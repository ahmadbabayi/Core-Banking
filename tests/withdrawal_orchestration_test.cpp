#include "../src/application/contracts/iaccountstaterepository.h"
#include "../src/application/contracts/iauditeventrepository.h"
#include "../src/application/contracts/ibalancerepository.h"
#include "../src/application/contracts/iholdrepository.h"
#include "../src/application/contracts/ijournalrepository.h"
#include "../src/application/contracts/itransactionrepository.h"
#include "../src/application/contracts/itransactionunitofwork.h"
#include "../src/application/feeservice.h"
#include "../src/application/withdrawalservice.h"
#include "../src/domain/transaction.h"
#include "../src/web/withdrawalcontroller.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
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

QString fingerprintFor(
    qint64 accountId,
    const QString& amount,
    const QString& description)
{
    const QByteArray payload = QStringLiteral("WITHDRAWAL\n%1\n%2\n%3")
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
            88,
            QStringLiteral("WDR-REPLAY"),
            Transaction::Type::WITHDRAWAL,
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
            QStringLiteral("WITHDRAWAL_COMPLETED"),
            QStringLiteral("Withdrawal completed"),
            QDateTime(),
            QDateTime());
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
        const Transaction& transaction,
        OperationError*) override
    {
        lastCreatedAmount = transaction.getAmount();
        log.add(QStringLiteral("transactions.createInitiated"));
        return 42;
    }

    qint64 createInitiatedWithActor(
        const Transaction& transaction,
        const AccessControl::ActorContext& actor,
        OperationError*) override
    {
        lastCreatedAmount = transaction.getAmount();
        lastActor = actor.actor();
        log.add(QStringLiteral("transactions.createInitiatedWithActor"));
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
        log.add(QStringLiteral("transactions.appendDestinationEntry"));
        return true;
    }

    bool appendSourceEntry(
        qint64,
        qint64,
        const QString& amount,
        qint64,
        const QString&,
        OperationError*) override
    {
        lastSourceAmount = amount;
        log.add(QStringLiteral("transactions.appendSourceEntry"));
        return true;
    }

    bool appendSourceEntryWithFee(
        qint64,
        qint64,
        const QString& principal,
        const QString& fee,
        qint64,
        const QString&,
        OperationError*) override
    {
        lastSourcePrincipal = principal;
        lastSourceFee = fee;
        log.add(QStringLiteral("transactions.appendSourceEntryWithFee"));
        return true;
    }

    bool appendTransactionFee(
        qint64,
        const QString& feeType,
        const QString& amount,
        qint64 currencyId,
        qint64 ledgerAccountId,
        OperationError*) override
    {
        lastFeeType = feeType;
        lastFeeAmount = amount;
        lastFeeCurrencyId = currencyId;
        lastFeeLedgerAccountId = ledgerAccountId;
        log.add(QStringLiteral("transactions.appendTransactionFee"));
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
        else if (nextStatus == Transaction::Status::REJECTED)
            log.add(QStringLiteral("transactions.updateStatus.REJECTED"));
        else
            log.add(QStringLiteral("transactions.updateStatus.OTHER"));
        return true;
    }

    LookupMode lookupMode = LookupMode::NotFound;
    QString replayAmount = QStringLiteral("1.25");
    QString replayDescription = QStringLiteral("test");
    QString replayIdempotencyKey = QStringLiteral("key-replay");
    QString replayFingerprint;
    QString lastCreatedAmount;
    QString lastSourceAmount;
    QString lastSourcePrincipal;
    QString lastSourceFee;
    QString lastFeeType;
    QString lastFeeAmount;
    qint64 lastFeeCurrencyId = 0;
    qint64 lastFeeLedgerAccountId = 0;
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
        log.add(QStringLiteral("balances.lockProductGate"));
        return productGateLocked;
    }

    bool captureWithdrawalDecisionTimestamp(
        QString* timestamp,
        OperationError*) override
    {
        log.add(QStringLiteral("balances.captureDecisionTimestamp"));
        if (timestampFailed)
            return false;
        *timestamp = QStringLiteral("2026-11-30 09:30:00.123456+00");
        return true;
    }

    WithdrawalOverdraftLimitResult readWithdrawalOverdraftLimit(
        qint64,
        qint64 productId,
        const QString& decisionTimestamp) override
    {
        log.add(QStringLiteral("balances.readOverdraftLimit"));
        lastOverdraftProductId = productId;
        lastDecisionTimestamp = decisionTimestamp;

        WithdrawalOverdraftLimitResult result;
        if (overdraftLimitReadFailed)
        {
            result.status = WithdrawalOverdraftLimitResult::Status::Failed;
            result.error.code = PersistenceErrorCode::QueryFailed;
            result.error.message =
                QStringLiteral("Withdrawal overdraft policy could not be read");
            return result;
        }

        result.status = WithdrawalOverdraftLimitResult::Status::Resolved;
        result.activationId = activationId;
        result.policyId = policyId;
        result.grantId = grantId;
        result.productCap = productCap;
        result.grantCap = grantCap;
        result.effectiveLimit = effectiveOverdraftLimit;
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
        result.snapshot.ledgerBalance = QStringLiteral("10");
        result.snapshot.minimumBalance = QStringLiteral("0");
        return result;
    }

    bool applyDepositIncrement(
        qint64,
        const QString&,
        const QString&,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("balances.applyDeposit"));
        return true;
    }

    WithdrawalFundsResult checkWithdrawalFunds(
        const QString&,
        const QString&,
        const QString&,
        const QString&,
        const QString& effectiveOverdraftLimit) override
    {
        log.add(QStringLiteral("balances.checkFunds"));
        lastFundsLimit = effectiveOverdraftLimit;

        WithdrawalFundsResult result;
        result.status = fundsStatus;
        return result;
    }

    WithdrawalFundsResult checkWithdrawalFundsWithFee(
        const QString& principal,
        const QString& fee,
        const QString& ledgerBalance,
        const QString& activeHolds,
        const QString& minimumBalance) override
    {
        log.add(QStringLiteral("balances.checkFundsWithFee"));
        lastFeeFundsPrincipal = principal;
        lastFeeFundsFee = fee;
        lastFeeFundsLedgerBalance = ledgerBalance;
        lastFeeFundsHolds = activeHolds;
        lastFeeFundsMinimum = minimumBalance;

        WithdrawalFundsResult result;
        result.status = feeFundsStatus;
        return result;
    }

    bool applyWithdrawalDecrement(
        qint64,
        const QString& amount,
        const QString&,
        const QString& effectiveOverdraftLimit,
        OperationError*) override
    {
        lastWithdrawalAmount = amount;
        lastDecrementLimit = effectiveOverdraftLimit;
        log.add(QStringLiteral("balances.applyWithdrawal"));
        return true;
    }

    bool applyWithdrawalDecrementWithFee(
        qint64,
        const QString& principal,
        const QString& fee,
        const QString&,
        const QString& effectiveOverdraftLimit,
        OperationError*) override
    {
        lastWithdrawalPrincipal = principal;
        lastWithdrawalFee = fee;
        lastDecrementFeeLimit = effectiveOverdraftLimit;
        log.add(QStringLiteral("balances.applyWithdrawalWithFee"));
        return true;
    }

    bool snapshotFailed = false;
    bool productGateLocked = true;
    bool timestampFailed = false;
    bool overdraftLimitReadFailed = false;
    WithdrawalFundsStatus fundsStatus =
        WithdrawalFundsStatus::WithinDepositFunds;
    WithdrawalFundsStatus feeFundsStatus =
        WithdrawalFundsStatus::WithinDepositFunds;
    qint64 activationId = 0;
    qint64 policyId = 0;
    qint64 grantId = 0;
    QString productCap;
    QString grantCap;
    QString effectiveOverdraftLimit = QStringLiteral("0");
    QString lastWithdrawalAmount;
    QString lastWithdrawalPrincipal;
    QString lastWithdrawalFee;
    QString lastFeeFundsPrincipal;
    QString lastFeeFundsFee;
    QString lastFeeFundsLedgerBalance;
    QString lastFeeFundsHolds;
    QString lastFeeFundsMinimum;
    QString lastFundsLimit;
    QString lastDecrementLimit;
    QString lastDecrementFeeLimit;
    QString lastDecisionTimestamp;
    qint64 lastOverdraftProductId = 0;
    CallLog& log;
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

    WithdrawalLedgerResolution resolveWithdrawalLedgersForShare(
        const QString& settlementCode,
        const QString& revenueCode,
        qint64 currencyId,
        qint64 customerLedgerAccountId) override
    {
        log.add(QStringLiteral("journals.resolveWithdrawalLedgers"));
        lastSettlementCode = settlementCode;
        lastRevenueCode = revenueCode;
        lastLedgerCurrencyId = currencyId;
        lastCustomerLedgerAccountId = customerLedgerAccountId;

        WithdrawalLedgerResolution result;
        if (revenueLedgerStatus ==
            WithdrawalLedgerResolution::Status::SettlementNotFound)
        {
            result.status =
                WithdrawalLedgerResolution::Status::SettlementNotFound;
            return result;
        }
        if (revenueLedgerStatus ==
            WithdrawalLedgerResolution::Status::RevenueNotFound)
        {
            result.status =
                WithdrawalLedgerResolution::Status::RevenueNotFound;
            return result;
        }
        if (revenueLedgerStatus == WithdrawalLedgerResolution::Status::Failed)
        {
            result.status = WithdrawalLedgerResolution::Status::Failed;
            result.error.code = PersistenceErrorCode::QueryFailed;
            result.error.message =
                QStringLiteral("Withdrawal ledger lookup failed");
            return result;
        }

        result.status = WithdrawalLedgerResolution::Status::Found;
        result.settlementLedgerAccountId = 4;
        result.revenueLedgerAccountId = 5;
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

    bool ensureLedgerBalanceRowsForWithdrawal(
        qint64,
        qint64,
        qint64,
        OperationError*) override
    {
        log.add(QStringLiteral("journals.ensureLedgerWithFee"));
        return true;
    }

    LedgerBalanceLockResult lockLedgerBalanceRowsForWithdrawal(
        qint64,
        qint64,
        qint64) override
    {
        log.add(QStringLiteral("journals.lockLedgerWithFee"));

        LedgerBalanceLockResult result;
        result.status = LedgerBalanceLockResult::Status::Locked;
        result.lockedCount = 3;
        return result;
    }

    WithdrawalLedgerCapacityResult checkWithdrawalLedgerCapacity(
        qint64,
        const QString&) override
    {
        log.add(QStringLiteral("journals.checkWithdrawalCapacity"));

        WithdrawalLedgerCapacityResult result;
        result.status = capacityStatus;
        if (result.status == WithdrawalLedgerCapacityResult::Status::Failed)
        {
            result.error.code = PersistenceErrorCode::QueryFailed;
            result.error.message =
                QStringLiteral("Withdrawal ledger capacity check failed");
        }
        return result;
    }

    WithdrawalLedgerCapacityResult checkWithdrawalLedgerCapacityWithFee(
        qint64,
        const QString& principal,
        const QString& fee) override
    {
        log.add(QStringLiteral("journals.checkWithdrawalCapacityWithFee"));
        lastCapacityPrincipal = principal;
        lastCapacityFee = fee;

        WithdrawalLedgerCapacityResult result;
        result.status = feeCapacityStatus;
        if (result.status == WithdrawalLedgerCapacityResult::Status::Failed)
        {
            result.error.code = PersistenceErrorCode::QueryFailed;
            result.error.message =
                QStringLiteral("Withdrawal ledger capacity check failed");
        }
        return result;
    }

    bool beginWithdrawalLedgerSavepoint(OperationError*) override
    {
        log.add(QStringLiteral("journals.beginLedgerSavepoint"));
        return true;
    }

    bool rollbackWithdrawalLedgerSavepoint(OperationError*) override
    {
        log.add(QStringLiteral("journals.rollbackLedgerSavepoint"));
        return true;
    }

    bool releaseWithdrawalLedgerSavepoint(OperationError*) override
    {
        log.add(QStringLiteral("journals.releaseLedgerSavepoint"));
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
        log.add(QStringLiteral("journals.createDepositEntries"));
        return true;
    }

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

    bool createWithdrawalEntriesWithFee(
        qint64,
        qint64,
        qint64,
        qint64 revenueLedgerAccountId,
        qint64,
        qint64,
        const QString& principal,
        const QString& fee,
        const QString&,
        const QString&,
        OperationError*) override
    {
        lastJournalPrincipal = principal;
        lastJournalFee = fee;
        lastRevenueLedgerAccountId = revenueLedgerAccountId;
        feeEntriesCreated = true;
        log.add(QStringLiteral("journals.createWithdrawalEntriesWithFee"));
        return true;
    }

    JournalBalanceReadResult readJournalBalance(qint64) override
    {
        log.add(QStringLiteral("journals.readBalance"));

        JournalBalanceReadResult result;
        result.status = JournalBalanceReadResult::Status::Read;
        result.entryCount = feeEntriesCreated ? 3 : 2;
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

    LedgerBalanceUpdateOutcome applyWithdrawalLedgerDeltas(
        qint64,
        qint64,
        const QString&,
        OperationError*) override
    {
        log.add(QStringLiteral("journals.applyWithdrawalLedgerDeltas"));
        return LedgerBalanceUpdateOutcome::Updated;
    }

    LedgerBalanceUpdateOutcome applyWithdrawalLedgerDeltasWithFee(
        qint64,
        qint64,
        qint64 revenueLedgerAccountId,
        const QString& principal,
        const QString& fee,
        OperationError*) override
    {
        lastDeltaPrincipal = principal;
        lastDeltaFee = fee;
        lastDeltaRevenueLedgerAccountId = revenueLedgerAccountId;
        log.add(QStringLiteral("journals.applyWithdrawalLedgerDeltasWithFee"));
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
    WithdrawalLedgerCapacityResult::Status capacityStatus =
        WithdrawalLedgerCapacityResult::Status::WithinLimit;
    WithdrawalLedgerResolution::Status revenueLedgerStatus =
        WithdrawalLedgerResolution::Status::Found;
    WithdrawalLedgerCapacityResult::Status feeCapacityStatus =
        WithdrawalLedgerCapacityResult::Status::WithinLimit;
    bool feeEntriesCreated = false;
    QString lastSettlementCode;
    QString lastRevenueCode;
    qint64 lastLedgerCurrencyId = 0;
    qint64 lastCustomerLedgerAccountId = 0;
    QString lastCapacityPrincipal;
    QString lastCapacityFee;
    QString lastJournalPrincipal;
    QString lastJournalFee;
    qint64 lastRevenueLedgerAccountId = 0;
    QString lastDeltaPrincipal;
    QString lastDeltaFee;
    qint64 lastDeltaRevenueLedgerAccountId = 0;
    CallLog& log;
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
    OperationError append(const AccessControl::AuditEvent&) override
    {
        return OperationError{};
    }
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
          audits()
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

void testSuccessfulWithdrawalOrder()
{
    FakeUnitOfWorkFactory factory;
    WithdrawalService service(factory, QStringLiteral("10100101"));

    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"), QStringLiteral("key-1"));

    check(result.status == WithdrawalResult::Status::Completed,
          "successful withdrawal completes");
    check(result.transactionId == 42,
          "successful withdrawal returns transaction id");
    check(factory.balances.lastWithdrawalAmount == QStringLiteral("1.25"),
          "successful withdrawal passes the amount to balance update");
    check(factory.transactions.lastSourceAmount == QStringLiteral("1.25"),
          "successful withdrawal records the source entry amount");
    check(factory.balances.lastFundsLimit == QStringLiteral("0"),
          "successful withdrawal uses the resolved overdraft limit for the funds decision");
    check(factory.balances.lastDecrementLimit == QStringLiteral("0"),
          "successful withdrawal uses the resolved overdraft limit for the balance update");
    check(factory.balances.lastOverdraftProductId == 2,
          "successful withdrawal reads the policy for the account product");
    check(factory.balances.lastDecisionTimestamp ==
              QStringLiteral("2026-11-30 09:30:00.123456+00"),
          "successful withdrawal reuses the captured decision timestamp");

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
            QStringLiteral("balances.lockProductGate"),
            QStringLiteral("balances.captureDecisionTimestamp"),
            QStringLiteral("balances.lockRow"),
            QStringLiteral("holds.lockRows"),
            QStringLiteral("balances.snapshot"),
            QStringLiteral("balances.readOverdraftLimit"),
            QStringLiteral("balances.checkFunds"),
            QStringLiteral("journals.findSettlement"),
            QStringLiteral("journals.beginLedgerSavepoint"),
            QStringLiteral("journals.ensureLedger"),
            QStringLiteral("journals.lockLedger"),
            QStringLiteral("journals.checkWithdrawalCapacity"),
            QStringLiteral("journals.releaseLedgerSavepoint"),
            QStringLiteral("transactions.appendSourceEntry"),
            QStringLiteral("journals.createDraft"),
            QStringLiteral("journals.createWithdrawalEntries"),
            QStringLiteral("journals.readBalance"),
            QStringLiteral("balances.applyWithdrawal"),
            QStringLiteral("journals.applyWithdrawalLedgerDeltas"),
            QStringLiteral("journals.post"),
            QStringLiteral("transactions.updateStatus.COMPLETED"),
            QStringLiteral("uow.commit")
        },
        "withdrawal call order is preserved");
}

void testReplayDoesNotTouchAccountOrBalance()
{
    FakeUnitOfWorkFactory factory;
    factory.transactions.lookupMode =
        FakeTransactionRepository::LookupMode::Completed;
    factory.transactions.replayFingerprint =
        fingerprintFor(10, QStringLiteral("1.25"), QStringLiteral("test"));

    WithdrawalService service(factory, QStringLiteral("10100101"));
    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"), QStringLiteral("key-replay"));

    check(result.status == WithdrawalResult::Status::Completed,
          "replayed withdrawal completes");
    check(result.transactionId == 88,
          "replayed withdrawal returns original id");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) >= 0,
          "replayed withdrawal commits");
    check(factory.log.indexOf(QStringLiteral("accounts.findCurrency")) < 0,
          "replayed withdrawal skips account currency lookup");
    check(factory.log.indexOf(QStringLiteral("transactions.createInitiated")) < 0,
          "replayed withdrawal does not create a transaction");
    check(factory.log.indexOf(QStringLiteral("balances.lockRow")) < 0,
          "replayed withdrawal does not touch balance locks");
}

void testInsufficientFundsAreRejectedAndCommitted()
{
    FakeUnitOfWorkFactory factory;
    factory.balances.fundsStatus =
        WithdrawalFundsStatus::Insufficient;

    WithdrawalService service(factory, QStringLiteral("10100101"));
    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"), QStringLiteral("key-2"));

    check(result.status == WithdrawalResult::Status::Rejected,
          "insufficient funds are rejected");
    check(result.code == QStringLiteral("INSUFFICIENT_AVAILABLE_FUNDS"),
          "insufficient funds keep their API code");
    check(factory.log.indexOf(QStringLiteral("balances.applyWithdrawal")) < 0,
          "insufficient funds do not update the balance");
    check(factory.log.indexOf(QStringLiteral("journals.createDraft")) < 0,
          "insufficient funds do not create a journal");
    check(factory.log.indexOf(QStringLiteral("transactions.updateStatus.REJECTED")) >= 0,
          "insufficient funds persist a rejection");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) >= 0,
          "insufficient funds commit the rejection");
}

void testOverdraftCapacityIsAllowed()
{
    FakeUnitOfWorkFactory factory;
    factory.balances.fundsStatus =
        WithdrawalFundsStatus::WithinOverdraftCapacity;

    WithdrawalService service(factory, QStringLiteral("10100101"));
    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"), QStringLiteral("key-3"));

    check(result.status == WithdrawalResult::Status::Completed,
          "overdraft-capacity withdrawal completes");
    check(factory.log.indexOf(QStringLiteral("journals.checkWithdrawalCapacity")) >= 0,
          "overdraft-capacity withdrawal checks the shared ledger");
    check(factory.log.indexOf(QStringLiteral("balances.applyWithdrawal")) >= 0,
          "overdraft-capacity withdrawal updates the balance");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) >= 0,
          "overdraft-capacity withdrawal commits");
}

void testPolicyEffectiveLimitIsExactAndUsedEverywhere()
{
    FakeUnitOfWorkFactory factory;
    factory.balances.fundsStatus =
        WithdrawalFundsStatus::WithinOverdraftCapacity;
    factory.balances.activationId = 31;
    factory.balances.policyId = 77;
    factory.balances.grantId = 5;
    factory.balances.productCap = QStringLiteral("500.00000000");
    factory.balances.grantCap = QStringLiteral("100.12345678");
    factory.balances.effectiveOverdraftLimit = QStringLiteral("100.12345678");

    WithdrawalService service(factory, QStringLiteral("10100101"));
    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"), QStringLiteral("key-policy"));

    check(result.status == WithdrawalResult::Status::Completed,
          "policy-limit withdrawal completes");
    check(factory.balances.lastFundsLimit == QStringLiteral("100.12345678"),
          "policy limit is passed exactly to the funds decision");
    check(factory.balances.lastDecrementLimit == QStringLiteral("100.12345678"),
          "policy limit is passed exactly to the balance update");
}

void testMissingGrantFallsBackToZero()
{
    FakeUnitOfWorkFactory factory;
    factory.balances.fundsStatus =
        WithdrawalFundsStatus::WithinOverdraftCapacity;
    factory.balances.activationId = 31;
    factory.balances.policyId = 77;
    factory.balances.grantId = 0;
    factory.balances.productCap = QStringLiteral("500.00000000");
    factory.balances.effectiveOverdraftLimit = QStringLiteral("0");

    WithdrawalService service(factory, QStringLiteral("10100101"));
    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"), QStringLiteral("key-nogrant"));

    check(result.status == WithdrawalResult::Status::Completed,
          "no-grant withdrawal still runs with a zero limit");
    check(factory.balances.lastFundsLimit == QStringLiteral("0"),
          "no valid grant falls back to an effective limit of zero");
    check(factory.balances.lastDecrementLimit == QStringLiteral("0"),
          "no-grant balance update uses a zero limit");
}

void testOverdraftPolicyReadFailureRollsBack()
{
    FakeUnitOfWorkFactory factory;
    factory.balances.overdraftLimitReadFailed = true;

    WithdrawalService service(factory, QStringLiteral("10100101"));
    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"), QStringLiteral("key-policy-fail"));

    check(result.status == WithdrawalResult::Status::Failed,
          "policy read failure is reported");
    check(result.code == QStringLiteral("OVERDRAFT_POLICY_READ_FAILED"),
          "policy read failure keeps its API code");
    check(factory.log.indexOf(QStringLiteral("balances.checkFunds")) < 0,
          "policy read failure stops before the funds check");
    check(factory.log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "policy read failure rolls back");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) < 0,
          "policy read failure does not commit");
}

void testProductGateFailureRollsBack()
{
    FakeUnitOfWorkFactory factory;
    factory.balances.productGateLocked = false;

    WithdrawalService service(factory, QStringLiteral("10100101"));
    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"), QStringLiteral("key-gate-fail"));

    check(result.status == WithdrawalResult::Status::Failed,
          "product gate failure is reported");
    check(result.code == QStringLiteral("PRODUCT_GATE_LOCK_FAILED"),
          "product gate failure keeps its API code");
    check(factory.log.indexOf(QStringLiteral("balances.captureDecisionTimestamp")) < 0,
          "product gate failure stops before the decision timestamp");
    check(factory.log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "product gate failure rolls back");
}

void testDecisionTimestampFailureRollsBack()
{
    FakeUnitOfWorkFactory factory;
    factory.balances.timestampFailed = true;

    WithdrawalService service(factory, QStringLiteral("10100101"));
    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"), QStringLiteral("key-ts-fail"));

    check(result.status == WithdrawalResult::Status::Failed,
          "decision timestamp failure is reported");
    check(result.code == QStringLiteral("DECISION_TIMESTAMP_FAILED"),
          "decision timestamp failure keeps its API code");
    check(factory.log.indexOf(QStringLiteral("balances.lockRow")) < 0,
          "decision timestamp failure stops before the balance lock");
    check(factory.log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "decision timestamp failure rolls back");
}

void testLedgerZeroCrossingIsRejectedWithoutFinancialEffect()
{
    FakeUnitOfWorkFactory factory;
    factory.balances.fundsStatus =
        WithdrawalFundsStatus::WithinOverdraftCapacity;
    factory.journals.capacityStatus =
        WithdrawalLedgerCapacityResult::Status::WouldCrossZero;

    WithdrawalService service(factory, QStringLiteral("10100101"));
    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"), QStringLiteral("key-zero"));

    check(result.status == WithdrawalResult::Status::Rejected,
          "zero-crossing withdrawal is rejected");
    check(result.code == QStringLiteral("OVERDRAFT_LEDGER_ZERO_CROSSING"),
          "zero-crossing withdrawal keeps its distinct API code");
    check(factory.log.indexOf(QStringLiteral("transactions.appendSourceEntry")) < 0,
          "zero-crossing withdrawal does not create a source entry");
    check(factory.log.indexOf(QStringLiteral("journals.createDraft")) < 0,
          "zero-crossing withdrawal does not create a journal");
    check(factory.log.indexOf(QStringLiteral("balances.applyWithdrawal")) < 0,
          "zero-crossing withdrawal does not update the balance");
    check(factory.log.indexOf(QStringLiteral("journals.applyWithdrawalLedgerDeltas")) < 0,
          "zero-crossing withdrawal does not update the ledger");
    check(factory.log.indexOf(QStringLiteral("transactions.updateStatus.REJECTED")) >= 0,
          "zero-crossing withdrawal persists a rejection");
    check(factory.log.indexOf(QStringLiteral("journals.rollbackLedgerSavepoint")) >= 0,
          "zero-crossing withdrawal rolls back the ledger savepoint");
    check(factory.log.indexOf(QStringLiteral("journals.releaseLedgerSavepoint")) < 0,
          "zero-crossing withdrawal does not release the ledger savepoint");
    // Fake orchestration only: the fake logs one event per method. The real
    // PostgreSQL sequence inside JournalRepository::rollbackWithdrawalLedgerSavepoint
    // is ROLLBACK TO SAVEPOINT withdrawal_ledger_guard, then RELEASE SAVEPOINT
    // withdrawal_ledger_guard, and it must run before the REJECTED transaction
    // is committed.
    check(factory.log.indexOf(QStringLiteral("journals.rollbackLedgerSavepoint")) <
              factory.log.indexOf(QStringLiteral("transactions.updateStatus.REJECTED")),
          "zero-crossing rolls back the savepoint before persisting REJECTED");
    check(factory.log.indexOf(QStringLiteral("transactions.updateStatus.REJECTED")) <
              factory.log.indexOf(QStringLiteral("uow.commit")),
          "zero-crossing commits REJECTED after the savepoint rollback");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) >= 0,
          "zero-crossing withdrawal commits the rejection");
}

void testJournalPostFailureRollsBackBeforeCommit()
{
    FakeUnitOfWorkFactory factory;
    factory.journals.postFailed = true;

    WithdrawalService service(factory, QStringLiteral("10100101"));
    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"), QStringLiteral("key-4"));

    check(result.status == WithdrawalResult::Status::Failed,
          "journal post failure is reported");
    check(result.code == QStringLiteral("JOURNAL_POST_FAILED"),
          "journal post failure keeps its API code");
    check(factory.log.indexOf(QStringLiteral("balances.applyWithdrawal")) >= 0,
          "journal post failure happens after the balance write in this path");
    check(factory.log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "journal post failure rolls back");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) < 0,
          "journal post failure does not commit");
}

void testUnavailableConnectionStopsBeforeUnitOfWork()
{
    FakeUnitOfWorkFactory factory;
    factory.connectionAvailable = false;

    WithdrawalService service(factory, QStringLiteral("10100101"));
    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"), QStringLiteral("key-5"));

    check(result.status == WithdrawalResult::Status::Failed,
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
    WithdrawalService service(factory, QStringLiteral("10100101"));
    WithdrawalController controller(service);

    const HttpResponse response = controller.withdraw(
        QByteArrayLiteral("{\"accountId\":1,\"amount\":0.123456789,"
                          "\"idempotencyKey\":\"key-lossy-numeric\"}"));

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
    WithdrawalService service(factory, QStringLiteral("10100101"));
    WithdrawalController controller(service);

    const HttpResponse response = controller.withdraw(
        QByteArrayLiteral("{\"accountId\":10,\"amount\":0.12345678,"
                          "\"idempotencyKey\":\"key-valid-numeric\"}"));

    check(response.status == QByteArrayLiteral("201 Created"),
          "representable numeric amount is accepted");
    check(factory.balances.lastWithdrawalAmount == QStringLiteral("0.12345678"),
          "representable numeric amount is passed without rounding");
}

void testInvalidAmountAndMissingKeyAreRejectedAtController()
{
    const char* bodies[] = {
        "{\"accountId\":1,\"amount\":\"0\",\"idempotencyKey\":\"k1\"}",
        "{\"accountId\":1,\"amount\":\"-0.01\",\"idempotencyKey\":\"k2\"}",
        "{\"accountId\":1,\"amount\":\"0.123456789\",\"idempotencyKey\":\"k3\"}",
        "{\"accountId\":1,\"amount\":\"0.01\",\"idempotencyKey\":\"   \"}"
    };
    const char* expected[] = {
        "INVALID_AMOUNT",
        "INVALID_AMOUNT",
        "INVALID_AMOUNT",
        "MISSING_IDEMPOTENCY_KEY"
    };

    for (int i = 0; i < 4; ++i)
    {
        FakeUnitOfWorkFactory factory;
        WithdrawalService service(factory, QStringLiteral("10100101"));
        WithdrawalController controller(service);

        const HttpResponse response =
            controller.withdraw(QByteArray(bodies[i]));

        check(errorCode(response) == QString::fromLatin1(expected[i]),
              "invalid withdrawal input keeps its API code");
        check(factory.log.calls.isEmpty(),
              "invalid withdrawal input has no financial effect");
    }
}

void testFeeBearingWithdrawalPostsFeeRowAndThreeLineJournal()
{
    FakeUnitOfWorkFactory factory;
    FeeService feeService(
        1, QStringLiteral("0.25"), QStringLiteral("40100101"));
    WithdrawalService service(
        factory, QStringLiteral("10100101"), feeService);

    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"), QStringLiteral("key-fee-1"));

    check(result.status == WithdrawalResult::Status::Completed,
          "fee-bearing withdrawal completes");
    check(factory.transactions.lastCreatedAmount == QStringLiteral("1.25"),
          "transaction amount remains the principal");
    check(factory.transactions.lastSourcePrincipal == QStringLiteral("1.25"),
          "fee-bearing source entry keeps the principal separate");
    check(factory.transactions.lastSourceFee == QStringLiteral("0.25"),
          "fee-bearing source entry carries the fee");
    check(factory.transactions.lastFeeType == QStringLiteral("WITHDRAWAL_FEE"),
          "fee row uses the withdrawal fee type");
    check(factory.transactions.lastFeeAmount == QStringLiteral("0.25"),
          "fee row carries the fixed fee");
    check(factory.transactions.lastFeeCurrencyId == 1,
          "fee row uses the account currency");
    check(factory.transactions.lastFeeLedgerAccountId == 5,
          "fee row points at the resolved revenue ledger");
    check(factory.balances.lastFeeFundsPrincipal == QStringLiteral("1.25"),
          "fee funds check receives the principal");
    check(factory.balances.lastFeeFundsFee == QStringLiteral("0.25"),
          "fee funds check receives the fee");
    check(factory.balances.lastWithdrawalPrincipal == QStringLiteral("1.25"),
          "fee balance decrement receives the principal");
    check(factory.balances.lastWithdrawalFee == QStringLiteral("0.25"),
          "fee balance decrement receives the fee");
    check(factory.balances.lastDecrementFeeLimit == QStringLiteral("0"),
          "fee balance decrement keeps the effective overdraft contribution");
    check(factory.journals.lastSettlementCode == QStringLiteral("10100101"),
          "fee ledger resolution receives the settlement code");
    check(factory.journals.lastRevenueCode == QStringLiteral("40100101"),
          "fee ledger resolution receives the revenue code");
    check(factory.journals.lastCapacityPrincipal == QStringLiteral("1.25"),
          "fee capacity check receives the principal");
    check(factory.journals.lastCapacityFee == QStringLiteral("0.25"),
          "fee capacity check receives the fee");
    check(factory.journals.lastJournalPrincipal == QStringLiteral("1.25"),
          "fee journal keeps the principal separate");
    check(factory.journals.lastJournalFee == QStringLiteral("0.25"),
          "fee journal carries the fee");
    check(factory.journals.lastRevenueLedgerAccountId == 5,
          "fee journal credits the revenue ledger");
    check(factory.journals.lastDeltaPrincipal == QStringLiteral("1.25"),
          "fee ledger deltas keep the principal separate");
    check(factory.journals.lastDeltaFee == QStringLiteral("0.25"),
          "fee ledger deltas carry the fee");
    check(factory.journals.lastDeltaRevenueLedgerAccountId == 5,
          "fee ledger deltas credit the revenue ledger");

    check(factory.log.indexOf(QStringLiteral("balances.checkFunds")) < 0,
          "fee-bearing withdrawal does not use the overdraft funds check");
    check(factory.log.indexOf(QStringLiteral("balances.checkFundsWithFee")) >= 0,
          "fee-bearing withdrawal uses the deposit-only funds check");
    check(factory.log.indexOf(QStringLiteral("journals.findSettlement")) < 0,
          "fee-bearing withdrawal uses the combined ledger resolution");
    check(factory.log.indexOf(QStringLiteral("journals.resolveWithdrawalLedgers")) >= 0,
          "fee-bearing withdrawal resolves the settlement and revenue ledgers");
    check(factory.log.indexOf(QStringLiteral("transactions.appendSourceEntry")) < 0,
          "fee-bearing withdrawal does not use the no-fee source entry");
    check(factory.log.indexOf(QStringLiteral("transactions.appendSourceEntryWithFee")) >= 0,
          "fee-bearing withdrawal records the total debit source entry");
    check(factory.log.indexOf(QStringLiteral("transactions.appendTransactionFee")) >= 0,
          "fee-bearing withdrawal records one transaction_fee row");
    check(factory.log.indexOf(QStringLiteral("journals.createWithdrawalEntries")) < 0,
          "fee-bearing withdrawal does not use the two-line journal");
    check(factory.log.indexOf(QStringLiteral("journals.createWithdrawalEntriesWithFee")) >= 0,
          "fee-bearing withdrawal creates the three-line journal");
    check(factory.log.indexOf(QStringLiteral("balances.applyWithdrawal")) < 0,
          "fee-bearing withdrawal does not use the no-fee balance decrement");
    check(factory.log.indexOf(QStringLiteral("balances.applyWithdrawalWithFee")) >= 0,
          "fee-bearing withdrawal decrements principal plus fee");
    check(factory.log.indexOf(QStringLiteral("journals.applyWithdrawalLedgerDeltas")) < 0,
          "fee-bearing withdrawal does not use the two-ledger delta");
    check(factory.log.indexOf(QStringLiteral("journals.applyWithdrawalLedgerDeltasWithFee")) >= 0,
          "fee-bearing withdrawal updates the three ledger balances");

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
            QStringLiteral("balances.lockProductGate"),
            QStringLiteral("balances.captureDecisionTimestamp"),
            QStringLiteral("balances.lockRow"),
            QStringLiteral("holds.lockRows"),
            QStringLiteral("balances.snapshot"),
            QStringLiteral("balances.readOverdraftLimit"),
            QStringLiteral("balances.checkFundsWithFee"),
            QStringLiteral("journals.resolveWithdrawalLedgers"),
            QStringLiteral("journals.beginLedgerSavepoint"),
            QStringLiteral("journals.ensureLedgerWithFee"),
            QStringLiteral("journals.lockLedgerWithFee"),
            QStringLiteral("journals.checkWithdrawalCapacityWithFee"),
            QStringLiteral("journals.releaseLedgerSavepoint"),
            QStringLiteral("transactions.appendSourceEntryWithFee"),
            QStringLiteral("transactions.appendTransactionFee"),
            QStringLiteral("journals.createDraft"),
            QStringLiteral("journals.createWithdrawalEntriesWithFee"),
            QStringLiteral("journals.readBalance"),
            QStringLiteral("balances.applyWithdrawalWithFee"),
            QStringLiteral("journals.applyWithdrawalLedgerDeltasWithFee"),
            QStringLiteral("journals.post"),
            QStringLiteral("transactions.updateStatus.COMPLETED"),
            QStringLiteral("uow.commit")
        },
        "fee-bearing withdrawal call order is preserved");
}

void testFeeBearingWithdrawalRejectsInsufficientDepositFundsEvenWithOverdraft()
{
    FakeUnitOfWorkFactory factory;
    factory.balances.effectiveOverdraftLimit = QStringLiteral("100");
    factory.balances.feeFundsStatus = WithdrawalFundsStatus::Insufficient;

    FeeService feeService(
        1, QStringLiteral("0.25"), QStringLiteral("40100101"));
    WithdrawalService service(
        factory, QStringLiteral("10100101"), feeService);

    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"),
                         QStringLiteral("key-fee-insufficient"));

    check(result.status == WithdrawalResult::Status::Rejected,
          "fee-bearing insufficient deposit funds are rejected");
    check(result.code == QStringLiteral("INSUFFICIENT_AVAILABLE_FUNDS"),
          "fee-bearing insufficient funds keep their API code");
    check(factory.log.indexOf(QStringLiteral("balances.checkFunds")) < 0,
          "fee-bearing rejection never consults overdraft capacity");
    check(factory.log.indexOf(QStringLiteral("balances.checkFundsWithFee")) >= 0,
          "fee-bearing rejection uses the deposit-only funds check");
    check(factory.log.indexOf(QStringLiteral("transactions.appendSourceEntryWithFee")) < 0,
          "fee-bearing rejection does not create a source entry");
    check(factory.log.indexOf(QStringLiteral("transactions.appendTransactionFee")) < 0,
          "fee-bearing rejection does not create a fee row");
    check(factory.log.indexOf(QStringLiteral("journals.createDraft")) < 0,
          "fee-bearing rejection does not create a journal");
    check(factory.log.indexOf(QStringLiteral("balances.applyWithdrawalWithFee")) < 0,
          "fee-bearing rejection does not update the balance");
    check(factory.log.indexOf(QStringLiteral("transactions.updateStatus.REJECTED")) >= 0,
          "fee-bearing rejection is persisted");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) >= 0,
          "fee-bearing rejection commits only the rejection");
}

void testFeeCurrencyMismatchFailsClosedBeforeTransaction()
{
    FakeUnitOfWorkFactory factory;
    FeeService feeService(
        2, QStringLiteral("0.25"), QStringLiteral("40100101"));
    WithdrawalService service(
        factory, QStringLiteral("10100101"), feeService);

    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"),
                         QStringLiteral("key-fee-currency"));

    check(result.status == WithdrawalResult::Status::Failed,
          "fee currency mismatch fails closed");
    check(result.code == QStringLiteral("FEE_CURRENCY_MISMATCH"),
          "fee currency mismatch keeps its code");
    check(factory.log.indexOf(QStringLiteral("transactions.createInitiated")) < 0,
          "fee currency mismatch creates no transaction");
    check(factory.log.indexOf(QStringLiteral("balances.checkFundsWithFee")) < 0,
          "fee currency mismatch performs no funds check");
    check(factory.log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "fee currency mismatch rolls back");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) < 0,
          "fee currency mismatch does not commit");
}

void testInvalidFeeConfigurationFailsClosedBeforeTransaction()
{
    FakeUnitOfWorkFactory factory;
    FeeService feeService(
        1, QStringLiteral("0"), QStringLiteral("40100101"));
    WithdrawalService service(
        factory, QStringLiteral("10100101"), feeService);

    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"),
                         QStringLiteral("key-fee-invalid"));

    check(result.status == WithdrawalResult::Status::Failed,
          "invalid fee configuration fails closed");
    check(result.code == QStringLiteral("FEE_CONFIGURATION_INVALID"),
          "invalid fee configuration keeps its code");
    check(factory.log.indexOf(QStringLiteral("transactions.createInitiated")) < 0,
          "invalid fee configuration creates no transaction");
    check(factory.log.indexOf(QStringLiteral("uow.rollback")) >= 0,
          "invalid fee configuration rolls back");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) < 0,
          "invalid fee configuration does not commit");
}

void testMissingRevenueLedgerRejectsWithoutFinancialEffect()
{
    FakeUnitOfWorkFactory factory;
    factory.journals.revenueLedgerStatus =
        WithdrawalLedgerResolution::Status::RevenueNotFound;

    FeeService feeService(
        1, QStringLiteral("0.25"), QStringLiteral("40100101"));
    WithdrawalService service(
        factory, QStringLiteral("10100101"), feeService);

    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"),
                         QStringLiteral("key-fee-revenue"));

    check(result.status == WithdrawalResult::Status::Rejected,
          "missing revenue ledger is rejected");
    check(result.code == QStringLiteral("REVENUE_LEDGER_NOT_CONFIGURED"),
          "missing revenue ledger keeps its code");
    check(factory.log.indexOf(QStringLiteral("journals.beginLedgerSavepoint")) < 0,
          "missing revenue ledger stops before the ledger savepoint");
    check(factory.log.indexOf(QStringLiteral("transactions.appendSourceEntryWithFee")) < 0,
          "missing revenue ledger creates no source entry");
    check(factory.log.indexOf(QStringLiteral("transactions.appendTransactionFee")) < 0,
          "missing revenue ledger creates no fee row");
    check(factory.log.indexOf(QStringLiteral("transactions.updateStatus.REJECTED")) >= 0,
          "missing revenue ledger persists a rejection");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) >= 0,
          "missing revenue ledger commits only the rejection");
}

void testFeeReplayDoesNotRepriceOrCreateAnotherFee()
{
    FakeUnitOfWorkFactory factory;
    factory.transactions.lookupMode =
        FakeTransactionRepository::LookupMode::Completed;
    factory.transactions.replayFingerprint =
        fingerprintFor(10, QStringLiteral("1.25"), QStringLiteral("test"));

    FeeService feeService(
        1, QStringLiteral("0.25"), QStringLiteral("40100101"));
    WithdrawalService service(
        factory, QStringLiteral("10100101"), feeService);

    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"),
                         QStringLiteral("key-replay"));

    check(result.status == WithdrawalResult::Status::Completed,
          "fee-bearing replay completes");
    check(result.transactionId == 88,
          "fee-bearing replay returns the original id");
    check(factory.log.indexOf(QStringLiteral("accounts.findCurrency")) < 0,
          "fee-bearing replay skips currency lookup and fee evaluation");
    check(factory.log.indexOf(QStringLiteral("transactions.appendSourceEntryWithFee")) < 0,
          "fee-bearing replay creates no source entry");
    check(factory.log.indexOf(QStringLiteral("transactions.appendTransactionFee")) < 0,
          "fee-bearing replay creates no fee row");
    check(factory.log.indexOf(QStringLiteral("journals.resolveWithdrawalLedgers")) < 0,
          "fee-bearing replay does not resolve ledgers");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) >= 0,
          "fee-bearing replay commits the stored result");
}

void testFeeBearingZeroCrossingRejectsAndRollsBackSavepoint()
{
    FakeUnitOfWorkFactory factory;
    factory.journals.feeCapacityStatus =
        WithdrawalLedgerCapacityResult::Status::WouldCrossZero;

    FeeService feeService(
        1, QStringLiteral("0.25"), QStringLiteral("40100101"));
    WithdrawalService service(
        factory, QStringLiteral("10100101"), feeService);

    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"),
                         QStringLiteral("key-fee-zero"));

    check(result.status == WithdrawalResult::Status::Rejected,
          "fee-bearing zero crossing is rejected");
    check(result.code == QStringLiteral("OVERDRAFT_LEDGER_ZERO_CROSSING"),
          "fee-bearing zero crossing keeps its code");
    check(factory.log.indexOf(QStringLiteral("journals.rollbackLedgerSavepoint")) >= 0,
          "fee-bearing zero crossing rolls back the ledger savepoint");
    check(factory.log.indexOf(QStringLiteral("journals.releaseLedgerSavepoint")) < 0,
          "fee-bearing zero crossing does not release the ledger savepoint");
    check(factory.log.indexOf(QStringLiteral("transactions.appendSourceEntryWithFee")) < 0,
          "fee-bearing zero crossing creates no source entry");
    check(factory.log.indexOf(QStringLiteral("transactions.appendTransactionFee")) < 0,
          "fee-bearing zero crossing creates no fee row");
    check(factory.log.indexOf(QStringLiteral("journals.createWithdrawalEntriesWithFee")) < 0,
          "fee-bearing zero crossing creates no journal");
    check(factory.log.indexOf(QStringLiteral("balances.applyWithdrawalWithFee")) < 0,
          "fee-bearing zero crossing does not update the balance");
    check(factory.log.indexOf(QStringLiteral("journals.applyWithdrawalLedgerDeltasWithFee")) < 0,
          "fee-bearing zero crossing does not update the ledger");
    check(factory.log.indexOf(QStringLiteral("transactions.updateStatus.REJECTED")) >= 0,
          "fee-bearing zero crossing persists a rejection");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) >= 0,
          "fee-bearing zero crossing commits only the rejection");
}

void testFeePostingFailureRollsBackAfterFinancialWrites()
{
    FakeUnitOfWorkFactory factory;
    factory.journals.postFailed = true;

    FeeService feeService(
        1, QStringLiteral("0.25"), QStringLiteral("40100101"));
    WithdrawalService service(
        factory, QStringLiteral("10100101"), feeService);

    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"),
                         QStringLiteral("key-fee-post-fail"));

    check(result.status == WithdrawalResult::Status::Failed,
          "fee posting failure is reported as failed");
    check(result.code == QStringLiteral("JOURNAL_POST_FAILED"),
          "fee posting failure keeps JOURNAL_POST_FAILED");

    check(factory.log.indexOf(QStringLiteral("transactions.appendSourceEntryWithFee")) >= 0,
          "posting failure happens after the fee source entry");
    check(factory.log.indexOf(QStringLiteral("transactions.appendTransactionFee")) >= 0,
          "posting failure happens after the fee row");
    check(factory.log.indexOf(QStringLiteral("balances.applyWithdrawalWithFee")) >= 0,
          "posting failure happens after the account decrement");
    check(factory.log.indexOf(QStringLiteral("journals.applyWithdrawalLedgerDeltasWithFee")) >= 0,
          "posting failure happens after the GL deltas");
    check(factory.log.indexOf(QStringLiteral("journals.post")) >= 0,
          "fee posting is attempted");

    checkOrder(
        factory.log,
        {
            QStringLiteral("transactions.appendSourceEntryWithFee"),
            QStringLiteral("transactions.appendTransactionFee"),
            QStringLiteral("journals.createWithdrawalEntriesWithFee"),
            QStringLiteral("balances.applyWithdrawalWithFee"),
            QStringLiteral("journals.applyWithdrawalLedgerDeltasWithFee"),
            QStringLiteral("journals.post"),
            QStringLiteral("uow.rollback")
        },
        "fee posting failure rolls back after the financial writes");

    check(factory.log.indexOf(QStringLiteral("transactions.updateStatus.COMPLETED")) < 0,
          "fee posting failure never marks the transaction COMPLETED");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) < 0,
          "fee posting failure never commits");
}

void testFeeFundsCheckReceivesLockedSnapshotAndOverdraftStaysCached()
{
    FakeUnitOfWorkFactory factory;
    factory.balances.effectiveOverdraftLimit = QStringLiteral("25.5");

    FeeService feeService(
        1, QStringLiteral("0.25"), QStringLiteral("40100101"));
    WithdrawalService service(
        factory, QStringLiteral("10100101"), feeService);

    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"),
                         QStringLiteral("key-fee-snapshot"));

    check(result.status == WithdrawalResult::Status::Completed,
          "fee-bearing withdrawal with overdraft completes");
    check(factory.balances.lastFeeFundsLedgerBalance == QStringLiteral("10"),
          "fee funds check receives the locked ledger balance");
    check(factory.balances.lastFeeFundsHolds == QStringLiteral("0.5"),
          "fee funds check receives the locked holds");
    check(factory.balances.lastFeeFundsMinimum == QStringLiteral("0"),
          "fee funds check receives the locked minimum balance");
    check(factory.balances.lastFeeFundsPrincipal == QStringLiteral("1.25"),
          "fee funds check receives the principal");
    check(factory.balances.lastFeeFundsFee == QStringLiteral("0.25"),
          "fee funds check receives the fee");
    check(factory.balances.lastDecrementFeeLimit == QStringLiteral("25.5"),
          "nonzero effective overdraft is forwarded to the cached balance update");
    check(factory.log.indexOf(QStringLiteral("balances.checkFunds")) < 0,
          "nonzero overdraft is not consulted for fee eligibility");

    // Later PostgreSQL verification cases (these fakes do not execute the SQL
    // arithmetic and do not read persisted rows):
    //  - exact equality: ledger_balance - holds - minimum == principal + fee
    //    must be eligible.
    //  - one smallest unit below the threshold
    //    (ledger_balance - holds - minimum == principal + fee - 0.00000001)
    //    must be rejected with INSUFFICIENT_AVAILABLE_FUNDS.
}

void testFeeReplayWithInvalidConfigurationUsesStoredResult()
{
    FakeUnitOfWorkFactory factory;
    factory.transactions.lookupMode =
        FakeTransactionRepository::LookupMode::Completed;
    factory.transactions.replayFingerprint =
        fingerprintFor(10, QStringLiteral("1.25"), QStringLiteral("test"));

    // The current fee configuration is invalid, but the stored result must win.
    FeeService feeService(
        1, QStringLiteral("0"), QStringLiteral("40100101"));
    WithdrawalService service(
        factory, QStringLiteral("10100101"), feeService);

    const WithdrawalResult result =
        service.withdraw(10, QStringLiteral("1.25"),
                         QStringLiteral("test"),
                         QStringLiteral("key-replay"));

    check(result.status == WithdrawalResult::Status::Completed,
          "replay with invalid current fee config returns the stored result");
    check(result.transactionId == 88,
          "replay with invalid fee config returns the stored id");
    check(factory.log.indexOf(QStringLiteral("accounts.findCurrency")) < 0,
          "replay with invalid fee config skips fee evaluation");
    check(factory.log.indexOf(QStringLiteral("transactions.appendSourceEntryWithFee")) < 0,
          "replay with invalid fee config creates no fee source entry");
    check(factory.log.indexOf(QStringLiteral("transactions.appendTransactionFee")) < 0,
          "replay with invalid fee config creates no fee row");
    check(factory.log.indexOf(QStringLiteral("journals.createDraft")) < 0,
          "replay with invalid fee config creates no journal");
    check(factory.log.indexOf(QStringLiteral("journals.post")) < 0,
          "replay with invalid fee config posts nothing");
    check(factory.log.indexOf(QStringLiteral("uow.commit")) >= 0,
          "replay with invalid fee config commits the stored result");
}

} // namespace

AccessControl::ActorContext makeActor(
    const QString& id = QStringLiteral("test"))
{
    return {
        AccessControl::PrincipalRef{
            QStringLiteral("corebanking-development"),
            AccessControl::PrincipalKind::Person,
            id},
        std::nullopt,
        QStringLiteral("corr-withdrawal")};
}

void testWithdrawalWithAttributionPersistsActor()
{
    FakeUnitOfWorkFactory factory;
    WithdrawalService service(factory, QStringLiteral("10100101"));

    const WithdrawalResult result = service.withdraw(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-attribution-1"), makeActor());

    check(result.status == WithdrawalResult::Status::Completed,
          "attributed withdrawal completes");
    check(factory.log.calls.contains(
              QStringLiteral("transactions.createInitiatedWithActor")),
          "attributed withdrawal uses the actor-bearing insert");
    check(!factory.log.calls.contains(
              QStringLiteral("transactions.createInitiated")),
          "attributed withdrawal does not use the legacy insert");
    check(factory.transactions.lastActor.has_value() &&
              factory.transactions.lastActor->id == QStringLiteral("test"),
          "attributed withdrawal persists the resolved actor");
}

void testWithdrawalWithoutAttributionUsesLegacyInsert()
{
    FakeUnitOfWorkFactory factory;
    WithdrawalService service(factory, QStringLiteral("10100101"));

    const WithdrawalResult result = service.withdraw(
        10, QStringLiteral("1.25"), QStringLiteral("test"),
        QStringLiteral("key-legacy-1"));

    check(result.status == WithdrawalResult::Status::Completed,
          "legacy withdrawal completes");
    check(factory.log.calls.contains(
              QStringLiteral("transactions.createInitiated")),
          "legacy withdrawal uses the legacy insert");
    check(!factory.log.calls.contains(
              QStringLiteral("transactions.createInitiatedWithActor")),
          "legacy withdrawal does not write actor columns");
    check(!factory.transactions.lastActor.has_value(),
          "legacy withdrawal persists no actor");
}

void testWithdrawalAttributionIsNotReadFromRequestBody()
{
    FakeUnitOfWorkFactory factory;
    WithdrawalService service(factory, QStringLiteral("10100101"));
    WithdrawalController controller(service);

    const HttpResponse response = controller.withdraw(
        QByteArrayLiteral("{\"accountId\":10,\"amount\":\"1.25\","
                          "\"description\":\"test\",\"idempotencyKey\":\"key-body-actor\","
                          "\"actor\":\"attacker\",\"actorId\":\"attacker\"}"),
        makeActor());

    check(response.status == QByteArrayLiteral("201 Created"),
          "withdrawal with body actor fields completes");
    check(factory.transactions.lastActor.has_value() &&
              factory.transactions.lastActor->id == QStringLiteral("test"),
          "withdrawal uses the server-resolved actor, not request body fields");
}

int main()
{
    testSuccessfulWithdrawalOrder();
    testReplayDoesNotTouchAccountOrBalance();
    testInsufficientFundsAreRejectedAndCommitted();
    testOverdraftCapacityIsAllowed();
    testPolicyEffectiveLimitIsExactAndUsedEverywhere();
    testMissingGrantFallsBackToZero();
    testOverdraftPolicyReadFailureRollsBack();
    testProductGateFailureRollsBack();
    testDecisionTimestampFailureRollsBack();
    testLedgerZeroCrossingIsRejectedWithoutFinancialEffect();
    testJournalPostFailureRollsBackBeforeCommit();
    testUnavailableConnectionStopsBeforeUnitOfWork();
    testLossyNumericAmountIsRejectedBeforeUnitOfWork();
    testRepresentableNumericAmountIsAccepted();
    testInvalidAmountAndMissingKeyAreRejectedAtController();
    testFeeBearingWithdrawalPostsFeeRowAndThreeLineJournal();
    testFeeBearingWithdrawalRejectsInsufficientDepositFundsEvenWithOverdraft();
    testFeeCurrencyMismatchFailsClosedBeforeTransaction();
    testInvalidFeeConfigurationFailsClosedBeforeTransaction();
    testMissingRevenueLedgerRejectsWithoutFinancialEffect();
    testFeeReplayDoesNotRepriceOrCreateAnotherFee();
    testFeeBearingZeroCrossingRejectsAndRollsBackSavepoint();
    testFeePostingFailureRollsBackAfterFinancialWrites();
    testFeeFundsCheckReceivesLockedSnapshotAndOverdraftStaysCached();
    testFeeReplayWithInvalidConfigurationUsesStoredResult();
    testWithdrawalWithAttributionPersistsActor();
    testWithdrawalWithoutAttributionUsesLegacyInsert();
    testWithdrawalAttributionIsNotReadFromRequestBody();

    if (failures == 0)
    {
        std::cout << "All withdrawal orchestration tests passed\n";
        return 0;
    }

    std::cerr << "TOTAL FAILURES: " << failures << '\n';
    return 1;
}
