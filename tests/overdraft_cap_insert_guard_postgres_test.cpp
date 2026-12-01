// ============================================================
// PREPARED, NOT RUN.
//
// Standalone real-PostgreSQL check for the migration-019 cap INSERT guard
// (public.trg_pop_guard). It is deliberately separate from the service-level
// editCap checks: editCap rejects an expired activation before any cap INSERT,
// so it never reaches the trigger. This harness exercises the trigger directly.
//
// What it proves (when run by the operator):
//   * An expired-but-ACTIVE activation with NO current cap is created as a
//     fixture.
//   * An otherwise valid cap INSERT whose created_at equals the activation's
//     effective_to is rejected by the trigger with the exact message
//     "cannot set a current cap on a naturally expired activation".
//   * No cap row is inserted. This is verified after ROLLBACK TO SAVEPOINT
//     while the activation fixture is still present, so the check is not
//     merely "the whole transaction was rolled back".
//   * The fixture transaction is rolled back, so no activation/cap row remains.
//   * The only residual effect is identity-sequence advancement, which
//     PostgreSQL does not roll back.
//
// Preconditions (checked by the operator):
//   * migration 019 applied on the target database;
//   * --product-id identifies a dedicated product with NO ACTIVE activation
//     and no activation period overlapping the fixture window
//     [now-60d, now-30d).
//
// This harness writes one activation fixture and attempts one cap INSERT, all
// inside a transaction that is rolled back. It does not install, replace or
// drop any database object. It never COMMITs.
//
// Compile (example):
//   g++ -std=c++17 -fPIC -I. tests/overdraft_cap_insert_guard_postgres_test.cpp \
//     $(pkg-config --cflags --libs Qt5Core Qt5Sql) \
//     -o /tmp/opencode/overdraft_cap_insert_guard_postgres_test
//
// Run (example; credentials come from ~/.pgpass, never on the command line):
//   /tmp/opencode/overdraft_cap_insert_guard_postgres_test \
//     --host <HOST> --port <PORT> --db <DATABASE> --user <ROLE> \
//     --product-id <DEDICATED_PRODUCT_ID>
// ============================================================

#include <QCoreApplication>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QVariant>

#include <iostream>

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

QString sequenceLastValue(QSqlDatabase& db, const QString& table)
{
    const QString sequence = scalar(
        db,
        QStringLiteral("SELECT pg_get_serial_sequence('public.%1', 'id')")
            .arg(table));

    if (sequence.isEmpty())
        return QStringLiteral("<none>");

    return scalar(db, QStringLiteral("SELECT last_value FROM %1").arg(sequence));
}

} // namespace

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    QString host;
    int port = 0;
    QString database;
    QString user;
    qint64 productId = 0;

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
        else if (arg == QStringLiteral("--product-id"))
            productId = next().toLongLong();
    }

    if (host.isEmpty() || port <= 0 || database.isEmpty() || user.isEmpty())
    {
        std::cerr << "--host, --port, --db and --user are required "
                     "(no localhost/corebanking defaults)\n";
        return 2;
    }

    if (productId <= 0)
    {
        std::cerr << "--product-id is required\n";
        return 2;
    }

    QSqlDatabase db = openConnection(
        QStringLiteral("cap_guard_test"), host, port, database, user);

    if (!db.isOpen())
        return 2;

    // ---------------------------------------------------------
    // Preflight: migration objects and a clean fixture window.
    // ---------------------------------------------------------
    check(scalar(db,
            QStringLiteral(
                "SELECT (to_regclass('public.product_overdraft_activation') IS NOT NULL "
                "    AND to_regclass('public.product_overdraft_policy') IS NOT NULL "
                "    AND to_regclass('public.account_overdraft_grant') IS NOT NULL)::text"))
              == QStringLiteral("true"),
          "migration 019 tables exist");

    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM pg_trigger t "
                "JOIN pg_class c ON c.oid = t.tgrelid "
                "JOIN pg_namespace n ON n.oid = c.relnamespace "
                "WHERE n.nspname = 'public' "
                "  AND c.relname = 'product_overdraft_policy' "
                "  AND t.tgname = 'trg_pop_guard' "
                "  AND t.tgenabled = 'O' "
                "  AND NOT t.tgisinternal"))
              == QStringLiteral("1"),
          "cap guard trigger trg_pop_guard exists and is enabled");

    check(scalar(db,
            QStringLiteral(
                "SELECT (position('naturally expired activation' in p.prosrc) > 0)::text "
                "FROM pg_proc p "
                "JOIN pg_namespace n ON n.oid = p.pronamespace "
                "WHERE n.nspname = 'public' AND p.proname = 'trg_pop_guard'"))
              == QStringLiteral("true"),
          "trg_pop_guard contains the expiry guard");

    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM public.product WHERE id = %1")
                .arg(productId))
              == QStringLiteral("1"),
          "fixture product exists");

    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM public.product_overdraft_activation "
                "WHERE product_id = %1 AND status = 'ACTIVE'")
                .arg(productId))
              == QStringLiteral("0"),
          "fixture product has no ACTIVE activation");

    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM public.product_overdraft_activation "
                "WHERE product_id = %1 "
                "  AND tstzrange(effective_from, LEAST(effective_to, revoked_at), '[)') "
                "      && tstzrange(statement_timestamp() - interval '60 days', "
                "                   statement_timestamp() - interval '30 days', '[)')")
                .arg(productId))
              == QStringLiteral("0"),
          "fixture product has no activation period overlapping the fixture window");

    const QString activationSequenceBefore =
        sequenceLastValue(db, QStringLiteral("product_overdraft_activation"));
    const QString policySequenceBefore =
        sequenceLastValue(db, QStringLiteral("product_overdraft_policy"));

    // ---------------------------------------------------------
    // Fixture transaction (never committed).
    // ---------------------------------------------------------
    check(exec(db, QStringLiteral("BEGIN")), "fixture transaction starts");

    qint64 activationId = 0;
    {
        QSqlQuery insert(db);
        insert.prepare(
            QStringLiteral(
                "INSERT INTO public.product_overdraft_activation "
                "(product_id, status, effective_from, effective_to, created_at, created_by) "
                "VALUES (:product_id, 'ACTIVE', "
                "        statement_timestamp() - interval '60 days', "
                "        statement_timestamp() - interval '30 days', "
                "        statement_timestamp() - interval '60 days', "
                "        'cap-guard-test') "
                "RETURNING id"));
        insert.bindValue(QStringLiteral(":product_id"), productId);

        if (!insert.exec() || !insert.next())
        {
            std::cerr << "expired activation fixture failed: "
                      << insert.lastError().text().toStdString() << '\n';
            exec(db, QStringLiteral("ROLLBACK"));
            return 2;
        }

        activationId = insert.value(0).toLongLong();
    }

    check(activationId > 0, "expired-but-ACTIVE activation fixture inserted");

    // No cap exists for this activation: the INSERT must fail on the expiry
    // guard, not on the one-current-cap unique index.
    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM public.product_overdraft_policy "
                "WHERE activation_id = %1")
                .arg(activationId))
              == QStringLiteral("0"),
          "activation fixture has no current cap");

    check(exec(db, QStringLiteral("SAVEPOINT cap_attempt")),
          "cap attempt savepoint created");

    // created_at is the activation's exact effective_to, so effective_to ==
    // created_at (the boundary that must count as expired). The timestamp is
    // read back as text at microsecond precision and cast back, so no
    // precision is lost and no named placeholder is reused.
    const QString effectiveTo = scalar(
        db,
        QStringLiteral(
            "SELECT to_char(effective_to AT TIME ZONE 'UTC', "
            "'YYYY-MM-DD HH24:MI:SS.US') || '+00' "
            "FROM public.product_overdraft_activation WHERE id = %1")
            .arg(activationId));
    check(!effectiveTo.isEmpty(), "expired activation effective_to is readable");

    QSqlQuery capInsert(db);
    capInsert.prepare(
        QStringLiteral(
            "INSERT INTO public.product_overdraft_policy "
            "(activation_id, limit_amount, created_at, created_by, change_reason) "
            "VALUES (:activation_id, CAST('100.00000000' AS NUMERIC), "
            "        CAST(:created_at AS TIMESTAMPTZ), "
            "        'cap-guard-test', 'cap guard boundary')"));
    capInsert.bindValue(QStringLiteral(":activation_id"), activationId);
    capInsert.bindValue(QStringLiteral(":created_at"), effectiveTo);

    const bool inserted = capInsert.exec();
    const QSqlError capError = capInsert.lastError();
    const QString capErrorText =
        capError.databaseText() + QLatin1Char('\n') + capError.text();

    check(!inserted, "cap INSERT at the expiry boundary is rejected");
    check(capErrorText.contains(
              QStringLiteral("cannot set a current cap on a naturally expired activation")),
          "cap INSERT is rejected by the exact trigger message");
    check(capError.nativeErrorCode() == QStringLiteral("P0001"),
          "cap INSERT failure has SQLSTATE P0001 (RAISE EXCEPTION)");

    std::cout << "cap INSERT SQLSTATE=" << capError.nativeErrorCode().toStdString()
              << " databaseText=" << capError.databaseText().toStdString() << '\n';

    check(exec(db, QStringLiteral("ROLLBACK TO SAVEPOINT cap_attempt")),
          "savepoint rollback clears the aborted cap INSERT");

    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM public.product_overdraft_policy "
                "WHERE activation_id = %1")
                .arg(activationId))
              == QStringLiteral("0"),
          "no cap row exists after the rejected INSERT");

    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM public.product_overdraft_activation "
                "WHERE id = %1")
                .arg(activationId))
              == QStringLiteral("1"),
          "activation fixture is still present inside the transaction");

    check(exec(db, QStringLiteral("ROLLBACK")), "fixture transaction rolls back");

    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM public.product_overdraft_activation "
                "WHERE id = %1")
                .arg(activationId))
              == QStringLiteral("0"),
          "activation fixture is gone after rollback");

    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM public.product_overdraft_policy "
                "WHERE activation_id = %1")
                .arg(activationId))
              == QStringLiteral("0"),
          "no cap row remains after rollback");

    const QString activationSequenceAfter =
        sequenceLastValue(db, QStringLiteral("product_overdraft_activation"));
    const QString policySequenceAfter =
        sequenceLastValue(db, QStringLiteral("product_overdraft_policy"));

    std::cout << "residual: activation sequence last_value before="
              << activationSequenceBefore.toStdString()
              << " after=" << activationSequenceAfter.toStdString()
              << "; policy sequence before=" << policySequenceBefore.toStdString()
              << " after=" << policySequenceAfter.toStdString()
              << " (identity sequences are not rolled back)\n";
    std::cout << "fixture activation id consumed=" << activationId << '\n';

    if (failures == 0)
    {
        std::cout << "OVERDRAFT_CAP_INSERT_GUARD_CHECKS_PASSED\n";
        return 0;
    }

    std::cerr << "TOTAL FAILURES: " << failures << '\n';
    return 1;
}
