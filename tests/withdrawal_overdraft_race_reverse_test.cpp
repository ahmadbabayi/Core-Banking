// ============================================================
// PREPARED, NOT RUN.
//
// Companion real-PostgreSQL race check for the opposite ordering of
// tests/withdrawal_overdraft_race_test.cpp. That harness commits the
// activation + cap BEFORE the withdrawal reads the policy. This one makes the
// withdrawal reader acquire its locks and read the policy BEFORE the activation
// writer can commit.
//
// Ordering is established explicitly, not by sleeping:
//   1. Reader connection: BEGIN, lock the account FOR UPDATE, take the product
//      gate (FOR SHARE OF p), capture one decision timestamp, read the policy.
//      It sees no activation/policy/grant and an effective limit of "0".
//   2. Writer thread: BEGIN, capture its backend pid, signal ready, then block
//      on SELECT ... FROM product FOR UPDATE (conflicts with the reader's
//      FOR SHARE).
//   3. Coordinator connection: polls pg_locks (bounded deadline) until the
//      writer's backend is observed waiting on the product lock.
//   4. Reader ROLLBACKs, releasing its locks.
//   5. Writer acquires the lock, inserts the activation + cap, and COMMITs.
//   6. Coordinator verifies the committed activation + cap.
//
// Bounded waits: writer statement_timeout, condition_variable wait_for, and a
// pg_locks polling deadline. The poll interval is a sleep, but ordering is
// established by the observed lock wait, not by the sleep.
//
// Preconditions (checked by the operator):
//   * migration 019 applied on the target database;
//   * --account-id exists and belongs to --product-id;
//   * the product has NO ACTIVE activation when the harness starts.
//
// This harness commits one activation + one current cap as the application
// role. It does not create a grant. DELETE is blocked by the guard triggers, so
// those two rows remain; the harness prints their ids. It does not install,
// replace or drop any database object.
//
// Compile (example):
//   g++ -std=c++17 -pthread -fPIC -I. \
//     tests/withdrawal_overdraft_race_reverse_test.cpp \
//     src/infrastructure/repository/balancerepository.cpp \
//     $(pkg-config --cflags --libs Qt5Core Qt5Sql) \
//     -o /tmp/opencode/withdrawal_overdraft_race_reverse_test
//
// Run (example; credentials come from ~/.pgpass, never on the command line):
//   /tmp/opencode/withdrawal_overdraft_race_reverse_test \
//     --host <HOST> --port <PORT> --db <DATABASE> --user <ROLE> \
//     --account-id <DEDICATED_ACCOUNT_ID> --product-id <DEDICATED_PRODUCT_ID> \
//     --cap 300.00000000
// ============================================================

#include "../src/infrastructure/repository/balancerepository.h"

#include <QCoreApplication>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QVariant>

#include <chrono>
#include <condition_variable>
#include <iostream>
#include <mutex>
#include <thread>

namespace {

int failures = 0;

void check(bool condition, const char* name)
{
    if (!condition)
    {
        ++failures;
        std::cerr << "FAIL: " << name << '\n';
    }
}

QSqlDatabase openConnection(
    const QString& name,
    const QString& host,
    int port,
    const QString& database,
    const QString& user)
{
    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QPSQL"), name);
    db.setHostName(host);
    db.setPort(port);
    db.setDatabaseName(database);
    db.setUserName(user);

    if (!db.open())
    {
        std::cerr << "cannot open connection " << name.toStdString()
                  << ": " << db.lastError().text().toStdString() << '\n';
    }

    return db;
}

bool exec(QSqlDatabase& db, const QString& sql)
{
    QSqlQuery query(db);

    if (!query.exec(sql))
    {
        std::cerr << "SQL failed: " << sql.toStdString()
                  << " -> " << query.lastError().text().toStdString() << '\n';
        return false;
    }

    return true;
}

QString scalar(QSqlDatabase& db, const QString& sql)
{
    QSqlQuery query(db);

    if (!query.exec(sql) || !query.next())
    {
        std::cerr << "scalar failed: " << sql.toStdString()
                  << " -> " << query.lastError().text().toStdString() << '\n';
        return QString();
    }

    return query.value(0).toString();
}

struct WriterState
{
    std::mutex mutex;
    std::condition_variable cv;
    bool ready = false;
    bool finished = false;
    bool failed = false;
    qint64 backendPid = 0;
    qint64 activationId = 0;
    QString error;

    void markReady(qint64 pid)
    {
        std::lock_guard<std::mutex> lock(mutex);
        backendPid = pid;
        ready = true;
        cv.notify_all();
    }

    void markFinished(bool ok, const QString& message, qint64 activation)
    {
        std::lock_guard<std::mutex> lock(mutex);
        failed = !ok;
        error = message;
        activationId = activation;
        finished = true;
        cv.notify_all();
    }

    bool waitReady(int milliseconds)
    {
        std::unique_lock<std::mutex> lock(mutex);
        cv.wait_for(
            lock,
            std::chrono::milliseconds(milliseconds),
            [this] { return ready || finished; });
        return ready;
    }

    bool waitFinished(int milliseconds)
    {
        std::unique_lock<std::mutex> lock(mutex);
        return cv.wait_for(
            lock,
            std::chrono::milliseconds(milliseconds),
            [this] { return finished; });
    }

    bool isFinished()
    {
        std::lock_guard<std::mutex> lock(mutex);
        return finished;
    }

    bool hasFailed()
    {
        std::lock_guard<std::mutex> lock(mutex);
        return failed;
    }

    qint64 pid()
    {
        std::lock_guard<std::mutex> lock(mutex);
        return backendPid;
    }

    qint64 activation()
    {
        std::lock_guard<std::mutex> lock(mutex);
        return activationId;
    }

    QString errorText()
    {
        std::lock_guard<std::mutex> lock(mutex);
        return error;
    }
};

void runWriter(
    QString host,
    int port,
    QString database,
    QString user,
    qint64 productId,
    QString cap,
    WriterState* state)
{
    QSqlDatabase writer = openConnection(
        QStringLiteral("race_reverse_writer"), host, port, database, user);

    if (!writer.isOpen())
    {
        state->markFinished(false, QStringLiteral("writer connection failed"), 0);
        return;
    }

    qint64 backendPid = 0;
    {
        QSqlQuery query(writer);
        if (query.exec(QStringLiteral("SELECT pg_backend_pid()")) && query.next())
            backendPid = query.value(0).toLongLong();
    }

    if (backendPid <= 0)
    {
        state->markFinished(false, QStringLiteral("writer backend pid unavailable"), 0);
        return;
    }

    if (!exec(writer, QStringLiteral("BEGIN")))
    {
        state->markFinished(false, QStringLiteral("writer BEGIN failed"), 0);
        return;
    }

    // Bound the lock wait so an unresponsive reader cannot hang the process.
    if (!exec(writer, QStringLiteral("SET LOCAL statement_timeout = '20s'")))
    {
        exec(writer, QStringLiteral("ROLLBACK"));
        state->markFinished(false, QStringLiteral("writer statement_timeout failed"), 0);
        return;
    }

    state->markReady(backendPid);

    // Blocks until the reader releases the product gate.
    {
        QSqlQuery lock(writer);
        lock.prepare(
            QStringLiteral(
                "SELECT id FROM public.product WHERE id = :product_id FOR UPDATE"));
        lock.bindValue(QStringLiteral(":product_id"), productId);

        if (!lock.exec() || !lock.next())
        {
            const QString message = lock.lastError().text();
            exec(writer, QStringLiteral("ROLLBACK"));
            state->markFinished(
                false,
                QStringLiteral("writer product lock failed: ") + message,
                0);
            return;
        }
    }

    qint64 activationId = 0;
    {
        QSqlQuery insert(writer);
        insert.prepare(
            QStringLiteral(
                "INSERT INTO public.product_overdraft_activation "
                "(product_id, status, effective_from, effective_to, created_at, created_by) "
                "VALUES (:product_id, 'ACTIVE', statement_timestamp(), NULL, "
                "        statement_timestamp(), 'race-reverse-test') "
                "RETURNING id"));
        insert.bindValue(QStringLiteral(":product_id"), productId);

        if (!insert.exec() || !insert.next())
        {
            const QString message = insert.lastError().text();
            exec(writer, QStringLiteral("ROLLBACK"));
            state->markFinished(
                false,
                QStringLiteral("writer activation insert failed: ") + message,
                0);
            return;
        }

        activationId = insert.value(0).toLongLong();
    }

    {
        QSqlQuery insert(writer);
        insert.prepare(
            QStringLiteral(
                "INSERT INTO public.product_overdraft_policy "
                "(activation_id, limit_amount, created_at, created_by, change_reason) "
                "VALUES (:activation_id, CAST(:cap AS NUMERIC), "
                "        statement_timestamp(), 'race-reverse-test', 'race-reverse-test')"));
        insert.bindValue(QStringLiteral(":activation_id"), activationId);
        insert.bindValue(QStringLiteral(":cap"), cap);

        if (!insert.exec())
        {
            const QString message = insert.lastError().text();
            exec(writer, QStringLiteral("ROLLBACK"));
            state->markFinished(
                false,
                QStringLiteral("writer policy insert failed: ") + message,
                0);
            return;
        }
    }

    if (!exec(writer, QStringLiteral("COMMIT")))
    {
        state->markFinished(false, QStringLiteral("writer COMMIT failed"), 0);
        return;
    }

    state->markFinished(true, QString(), activationId);
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    QString host;
    int port = 0;
    QString database;
    QString user;
    qint64 accountId = 0;
    qint64 productId = 0;
    QString cap = QStringLiteral("300.00000000");

    for (int i = 1; i < argc; ++i)
    {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        const auto next = [&]() -> QString {
            return (i + 1 < argc)
                ? QString::fromLocal8Bit(argv[++i])
                : QString();
        };

        if (arg == QStringLiteral("--host"))
            host = next();
        else if (arg == QStringLiteral("--port"))
            port = next().toInt();
        else if (arg == QStringLiteral("--db"))
            database = next();
        else if (arg == QStringLiteral("--user"))
            user = next();
        else if (arg == QStringLiteral("--account-id"))
            accountId = next().toLongLong();
        else if (arg == QStringLiteral("--product-id"))
            productId = next().toLongLong();
        else if (arg == QStringLiteral("--cap"))
            cap = next();
    }

    if (host.isEmpty() || port <= 0 || database.isEmpty() || user.isEmpty())
    {
        std::cerr << "--host, --port, --db and --user are required "
                     "(no localhost/corebanking defaults)\n";
        return 2;
    }

    if (accountId <= 0 || productId <= 0)
    {
        std::cerr << "--account-id and --product-id are required\n";
        return 2;
    }

    QSqlDatabase reader = openConnection(
        QStringLiteral("race_reverse_reader"), host, port, database, user);
    QSqlDatabase coordinator = openConnection(
        QStringLiteral("race_reverse_coordinator"), host, port, database, user);

    if (!reader.isOpen() || !coordinator.isOpen())
        return 2;

    // ---------------------------------------------------------
    // Preflight: fixture identity and a clean product.
    // ---------------------------------------------------------
    check(scalar(coordinator,
            QStringLiteral(
                "SELECT (to_regclass('public.product_overdraft_activation') IS NOT NULL "
                "    AND to_regclass('public.product_overdraft_policy') IS NOT NULL "
                "    AND to_regclass('public.account_overdraft_grant') IS NOT NULL)::text"))
              == QStringLiteral("true"),
          "migration 019 tables exist");

    check(scalar(coordinator,
            QStringLiteral(
                "SELECT count(*) FROM public.product WHERE id = %1")
                .arg(productId))
              == QStringLiteral("1"),
          "fixture product exists");

    check(scalar(coordinator,
            QStringLiteral(
                "SELECT count(*) FROM public.account "
                "WHERE id = %1 AND product_id = %2")
                .arg(accountId)
                .arg(productId))
              == QStringLiteral("1"),
          "fixture account exists and belongs to the product");

    check(scalar(coordinator,
            QStringLiteral(
                "SELECT count(*) FROM public.product_overdraft_activation "
                "WHERE product_id = %1 AND status = 'ACTIVE'")
                .arg(productId))
              == QStringLiteral("0"),
          "fixture product has no ACTIVE activation");

    // ---------------------------------------------------------
    // 1) Reader acquires the locks and reads the policy first.
    // ---------------------------------------------------------
    check(exec(reader, QStringLiteral("BEGIN")), "reader transaction starts");

    {
        QSqlQuery lock(reader);
        lock.prepare(
            QStringLiteral(
                "SELECT id FROM public.account WHERE id = :account_id FOR UPDATE"));
        lock.bindValue(QStringLiteral(":account_id"), accountId);
        check(lock.exec() && lock.next(), "reader locks the account FOR UPDATE");
    }

    BalanceRepository repository(reader);
    OperationError error;

    check(repository.lockWithdrawalProductGate(accountId, &error),
          "reader takes the product gate after the account lock");

    QString decisionTimestamp;
    check(repository.captureWithdrawalDecisionTimestamp(&decisionTimestamp, &error),
          "reader captures one decision timestamp");

    const WithdrawalOverdraftLimitResult limit =
        repository.readWithdrawalOverdraftLimit(
            accountId, productId, decisionTimestamp);

    check(limit.status == WithdrawalOverdraftLimitResult::Status::Resolved,
          "reader policy read resolves");
    check(limit.activationId == 0,
          "reader sees no activation before the writer commits");
    check(limit.policyId == 0,
          "reader sees no policy before the writer commits");
    check(limit.grantId == 0,
          "reader sees no grant before the writer commits");
    check(limit.effectiveLimit == QStringLiteral("0"),
          "reader resolves the effective limit to exactly zero");

    check(scalar(reader,
            QStringLiteral(
                "SELECT count(*) FROM public.product_overdraft_activation "
                "WHERE product_id = %1 AND status = 'ACTIVE'")
                .arg(productId))
              == QStringLiteral("0"),
          "reader sees no ACTIVE activation row before the writer commits");

    check(scalar(reader,
            QStringLiteral(
                "SELECT count(*) FROM public.product_overdraft_policy p "
                "JOIN public.product_overdraft_activation a ON a.id = p.activation_id "
                "WHERE a.product_id = %1 AND p.superseded_at IS NULL")
                .arg(productId))
              == QStringLiteral("0"),
          "reader sees no current policy row before the writer commits");

    check(scalar(reader,
            QStringLiteral(
                "SELECT count(*) FROM public.account_overdraft_grant "
                "WHERE account_id = %1 AND state = 'ACTIVE'")
                .arg(accountId))
              == QStringLiteral("0"),
          "reader sees no ACTIVE grant row before the writer commits");

    // ---------------------------------------------------------
    // 2) Writer starts and blocks on the product lock.
    // ---------------------------------------------------------
    WriterState state;
    std::thread writerThread(
        runWriter, host, port, database, user, productId, cap, &state);

    const bool ready = state.waitReady(10000);
    check(ready, "writer reached the product lock attempt");

    const qint64 writerPid = state.pid();
    check(writerPid > 0, "writer backend pid was captured");
    check(!state.hasFailed(), "writer started without an early error");

    // ---------------------------------------------------------
    // 3) Observe the writer actually waiting on the product lock.
    // ---------------------------------------------------------
    bool observedWaiting = false;
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::seconds(10);

    while (std::chrono::steady_clock::now() < deadline)
    {
        if (state.hasFailed() || state.isFinished())
            break;

        const QString waiting = scalar(
            coordinator,
            QStringLiteral(
                "SELECT count(*) FROM pg_locks l "
                "WHERE l.pid = %1 AND NOT l.granted "
                "  AND (l.relation = 'public.product'::regclass "
                "       OR l.locktype = 'tuple' "
                "       OR l.locktype = 'transactionid')")
                .arg(writerPid));

        if (waiting.toInt() > 0)
        {
            observedWaiting = true;
            break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    check(observedWaiting,
          "writer is observed waiting on the reader's product lock");

    // ---------------------------------------------------------
    // 4) Reader releases its locks; the writer must then complete.
    // ---------------------------------------------------------
    check(exec(reader, QStringLiteral("ROLLBACK")),
          "reader releases its locks");

    const bool finished = state.waitFinished(25000);
    check(finished, "writer finished after the reader released its locks");

    writerThread.join();

    check(!state.hasFailed(), "writer committed without error");
    if (state.hasFailed())
        std::cerr << "writer error: " << state.errorText().toStdString() << '\n';

    // ---------------------------------------------------------
    // 5) Verify the committed fixture rows.
    // ---------------------------------------------------------
    const qint64 activationId = state.activation();

    check(activationId > 0, "writer reported an activation id");
    check(scalar(coordinator,
            QStringLiteral(
                "SELECT count(*) FROM public.product_overdraft_activation "
                "WHERE id = %1 AND product_id = %2 AND status = 'ACTIVE'")
                .arg(activationId)
                .arg(productId))
              == QStringLiteral("1"),
          "committed activation is ACTIVE for the product");

    check(scalar(coordinator,
            QStringLiteral(
                "SELECT count(*) FROM public.product_overdraft_policy "
                "WHERE activation_id = %1 AND superseded_at IS NULL")
                .arg(activationId))
              == QStringLiteral("1"),
          "committed activation has exactly one current cap");

    check(scalar(coordinator,
            QStringLiteral(
                "SELECT limit_amount::text FROM public.product_overdraft_policy "
                "WHERE activation_id = %1 AND superseded_at IS NULL")
                .arg(activationId))
              == cap,
          "committed cap stores the exact decimal string");

    std::cout << "committed activation id=" << activationId
              << " product id=" << productId
              << " cap=" << cap.toStdString()
              << " (activation + policy rows remain; DELETE is blocked)\n";

    reader.close();
    coordinator.close();

    if (failures == 0)
    {
        std::cout << "WITHDRAWAL_OVERDRAFT_REVERSE_RACE_CHECKS_PASSED\n";
        return 0;
    }

    std::cerr << "TOTAL FAILURES: " << failures << '\n';
    return 1;
}
