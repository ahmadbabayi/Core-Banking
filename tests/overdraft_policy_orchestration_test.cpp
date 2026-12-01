// ============================================================
// Fake orchestration tests for the internal overdraft-policy writes.
//
// These tests prove the service's lock order, transaction lifecycle, and
// argument handling. They do NOT prove PostgreSQL constraint/trigger
// behaviour; that is covered by tests/overdraft_policy_postgres_test.cpp.
// ============================================================

#include "../src/application/contracts/ioverdraftpolicyrepository.h"
#include "../src/application/contracts/ioverdraftpolicyunitofwork.h"
#include "../src/application/overdraftpolicyservice.h"

#include <QList>
#include <QString>
#include <QStringList>
#include <QVector>

#include <iostream>
#include <memory>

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

struct CallLog
{
    QStringList calls;

    void add(const QString& call)
    {
        calls.append(call);
    }

    int indexOf(const QString& call) const
    {
        return calls.indexOf(call);
    }
};

void checkOrder(
    const CallLog& log,
    const QStringList& expected,
    const char* name)
{
    int position = 0;

    for (const QString& call : expected)
    {
        const int index = log.calls.indexOf(call, position);

        if (index < 0)
        {
            ++failures;
            std::cerr << "FAIL: " << name << "\n  expected order:\n";

            for (const QString& item : expected)
                std::cerr << "    " << item.toStdString() << '\n';

            std::cerr << "  actual:\n";

            for (const QString& item : log.calls)
                std::cerr << "    " << item.toStdString() << '\n';

            return;
        }

        position = index + 1;
    }
}

class FakeOverdraftRepository : public IOverdraftPolicyRepository
{
public:
    explicit FakeOverdraftRepository(CallLog& log)
        : log(log)
    {
    }

    bool findActivationProduct(
        qint64,
        qint64* productId,
        bool* found,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.findActivationProduct"));
        *productId = activationProductId;
        *found = activationProductFound;
        return true;
    }

    bool lockProduct(qint64 productId, OperationError*) override
    {
        log.add(QStringLiteral("policies.lockProduct"));
        lastLockedProductId = productId;
        return productLockSucceeds;
    }

    bool lockProductShared(qint64 productId, OperationError*) override
    {
        log.add(QStringLiteral("policies.lockProductShared"));
        lastSharedProductId = productId;
        return true;
    }

    bool lockAccount(qint64 accountId, OperationError*) override
    {
        log.add(QStringLiteral("policies.lockAccount"));
        lastLockedAccountId = accountId;
        return accountLockSucceeds;
    }

    bool findAccountProduct(
        qint64,
        qint64* productId,
        bool* found,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.findAccountProduct"));
        *productId = accountProductId;
        *found = accountProductFound;
        return true;
    }

    bool captureTimestamp(QString* timestamp, OperationError*) override
    {
        log.add(QStringLiteral("policies.captureTimestamp"));
        *timestamp = decisionTimestamp;
        return true;
    }

    bool readActivation(
        qint64,
        OverdraftActivationRecord* record,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.readActivation"));
        *record = activation;
        return true;
    }

    bool readActiveActivation(
        qint64,
        OverdraftActivationRecord* record,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.readActiveActivation"));
        *record = activeActivation;
        return true;
    }

    bool readCurrentCap(
        qint64,
        OverdraftCapRecord* record,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.readCurrentCap"));
        *record = currentCap;
        return true;
    }

    bool readCurrentGrant(
        qint64,
        qint64 activationId,
        OverdraftGrantRecord* record,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.readCurrentGrant"));
        lastReadGrantActivationId = activationId;
        *record = currentGrant;
        return true;
    }

    bool compareTimestamps(
        const QString&,
        const QString&,
        int* comparison,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.compareTimestamps"));
        *comparison = comparisons.isEmpty() ? 0 : comparisons.takeFirst();
        return true;
    }

    bool insertActivation(
        qint64 productId,
        const QString& effectiveFrom,
        const QString& effectiveTo,
        const QString&,
        qint64* newId,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.insertActivation"));
        lastInsertActivationProductId = productId;
        lastInsertActivationEffectiveFrom = effectiveFrom;
        lastInsertActivationEffectiveTo = effectiveTo;
        *newId = nextActivationId;
        return true;
    }

    bool insertCap(
        qint64 activationId,
        const QString& limitAmount,
        const QString& createdAt,
        const QString&,
        const QString&,
        qint64* newId,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.insertCap"));
        lastInsertCapActivationId = activationId;
        lastInsertCapLimit = limitAmount;
        lastInsertCapCreatedAt = createdAt;

        if (failInsertCap)
            return false;

        *newId = nextPolicyId;
        return true;
    }

    bool closeExpiredActivation(
        qint64 activationId,
        const QString& revokedAt,
        const QString&,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.closeExpiredActivation"));
        lastCloseActivationId = activationId;
        lastCloseRevokedAt = revokedAt;

        // Simulate the database: status becomes REVOKED and effective_to is
        // deliberately left untouched.
        activeActivation.status = QStringLiteral("REVOKED");
        return closeSucceeds;
    }

    bool revokeActivation(
        qint64 activationId,
        const QString&,
        const QString&,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.revokeActivation"));
        lastRevokedActivationId = activationId;
        return true;
    }

    bool supersedeCap(
        qint64 policyId,
        const QString&,
        const QString&,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.supersedeCap"));
        lastSupersededCapId = policyId;
        return true;
    }

    bool insertGrant(
        qint64 accountId,
        qint64 activationId,
        const QString& limitAmount,
        const QString& effectiveFrom,
        const QString& effectiveTo,
        const QString&,
        const QString&,
        qint64* newId,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.insertGrant"));
        lastInsertGrantAccountId = accountId;
        lastInsertGrantActivationId = activationId;
        lastInsertGrantLimit = limitAmount;
        lastInsertGrantEffectiveFrom = effectiveFrom;
        lastInsertGrantEffectiveTo = effectiveTo;

        if (failInsertGrant)
            return false;

        *newId = nextGrantId;
        return true;
    }

    bool supersedeGrant(
        qint64 grantId,
        const QString&,
        const QString&,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.supersedeGrant"));
        lastSupersededGrantId = grantId;
        return true;
    }

    bool revokeGrant(
        qint64 grantId,
        const QString&,
        const QString&,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("policies.revokeGrant"));
        lastRevokedGrantId = grantId;
        return true;
    }

    CallLog& log;
    QString decisionTimestamp =
        QStringLiteral("2026-11-30 10:00:00.123456+00");
    bool productLockSucceeds = true;
    bool accountLockSucceeds = true;
    bool activationProductFound = true;
    bool accountProductFound = true;
    qint64 activationProductId = 2;
    qint64 accountProductId = 2;
    OverdraftActivationRecord activation;
    OverdraftActivationRecord activeActivation;
    OverdraftCapRecord currentCap;
    OverdraftGrantRecord currentGrant;
    QList<int> comparisons;
    bool failInsertCap = false;
    bool failInsertGrant = false;
    bool closeSucceeds = true;
    qint64 nextActivationId = 100;
    qint64 nextPolicyId = 200;
    qint64 nextGrantId = 300;
    qint64 lastLockedProductId = 0;
    qint64 lastSharedProductId = 0;
    qint64 lastLockedAccountId = 0;
    qint64 lastInsertActivationProductId = 0;
    QString lastInsertActivationEffectiveFrom;
    QString lastInsertActivationEffectiveTo;
    qint64 lastInsertCapActivationId = 0;
    QString lastInsertCapLimit;
    QString lastInsertCapCreatedAt;
    qint64 lastCloseActivationId = 0;
    QString lastCloseRevokedAt;
    qint64 lastRevokedActivationId = 0;
    qint64 lastSupersededCapId = 0;
    qint64 lastInsertGrantAccountId = 0;
    qint64 lastInsertGrantActivationId = 0;
    QString lastInsertGrantLimit;
    QString lastInsertGrantEffectiveFrom;
    QString lastInsertGrantEffectiveTo;
    qint64 lastSupersededGrantId = 0;
    qint64 lastRevokedGrantId = 0;
    qint64 lastReadGrantActivationId = 0;
};

class FakeOverdraftUnitOfWork : public IOverdraftPolicyUnitOfWork
{
public:
    FakeOverdraftUnitOfWork(
        FakeOverdraftRepository& repository,
        CallLog& log)
        : m_repository(repository),
          m_log(log)
    {
    }

    BeginOutcome begin(OperationError*) override
    {
        m_log.add(QStringLiteral("uow.begin"));
        return BeginOutcome::Started;
    }

    CommitOutcome commit(OperationError*) override
    {
        m_log.add(QStringLiteral("uow.commit"));
        return CommitOutcome::Committed;
    }

    RollbackOutcome rollback(OperationError*) override
    {
        m_log.add(QStringLiteral("uow.rollback"));
        return RollbackOutcome::RolledBack;
    }

    IOverdraftPolicyRepository& policies() override
    {
        return m_repository;
    }

private:
    FakeOverdraftRepository& m_repository;
    CallLog& m_log;
};

class FakeOverdraftUnitOfWorkFactory
    : public IOverdraftPolicyUnitOfWorkFactory
{
public:
    explicit FakeOverdraftUnitOfWorkFactory(
        FakeOverdraftRepository& repository)
        : m_repository(repository)
    {
    }

    bool isConnectionAvailable() const override
    {
        return true;
    }

    std::unique_ptr<IOverdraftPolicyUnitOfWork> create() override
    {
        return std::make_unique<FakeOverdraftUnitOfWork>(
            m_repository, m_repository.log);
    }

private:
    FakeOverdraftRepository& m_repository;
};

void testNaturalExpiryReactivation()
{
    CallLog log;
    FakeOverdraftRepository repository(log);
    repository.activeActivation.found = true;
    repository.activeActivation.id = 10;
    repository.activeActivation.productId = 2;
    repository.activeActivation.status = QStringLiteral("ACTIVE");
    repository.activeActivation.effectiveFrom =
        QStringLiteral("2026-01-01 00:00:00.000000+00");
    repository.activeActivation.effectiveTo =
        QStringLiteral("2026-11-01 00:00:00.000000+00");
    repository.comparisons.append(-1); // effective_to < decision timestamp
    repository.nextActivationId = 101;
    repository.nextPolicyId = 201;

    FakeOverdraftUnitOfWorkFactory factory(repository);
    OverdraftPolicyService service(factory);

    const OverdraftPolicyResult result = service.reactivateProduct(
        2,
        QStringLiteral("250.50000000"),
        QString(),
        QStringLiteral("ops"),
        QStringLiteral("natural expiry reactivation"),
        QStringLiteral("expired"));

    check(result.status == OverdraftPolicyResult::Status::Completed,
          "natural-expiry reactivation completes");
    check(result.activationId == 101,
          "reactivation returns the new activation id");
    check(result.policyId == 201,
          "reactivation returns the initial cap id");
    check(repository.lastCloseActivationId == 10,
          "reactivation closes the expired activation");
    check(repository.activeActivation.effectiveTo ==
              QStringLiteral("2026-11-01 00:00:00.000000+00"),
          "reactivation does not change the old effective_to");
    check(repository.lastInsertActivationEffectiveFrom ==
              repository.decisionTimestamp,
          "new activation starts at the captured timestamp");
    check(repository.lastInsertCapActivationId == 101,
          "initial cap belongs to the new activation");
    check(repository.lastInsertCapLimit == QStringLiteral("250.50000000"),
          "initial cap keeps the exact decimal text");
    check(repository.lastInsertCapCreatedAt == repository.decisionTimestamp,
          "initial cap reuses the captured timestamp");
    checkOrder(log,
        {
            QStringLiteral("uow.begin"),
            QStringLiteral("policies.lockProduct"),
            QStringLiteral("policies.captureTimestamp"),
            QStringLiteral("policies.readActiveActivation"),
            QStringLiteral("policies.compareTimestamps"),
            QStringLiteral("policies.closeExpiredActivation"),
            QStringLiteral("policies.insertActivation"),
            QStringLiteral("policies.insertCap"),
            QStringLiteral("uow.commit")
        },
        "reactivation takes the product lock before closing and inserting");
}

void testReactivationRefusesUnexpiredActivation()
{
    CallLog log;
    FakeOverdraftRepository repository(log);
    repository.activeActivation.found = true;
    repository.activeActivation.id = 10;
    repository.activeActivation.productId = 2;
    repository.activeActivation.status = QStringLiteral("ACTIVE");
    repository.activeActivation.effectiveTo =
        QStringLiteral("2026-12-31 00:00:00.000000+00");
    repository.comparisons.append(1); // effective_to > decision timestamp

    FakeOverdraftUnitOfWorkFactory factory(repository);
    OverdraftPolicyService service(factory);

    const OverdraftPolicyResult result = service.reactivateProduct(
        2,
        QStringLiteral("250"),
        QString(),
        QStringLiteral("ops"),
        QStringLiteral("reactivate"),
        QStringLiteral("expired"));

    check(result.status == OverdraftPolicyResult::Status::Rejected,
          "unexpired reactivation is rejected");
    check(result.code == QStringLiteral("OVERDRAFT_ACTIVATION_NOT_EXPIRED"),
          "unexpired reactivation keeps its code");
    check(repository.lastCloseActivationId == 0,
          "unexpired activation is not closed");
    check(log.indexOf(QStringLiteral("policies.insertActivation")) < 0,
          "unexpired activation is not displaced");
    check(log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "unexpired reactivation rolls back");
    check(log.indexOf(QStringLiteral("uow.commit")) < 0,
          "unexpired reactivation does not commit");
}

void testCapEditKeepsActivationId()
{
    CallLog log;
    FakeOverdraftRepository repository(log);
    repository.activation.found = true;
    repository.activation.id = 10;
    repository.activation.productId = 2;
    repository.activation.status = QStringLiteral("ACTIVE");
    repository.currentCap.found = true;
    repository.currentCap.id = 50;
    repository.currentCap.activationId = 10;
    repository.currentCap.limitAmount = QStringLiteral("100.00000000");
    repository.nextPolicyId = 202;

    FakeOverdraftUnitOfWorkFactory factory(repository);
    OverdraftPolicyService service(factory);

    const OverdraftPolicyResult result = service.editCap(
        10,
        QStringLiteral("200.25000000"),
        QStringLiteral("ops"),
        QStringLiteral("raise cap"),
        QStringLiteral("old cap"));

    check(result.status == OverdraftPolicyResult::Status::Completed,
          "cap edit completes");
    check(result.activationId == 10,
          "cap edit keeps the activation id");
    check(result.policyId == 202,
          "cap edit returns the new policy id");
    check(repository.lastSupersededCapId == 50,
          "cap edit supersedes the current cap");
    check(repository.lastInsertCapActivationId == 10,
          "new cap is inserted with the same activation id");
    check(repository.lastInsertCapLimit == QStringLiteral("200.25000000"),
          "new cap keeps the exact decimal text");
    checkOrder(log,
        {
            QStringLiteral("uow.begin"),
            QStringLiteral("policies.findActivationProduct"),
            QStringLiteral("policies.lockProduct"),
            QStringLiteral("policies.captureTimestamp"),
            QStringLiteral("policies.readActivation"),
            QStringLiteral("policies.readCurrentCap"),
            QStringLiteral("policies.supersedeCap"),
            QStringLiteral("policies.insertCap"),
            QStringLiteral("uow.commit")
        },
        "cap edit supersedes then inserts under the product lock");
}

void testFailedGrantReplacementRollsBack()
{
    CallLog log;
    FakeOverdraftRepository repository(log);
    repository.activation.found = true;
    repository.activation.id = 10;
    repository.activation.productId = 2;
    repository.activation.status = QStringLiteral("ACTIVE");
    repository.currentGrant.found = true;
    repository.currentGrant.id = 70;
    repository.currentGrant.accountId = 6;
    repository.currentGrant.activationId = 10;
    repository.currentGrant.state = QStringLiteral("ACTIVE");
    repository.currentGrant.limitAmount = QStringLiteral("100.00000000");
    repository.failInsertGrant = true;

    FakeOverdraftUnitOfWorkFactory factory(repository);
    OverdraftPolicyService service(factory);

    const OverdraftPolicyResult result = service.replaceGrant(
        6,
        10,
        QStringLiteral("300.00000000"),
        QString(),
        QStringLiteral("ops"),
        QStringLiteral("replace grant"),
        QStringLiteral("old grant"));

    check(result.status == OverdraftPolicyResult::Status::Failed,
          "failed grant replacement is reported as failed");
    check(result.code == QStringLiteral("OVERDRAFT_GRANT_INSERT_FAILED"),
          "failed grant replacement keeps its code");
    check(repository.lastSupersededGrantId == 70,
          "replacement superseded the old grant before failing");
    check(log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "failed replacement rolls back the whole operation");
    check(log.indexOf(QStringLiteral("uow.commit")) < 0,
          "failed replacement does not commit");
    checkOrder(log,
        {
            QStringLiteral("uow.begin"),
            QStringLiteral("policies.lockAccount"),
            QStringLiteral("policies.findAccountProduct"),
            QStringLiteral("policies.lockProductShared"),
            QStringLiteral("policies.captureTimestamp"),
            QStringLiteral("policies.readActivation"),
            QStringLiteral("policies.readCurrentGrant"),
            QStringLiteral("policies.supersedeGrant"),
            QStringLiteral("policies.insertGrant"),
            QStringLiteral("uow.rollback")
        },
        "grant replacement locks account then product and rolls back on failure");
}

void testOldGrantCannotBeCreatedOnRevokedActivation()
{
    CallLog log;
    FakeOverdraftRepository repository(log);
    repository.activation.found = true;
    repository.activation.id = 10;
    repository.activation.productId = 2;
    repository.activation.status = QStringLiteral("REVOKED");
    repository.currentGrant.found = false;

    FakeOverdraftUnitOfWorkFactory factory(repository);
    OverdraftPolicyService service(factory);

    const OverdraftPolicyResult result = service.createGrant(
        6,
        10,
        QStringLiteral("100.00000000"),
        QString(),
        QStringLiteral("ops"),
        QStringLiteral("old activation"));

    check(result.status == OverdraftPolicyResult::Status::Rejected,
          "grant on a revoked activation is rejected");
    check(result.code == QStringLiteral("OVERDRAFT_ACTIVATION_NOT_ACTIVE"),
          "revoked activation grant keeps its code");
    check(log.indexOf(QStringLiteral("policies.insertGrant")) < 0,
          "no grant is inserted for a revoked activation");
    check(log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "revoked activation grant rolls back");
}

void testCreateGrantLockOrderAndExactLimit()
{
    CallLog log;
    FakeOverdraftRepository repository(log);
    repository.activation.found = true;
    repository.activation.id = 10;
    repository.activation.productId = 2;
    repository.activation.status = QStringLiteral("ACTIVE");
    repository.currentGrant.found = false;
    repository.nextGrantId = 301;

    FakeOverdraftUnitOfWorkFactory factory(repository);
    OverdraftPolicyService service(factory);

    const OverdraftPolicyResult result = service.createGrant(
        6,
        10,
        QStringLiteral("75.12345678"),
        QString(),
        QStringLiteral("ops"),
        QStringLiteral("grant"));

    check(result.status == OverdraftPolicyResult::Status::Completed,
          "grant creation completes");
    check(result.grantId == 301,
          "grant creation returns the grant id");
    check(result.effectiveLimit == QStringLiteral("75.12345678"),
          "grant creation returns the exact decimal text");
    check(repository.lastInsertGrantActivationId == 10,
          "grant is tied to the requested activation");
    check(repository.lastInsertGrantLimit == QStringLiteral("75.12345678"),
          "grant keeps the exact decimal text");
    checkOrder(log,
        {
            QStringLiteral("uow.begin"),
            QStringLiteral("policies.lockAccount"),
            QStringLiteral("policies.findAccountProduct"),
            QStringLiteral("policies.lockProductShared"),
            QStringLiteral("policies.captureTimestamp"),
            QStringLiteral("policies.readActivation"),
            QStringLiteral("policies.readCurrentGrant"),
            QStringLiteral("policies.insertGrant"),
            QStringLiteral("uow.commit")
        },
        "grant creation locks account then product before writing");
}

void testActivationRefusesExistingActivation()
{
    CallLog log;
    FakeOverdraftRepository repository(log);
    repository.activeActivation.found = true;
    repository.activeActivation.id = 10;
    repository.activeActivation.productId = 2;
    repository.activeActivation.status = QStringLiteral("ACTIVE");
    repository.activeActivation.effectiveTo =
        QStringLiteral("2026-11-01 00:00:00.000000+00");

    FakeOverdraftUnitOfWorkFactory factory(repository);
    OverdraftPolicyService service(factory);

    const OverdraftPolicyResult result = service.activateProduct(
        2,
        QStringLiteral("100.00000000"),
        QString(),
        QStringLiteral("ops"),
        QStringLiteral("activate"));

    check(result.status == OverdraftPolicyResult::Status::Rejected,
          "activation with an existing active row is rejected");
    check(result.code == QStringLiteral("OVERDRAFT_ACTIVATION_ALREADY_EXISTS"),
          "existing activation keeps its code");
    check(log.indexOf(QStringLiteral("policies.insertActivation")) < 0,
          "existing activation is not displaced by activateProduct");
    check(log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "existing activation rolls back");
}

void testActivationCreatesActivationAndInitialCap()
{
    CallLog log;
    FakeOverdraftRepository repository(log);
    repository.activeActivation.found = false;
    repository.nextActivationId = 100;
    repository.nextPolicyId = 200;

    FakeOverdraftUnitOfWorkFactory factory(repository);
    OverdraftPolicyService service(factory);

    const OverdraftPolicyResult result = service.activateProduct(
        2,
        QStringLiteral("500.00000000"),
        QString(),
        QStringLiteral("ops"),
        QStringLiteral("activate"));

    check(result.status == OverdraftPolicyResult::Status::Completed,
          "activation completes");
    check(result.activationId == 100,
          "activation returns the activation id");
    check(result.policyId == 200,
          "activation returns the initial cap id");
    check(repository.lastInsertActivationProductId == 2,
          "activation is tied to the product");
    check(repository.lastInsertCapActivationId == 100,
          "initial cap belongs to the new activation");
    check(repository.lastInsertCapLimit == QStringLiteral("500.00000000"),
          "initial cap keeps the exact decimal text");
    checkOrder(log,
        {
            QStringLiteral("uow.begin"),
            QStringLiteral("policies.lockProduct"),
            QStringLiteral("policies.captureTimestamp"),
            QStringLiteral("policies.readActiveActivation"),
            QStringLiteral("policies.insertActivation"),
            QStringLiteral("policies.insertCap"),
            QStringLiteral("uow.commit")
        },
        "activation takes the product lock before inserting");
}

void testInvalidLimitRejectedBeforeTransaction()
{
    CallLog log;
    FakeOverdraftRepository repository(log);
    FakeOverdraftUnitOfWorkFactory factory(repository);
    OverdraftPolicyService service(factory);

    const OverdraftPolicyResult result = service.activateProduct(
        2,
        QStringLiteral("-1"),
        QString(),
        QStringLiteral("ops"),
        QStringLiteral("activate"));

    check(result.status == OverdraftPolicyResult::Status::Rejected,
          "negative limit is rejected");
    check(result.code == QStringLiteral("OVERDRAFT_INVALID_LIMIT"),
          "negative limit keeps its code");
    check(log.calls.isEmpty(),
          "invalid input does not start a transaction");
}

void testRevokeActivationTakesProductLock()
{
    CallLog log;
    FakeOverdraftRepository repository(log);
    repository.activationProductFound = true;
    repository.activationProductId = 2;
    repository.activation.found = true;
    repository.activation.id = 10;
    repository.activation.productId = 2;
    repository.activation.status = QStringLiteral("ACTIVE");

    FakeOverdraftUnitOfWorkFactory factory(repository);
    OverdraftPolicyService service(factory);

    const OverdraftPolicyResult result = service.revokeActivation(
        10,
        QStringLiteral("ops"),
        QStringLiteral("fraud"));

    check(result.status == OverdraftPolicyResult::Status::Completed,
          "activation revocation completes");
    check(repository.lastRevokedActivationId == 10,
          "activation revocation targets the activation");
    check(repository.lastLockedProductId == 2,
          "activation revocation takes the product lock");
    checkOrder(log,
        {
            QStringLiteral("uow.begin"),
            QStringLiteral("policies.findActivationProduct"),
            QStringLiteral("policies.lockProduct"),
            QStringLiteral("policies.captureTimestamp"),
            QStringLiteral("policies.readActivation"),
            QStringLiteral("policies.revokeActivation"),
            QStringLiteral("uow.commit")
        },
        "activation revocation locks the product before writing");
}

void testGrantExpiryRequiredWhenActivationExpires()
{
    CallLog log;
    FakeOverdraftRepository repository(log);
    repository.activation.found = true;
    repository.activation.id = 10;
    repository.activation.productId = 2;
    repository.activation.status = QStringLiteral("ACTIVE");
    repository.activation.effectiveTo =
        QStringLiteral("2026-12-31 00:00:00.000000+00");
    repository.comparisons.append(1); // activation not expired
    repository.currentGrant.found = false;

    FakeOverdraftUnitOfWorkFactory factory(repository);
    OverdraftPolicyService service(factory);

    const OverdraftPolicyResult result = service.createGrant(
        6,
        10,
        QStringLiteral("100.00000000"),
        QString(),
        QStringLiteral("ops"),
        QStringLiteral("grant"));

    check(result.status == OverdraftPolicyResult::Status::Rejected,
          "grant without expiry on an expiring activation is rejected");
    check(result.code == QStringLiteral("OVERDRAFT_GRANT_EXPIRY_REQUIRED"),
          "missing grant expiry keeps its code");
    check(log.indexOf(QStringLiteral("policies.insertGrant")) < 0,
          "no grant is inserted without a required expiry");
}

void testEditCapRejectsActivationExpiredBeforeWriterTimestamp()
{
    CallLog log;
    FakeOverdraftRepository repository(log);
    repository.activation.found = true;
    repository.activation.id = 10;
    repository.activation.productId = 2;
    repository.activation.status = QStringLiteral("ACTIVE");
    repository.activation.effectiveTo =
        QStringLiteral("2026-11-01 00:00:00.000000+00");
    repository.currentCap.found = true;
    repository.currentCap.id = 50;
    repository.currentCap.activationId = 10;
    repository.currentCap.limitAmount = QStringLiteral("100.00000000");
    repository.comparisons.append(-1); // effective_to < writer timestamp

    FakeOverdraftUnitOfWorkFactory factory(repository);
    OverdraftPolicyService service(factory);

    const OverdraftPolicyResult result = service.editCap(
        10,
        QStringLiteral("200.00000000"),
        QStringLiteral("ops"),
        QStringLiteral("raise cap"),
        QStringLiteral("old cap"));

    check(result.status == OverdraftPolicyResult::Status::Rejected,
          "editCap rejects an activation expired before the writer timestamp");
    check(result.code == QStringLiteral("OVERDRAFT_ACTIVATION_EXPIRED"),
          "editCap keeps the expiry rejection code");
    check(log.indexOf(QStringLiteral("policies.supersedeCap")) < 0,
          "no cap supersession is attempted for an expired activation");
    check(log.indexOf(QStringLiteral("policies.insertCap")) < 0,
          "no cap insertion is attempted for an expired activation");
    check(log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "expired editCap rolls back");
    check(log.indexOf(QStringLiteral("uow.commit")) < 0,
          "expired editCap does not commit");
}

void testEditCapRejectsActivationExpiringExactlyAtWriterTimestamp()
{
    CallLog log;
    FakeOverdraftRepository repository(log);
    repository.activation.found = true;
    repository.activation.id = 10;
    repository.activation.productId = 2;
    repository.activation.status = QStringLiteral("ACTIVE");
    repository.activation.effectiveTo =
        QStringLiteral("2026-11-30 10:00:00.123456+00");
    repository.currentCap.found = true;
    repository.currentCap.id = 50;
    repository.currentCap.activationId = 10;
    repository.currentCap.limitAmount = QStringLiteral("100.00000000");
    repository.comparisons.append(0); // effective_to == writer timestamp

    FakeOverdraftUnitOfWorkFactory factory(repository);
    OverdraftPolicyService service(factory);

    const OverdraftPolicyResult result = service.editCap(
        10,
        QStringLiteral("200.00000000"),
        QStringLiteral("ops"),
        QStringLiteral("raise cap"),
        QStringLiteral("old cap"));

    check(result.status == OverdraftPolicyResult::Status::Rejected,
          "editCap treats effective_to == writer timestamp as expired");
    check(result.code == QStringLiteral("OVERDRAFT_ACTIVATION_EXPIRED"),
          "boundary expiry keeps the expiry rejection code");
    check(log.indexOf(QStringLiteral("policies.supersedeCap")) < 0,
          "no cap supersession is attempted at the expiry boundary");
    check(log.indexOf(QStringLiteral("policies.insertCap")) < 0,
          "no cap insertion is attempted at the expiry boundary");
    check(log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "boundary expiry editCap rolls back");
    check(log.indexOf(QStringLiteral("uow.commit")) < 0,
          "boundary expiry editCap does not commit");
}

} // namespace

int main()
{
    testNaturalExpiryReactivation();
    testReactivationRefusesUnexpiredActivation();
    testCapEditKeepsActivationId();
    testFailedGrantReplacementRollsBack();
    testOldGrantCannotBeCreatedOnRevokedActivation();
    testCreateGrantLockOrderAndExactLimit();
    testActivationRefusesExistingActivation();
    testActivationCreatesActivationAndInitialCap();
    testInvalidLimitRejectedBeforeTransaction();
    testRevokeActivationTakesProductLock();
    testGrantExpiryRequiredWhenActivationExpires();
    testEditCapRejectsActivationExpiredBeforeWriterTimestamp();
    testEditCapRejectsActivationExpiringExactlyAtWriterTimestamp();

    if (failures == 0)
    {
        std::cout << "All overdraft policy orchestration tests passed\n";
        return 0;
    }

    std::cerr << "TOTAL FAILURES: " << failures << '\n';
    return 1;
}
