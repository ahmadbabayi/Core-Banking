#include "../src/application/contracts/iaccountstaterepository.h"
#include "../src/application/contracts/iaccountownershipfacts.h"
#include "../src/application/contracts/iauditeventrepository.h"
#include "../src/application/contracts/iauthorizationdecider.h"
#include "../src/application/contracts/ibalancerepository.h"
#include "../src/application/contracts/iholdrepository.h"
#include "../src/application/contracts/ijournalrepository.h"
#include "../src/application/contracts/ioperatorscopefacts.h"
#include "../src/application/contracts/itransactionrepository.h"
#include "../src/application/contracts/itransactionunitofwork.h"
#include "../src/application/depositauthorizationdecider.h"
#include "../src/application/depositservice.h"
#include "../src/domain/transaction.h"
#include "../src/web/actorcontextresolver.h"
#include "../src/web/depositcontroller.h"
#include "../src/web/financialidentitygate.h"
#include "../src/web/testactorcontextresolver.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

#include <iostream>
#include <memory>
#include <optional>
#include <variant>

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

QString fingerprintFor(
    qint64 accountId,
    const QString& amount,
    const QString& description)
{
    const QByteArray payload = QStringLiteral("DEPOSIT\n%1\n%2\n%3")
        .arg(accountId)
        .arg(amount)
        .arg(description)
        .toUtf8();

    return QString::fromLatin1(
        QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex());
}

class FakeTransactionRepository : public ITransactionRepository
{
public:
    enum class LookupMode
    {
        NotFound,
        Completed
    };

    explicit FakeTransactionRepository(CallLog& log)
        : log(log)
    {
    }

    bool acquireApiIdempotencyLock(
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("transactions.acquireLock"));
        return true;
    }

    TransactionLookupResult findByIdempotencyKeyForUpdate(
        const QString&) override
    {
        log.add(QStringLiteral("transactions.findByIdempotency"));

        TransactionLookupResult result;
        if (lookupMode == LookupMode::NotFound)
        {
            result.status = TransactionLookupResult::Status::NotFound;
            return result;
        }

        result.status = TransactionLookupResult::Status::Found;
        result.transaction = Transaction(
            77,
            QStringLiteral("DEP-REPLAY"),
            Transaction::Type::DEPOSIT,
            Transaction::Status::COMPLETED,
            Transaction::Channel::API,
            replayAmount,
            1,
            0,
            QDateTime(),
            QDateTime(),
            replayDescription,
            QString(),
            replayIdempotencyKey,
            replayFingerprint,
            QStringLiteral("DEPOSIT_COMPLETED"),
            QStringLiteral("Deposit completed"),
            QDateTime(),
            QDateTime());
        result.actor = replayActor;
        return result;
    }

    TransactionLookupResult findById(qint64) override
    {
        TransactionLookupResult result;
        result.status = TransactionLookupResult::Status::NotFound;
        return result;
    }

    TransactionLookupResult findByIdForUpdate(qint64) override
    {
        TransactionLookupResult result;
        result.status = TransactionLookupResult::Status::NotFound;
        return result;
    }

    TransactionLookupResult findSuccessfulReversalForTransaction(
        qint64) override
    {
        TransactionLookupResult result;
        result.status = TransactionLookupResult::Status::NotFound;
        return result;
    }

    TransactionFeeLookupResult findFeeForTransaction(qint64) override
    {
        TransactionFeeLookupResult result;
        result.status = TransactionFeeLookupResult::Status::NoFees;
        return result;
    }

    AccountEntryListResult findAccountEntries(
        qint64,
        const QDateTime&,
        const QDateTime&) override
    {
        AccountEntryListResult result;
        result.status = AccountEntryListResult::Status::Found;
        return result;
    }

    qint64 createInitiated(
        const Transaction&,
        OperationError*) override
    {
        log.add(QStringLiteral("transactions.createInitiated"));
        return 42;
    }

    qint64 createInitiatedWithActor(
        const Transaction&,
        const AccessControl::ActorContext& actor,
        OperationError*) override
    {
        log.add(QStringLiteral("transactions.createInitiatedWithActor"));
        lastActor = actor.actor();
        return 42;
    }

    bool appendDestinationEntry(
        qint64,
        qint64,
        const QString&,
        qint64,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("transactions.appendEntry"));
        return true;
    }

    bool appendSourceEntry(
        qint64,
        qint64,
        const QString&,
        qint64,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("transactions.appendSourceEntry"));
        return true;
    }

    bool updateStatus(
        qint64,
        Transaction::Status,
        Transaction::Status nextStatus,
        const QString&,
        const QString&,
        OperationError*) override
    {
        if (nextStatus == Transaction::Status::PROCESSING)
            log.add(QStringLiteral("transactions.updateStatus.PROCESSING"));
        else if (nextStatus == Transaction::Status::COMPLETED)
            log.add(QStringLiteral("transactions.updateStatus.COMPLETED"));
        else
            log.add(QStringLiteral("transactions.updateStatus.OTHER"));
        return true;
    }

    LookupMode lookupMode = LookupMode::NotFound;
    QString replayAmount = QStringLiteral("1.25");
    QString replayDescription = QStringLiteral("test");
    QString replayIdempotencyKey = QStringLiteral("key-replay");
    QString replayFingerprint;
    std::optional<AccessControl::PrincipalRef> replayActor;
    std::optional<AccessControl::PrincipalRef> lastActor;
    CallLog& log;
};

class FakeBalanceRepository : public IBalanceRepository
{
public:
    explicit FakeBalanceRepository(CallLog& log)
        : log(log)
    {
    }

    bool lockAccountBalanceRow(qint64, OperationError*) override
    {
        log.add(QStringLiteral("balances.lockRow"));
        return true;
    }

    bool lockWithdrawalProductGate(qint64, OperationError*) override
    {
        return true;
    }

    bool captureWithdrawalDecisionTimestamp(
        QString* timestamp,
        OperationError*) override
    {
        *timestamp = QStringLiteral("2026-11-30 09:30:00.123456+00");
        return true;
    }

    WithdrawalOverdraftLimitResult readWithdrawalOverdraftLimit(
        qint64,
        qint64,
        const QString&) override
    {
        WithdrawalOverdraftLimitResult result;
        result.status = WithdrawalOverdraftLimitResult::Status::Resolved;
        return result;
    }

    BalanceSnapshotResult loadLockedAccountSnapshot(qint64) override
    {
        log.add(QStringLiteral("balances.snapshot"));

        BalanceSnapshotResult result;
        if (snapshotFailed)
        {
            result.status = BalanceSnapshotStatus::Failed;
            result.error.code = PersistenceErrorCode::QueryFailed;
            result.error.message =
                QStringLiteral("Account balance state could not be loaded");
            return result;
        }

        result.status = BalanceSnapshotStatus::Found;
        result.snapshot.accountId = 10;
        result.snapshot.currencyId = 1;
        result.snapshot.productId = 2;
        result.snapshot.customerLedgerAccountId = 1;
        result.snapshot.accountStatus = QStringLiteral("ACTIVE");
        result.snapshot.productStatus = QStringLiteral("ACTIVE");
        result.snapshot.customerLedgerStatus = QStringLiteral("ACTIVE");
        result.snapshot.customerLedgerCategory = QStringLiteral("LIABILITY");
        result.snapshot.customerLedgerPostable = true;
        result.snapshot.customerLedgerCurrencyId = 1;
        result.snapshot.activeHolds = QStringLiteral("0.5");
        result.snapshot.effectiveOverdraftLimit = QStringLiteral("0");
        return result;
    }

    bool applyDepositIncrement(
        qint64,
        const QString& amount,
        const QString&,
        const QString&,
        OperationError*) override
    {
        lastDepositAmount = amount;
        log.add(QStringLiteral("balances.applyDeposit"));
        return true;
    }

    bool snapshotFailed = false;
    QString lastDepositAmount;
    CallLog& log;

    WithdrawalFundsResult checkWithdrawalFunds(
        const QString&,
        const QString&,
        const QString&,
        const QString&,
        const QString&) override
    {
        WithdrawalFundsResult result;
        result.status = WithdrawalFundsStatus::WithinDepositFunds;
        return result;
    }

    bool applyWithdrawalDecrement(
        qint64,
        const QString&,
        const QString&,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("balances.applyWithdrawal"));
        return true;
    }
};

class FakeJournalRepository : public IJournalRepository
{
public:
    explicit FakeJournalRepository(CallLog& log)
        : log(log)
    {
    }

    SettlementLedgerLookupResult findSettlementLedgerForShare(
        const QString&,
        qint64) override
    {
        log.add(QStringLiteral("journals.findSettlement"));

        SettlementLedgerLookupResult result;
        result.status = SettlementLedgerLookupResult::Status::Found;
        result.ledgerAccountId = 4;
        return result;
    }

    SettlementLedgerLookupResult findSettlementLedgerById(
        qint64,
        qint64) override
    {
        SettlementLedgerLookupResult result;
        result.status = SettlementLedgerLookupResult::Status::NotFound;
        return result;
    }

    bool ensureLedgerBalanceRows(
        qint64,
        qint64,
        OperationError*) override
    {
        log.add(QStringLiteral("journals.ensureLedger"));
        return true;
    }

    LedgerBalanceLockResult lockLedgerBalanceRows(
        qint64,
        qint64) override
    {
        log.add(QStringLiteral("journals.lockLedger"));

        LedgerBalanceLockResult result;
        result.status = LedgerBalanceLockResult::Status::Locked;
        result.lockedCount = 2;
        return result;
    }

    WithdrawalLedgerCapacityResult checkWithdrawalLedgerCapacity(
        qint64,
        const QString&) override
    {
        WithdrawalLedgerCapacityResult result;
        result.status = WithdrawalLedgerCapacityResult::Status::WithinLimit;
        return result;
    }

    bool beginWithdrawalLedgerSavepoint(OperationError*) override
    {
        return true;
    }

    bool rollbackWithdrawalLedgerSavepoint(OperationError*) override
    {
        return true;
    }

    bool releaseWithdrawalLedgerSavepoint(OperationError*) override
    {
        return true;
    }

    JournalCreateResult createDraft(
        qint64,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("journals.createDraft"));

        JournalCreateResult result;
        result.status = JournalCreateResult::Status::Created;
        result.journalId = 7;
        return result;
    }

    bool createDepositEntries(
        qint64,
        qint64,
        qint64,
        qint64,
        qint64,
        const QString&,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("journals.createEntries"));
        return true;
    }

    JournalBalanceReadResult readJournalBalance(qint64) override
    {
        log.add(QStringLiteral("journals.readBalance"));

        JournalBalanceReadResult result;
        result.status = JournalBalanceReadResult::Status::Read;
        result.entryCount = 2;
        result.debitEqualsCredit = true;
        return result;
    }

    JournalLinesResult readPostedJournalLinesForTransaction(
        qint64,
        const QString&) override
    {
        JournalLinesResult result;
        result.status = JournalLinesResult::Status::NotFound;
        return result;
    }

    bool createReversalEntries(
        qint64,
        const QVector<JournalEntryLine>&,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("journals.createReversalEntries"));
        return true;
    }

    LedgerBalanceUpdateOutcome applyLedgerDeltas(
        qint64,
        qint64,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("journals.applyLedgerDeltas"));
        return LedgerBalanceUpdateOutcome::Updated;
    }

    JournalPostResult postIfBalanced(qint64) override
    {
        log.add(QStringLiteral("journals.post"));

        JournalPostResult result;
        if (postFailed)
        {
            result.status = JournalPostResult::Status::Failed;
            result.error.code = PersistenceErrorCode::QueryFailed;
            result.error.message = QStringLiteral("Journal could not be posted");
            return result;
        }

        result.status = JournalPostResult::Status::Posted;
        return result;
    }

    bool postFailed = false;
    CallLog& log;

    bool createWithdrawalEntries(
        qint64,
        qint64,
        qint64,
        qint64,
        qint64,
        const QString&,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("journals.createWithdrawalEntries"));
        return true;
    }

    LedgerBalanceUpdateOutcome applyWithdrawalLedgerDeltas(
        qint64,
        qint64,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("journals.applyWithdrawalLedgerDeltas"));
        return LedgerBalanceUpdateOutcome::Updated;
    }
};

class FakeAccountStateRepository : public IAccountStateRepository
{
public:
    explicit FakeAccountStateRepository(CallLog& log)
        : log(log)
    {
    }

    AccountCurrencyLookupResult findCurrencyById(qint64) override
    {
        log.add(QStringLiteral("accounts.findCurrency"));

        AccountCurrencyLookupResult result;
        result.status = currencyStatus;
        if (result.status == AccountCurrencyLookupResult::Status::Found)
            result.currencyId = 1;
        else if (result.status == AccountCurrencyLookupResult::Status::Failed)
        {
            result.error.code = PersistenceErrorCode::QueryFailed;
            result.error.message =
                QStringLiteral("Account currency lookup failed");
        }
        return result;
    }

    AccountRowLockResult lockAccountRow(qint64) override
    {
        log.add(QStringLiteral("accounts.lockRow"));

        AccountRowLockResult result;
        result.status = accountLockStatus;
        if (result.status == AccountRowLockResult::Status::Failed)
        {
            result.error.code = PersistenceErrorCode::QueryFailed;
            result.error.message = QStringLiteral("Account row lock failed");
        }
        return result;
    }

    AccountCurrencyLookupResult::Status currencyStatus =
        AccountCurrencyLookupResult::Status::Found;
    AccountRowLockResult::Status accountLockStatus =
        AccountRowLockResult::Status::Locked;
    CallLog& log;
};

class FakeHoldRepository : public IHoldRepository
{
public:
    explicit FakeHoldRepository(CallLog& log)
        : log(log)
    {
    }

    HoldLockResult lockAccountHolds(qint64) override
    {
        log.add(QStringLiteral("holds.lockRows"));

        HoldLockResult result;
        result.status = status;
        if (result.status == HoldLockResult::Status::Failed)
        {
            result.error.code = PersistenceErrorCode::QueryFailed;
            result.error.message =
                QStringLiteral("Account hold rows could not be locked");
        }
        return result;
    }

    HoldLockResult::Status status = HoldLockResult::Status::Locked;
    CallLog& log;
};

class FakeAuditEventRepository : public AccessControl::IAuditEventRepository
{
public:
    explicit FakeAuditEventRepository(CallLog& log)
        : log(log)
    {
    }

    OperationError append(const AccessControl::AuditEvent& event) override
    {
        log.add(QStringLiteral("audits.append"));
        if (result.isOk())
            appended.append(event);
        return result;
    }

    OperationError result{PersistenceErrorCode::None, QString()};
    QVector<AccessControl::AuditEvent> appended;
    CallLog& log;
};

class FakeAuthorizationDecider : public AccessControl::IAuthorizationDecider
{
public:
    AccessControl::AuthorizationDecision authorize(
        const AccessControl::ActorContext&,
        const AccessControl::ScopedOperation&) override
    {
        return decision;
    }

    AccessControl::AuthorizationDecision decision =
        AccessControl::AuthorizationDecision::Allowed;
};

class FakeAccountOwnershipFacts : public AccessControl::IAccountOwnershipFacts
{
public:
    AccessControl::OwnershipFact ownership(
        qint64 accountId,
        const AccessControl::PrincipalRef&) override
    {
        lastAccountId = accountId;
        return result;
    }

    AccessControl::OwnershipFact result =
        AccessControl::OwnershipFact::DoesNotOwn;
    qint64 lastAccountId = 0;
};

class FakeOperatorScopeFacts : public AccessControl::IOperatorScopeFacts
{
public:
    AccessControl::OperatorScopeFact scope(
        qint64 accountId,
        const AccessControl::PrincipalRef&) override
    {
        lastAccountId = accountId;
        return result;
    }

    AccessControl::OperatorScopeFact result =
        AccessControl::OperatorScopeFact::OutOfScope;
    qint64 lastAccountId = 0;
};

class FakeUnitOfWork : public ITransactionUnitOfWork
{
public:
    FakeUnitOfWork(
        CallLog& log,
        FakeTransactionRepository& transactions,
        FakeBalanceRepository& balances,
        FakeJournalRepository& journals,
        FakeAccountStateRepository& accounts,
        FakeHoldRepository& holds,
        FakeAuditEventRepository& audits)
        : log(log),
          transactionRepository(transactions),
          balanceRepository(balances),
          journalRepository(journals),
          accountStateRepository(accounts),
          holdRepository(holds),
          auditEventRepository(audits)
    {
    }

    BeginOutcome begin(OperationError*) override
    {
        log.add(QStringLiteral("uow.begin"));
        return BeginOutcome::Started;
    }

    CommitOutcome commit(OperationError*) override
    {
        log.add(QStringLiteral("uow.commit"));
        return CommitOutcome::Committed;
    }

    RollbackOutcome rollback(OperationError*) override
    {
        log.add(QStringLiteral("uow.rollback"));
        return RollbackOutcome::RolledBack;
    }

    ITransactionRepository& transactions() override
    {
        return transactionRepository;
    }

    IBalanceRepository& balances() override
    {
        return balanceRepository;
    }

    IJournalRepository& journals() override
    {
        return journalRepository;
    }

    IAccountStateRepository& accounts() override
    {
        return accountStateRepository;
    }

    IHoldRepository& holds() override
    {
        return holdRepository;
    }

    AccessControl::IAuditEventRepository& audits() override
    {
        return auditEventRepository;
    }

    CallLog& log;
    FakeTransactionRepository& transactionRepository;
    FakeBalanceRepository& balanceRepository;
    FakeJournalRepository& journalRepository;
    FakeAccountStateRepository& accountStateRepository;
    FakeHoldRepository& holdRepository;
    FakeAuditEventRepository& auditEventRepository;
};

class FakeUnitOfWorkFactory : public ITransactionUnitOfWorkFactory
{
public:
    FakeUnitOfWorkFactory()
        : transactions(log),
          balances(log),
          journals(log),
          accounts(log),
          holds(log),
          audits(log)
    {
    }

    bool isConnectionAvailable() const override
    {
        return connectionAvailable;
    }

    std::unique_ptr<ITransactionUnitOfWork> create() override
    {
        return std::make_unique<FakeUnitOfWork>(
            log, transactions, balances, journals, accounts, holds, audits);
    }

    bool connectionAvailable = true;
    CallLog log;
    FakeTransactionRepository transactions;
    FakeBalanceRepository balances;
    FakeJournalRepository journals;
    FakeAccountStateRepository accounts;
    FakeHoldRepository holds;
    FakeAuditEventRepository audits;
};

void checkOrder(
    const CallLog& log,
    const QVector<QString>& expected,
    const char* name)
{
    int previous = -1;
    for (const QString& call : expected)
    {
        const int position = log.indexOf(call);
        check(position >= 0, name);
        check(position > previous, name);
        previous = position;
    }
}

void testSuccessfulDepositOrder()
{
    FakeUnitOfWorkFactory factory;
    DepositService service(factory, QStringLiteral("10100101"));

    const DepositResult result =
        service.deposit(10, QStringLiteral("1.25"),
                        QStringLiteral("test"), QStringLiteral("key-1"), std::nullopt);

    check(result.status == DepositResult::Status::Completed,
          "successful deposit completes");
    check(result.transactionId == 42, "successful deposit returns transaction id");

    checkOrder(
        factory.log,
        {
            QStringLiteral("uow.begin"),
            QStringLiteral("transactions.acquireLock"),
            QStringLiteral("transactions.findByIdempotency"),
            QStringLiteral("accounts.findCurrency"),
            QStringLiteral("transactions.createInitiated"),
            QStringLiteral("transactions.updateStatus.PROCESSING"),
            QStringLiteral("accounts.lockRow"),
            QStringLiteral("balances.lockRow"),
            QStringLiteral("holds.lockRows"),
            QStringLiteral("balances.snapshot"),
            QStringLiteral("journals.findSettlement"),
            QStringLiteral("journals.ensureLedger"),
            QStringLiteral("journals.lockLedger"),
            QStringLiteral("transactions.appendEntry"),
            QStringLiteral("journals.createDraft"),
            QStringLiteral("journals.createEntries"),
            QStringLiteral("journals.readBalance"),
            QStringLiteral("balances.applyDeposit"),
            QStringLiteral("journals.applyLedgerDeltas"),
            QStringLiteral("journals.post"),
            QStringLiteral("transactions.updateStatus.COMPLETED"),
            QStringLiteral("uow.commit")
        },
        "deposit call order is preserved");
}

void testReplayDoesNotTouchAccountOrBalance()
{
    FakeUnitOfWorkFactory factory;
    factory.transactions.lookupMode =
        FakeTransactionRepository::LookupMode::Completed;
    factory.transactions.replayFingerprint =
        fingerprintFor(10, QStringLiteral("1.25"), QStringLiteral("test"));

    DepositService service(factory, QStringLiteral("10100101"));
    const DepositResult result =
        service.deposit(10, QStringLiteral("1.25"),
                        QStringLiteral("test"), QStringLiteral("key-replay"), std::nullopt);

    check(result.status == DepositResult::Status::Completed,
          "replayed deposit completes");
    check(result.transactionId == 77, "replayed deposit returns original id");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) >= 0,
          "replayed deposit commits");
    check(factory.log.indexOf(QStringLiteral("accounts.findCurrency")) < 0,
          "replayed deposit skips account currency lookup");
    check(factory.log.indexOf(QStringLiteral("transactions.createInitiated")) < 0,
          "replayed deposit does not create a transaction");
    check(factory.log.indexOf(QStringLiteral("balances.lockRow")) < 0,
          "replayed deposit does not touch balance locks");
}

void testAccountNotFoundRollsBack()
{
    FakeUnitOfWorkFactory factory;
    factory.accounts.currencyStatus =
        AccountCurrencyLookupResult::Status::NotFound;

    DepositService service(factory, QStringLiteral("10100101"));
    const DepositResult result =
        service.deposit(10, QStringLiteral("1.25"),
                        QStringLiteral("test"), QStringLiteral("key-2"), std::nullopt);

    check(result.status == DepositResult::Status::Rejected,
          "missing account is rejected");
    check(result.code == QStringLiteral("ACCOUNT_NOT_FOUND"),
          "missing account keeps its API code");
    check(factory.log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "missing account rolls back");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) < 0,
          "missing account does not commit");
    check(factory.log.indexOf(QStringLiteral("transactions.createInitiated")) < 0,
          "missing account does not create a transaction");
}

void testPersistenceFailurePropagatesSafeMessage()
{
    FakeUnitOfWorkFactory factory;
    factory.accounts.currencyStatus =
        AccountCurrencyLookupResult::Status::Failed;

    DepositService service(factory, QStringLiteral("10100101"));
    const DepositResult result =
        service.deposit(10, QStringLiteral("1.25"),
                        QStringLiteral("test"), QStringLiteral("key-3"), std::nullopt);

    check(result.status == DepositResult::Status::Failed,
          "account persistence failure is reported");
    check(result.code == QStringLiteral("ACCOUNT_LOOKUP_FAILED"),
          "account persistence failure keeps its API code");
    check(result.message == QStringLiteral("Account currency lookup failed"),
          "account persistence failure carries a safe message");
    check(factory.log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "account persistence failure rolls back");
}

void testHoldLockFailureRollsBackBeforeJournal()
{
    FakeUnitOfWorkFactory factory;
    factory.holds.status = HoldLockResult::Status::Failed;

    DepositService service(factory, QStringLiteral("10100101"));
    const DepositResult result =
        service.deposit(10, QStringLiteral("1.25"),
                        QStringLiteral("test"), QStringLiteral("key-4"), std::nullopt);

    check(result.status == DepositResult::Status::Failed,
          "hold lock failure is reported");
    check(result.code == QStringLiteral("HOLD_LOCK_FAILED"),
          "hold lock failure keeps its API code");
    check(result.message ==
              QStringLiteral("Account hold rows could not be locked"),
          "hold lock failure carries a safe message");
    check(factory.log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "hold lock failure rolls back");
    check(factory.log.indexOf(QStringLiteral("journals.findSettlement")) < 0,
          "hold lock failure stops before journal work");
}

void testJournalPostFailureRollsBackBeforeCommit()
{
    FakeUnitOfWorkFactory factory;
    factory.journals.postFailed = true;

    DepositService service(factory, QStringLiteral("10100101"));
    const DepositResult result =
        service.deposit(10, QStringLiteral("1.25"),
                        QStringLiteral("test"), QStringLiteral("key-5"), std::nullopt);

    check(result.status == DepositResult::Status::Failed,
          "journal post failure is reported");
    check(result.code == QStringLiteral("JOURNAL_POST_FAILED"),
          "journal post failure keeps its API code");
    check(result.message == QStringLiteral("Journal could not be posted"),
          "journal post failure carries a safe message");
    check(factory.log.indexOf(QStringLiteral("balances.applyDeposit")) >= 0,
          "journal post failure happens after financial write in this path");
    check(factory.log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "journal post failure rolls back");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) < 0,
          "journal post failure does not commit");
}

void testUnavailableConnectionStopsBeforeUnitOfWork()
{
    FakeUnitOfWorkFactory factory;
    factory.connectionAvailable = false;

    DepositService service(factory, QStringLiteral("10100101"));
    const DepositResult result =
        service.deposit(10, QStringLiteral("1.25"),
                        QStringLiteral("test"), QStringLiteral("key-6"), std::nullopt);

    check(result.status == DepositResult::Status::Failed,
          "unavailable connection is reported");
    check(result.code == QStringLiteral("DATABASE_UNAVAILABLE"),
          "unavailable connection keeps its API code");
    check(factory.log.calls.isEmpty(),
          "unavailable connection stops before creating a unit of work");
}

QString errorCode(const HttpResponse& response)
{
    return QJsonDocument::fromJson(response.body)
        .object()
        .value(QStringLiteral("error"))
        .toObject()
        .value(QStringLiteral("code"))
        .toString();
}

void testLossyNumericAmountIsRejectedBeforeUnitOfWork()
{
    FakeUnitOfWorkFactory factory;
    DepositService service(factory, QStringLiteral("10100101"));
    DepositController controller(service);

    const HttpResponse response = controller.deposit(
        QByteArrayLiteral("{\"accountId\":1,\"amount\":0.123456789,"
                          "\"idempotencyKey\":\"key-lossy-numeric\"}"),
        std::nullopt);

    check(response.status == QByteArrayLiteral("422 Unprocessable Entity"),
          "lossy numeric amount is rejected");
    check(errorCode(response) == QStringLiteral("INVALID_AMOUNT"),
          "lossy numeric amount keeps INVALID_AMOUNT");
    check(factory.log.calls.isEmpty(),
          "lossy numeric amount stops before creating a unit of work");
}

void testRepresentableNumericAmountIsAccepted()
{
    FakeUnitOfWorkFactory factory;
    DepositService service(factory, QStringLiteral("10100101"));
    DepositController controller(service);

    const HttpResponse response = controller.deposit(
        QByteArrayLiteral("{\"accountId\":10,\"amount\":0.12345678,"
                          "\"idempotencyKey\":\"key-valid-numeric\"}"),
        std::nullopt);

    check(response.status == QByteArrayLiteral("201 Created"),
          "representable numeric amount is accepted");
    check(factory.balances.lastDepositAmount == QStringLiteral("0.12345678"),
          "representable numeric amount is passed without rounding");
}

AccessControl::ActorContext makeActor(
    const QString& id = QStringLiteral("test"))
{
    return {
        AccessControl::PrincipalRef{
            QStringLiteral("corebanking-development"),
            AccessControl::PrincipalKind::Person,
            id},
        std::nullopt,
        QStringLiteral("corr-1")};
}

void testAuthorizedDepositWritesActorAndAuditBeforeCommit()
{
    FakeUnitOfWorkFactory factory;
    FakeAuthorizationDecider decider;
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-auth-1"), makeActor());

    check(result.status == DepositResult::Status::Completed,
          "authorized deposit completes");
    check(factory.log.calls.contains(
              QStringLiteral("transactions.createInitiatedWithActor")),
          "authorized deposit uses the actor-bearing insert");
    check(!factory.log.calls.contains(
              QStringLiteral("transactions.createInitiated")),
          "authorized deposit does not use the legacy insert");
    check(factory.log.indexOf(QStringLiteral("audits.append")) >= 0,
          "authorized deposit appends an audit event");
    checkOrder(
        factory.log,
        {
            QStringLiteral("uow.begin"),
            QStringLiteral("transactions.createInitiatedWithActor"),
            QStringLiteral("transactions.updateStatus.COMPLETED"),
            QStringLiteral("audits.append"),
            QStringLiteral("uow.commit")
        },
        "audit append happens after completion and before commit");
    check(factory.audits.appended.size() == 1,
          "exactly one audit event is appended");
    if (factory.audits.appended.size() == 1)
    {
        const auto* financial = std::get_if<AccessControl::FinancialChange>(
            &factory.audits.appended.first().detail);
        check(financial != nullptr,
              "audit detail is a financial change");
        if (financial != nullptr)
        {
            const auto* deposit =
                std::get_if<AccessControl::Deposit>(&financial->operation);
            check(deposit != nullptr && deposit->destinationAccountId == 10,
                  "audit event carries the destination account");
            check(financial->transactionId == 42,
                  "audit event carries the transaction id");
            check(financial->journalId.has_value() &&
                      *financial->journalId == 7,
                  "audit event carries the journal id");
        }
        check(factory.audits.appended.first().actor.actor().id ==
                  QStringLiteral("test"),
              "audit event carries the resolved actor");
        check(factory.audits.appended.first().actor.correlationId() ==
                  QStringLiteral("corr-1"),
              "audit event carries the correlation id");
    }
}

void testAuditFailureRollsBackWithoutCommit()
{
    FakeUnitOfWorkFactory factory;
    factory.audits.result = {
        PersistenceErrorCode::QueryFailed,
        QStringLiteral("audit insert failed")};
    FakeAuthorizationDecider decider;
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-auth-2"), makeActor());

    check(result.status == DepositResult::Status::Failed,
          "audit failure fails the deposit");
    check(result.code == QStringLiteral("AUDIT_APPEND_FAILED"),
          "audit failure keeps AUDIT_APPEND_FAILED");
    check(factory.log.indexOf(QStringLiteral("audits.append")) >= 0,
          "audit failure happens after an append attempt");
    check(factory.audits.appended.isEmpty(),
          "failed append stores no audit event");
    check(factory.log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "audit failure rolls back");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) < 0,
          "audit failure does not commit");
    check(factory.log.indexOf(QStringLiteral("audits.append")) <
              factory.log.indexOf(QStringLiteral("uow.rollback")),
          "audit append precedes rollback");
}

void testSameActorReplayDoesNotAppendOrWrite()
{
    FakeUnitOfWorkFactory factory;
    factory.transactions.lookupMode =
        FakeTransactionRepository::LookupMode::Completed;
    factory.transactions.replayFingerprint =
        fingerprintFor(10, QStringLiteral("1.25"), QStringLiteral("test"));
    factory.transactions.replayActor = makeActor().actor();
    FakeAuthorizationDecider decider;
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-replay"), makeActor());

    check(result.status == DepositResult::Status::Completed,
          "same-actor replay completes");
    check(!factory.log.calls.contains(
              QStringLiteral("transactions.createInitiated")),
          "same-actor replay does not create a transaction");
    check(!factory.log.calls.contains(
              QStringLiteral("transactions.createInitiatedWithActor")),
          "same-actor replay does not write actor columns");
    check(factory.log.indexOf(QStringLiteral("audits.append")) < 0,
          "same-actor replay appends no second success event");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) >= 0,
          "same-actor replay commits");
}

void testReplayWithDifferentStoredActorIsRejected()
{
    FakeUnitOfWorkFactory factory;
    factory.transactions.lookupMode =
        FakeTransactionRepository::LookupMode::Completed;
    factory.transactions.replayFingerprint =
        fingerprintFor(10, QStringLiteral("1.25"), QStringLiteral("test"));
    factory.transactions.replayActor = makeActor(QStringLiteral("someone-else")).actor();
    FakeAuthorizationDecider decider;
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-replay"), makeActor());

    check(result.status == DepositResult::Status::Rejected,
          "different stored actor is rejected");
    check(result.code == QStringLiteral("IDEMPOTENCY_ACTOR_MISMATCH"),
          "different stored actor keeps IDEMPOTENCY_ACTOR_MISMATCH");
    check(factory.log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "different stored actor rolls back");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) < 0,
          "different stored actor does not commit");
    check(factory.log.indexOf(QStringLiteral("audits.append")) < 0,
          "different stored actor appends no event");
}

void testReplayWithAbsentStoredActorIsRejected()
{
    FakeUnitOfWorkFactory factory;
    factory.transactions.lookupMode =
        FakeTransactionRepository::LookupMode::Completed;
    factory.transactions.replayFingerprint =
        fingerprintFor(10, QStringLiteral("1.25"), QStringLiteral("test"));
    factory.transactions.replayActor = std::nullopt;
    FakeAuthorizationDecider decider;
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-replay"), makeActor());

    check(result.status == DepositResult::Status::Rejected,
          "absent stored actor is rejected");
    check(result.code == QStringLiteral("IDEMPOTENCY_ACTOR_MISMATCH"),
          "absent stored actor keeps IDEMPOTENCY_ACTOR_MISMATCH");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) < 0,
          "absent stored actor does not commit");
}

void testDeniedAuthorizationStopsBeforeUnitOfWork()
{
    FakeUnitOfWorkFactory factory;
    FakeAuthorizationDecider decider;
    decider.decision = AccessControl::AuthorizationDecision::Denied;
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-denied"), makeActor());

    check(result.status == DepositResult::Status::Failed,
          "denied authorization fails the deposit");
    check(result.code == QStringLiteral("AUTHORIZATION_DENIED"),
          "denied authorization keeps AUTHORIZATION_DENIED");
    check(factory.log.calls.isEmpty(),
          "denied authorization stops before creating a unit of work");
}

void testMissingAuthorizationDependencyStopsBeforeUnitOfWork()
{
    FakeUnitOfWorkFactory factory;
    DepositService service(factory, QStringLiteral("10100101"), nullptr);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-missing"), makeActor());

    check(result.status == DepositResult::Status::Failed,
          "missing authorization dependency fails the deposit");
    check(result.code == QStringLiteral("AUTHORIZATION_UNAVAILABLE"),
          "missing authorization dependency keeps AUTHORIZATION_UNAVAILABLE");
    check(factory.log.calls.isEmpty(),
          "missing authorization dependency stops before a unit of work");
}

void testAttributionOnlyDepositWritesActorWhenAllowed()
{
    FakeUnitOfWorkFactory factory;
    FakeAuthorizationDecider decider;
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-attribution-allowed"),
        std::nullopt, makeActor());

    check(result.status == DepositResult::Status::Completed,
          "attribution-only deposit completes when attribution is allowed");
    check(factory.log.calls.contains(
              QStringLiteral("transactions.createInitiatedWithActor")),
          "allowed attribution uses the actor-bearing insert");
    check(!factory.log.calls.contains(
              QStringLiteral("transactions.createInitiated")),
          "allowed attribution does not use the legacy insert");
    check(factory.transactions.lastActor.has_value() &&
              factory.transactions.lastActor->id == QStringLiteral("test"),
          "allowed attribution persists the resolved actor");
    check(factory.log.indexOf(QStringLiteral("audits.append")) < 0,
          "attribution-only deposit appends no authorization audit event");
}

void testAttributionOnlyDepositPersistsActorWithoutDecider()
{
    FakeUnitOfWorkFactory factory;
    DepositService service(factory, QStringLiteral("10100101"), nullptr);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-attribution-no-decider"),
        std::nullopt, makeActor());

    check(result.status == DepositResult::Status::Completed,
          "attribution-only deposit without a decider still completes");
    check(factory.log.calls.contains(
              QStringLiteral("transactions.createInitiatedWithActor")),
          "attribution-only deposit without a decider writes the actor columns");
    check(!factory.log.calls.contains(
              QStringLiteral("transactions.createInitiated")),
          "attribution-only deposit without a decider does not use the legacy insert");
    check(factory.transactions.lastActor.has_value() &&
              factory.transactions.lastActor->id == QStringLiteral("test"),
          "attribution-only deposit without a decider persists the resolved actor");
}

void testAttributionOnlyDepositIgnoresDeniedDecider()
{
    FakeUnitOfWorkFactory factory;
    FakeAuthorizationDecider decider;
    decider.decision = AccessControl::AuthorizationDecision::Denied;
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-attribution-denied"),
        std::nullopt, makeActor());

    check(result.status == DepositResult::Status::Completed,
          "attribution-only deposit is not blocked by a denied decider");
    check(factory.log.calls.contains(
              QStringLiteral("transactions.createInitiatedWithActor")),
          "attribution-only deposit writes the actor even when the decider denies");
    check(factory.transactions.lastActor.has_value() &&
              factory.transactions.lastActor->id == QStringLiteral("test"),
          "attribution-only deposit persists the resolved actor regardless of the decider");
}

void testAttributionOnlyDepositReplayPreservesStoredResult()
{
    FakeUnitOfWorkFactory factory;
    factory.transactions.lookupMode =
        FakeTransactionRepository::LookupMode::Completed;
    factory.transactions.replayFingerprint =
        fingerprintFor(10, QStringLiteral("1.25"), QStringLiteral("test"));
    factory.transactions.replayActor =
        makeActor(QStringLiteral("someone-else")).actor();
    DepositService service(factory, QStringLiteral("10100101"), nullptr);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-attribution-replay"),
        std::nullopt, makeActor());

    check(result.status == DepositResult::Status::Completed,
          "attribution-only replay keeps legacy idempotency behavior");
    check(factory.log.indexOf(
              QStringLiteral("transactions.createInitiatedWithActor")) < 0,
          "attribution-only replay creates no new attributed transaction");
    check(factory.log.indexOf(
              QStringLiteral("transactions.createInitiated")) < 0,
          "attribution-only replay creates no new transaction");
}

void testAttributionActorIsNotReadFromDepositRequestBody()
{
    FakeUnitOfWorkFactory factory;
    FakeAuthorizationDecider decider;
    DepositService service(factory, QStringLiteral("10100101"), &decider);
    DepositController controller(service);

    const HttpResponse response = controller.deposit(
        QByteArrayLiteral("{\"accountId\":10,\"amount\":\"1.25\","
                          "\"description\":\"test\",\"idempotencyKey\":\"key-body-actor\","
                          "\"actor\":\"attacker\",\"actorId\":\"attacker\"}"),
        std::nullopt,
        makeActor());

    check(response.status == QByteArrayLiteral("201 Created"),
          "deposit with body actor fields completes");
    check(factory.transactions.lastActor.has_value() &&
              factory.transactions.lastActor->id == QStringLiteral("test"),
          "deposit uses the server-resolved actor, not request body fields");
}

HttpBoundary::RequestIdentityFacts loopbackFacts()
{
    HttpBoundary::RequestIdentityFacts facts;
    facts.peerAddress = QHostAddress(QStringLiteral("127.0.0.1"));
    facts.authorizationHeader = std::nullopt;
    return facts;
}

void testIdentityGateOffPreservesLegacyDeposit()
{
    const HttpBoundary::FinancialIdentityDecision decision =
        HttpBoundary::resolveFinancialIdentity(nullptr, loopbackFacts());

    check(!decision.rejected,
          "identity mode OFF does not reject the deposit");
    check(!decision.actor.has_value(),
          "identity mode OFF produces no actor");
}

void testIdentityGateRejectsNonLoopbackPeer()
{
    HttpBoundary::TestActorContextResolver resolver(true);
    HttpBoundary::RequestIdentityFacts facts = loopbackFacts();
    facts.peerAddress = QHostAddress(QStringLiteral("192.168.1.20"));

    const HttpBoundary::FinancialIdentityDecision decision =
        HttpBoundary::resolveFinancialIdentity(&resolver, facts);

    check(decision.rejected,
          "non-loopback peer is rejected before the unit of work");
    check(decision.response.status == QByteArrayLiteral("401 Unauthorized"),
          "non-loopback peer yields 401");
    check(!decision.actor.has_value(),
          "non-loopback peer produces no actor");
}

void testIdentityGateRejectsPresentAuthorization()
{
    HttpBoundary::TestActorContextResolver resolver(true);

    HttpBoundary::RequestIdentityFacts empty = loopbackFacts();
    empty.authorizationHeader = QByteArray();
    const HttpBoundary::FinancialIdentityDecision emptyDecision =
        HttpBoundary::resolveFinancialIdentity(&resolver, empty);
    check(emptyDecision.rejected,
          "present-but-empty Authorization is rejected");

    HttpBoundary::RequestIdentityFacts value = loopbackFacts();
    value.authorizationHeader = QByteArrayLiteral("Bearer something");
    const HttpBoundary::FinancialIdentityDecision valueDecision =
        HttpBoundary::resolveFinancialIdentity(&resolver, value);
    check(valueDecision.rejected,
          "present Authorization is rejected");
}

void testIdentityGateResolvesLoopbackTestActor()
{
    HttpBoundary::TestActorContextResolver resolver(true);
    const HttpBoundary::FinancialIdentityDecision decision =
        HttpBoundary::resolveFinancialIdentity(&resolver, loopbackFacts());

    check(!decision.rejected,
          "loopback peer without Authorization is accepted");
    check(decision.actor.has_value(),
          "loopback peer yields an actor");

    if (decision.actor)
    {
        check(decision.actor->actor().id == QStringLiteral("test"),
              "resolved actor id is test");
        check(decision.actor->actor().identityNamespace ==
                  QStringLiteral("corebanking-development"),
              "resolved actor uses the development namespace");
        check(!decision.actor->correlationId().isEmpty(),
              "resolved actor carries a server-side correlation id");
    }
}

void testCustomerOwnershipAllowsDeposit()
{
    FakeUnitOfWorkFactory factory;
    FakeAccountOwnershipFacts ownership;
    ownership.result = AccessControl::OwnershipFact::Owns;
    FakeOperatorScopeFacts scope;
    scope.result = AccessControl::OperatorScopeFact::OutOfScope;
    AccessControl::DepositAuthorizationDecider decider(ownership, scope);
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-owner"), makeActor());

    check(result.status == DepositResult::Status::Completed,
          "customer owning the account may deposit");
    check(factory.log.calls.contains(
              QStringLiteral("transactions.createInitiatedWithActor")),
          "customer deposit uses the actor-bearing insert");
    check(factory.audits.appended.size() == 1,
          "customer deposit appends exactly one success audit event");

    if (factory.audits.appended.size() == 1)
        check(factory.audits.appended.first().actor.actor().id ==
                  QStringLiteral("test"),
              "customer deposit audit records actor id test");
}

void testCustomerOutsideOwnershipIsDenied()
{
    FakeUnitOfWorkFactory factory;
    FakeAccountOwnershipFacts ownership;
    ownership.result = AccessControl::OwnershipFact::DoesNotOwn;
    FakeOperatorScopeFacts scope;
    scope.result = AccessControl::OperatorScopeFact::OutOfScope;
    AccessControl::DepositAuthorizationDecider decider(ownership, scope);
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-not-owner"), makeActor());

    check(result.status == DepositResult::Status::Failed,
          "customer outside ownership is denied");
    check(result.code == QStringLiteral("AUTHORIZATION_DENIED"),
          "customer outside ownership keeps AUTHORIZATION_DENIED");
    check(factory.log.calls.isEmpty(),
          "customer outside ownership creates no unit of work");
}

void testOperatorInScopeAllowsDeposit()
{
    FakeUnitOfWorkFactory factory;
    FakeAccountOwnershipFacts ownership;
    ownership.result = AccessControl::OwnershipFact::DoesNotOwn;
    FakeOperatorScopeFacts scope;
    scope.result = AccessControl::OperatorScopeFact::InScope;
    AccessControl::DepositAuthorizationDecider decider(ownership, scope);
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-operator"),
        makeActor(QStringLiteral("operator-1")));

    check(result.status == DepositResult::Status::Completed,
          "operator within scope may deposit");
    check(factory.audits.appended.size() == 1,
          "operator deposit appends exactly one success audit event");
}

void testOperatorOutsideScopeIsDenied()
{
    FakeUnitOfWorkFactory factory;
    FakeAccountOwnershipFacts ownership;
    ownership.result = AccessControl::OwnershipFact::DoesNotOwn;
    FakeOperatorScopeFacts scope;
    scope.result = AccessControl::OperatorScopeFact::OutOfScope;
    AccessControl::DepositAuthorizationDecider decider(ownership, scope);
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-operator-out"),
        makeActor(QStringLiteral("operator-1")));

    check(result.status == DepositResult::Status::Failed,
          "operator outside scope is denied");
    check(result.code == QStringLiteral("AUTHORIZATION_DENIED"),
          "operator outside scope keeps AUTHORIZATION_DENIED");
    check(factory.log.calls.isEmpty(),
          "operator outside scope creates no unit of work");
}

void testUnavailableAuthorityFactsFailClosed()
{
    FakeUnitOfWorkFactory factory;
    FakeAccountOwnershipFacts ownership;
    ownership.result = AccessControl::OwnershipFact::Unavailable;
    FakeOperatorScopeFacts scope;
    scope.result = AccessControl::OperatorScopeFact::Unavailable;
    AccessControl::DepositAuthorizationDecider decider(ownership, scope);
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-unavailable"), makeActor());

    check(result.status == DepositResult::Status::Failed,
          "unavailable authority facts fail closed");
    check(result.code == QStringLiteral("AUTHORIZATION_UNAVAILABLE"),
          "unavailable authority facts keep AUTHORIZATION_UNAVAILABLE");
    check(factory.log.calls.isEmpty(),
          "unavailable authority facts create no unit of work");
}

void testVerifiedTestActorReachesAuditedDepositPath()
{
    FakeUnitOfWorkFactory factory;
    FakeAccountOwnershipFacts ownership;
    ownership.result = AccessControl::OwnershipFact::Owns;
    FakeOperatorScopeFacts scope;
    AccessControl::DepositAuthorizationDecider decider(ownership, scope);
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    HttpBoundary::TestActorContextResolver resolver(true);
    const HttpBoundary::FinancialIdentityDecision decision =
        HttpBoundary::resolveFinancialIdentity(&resolver, loopbackFacts());

    check(!decision.rejected && decision.actor.has_value(),
          "loopback test identity resolves before the service");

    if (!decision.actor)
        return;

    const DepositResult result = service.deposit(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-verified"), decision.actor);

    check(result.status == DepositResult::Status::Completed,
          "verified test actor deposit completes");
    check(factory.log.calls.contains(
              QStringLiteral("transactions.createInitiatedWithActor")),
          "verified test actor uses the actor-bearing insert");
    check(factory.audits.appended.size() == 1,
          "verified test actor appends exactly one success audit event");

    if (factory.audits.appended.size() == 1)
    {
        check(factory.audits.appended.first().actor.actor().id ==
                  QStringLiteral("test"),
              "verified test actor audit records actor id test");
        check(!factory.audits.appended.first().actor.correlationId().isEmpty(),
              "verified test actor audit carries the correlation id");
    }
}

void testRejectedIdentityCreatesNoUnitOfWork()
{
    FakeUnitOfWorkFactory factory;
    FakeAccountOwnershipFacts ownership;
    ownership.result = AccessControl::OwnershipFact::Owns;
    FakeOperatorScopeFacts scope;
    AccessControl::DepositAuthorizationDecider decider(ownership, scope);
    DepositService service(factory, QStringLiteral("10100101"), &decider);

    HttpBoundary::TestActorContextResolver resolver(true);
    HttpBoundary::RequestIdentityFacts facts = loopbackFacts();
    facts.peerAddress = QHostAddress(QStringLiteral("192.168.1.20"));

    const HttpBoundary::FinancialIdentityDecision decision =
        HttpBoundary::resolveFinancialIdentity(&resolver, facts);

    check(decision.rejected,
          "identity failure is rejected at the boundary");

    // The boundary returns before the controller/service is invoked, so the
    // service factory is never asked for a UnitOfWork.
    if (!decision.rejected)
        service.deposit(10, QStringLiteral("1.25"), QStringLiteral("test"),
                        QStringLiteral("key-should-not-run"), decision.actor);

    check(factory.log.calls.isEmpty(),
          "rejected identity creates no unit of work");
}

} // namespace

int main()
{
    testSuccessfulDepositOrder();
    testReplayDoesNotTouchAccountOrBalance();
    testAccountNotFoundRollsBack();
    testPersistenceFailurePropagatesSafeMessage();
    testHoldLockFailureRollsBackBeforeJournal();
    testJournalPostFailureRollsBackBeforeCommit();
    testUnavailableConnectionStopsBeforeUnitOfWork();
    testLossyNumericAmountIsRejectedBeforeUnitOfWork();
    testRepresentableNumericAmountIsAccepted();
    testAuthorizedDepositWritesActorAndAuditBeforeCommit();
    testAuditFailureRollsBackWithoutCommit();
    testSameActorReplayDoesNotAppendOrWrite();
    testReplayWithDifferentStoredActorIsRejected();
    testReplayWithAbsentStoredActorIsRejected();
    testDeniedAuthorizationStopsBeforeUnitOfWork();
    testMissingAuthorizationDependencyStopsBeforeUnitOfWork();
    testAttributionOnlyDepositWritesActorWhenAllowed();
    testAttributionOnlyDepositPersistsActorWithoutDecider();
    testAttributionOnlyDepositIgnoresDeniedDecider();
    testAttributionOnlyDepositReplayPreservesStoredResult();
    testAttributionActorIsNotReadFromDepositRequestBody();
    testIdentityGateOffPreservesLegacyDeposit();
    testIdentityGateRejectsNonLoopbackPeer();
    testIdentityGateRejectsPresentAuthorization();
    testIdentityGateResolvesLoopbackTestActor();
    testCustomerOwnershipAllowsDeposit();
    testCustomerOutsideOwnershipIsDenied();
    testOperatorInScopeAllowsDeposit();
    testOperatorOutsideScopeIsDenied();
    testUnavailableAuthorityFactsFailClosed();
    testVerifiedTestActorReachesAuditedDepositPath();
    testRejectedIdentityCreatesNoUnitOfWork();

    if (failures == 0)
    {
        std::cout << "All deposit orchestration tests passed\n";
        return 0;
    }

    std::cerr << "TOTAL FAILURES: " << failures << '\n';
    return 1;
}
