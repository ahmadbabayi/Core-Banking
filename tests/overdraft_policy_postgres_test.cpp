// ============================================================
// PREPARED, NOT RUN.
//
// Real PostgreSQL harness for the internal overdraft-policy writes. It is
// separate from tests/overdraft_policy_orchestration_test.cpp, which is a fake
// orchestration test and cannot observe real trigger/constraint behaviour.
//
// What this harness proves (when run by the operator):
//   * activateProduct creates an ACTIVE activation and its current cap.
//   * editCap supersedes the current cap and inserts a new current cap that
//     keeps the same activation id.
//   * revokeActivation followed by activateProduct creates a new activation id
//     and the old grant stays tied to the old id, so the new period resolves to
//     no grant and an effective limit of "0".
//   * editCap on an expired-but-ACTIVE activation is rejected and leaves the
//     original cap current with no new version.
//   * natural-expiry reactivation closes the old ACTIVE row without changing
//     its effective_to, inserts a new activation with a new id, and leaves the
//     old grant tied to the old activation so it is not used by the new
//     activation (readWithdrawalOverdraftLimit resolves to "0").
//   * a failed replacement rolls back the supersession, leaving the old grant
//     ACTIVE. This is checked twice: once by driving the repository manually,
//     and once by calling the service with valid input while an isolated
//     test-only trigger forces the replacement INSERT to fail. In the service
//     case the harness never calls rollback on the service's behalf; it verifies
//     the outcome from a second, independent connection.
//
// Preconditions (checked by the operator):
//   * migration 019 applied on the local development database;
//   * the product has NO active activation when the harness starts;
//   * the account belongs to that product.
//
// This harness writes fixture rows (activation/cap/grant) as the application
// role because there is no registered admin write route. Triggers block DELETE,
// so the harness is one-shot per dedicated product and prints the created ids.
// The forced-INSERT-failure case installs a temporary test-only trigger and
// removes it again; that is DDL and must be approved for the development
// database before running this harness. Run only against the local development
// database and only after approval.
//
// Compile (example):
//   g++ -std=c++17 -fPIC -I. tests/overdraft_policy_postgres_test.cpp \
//     src/application/overdraftpolicyservice.cpp \
//     src/infrastructure/overdraftpolicyunitofwork.cpp \
//     src/infrastructure/repository/overdraftpolicyrepository.cpp \
//     src/infrastructure/repository/balancerepository.cpp \
//     $(pkg-config --cflags --libs Qt5Core Qt5Sql) \
//     -o /tmp/opencode/overdraft_policy_postgres_test
//
// Run (example; credentials come from ~/.pgpass, never on the command line):
//   /tmp/opencode/overdraft_policy_postgres_test \
//     --host <HOST> --port <PORT> --db <DATABASE> --user <ROLE> \
//     --product-id <DEDICATED_PRODUCT_ID> --account-id <DEDICATED_ACCOUNT_ID>
//
// All target and fixture parameters are required; there are no
// localhost/corebanking defaults. Case F (the forced-INSERT-failure trigger) is
// opt-in and refuses to run when --db is corebanking:
//     --enable-case-f
// ============================================================

#include "../src/application/overdraftpolicyservice.h"
#include "../src/infrastructure/overdraftpolicyunitofwork.h"
#include "../src/infrastructure/repository/balancerepository.h"
#include "../src/infrastructure/repository/overdraftpolicyrepository.h"

#include <QCoreApplication>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QVariant>

#include <iostream>

namespace {

int failures = 0;

const QString kForcedInsertMarker =
    QStringLiteral("force-replacement-insert-failure");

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

qint64 insertExpiredActivationFixture(
    QSqlDatabase& db,
    qint64 productId)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO product_overdraft_activation "
            "(product_id, status, effective_from, effective_to, created_at, created_by) "
            "VALUES (:product_id, 'ACTIVE', "
            "        statement_timestamp() - interval '60 days', "
            "        statement_timestamp() - interval '30 days', "
            "        statement_timestamp() - interval '60 days', "
            "        'postgres-test') "
            "RETURNING id"));
    query.bindValue(QStringLiteral(":product_id"), productId);

    if (!query.exec() || !query.next())
    {
        std::cerr << "expired activation fixture failed: "
                  << query.lastError().text().toStdString() << '\n';
        return 0;
    }

    return query.value(0).toLongLong();
}

qint64 insertCapFixture(
    QSqlDatabase& db,
    qint64 activationId,
    const QString& limit)
{
    // created_at is backdated to before the activation expiry so the fixture
    // represents a cap that was legitimately current while the activation was
    // still valid. The cap-insert guard compares the activation expiry with
    // this writer timestamp, not with the current wall clock.
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO product_overdraft_policy "
            "(activation_id, limit_amount, created_at, created_by, change_reason) "
            "VALUES (:activation_id, CAST(:limit AS NUMERIC), "
            "        statement_timestamp() - interval '60 days', "
            "        'postgres-test', 'fixture') "
            "RETURNING id"));
    query.bindValue(QStringLiteral(":activation_id"), activationId);
    query.bindValue(QStringLiteral(":limit"), limit);

    if (!query.exec() || !query.next())
    {
        std::cerr << "cap fixture failed: "
                  << query.lastError().text().toStdString() << '\n';
        return 0;
    }

    return query.value(0).toLongLong();
}

qint64 insertGrantFixture(
    QSqlDatabase& db,
    qint64 accountId,
    qint64 activationId,
    const QString& limit)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO account_overdraft_grant "
            "(account_id, activation_id, limit_amount, state, "
            " effective_from, effective_to, created_at, created_by, change_reason) "
            "VALUES (:account_id, :activation_id, CAST(:limit AS NUMERIC), 'ACTIVE', "
            "        statement_timestamp() - interval '60 days', "
            "        statement_timestamp() - interval '30 days', "
            "        statement_timestamp() - interval '60 days', "
            "        'postgres-test', 'fixture') "
            "RETURNING id"));
    query.bindValue(QStringLiteral(":account_id"), accountId);
    query.bindValue(QStringLiteral(":activation_id"), activationId);
    query.bindValue(QStringLiteral(":limit"), limit);

    if (!query.exec() || !query.next())
    {
        std::cerr << "grant fixture failed: "
                  << query.lastError().text().toStdString() << '\n';
        return 0;
    }

    return query.value(0).toLongLong();
}

// Test-only fixture: a BEFORE INSERT trigger that raises only when the new
// grant carries the marker change_reason. It is installed just before the
// service-level replacement case and removed immediately afterwards.
bool installForcedInsertFailureTrigger(QSqlDatabase& db)
{
    return exec(db,
            QStringLiteral(
                "CREATE OR REPLACE FUNCTION public.trg_aog_force_fail_fn() "
                "RETURNS trigger LANGUAGE plpgsql AS $$ "
                "BEGIN "
                "    IF NEW.change_reason = 'force-replacement-insert-failure' THEN "
                "        RAISE EXCEPTION 'forced replacement insert failure'; "
                "    END IF; "
                "    RETURN NEW; "
                "END; "
                "$$"))
        && exec(db,
            QStringLiteral(
                "DROP TRIGGER IF EXISTS trg_aog_force_fail "
                "ON public.account_overdraft_grant"))
        && exec(db,
            QStringLiteral(
                "CREATE TRIGGER trg_aog_force_fail "
                "BEFORE INSERT ON public.account_overdraft_grant "
                "FOR EACH ROW EXECUTE FUNCTION public.trg_aog_force_fail_fn()"));
}

bool removeForcedInsertFailureTrigger(QSqlDatabase& db)
{
    return exec(db,
            QStringLiteral(
                "DROP TRIGGER IF EXISTS trg_aog_force_fail "
                "ON public.account_overdraft_grant"))
        && exec(db,
            QStringLiteral(
                "DROP FUNCTION IF EXISTS public.trg_aog_force_fail_fn()"));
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
    qint64 accountId = 0;
    bool enableCaseF = false;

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
        else if (arg == QStringLiteral("--account-id"))
            accountId = next().toLongLong();
        else if (arg == QStringLiteral("--enable-case-f"))
            enableCaseF = true;
    }

    if (host.isEmpty() || port <= 0 || database.isEmpty() || user.isEmpty())
    {
        std::cerr << "--host, --port, --db and --user are required "
                     "(no localhost/corebanking defaults)\n";
        return 2;
    }

    if (productId <= 0 || accountId <= 0)
    {
        std::cerr << "--product-id and --account-id are required\n";
        return 2;
    }

    if (enableCaseF && database == QStringLiteral("corebanking"))
    {
        std::cerr << "Case F is disabled on the main database (corebanking); "
                     "use an explicitly approved disposable target\n";
        return 2;
    }

    QSqlDatabase db = openConnection(
        QStringLiteral("policy_test"), host, port, database, user);

    if (!db.isOpen())
        return 2;

    const QString activeCount = scalar(
        db,
        QStringLiteral(
            "SELECT count(*) FROM product_overdraft_activation "
            "WHERE product_id = %1 AND status = 'ACTIVE'").arg(productId));

    if (activeCount != QStringLiteral("0"))
    {
        std::cerr << "product " << productId << " already has an ACTIVE activation; "
                  << "use a dedicated clean product\n";
        return 2;
    }

    OverdraftPolicyUnitOfWorkFactory unitOfWorkFactory(db);
    OverdraftPolicyService service(unitOfWorkFactory);

    // ---------------------------------------------------------
    // A. Activation, cap edit, grant creation.
    // ---------------------------------------------------------
    const OverdraftPolicyResult activationA = service.activateProduct(
        productId,
        QStringLiteral("500.00000000"),
        QString(),
        QStringLiteral("postgres-test"),
        QStringLiteral("initial activation"));

    check(activationA.status == OverdraftPolicyResult::Status::Completed,
          "activateProduct completes");
    check(activationA.activationId > 0,
          "activateProduct returns an activation id");
    check(activationA.policyId > 0,
          "activateProduct returns a cap id");

    const qint64 activationAId = activationA.activationId;

    check(scalar(db,
            QStringLiteral(
                "SELECT status FROM product_overdraft_activation WHERE id = %1")
                .arg(activationAId)) == QStringLiteral("ACTIVE"),
          "activation row is ACTIVE");
    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM product_overdraft_policy "
                "WHERE activation_id = %1 AND superseded_at IS NULL")
                .arg(activationAId)) == QStringLiteral("1"),
          "activation has exactly one current cap");

    const OverdraftPolicyResult capEditA = service.editCap(
        activationAId,
        QStringLiteral("600.00000000"),
        QStringLiteral("postgres-test"),
        QStringLiteral("raise cap"),
        QStringLiteral("old cap"));

    check(capEditA.status == OverdraftPolicyResult::Status::Completed,
          "editCap completes");
    check(capEditA.activationId == activationAId,
          "editCap keeps the activation id");
    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM product_overdraft_policy "
                "WHERE activation_id = %1 AND superseded_at IS NULL")
                .arg(activationAId)) == QStringLiteral("1"),
          "cap edit leaves exactly one current cap");
    check(scalar(db,
            QStringLiteral(
                "SELECT limit_amount::text FROM product_overdraft_policy "
                "WHERE id = %1").arg(capEditA.policyId)) ==
              QStringLiteral("600.00000000"),
          "cap edit stores the exact new limit");

    const OverdraftPolicyResult grantA = service.createGrant(
        accountId,
        activationAId,
        QStringLiteral("100.00000000"),
        QString(),
        QStringLiteral("postgres-test"),
        QStringLiteral("initial grant"));

    check(grantA.status == OverdraftPolicyResult::Status::Completed,
          "createGrant completes");
    check(grantA.grantId > 0, "createGrant returns a grant id");

    // ---------------------------------------------------------
    // B. revokeActivation followed by activateProduct.
    // ---------------------------------------------------------
    const OverdraftPolicyResult revokedA = service.revokeActivation(
        activationAId,
        QStringLiteral("postgres-test"),
        QStringLiteral("explicit revocation"));

    check(revokedA.status == OverdraftPolicyResult::Status::Completed,
          "revokeActivation completes");

    const OverdraftPolicyResult activationB = service.activateProduct(
        productId,
        QStringLiteral("400.00000000"),
        QString(),
        QStringLiteral("postgres-test"),
        QStringLiteral("activation after explicit revocation"));

    check(activationB.status == OverdraftPolicyResult::Status::Completed,
          "activateProduct after explicit revocation completes");
    check(activationB.activationId > 0 &&
              activationB.activationId != activationAId,
          "activation after revocation returns a new activation id");
    check(scalar(db,
            QStringLiteral(
                "SELECT status FROM product_overdraft_activation WHERE id = %1")
                .arg(activationB.activationId)) == QStringLiteral("ACTIVE"),
          "new activation after revocation is ACTIVE");
    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM product_overdraft_policy "
                "WHERE activation_id = %1 AND superseded_at IS NULL")
                .arg(activationB.activationId)) == QStringLiteral("1"),
          "new activation after revocation has its initial cap");
    check(scalar(db,
            QStringLiteral(
                "SELECT activation_id FROM account_overdraft_grant WHERE id = %1")
                .arg(grantA.grantId)) == QString::number(activationAId),
          "old grant stays tied to the revoked activation id");

    const QString decisionTimestampB = scalar(db,
        QStringLiteral(
            "SELECT to_char(statement_timestamp() AT TIME ZONE 'UTC', "
            "'YYYY-MM-DD HH24:MI:SS.US') || '+00'"));

    BalanceRepository balanceRepository(db);
    const WithdrawalOverdraftLimitResult limitB =
        balanceRepository.readWithdrawalOverdraftLimit(
            accountId, productId, decisionTimestampB);

    check(limitB.status == WithdrawalOverdraftLimitResult::Status::Resolved,
          "withdrawal policy read resolves after revocation and activation");
    check(limitB.activationId == activationB.activationId,
          "withdrawal policy read uses the new activation after revocation");
    check(limitB.grantId == 0,
          "withdrawal policy read does not use the old revoked-period grant");
    check(limitB.effectiveLimit == QStringLiteral("0"),
          "old grant does not become valid in the new activation period");

    // ---------------------------------------------------------
    // C. editCap on an expired-but-ACTIVE activation.
    // ---------------------------------------------------------
    const OverdraftPolicyResult revokedB = service.revokeActivation(
        activationB.activationId,
        QStringLiteral("postgres-test"),
        QStringLiteral("free the active slot for the expiry fixture"));

    check(revokedB.status == OverdraftPolicyResult::Status::Completed,
          "second revokeActivation completes");

    const qint64 expiredActivationId =
        insertExpiredActivationFixture(db, productId);
    check(expiredActivationId > 0, "expired activation fixture inserted");

    const qint64 expiredCapId = insertCapFixture(
        db, expiredActivationId, QStringLiteral("300.00000000"));
    check(expiredCapId > 0, "expired cap fixture inserted");

    const OverdraftPolicyResult editExpired = service.editCap(
        expiredActivationId,
        QStringLiteral("350.00000000"),
        QStringLiteral("postgres-test"),
        QStringLiteral("raise expired cap"),
        QStringLiteral("old expired cap"));

    check(editExpired.status == OverdraftPolicyResult::Status::Rejected,
          "editCap rejects an expired-but-ACTIVE activation");
    check(editExpired.code == QStringLiteral("OVERDRAFT_ACTIVATION_EXPIRED"),
          "expired editCap keeps the expiry rejection code");
    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM product_overdraft_policy "
                "WHERE activation_id = %1 AND superseded_at IS NULL")
                .arg(expiredActivationId)) == QStringLiteral("1"),
          "expired editCap leaves exactly one current cap");
    check(scalar(db,
            QStringLiteral(
                "SELECT id FROM product_overdraft_policy "
                "WHERE activation_id = %1 AND superseded_at IS NULL")
                .arg(expiredActivationId)) == QString::number(expiredCapId),
          "expired editCap leaves the original cap current");
    check(scalar(db,
            QStringLiteral(
                "SELECT limit_amount::text FROM product_overdraft_policy "
                "WHERE id = %1").arg(expiredCapId)) ==
              QStringLiteral("300.00000000"),
          "expired editCap does not change the original cap limit");
    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM product_overdraft_policy "
                "WHERE activation_id = %1").arg(expiredActivationId)) ==
              QStringLiteral("1"),
          "expired editCap creates no new cap version");

    // ---------------------------------------------------------
    // D. Natural-expiry reactivation and old-grant invalidation.
    // ---------------------------------------------------------
    const qint64 expiredGrantId = insertGrantFixture(
        db, accountId, expiredActivationId, QStringLiteral("50.00000000"));
    check(expiredGrantId > 0, "expired grant fixture inserted");

    const QString originalExpiry = scalar(db,
        QStringLiteral(
            "SELECT to_char(effective_to AT TIME ZONE 'UTC', "
            "'YYYY-MM-DD HH24:MI:SS.US') || '+00' "
            "FROM product_overdraft_activation WHERE id = %1")
            .arg(expiredActivationId));

    const OverdraftPolicyResult reactivation = service.reactivateProduct(
        productId,
        QStringLiteral("400.00000000"),
        QString(),
        QStringLiteral("postgres-test"),
        QStringLiteral("reactivation"),
        QStringLiteral("natural expiry"));

    check(reactivation.status == OverdraftPolicyResult::Status::Completed,
          "reactivateProduct completes");
    check(reactivation.activationId > 0 &&
              reactivation.activationId != expiredActivationId,
          "reactivation returns a new activation id");
    check(scalar(db,
            QStringLiteral(
                "SELECT status FROM product_overdraft_activation WHERE id = %1")
                .arg(expiredActivationId)) == QStringLiteral("REVOKED"),
          "old activation is REVOKED");
    check(scalar(db,
            QStringLiteral(
                "SELECT to_char(effective_to AT TIME ZONE 'UTC', "
                "'YYYY-MM-DD HH24:MI:SS.US') || '+00' "
                "FROM product_overdraft_activation WHERE id = %1")
                .arg(expiredActivationId)) == originalExpiry,
          "reactivation does not change the old effective_to");
    check(scalar(db,
            QStringLiteral(
                "SELECT status FROM product_overdraft_activation WHERE id = %1")
                .arg(reactivation.activationId)) == QStringLiteral("ACTIVE"),
          "new activation is ACTIVE");
    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM product_overdraft_policy "
                "WHERE activation_id = %1 AND superseded_at IS NULL")
                .arg(reactivation.activationId)) == QStringLiteral("1"),
          "new activation has its initial cap");
    check(scalar(db,
            QStringLiteral(
                "SELECT state FROM account_overdraft_grant WHERE id = %1")
                .arg(expiredGrantId)) == QStringLiteral("ACTIVE"),
          "old grant row is untouched");
    check(scalar(db,
            QStringLiteral(
                "SELECT activation_id FROM account_overdraft_grant WHERE id = %1")
                .arg(expiredGrantId)) == QString::number(expiredActivationId),
          "old grant stays tied to the old activation");

    const QString decisionTimestamp = scalar(db,
        QStringLiteral(
            "SELECT to_char(statement_timestamp() AT TIME ZONE 'UTC', "
            "'YYYY-MM-DD HH24:MI:SS.US') || '+00'"));

    const WithdrawalOverdraftLimitResult limit =
        balanceRepository.readWithdrawalOverdraftLimit(
            accountId, productId, decisionTimestamp);

    check(limit.status == WithdrawalOverdraftLimitResult::Status::Resolved,
          "withdrawal policy read resolves after reactivation");
    check(limit.activationId == reactivation.activationId,
          "withdrawal policy read uses the new activation");
    check(limit.grantId == 0,
          "withdrawal policy read does not use the old grant");
    check(limit.effectiveLimit == QStringLiteral("0"),
          "old grant does not become valid in the new activation period");

    // ---------------------------------------------------------
    // E. Database-level manual rollback of a supersession.
    // ---------------------------------------------------------
    const OverdraftPolicyResult grantR = service.createGrant(
        accountId,
        reactivation.activationId,
        QStringLiteral("80.00000000"),
        QString(),
        QStringLiteral("postgres-test"),
        QStringLiteral("new activation grant"));

    check(grantR.status == OverdraftPolicyResult::Status::Completed,
          "createGrant on the new activation completes");

    {
        OverdraftPolicyRepository repository(db);
        OperationError error;

        check(db.transaction(), "manual transaction starts");

        check(repository.lockAccount(accountId, &error),
              "manual transaction locks the account");
        check(repository.lockProductShared(productId, &error),
              "manual transaction locks the product shared");

        QString timestamp;

        check(repository.captureTimestamp(&timestamp, &error),
              "manual transaction captures a timestamp");

        OverdraftGrantRecord current;

        check(repository.readCurrentGrant(
                  accountId, reactivation.activationId, &current, &error),
              "manual transaction reads the current grant");
        check(current.found, "manual transaction finds the current grant");

        check(repository.supersedeGrant(
                  current.id, timestamp,
                  QStringLiteral("postgres-test"),
                  QStringLiteral("forced replacement"),
                  &error),
              "manual transaction supersedes the current grant");

        // A 9-decimal limit violates ck_aog_limit_scale, so the insert fails
        // after the supersession. The rollback must restore the old grant.
        qint64 failedGrantId = 0;
        const bool inserted = repository.insertGrant(
            accountId,
            reactivation.activationId,
            QStringLiteral("1.123456789"),
            timestamp,
            QString(),
            QStringLiteral("postgres-test"),
            QStringLiteral("forced replacement"),
            &failedGrantId,
            &error);

        check(!inserted, "invalid replacement insert fails");

        check(db.rollback(), "manual transaction rolls back");
    }

    check(scalar(db,
            QStringLiteral(
                "SELECT state FROM account_overdraft_grant WHERE id = %1")
                .arg(grantR.grantId)) == QStringLiteral("ACTIVE"),
          "manual rollback restores the old grant as ACTIVE");
    check(scalar(db,
            QStringLiteral(
                "SELECT count(*) FROM account_overdraft_grant "
                "WHERE account_id = %1 AND activation_id = %2 AND state = 'ACTIVE'")
                .arg(accountId)
                .arg(reactivation.activationId)) == QStringLiteral("1"),
          "manual rollback leaves exactly one ACTIVE grant");

    // ---------------------------------------------------------
    // F. Service-level replacement whose INSERT fails after supersession.
    //
    // The service is called with valid input; an isolated test-only trigger
    // makes the replacement INSERT fail. The service owns begin/commit/rollback,
    // so the harness must not call rollback on its behalf. The outcome is
    // verified from a second, independent connection.
    //
    // This case installs and drops a trigger/function on the shared
    // public.account_overdraft_grant table, so it is opt-in (--enable-case-f)
    // and refuses to run when --db is corebanking.
    // ---------------------------------------------------------
    if (!enableCaseF)
    {
        std::cout << "Case F skipped: pass --enable-case-f on an explicitly "
                     "approved disposable target to run the forced-INSERT-failure "
                     "case (it installs a temporary trigger/function).\n";
    }
    else
    {
        const bool triggerInstalled = installForcedInsertFailureTrigger(db);
        check(triggerInstalled, "forced insert failure trigger installed");

        const OverdraftPolicyResult replaceFailed = service.replaceGrant(
            accountId,
            reactivation.activationId,
            QStringLiteral("90.00000000"),
            QString(),
            QStringLiteral("postgres-test"),
            kForcedInsertMarker,
            QStringLiteral("forced replacement supersede"));

        check(replaceFailed.status == OverdraftPolicyResult::Status::Failed,
              "service replaceGrant reports failure when the insert fails");
        check(replaceFailed.code == QStringLiteral("OVERDRAFT_GRANT_INSERT_FAILED"),
              "service replaceGrant keeps the insert failure code");

        const bool triggerRemoved = removeForcedInsertFailureTrigger(db);
        check(triggerRemoved, "forced insert failure trigger removed");

        {
            QSqlDatabase verifyDb = openConnection(
                QStringLiteral("policy_test_verify"),
                host, port, database, user);

            if (verifyDb.isOpen())
            {
                check(scalar(verifyDb,
                        QStringLiteral(
                            "SELECT state FROM account_overdraft_grant WHERE id = %1")
                            .arg(grantR.grantId)) == QStringLiteral("ACTIVE"),
                      "independent connection sees the original grant ACTIVE");
                check(scalar(verifyDb,
                        QStringLiteral(
                            "SELECT (superseded_at IS NULL)::text "
                            "FROM account_overdraft_grant WHERE id = %1")
                            .arg(grantR.grantId)) == QStringLiteral("true"),
                      "independent connection sees the original grant not superseded");
                check(scalar(verifyDb,
                        QStringLiteral(
                            "SELECT limit_amount::text "
                            "FROM account_overdraft_grant WHERE id = %1")
                            .arg(grantR.grantId)) == QStringLiteral("80.00000000"),
                      "independent connection sees the original grant limit unchanged");
                check(scalar(verifyDb,
                        QStringLiteral(
                            "SELECT count(*) FROM account_overdraft_grant "
                            "WHERE account_id = %1 AND activation_id = %2")
                            .arg(accountId)
                            .arg(reactivation.activationId)) == QStringLiteral("1"),
                      "independent connection sees no committed replacement grant");

                verifyDb.close();
            }
            else
            {
                check(false, "independent verification connection opened");
            }
        }

        QSqlDatabase::removeDatabase(QStringLiteral("policy_test_verify"));
    }

    std::cout << "created activation id=" << activationAId
              << " post-revocation activation id=" << activationB.activationId
              << " expired fixture id=" << expiredActivationId
              << " reactivated id=" << reactivation.activationId
              << " grant id=" << grantR.grantId << '\n';

    if (failures == 0)
    {
        std::cout << "OVERDRAFT_POLICY_POSTGRES_CHECKS_PASSED\n";
        return 0;
    }

    std::cerr << "TOTAL FAILURES: " << failures << '\n';
    return 1;
}
