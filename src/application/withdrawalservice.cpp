#include "withdrawalservice.h"

#include "contracts/iaccountstaterepository.h"
#include "contracts/ibalancerepository.h"
#include "contracts/iholdrepository.h"
#include "contracts/ijournalrepository.h"
#include "contracts/itransactionunitofwork.h"
#include "contracts/operationerror.h"
#include "transactionservice.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDebug>
#include <QRegularExpression>
#include <QUuid>

namespace {

WithdrawalResult rejected(const QString& code, const QString& message,
                          qint64 id = 0, const QString& number = QString())
{
    WithdrawalResult result;
    result.status = WithdrawalResult::Status::Rejected;
    result.transactionId = id;
    result.transactionNumber = number;
    result.code = code;
    result.message = message;
    return result;
}

WithdrawalResult failed(const QString& code, const QString& message,
                        qint64 id = 0, const QString& number = QString())
{
    WithdrawalResult result;
    result.status = WithdrawalResult::Status::Failed;
    result.transactionId = id;
    result.transactionNumber = number;
    result.code = code;
    result.message = message;
    return result;
}

WithdrawalResult completed(qint64 id, const QString& number,
                           const QString& code = QStringLiteral("WITHDRAWAL_COMPLETED"),
                           const QString& message = QStringLiteral("Withdrawal completed"))
{
    WithdrawalResult result;
    result.status = WithdrawalResult::Status::Completed;
    result.transactionId = id;
    result.transactionNumber = number;
    result.code = code;
    result.message = message;
    return result;
}

QString safeError(
    const OperationError& error,
    const QString& fallback)
{
    return error.message.isEmpty() ? fallback : error.message;
}

bool normalizePositiveAmount(const QString& input, QString* normalized)
{
    const QString value = input.trimmed();
    static const QRegularExpression pattern(
        QStringLiteral("^(?:0|[1-9][0-9]*)(?:\\.[0-9]{1,8})?$")
    );

    if (!pattern.match(value).hasMatch() ||
        !value.contains(QRegularExpression(QStringLiteral("[1-9]")))) {
        return false;
    }

    QString decimal = value;
    if (decimal.contains('.')) {
        while (decimal.endsWith('0'))
            decimal.chop(1);
        if (decimal.endsWith('.'))
            decimal.chop(1);
    }

    *normalized = decimal;
    return true;
}

QString fingerprintFor(qint64 accountId,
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

} // namespace

WithdrawalService::WithdrawalService(
    ITransactionUnitOfWorkFactory& unitOfWorkFactory,
    const QString& settlementLedgerAccountCode)
    : WithdrawalService(
          unitOfWorkFactory,
          settlementLedgerAccountCode,
          FeeService())
{
}

WithdrawalService::WithdrawalService(
    ITransactionUnitOfWorkFactory& unitOfWorkFactory,
    const QString& settlementLedgerAccountCode,
    const FeeService& feeService)
    : m_unitOfWorkFactory(unitOfWorkFactory),
      m_settlementLedgerAccountCode(settlementLedgerAccountCode.trimmed()),
      m_feeService(feeService)
{
}

WithdrawalResult WithdrawalService::withdraw(
    qint64 accountId,
    const QString& amountInput,
    const QString& descriptionInput,
    const QString& idempotencyKeyInput,
    const std::optional<AccessControl::ActorContext>& attribution)
{
    if (!m_unitOfWorkFactory.isConnectionAvailable())
        return failed(QStringLiteral("DATABASE_UNAVAILABLE"),
                      QStringLiteral("Database connection is not open"));

    QString amount;
    const QString description = descriptionInput.trimmed();
    const QString idempotencyKey = idempotencyKeyInput.trimmed();

    if (accountId <= 0)
        return rejected(QStringLiteral("INVALID_ACCOUNT_ID"),
                        QStringLiteral("Account ID must be a positive integer"));

    if (!normalizePositiveAmount(amountInput, &amount))
        return rejected(QStringLiteral("INVALID_AMOUNT"),
                        QStringLiteral("Amount must be positive and have at most 8 decimal places"));

    if (idempotencyKey.isEmpty() || idempotencyKey.size() > 100)
        return rejected(QStringLiteral("INVALID_IDEMPOTENCY_KEY"),
                        QStringLiteral("idempotencyKey must contain 1 to 100 characters"));

    if (description.size() > 500)
        return rejected(QStringLiteral("INVALID_DESCRIPTION"),
                        QStringLiteral("description must not exceed 500 characters"));

    if (m_settlementLedgerAccountCode.isEmpty())
        return failed(QStringLiteral("SETTLEMENT_LEDGER_NOT_CONFIGURED"),
                      QStringLiteral("Withdrawal settlement ledger account code is not configured"));

    const QString fingerprint =
        fingerprintFor(accountId, amount, description);

    auto unitOfWork = m_unitOfWorkFactory.create();

    if (!unitOfWork)
        return failed(
            QStringLiteral("TRANSACTION_START_FAILED"),
            QStringLiteral("Database transaction could not be started"));

    OperationError unitOfWorkError;
    const BeginOutcome beginOutcome = unitOfWork->begin(&unitOfWorkError);

    if (beginOutcome != BeginOutcome::Started)
        return failed(
            QStringLiteral("TRANSACTION_START_FAILED"),
            safeError(
                unitOfWorkError,
                QStringLiteral("Database transaction could not be started")));

    ITransactionRepository& transactionRepository =
        unitOfWork->transactions();
    TransactionService transactionService(transactionRepository);
    IBalanceRepository& balanceRepository =
        unitOfWork->balances();
    IJournalRepository& journalRepository =
        unitOfWork->journals();
    IAccountStateRepository& accountStateRepository =
        unitOfWork->accounts();
    IHoldRepository& holdRepository =
        unitOfWork->holds();

    auto rollbackForError = [&](const QString& originalCode) {
        OperationError rollbackError;

        if (unitOfWork->rollback(&rollbackError) != RollbackOutcome::RolledBack) {
            qWarning()
                << "Withdrawal rollback failed; original code:"
                << originalCode
                << "connection will be quarantined";
            return false;
        }
        return true;
    };

    auto rollbackFailure = [&](const QString& code, const QString& message,
                               qint64 id = 0, const QString& number = QString()) {
        if (!rollbackForError(code))
            return failed(
                QStringLiteral("DATABASE_ROLLBACK_FAILED"),
                QStringLiteral("Database transaction could not be safely rolled back"),
                id, number);

        return failed(code, message, id, number);
    };

    // Idempotency is checked before variable account state is validated.
    const ExistingTransactionResult existing =
        transactionService.lockAndLookup(
            idempotencyKey, Transaction::Type::WITHDRAWAL, fingerprint);

    if (existing.status == ExistingTransactionResult::Status::Failed)
        return rollbackFailure(existing.errorCode, existing.errorMessage);

    if (existing.status == ExistingTransactionResult::Status::Conflict) {
        if (!rollbackForError(QStringLiteral("IDEMPOTENCY_KEY_REUSED")))
            return failed(
                QStringLiteral("DATABASE_ROLLBACK_FAILED"),
                QStringLiteral("Database transaction could not be safely rolled back"),
                existing.transactionId, existing.transactionNumber);

        return rejected(
            QStringLiteral("IDEMPOTENCY_KEY_REUSED"),
            QStringLiteral("This idempotencyKey was already used with a different request"),
            existing.transactionId, existing.transactionNumber);
    }

    if (existing.status == ExistingTransactionResult::Status::Completed) {
        OperationError commitError;

        if (unitOfWork->commit(&commitError) != CommitOutcome::Committed)
            return failed(
                QStringLiteral("DATABASE_COMMIT_FAILED"),
                safeError(commitError, QStringLiteral("Database commit failed")),
                existing.transactionId, existing.transactionNumber);

        return completed(
            existing.transactionId, existing.transactionNumber,
            existing.resultCode.isEmpty()
                ? QStringLiteral("WITHDRAWAL_COMPLETED") : existing.resultCode,
            existing.resultMessage.isEmpty()
                ? QStringLiteral("Withdrawal completed") : existing.resultMessage);
    }

    if (existing.status == ExistingTransactionResult::Status::Rejected) {
        OperationError commitError;

        if (unitOfWork->commit(&commitError) != CommitOutcome::Committed)
            return failed(
                QStringLiteral("DATABASE_COMMIT_FAILED"),
                safeError(commitError, QStringLiteral("Database commit failed")),
                existing.transactionId, existing.transactionNumber);

        return rejected(
            existing.resultCode.isEmpty()
                ? QStringLiteral("WITHDRAWAL_REJECTED") : existing.resultCode,
            existing.resultMessage.isEmpty()
                ? QStringLiteral("Withdrawal was rejected") : existing.resultMessage,
            existing.transactionId, existing.transactionNumber);
    }

    if (existing.status == ExistingTransactionResult::Status::InProgress) {
        return rollbackFailure(
            QStringLiteral("IDEMPOTENCY_IN_PROGRESS"),
            QStringLiteral("A request with this idempotencyKey is still in progress"),
            existing.transactionId, existing.transactionNumber);
    }

    qint64 currencyId = 0;
    {
        const AccountCurrencyLookupResult currency =
            accountStateRepository.findCurrencyById(accountId);

        if (currency.status == AccountCurrencyLookupResult::Status::Failed)
            return rollbackFailure(
                QStringLiteral("ACCOUNT_LOOKUP_FAILED"),
                safeError(
                    currency.error,
                    QStringLiteral("Account currency lookup failed")));

        if (currency.status == AccountCurrencyLookupResult::Status::NotFound) {
            if (!rollbackForError(QStringLiteral("ACCOUNT_NOT_FOUND")))
                return failed(
                    QStringLiteral("DATABASE_ROLLBACK_FAILED"),
                    QStringLiteral("Database transaction could not be safely rolled back"));

            return rejected(
                QStringLiteral("ACCOUNT_NOT_FOUND"),
                QStringLiteral("Customer account does not exist"));
        }

        currencyId = currency.currencyId;
    }

    // Replays are resolved above, before this point, so a replay never
    // reprices and never creates another fee. Configuration is evaluated only
    // after the replay branch and before any financial write.
    const WithdrawalFeeDecision feeDecision =
        m_feeService.evaluate(currencyId);
    const bool feeBearing =
        feeDecision.status == WithdrawalFeeDecision::Status::Applicable;

    if (feeDecision.status ==
        WithdrawalFeeDecision::Status::InvalidConfiguration)
        return rollbackFailure(
            feeDecision.errorCode,
            feeDecision.errorMessage);

    if (feeDecision.status ==
        WithdrawalFeeDecision::Status::CurrencyMismatch)
        return rollbackFailure(
            feeDecision.errorCode,
            feeDecision.errorMessage);

    const QString transactionNumber =
        QStringLiteral("WDR-%1-%2")
            .arg(QDateTime::currentMSecsSinceEpoch())
            .arg(QUuid::createUuid()
                     .toString(QUuid::WithoutBraces)
                     .left(8).toUpper());

    QString transactionError;
    qint64 transactionId = transactionService.createProcessing(
        transactionNumber,
        Transaction::Type::WITHDRAWAL,
        amount,
        currencyId,
        description,
        idempotencyKey,
        fingerprint,
        &transactionError,
        attribution);

    if (transactionId <= 0)
        return rollbackFailure(
            QStringLiteral("TRANSACTION_CREATE_FAILED"),
            transactionError);

    auto rejectAndCommit = [&](const QString& code, const QString& message) {
        QString persistenceError;

        if (!transactionService.reject(
                transactionId, code, message, &persistenceError)) {
            return rollbackFailure(
                QStringLiteral("REJECTION_PERSIST_FAILED"),
                persistenceError, transactionId, transactionNumber);
        }

        OperationError commitError;
        if (unitOfWork->commit(&commitError) != CommitOutcome::Committed)
            return failed(
                QStringLiteral("DATABASE_COMMIT_FAILED"),
                safeError(commitError, QStringLiteral("Database commit failed")),
                transactionId, transactionNumber);

        return rejected(code, message, transactionId, transactionNumber);
    };

    // Lock the account, product, balance, and hold rows in the global order:
    // account -> product -> account_balance -> holds. The product gate is
    // taken after the account lock and before the balance/hold locks so a
    // concurrent product change (which takes product FOR UPDATE) cannot commit
    // between the gate and the overdraft policy read.
    {
        const AccountRowLockResult lock =
            accountStateRepository.lockAccountRow(accountId);

        if (lock.status == AccountRowLockResult::Status::Failed)
            return rollbackFailure(
                QStringLiteral("ACCOUNT_LOCK_FAILED"),
                safeError(
                    lock.error,
                    QStringLiteral("Account row lock failed")),
                transactionId, transactionNumber);
    }

    {
        OperationError productGateError;

        if (!balanceRepository.lockWithdrawalProductGate(
                accountId, &productGateError))
            return rollbackFailure(
                QStringLiteral("PRODUCT_GATE_LOCK_FAILED"),
                safeError(
                    productGateError,
                    QStringLiteral("Withdrawal product gate lock failed")),
                transactionId, transactionNumber);
    }

    // One post-gate database timestamp for this withdrawal. It is taken in its
    // own statement after the gates and reused for every overdraft policy
    // predicate, so the whole decision uses a single instant.
    QString decisionTimestamp;
    {
        OperationError timestampError;

        if (!balanceRepository.captureWithdrawalDecisionTimestamp(
                &decisionTimestamp, &timestampError))
            return rollbackFailure(
                QStringLiteral("DECISION_TIMESTAMP_FAILED"),
                safeError(
                    timestampError,
                    QStringLiteral("Withdrawal decision timestamp could not be captured")),
                transactionId, transactionNumber);
    }

    {
        OperationError balanceLockError;

        if (!balanceRepository.lockAccountBalanceRow(
                accountId, &balanceLockError))
            return rollbackFailure(
                QStringLiteral("ACCOUNT_BALANCE_LOCK_FAILED"),
                safeError(
                    balanceLockError,
                    QStringLiteral("Account balance row lock failed")),
                transactionId, transactionNumber);
    }

    {
        const HoldLockResult holdLock =
            holdRepository.lockAccountHolds(accountId);

        if (holdLock.status == HoldLockResult::Status::Failed)
            return rollbackFailure(
                QStringLiteral("HOLD_LOCK_FAILED"),
                safeError(
                    holdLock.error,
                    QStringLiteral("Account hold rows could not be locked")),
                transactionId, transactionNumber);
    }

    const BalanceSnapshotResult accountResult =
        balanceRepository.loadLockedAccountSnapshot(accountId);

    if (accountResult.status == BalanceSnapshotStatus::Failed)
        return rollbackFailure(
            QStringLiteral("ACCOUNT_LOCK_OR_READ_FAILED"),
            safeError(
                accountResult.error,
                QStringLiteral("Account balance state could not be loaded")),
            transactionId, transactionNumber);

    const BalanceAccountSnapshot& account = accountResult.snapshot;

    if (account.accountId == 0)
        return rejectAndCommit(
            QStringLiteral("ACCOUNT_BALANCE_NOT_INITIALIZED"),
            QStringLiteral("Customer account is missing an initialized balance"));

    if (account.accountStatus != QStringLiteral("ACTIVE"))
        return rejectAndCommit(
            QStringLiteral("ACCOUNT_NOT_ACTIVE"),
            QStringLiteral("Customer account must be ACTIVE"));

    if (account.productStatus != QStringLiteral("ACTIVE"))
        return rejectAndCommit(
            QStringLiteral("PRODUCT_NOT_ACTIVE"),
            QStringLiteral("Account must belong to an active, effective product"));

    if (account.customerLedgerStatus != QStringLiteral("ACTIVE") ||
        !account.customerLedgerPostable ||
        account.customerLedgerCategory != QStringLiteral("LIABILITY")) {
        return rejectAndCommit(
            QStringLiteral("CUSTOMER_LEDGER_NOT_POSTABLE"),
            QStringLiteral("Assigned customer ledger must be an active, postable liability account"));
    }

    if (account.customerLedgerCurrencyId != account.currencyId)
        return rejectAndCommit(
            QStringLiteral("CUSTOMER_LEDGER_CURRENCY_MISMATCH"),
            QStringLiteral("Customer ledger currency does not match the account currency"));

    // Resolve the effective overdraft limit from the product activation + cap
    // and the account's current, valid grant. This is a separate READ COMMITTED
    // statement after the product/account gates. It does not read (and is not
    // affected by) the shared product_balance_rule / account_balance_rule_override
    // rules; the withdrawal still reads minimum balance and holds from those
    // rules through the snapshot above.
    WithdrawalOverdraftLimitResult overdraftLimit;
    {
        const WithdrawalOverdraftLimitResult limit =
            balanceRepository.readWithdrawalOverdraftLimit(
                accountId, account.productId, decisionTimestamp);

        if (limit.status == WithdrawalOverdraftLimitResult::Status::Failed)
            return rollbackFailure(
                QStringLiteral("OVERDRAFT_POLICY_READ_FAILED"),
                safeError(
                    limit.error,
                    QStringLiteral("Withdrawal overdraft policy could not be read")),
                transactionId, transactionNumber);

        overdraftLimit = limit;
    }

    WithdrawalFundsResult funds;

    if (feeBearing) {
        // A fee-bearing withdrawal must be covered by deposit funds after
        // holds and minimum balance. Overdraft capacity is not used.
        funds = balanceRepository.checkWithdrawalFundsWithFee(
            amount,
            feeDecision.amount,
            account.ledgerBalance,
            account.activeHolds,
            account.minimumBalance);
    } else {
        funds = balanceRepository.checkWithdrawalFunds(
            amount,
            account.ledgerBalance,
            account.activeHolds,
            account.minimumBalance,
            overdraftLimit.effectiveLimit);
    }

    if (funds.status == WithdrawalFundsStatus::Failed)
        return rollbackFailure(
            QStringLiteral("AVAILABLE_FUNDS_CHECK_FAILED"),
            safeError(
                funds.error,
                QStringLiteral("Withdrawal funds check failed")),
            transactionId, transactionNumber);

    // A withdrawal covered by the effective overdraft limit is allowed: the
    // customer deposit liability may become negative. The shared deposit
    // ledger must still stay net-credit, which is checked after its row lock.
    // A fee-bearing withdrawal never uses overdraft capacity.

    if (feeBearing) {
        if (funds.status != WithdrawalFundsStatus::WithinDepositFunds)
            return rejectAndCommit(
                QStringLiteral("INSUFFICIENT_AVAILABLE_FUNDS"),
                QStringLiteral("The account does not have enough available funds after holds and minimum balance to cover the withdrawal and fee"));
    } else if (funds.status == WithdrawalFundsStatus::Insufficient) {
        return rejectAndCommit(
            QStringLiteral("INSUFFICIENT_AVAILABLE_FUNDS"),
            QStringLiteral("The account does not have enough available funds after holds and minimum balance"));
    }

    qint64 settlementLedgerAccountId = 0;
    qint64 revenueLedgerAccountId = 0;

    if (feeBearing) {
        const WithdrawalLedgerResolution ledgers =
            journalRepository.resolveWithdrawalLedgersForShare(
                m_settlementLedgerAccountCode,
                feeDecision.revenueLedgerAccountCode,
                account.currencyId,
                account.customerLedgerAccountId);

        if (ledgers.status == WithdrawalLedgerResolution::Status::Failed)
            return rollbackFailure(
                QStringLiteral("WITHDRAWAL_LEDGER_LOOKUP_FAILED"),
                safeError(
                    ledgers.error,
                    QStringLiteral("Withdrawal ledger lookup failed")),
                transactionId, transactionNumber);

        if (ledgers.status ==
            WithdrawalLedgerResolution::Status::SettlementNotFound)
            return rejectAndCommit(
                QStringLiteral("SETTLEMENT_LEDGER_NOT_CONFIGURED"),
                QStringLiteral("No active, postable asset settlement ledger exists for this currency"));

        if (ledgers.status ==
            WithdrawalLedgerResolution::Status::RevenueNotFound)
            return rejectAndCommit(
                QStringLiteral("REVENUE_LEDGER_NOT_CONFIGURED"),
                QStringLiteral("No active, postable revenue ledger exists for this currency"));

        settlementLedgerAccountId = ledgers.settlementLedgerAccountId;
        revenueLedgerAccountId = ledgers.revenueLedgerAccountId;
    } else {
        const SettlementLedgerLookupResult settlement =
            journalRepository.findSettlementLedgerForShare(
                m_settlementLedgerAccountCode, account.currencyId);

        if (settlement.status == SettlementLedgerLookupResult::Status::Failed)
            return rollbackFailure(
                QStringLiteral("SETTLEMENT_LEDGER_LOOKUP_FAILED"),
                safeError(
                    settlement.error,
                    QStringLiteral("Settlement ledger lookup failed")),
                transactionId, transactionNumber);

        if (settlement.status == SettlementLedgerLookupResult::Status::NotFound)
            return rejectAndCommit(
                QStringLiteral("SETTLEMENT_LEDGER_NOT_CONFIGURED"),
                QStringLiteral("No active, postable asset settlement ledger exists for this currency"));

        settlementLedgerAccountId = settlement.ledgerAccountId;
    }

    // Guard the ledger initialization, locking, and capacity check with a
    // savepoint. ensureLedgerBalanceRows() may create missing
    // ledger_account_balance rows; if this withdrawal is rejected we must roll
    // the savepoint back so the only committed effect is the REJECTED
    // transaction (no ledger row, journal, entry, or balance change).
    {
        OperationError savepointError;

        if (!journalRepository.beginWithdrawalLedgerSavepoint(&savepointError))
            return rollbackFailure(
                QStringLiteral("LEDGER_SAVEPOINT_FAILED"),
                safeError(
                    savepointError,
                    QStringLiteral("Withdrawal ledger savepoint could not be created")),
                transactionId, transactionNumber);
    }

    // Initialize missing ledger balance rows before locking them.
    {
        OperationError ledgerInitError;
        const bool initialized = feeBearing
            ? journalRepository.ensureLedgerBalanceRowsForWithdrawal(
                  account.customerLedgerAccountId,
                  settlementLedgerAccountId,
                  revenueLedgerAccountId,
                  &ledgerInitError)
            : journalRepository.ensureLedgerBalanceRows(
                  account.customerLedgerAccountId,
                  settlementLedgerAccountId,
                  &ledgerInitError);

        if (!initialized)
            return rollbackFailure(
                QStringLiteral("LEDGER_BALANCE_INIT_FAILED"),
                safeError(
                    ledgerInitError,
                    QStringLiteral("Ledger balance initialization failed")),
                transactionId, transactionNumber);
    }

    {
        const LedgerBalanceLockResult lockResult = feeBearing
            ? journalRepository.lockLedgerBalanceRowsForWithdrawal(
                  account.customerLedgerAccountId,
                  settlementLedgerAccountId,
                  revenueLedgerAccountId)
            : journalRepository.lockLedgerBalanceRows(
                  account.customerLedgerAccountId,
                  settlementLedgerAccountId);

        if (lockResult.status == LedgerBalanceLockResult::Status::Failed)
            return rollbackFailure(
                QStringLiteral("LEDGER_BALANCE_LOCK_FAILED"),
                safeError(
                    lockResult.error,
                    QStringLiteral("Ledger balance rows could not be locked")),
                transactionId, transactionNumber);

        int expected = 1;
        if (account.customerLedgerAccountId != settlementLedgerAccountId)
            ++expected;
        if (feeBearing &&
            revenueLedgerAccountId != account.customerLedgerAccountId &&
            revenueLedgerAccountId != settlementLedgerAccountId)
            ++expected;

        if (lockResult.lockedCount != expected)
            return rollbackFailure(
                QStringLiteral("LEDGER_BALANCE_LOCK_FAILED"),
                QStringLiteral("Could not lock all ledger balance rows"),
                transactionId, transactionNumber);
    }

    // With the shared customer ledger row locked, reject any withdrawal that
    // would push its posted balance (debit_total - credit_total) above zero.
    // The check is NUMERIC and uses the locked ledger totals, not the cached
    // available_balance. Rejection happens before any journal or balance write.
    {
        const WithdrawalLedgerCapacityResult capacity = feeBearing
            ? journalRepository.checkWithdrawalLedgerCapacityWithFee(
                  account.customerLedgerAccountId,
                  amount,
                  feeDecision.amount)
            : journalRepository.checkWithdrawalLedgerCapacity(
                  account.customerLedgerAccountId, amount);

        if (capacity.status == WithdrawalLedgerCapacityResult::Status::Failed ||
            capacity.status == WithdrawalLedgerCapacityResult::Status::NotFound)
            return rollbackFailure(
                QStringLiteral("LEDGER_CAPACITY_CHECK_FAILED"),
                safeError(
                    capacity.error,
                    QStringLiteral("Withdrawal ledger capacity check failed")),
                transactionId, transactionNumber);

        if (capacity.status == WithdrawalLedgerCapacityResult::Status::WouldCrossZero)
        {
            OperationError savepointRollbackError;

            if (!journalRepository.rollbackWithdrawalLedgerSavepoint(
                    &savepointRollbackError))
                return rollbackFailure(
                    QStringLiteral("LEDGER_SAVEPOINT_ROLLBACK_FAILED"),
                    safeError(
                        savepointRollbackError,
                        QStringLiteral("Withdrawal ledger savepoint could not be rolled back")),
                    transactionId, transactionNumber);

            return rejectAndCommit(
                QStringLiteral("OVERDRAFT_LEDGER_ZERO_CROSSING"),
                QStringLiteral("Withdrawal would make the customer deposit ledger debit balance exceed its credit balance"));
        }
    }

    // The withdrawal will proceed; drop the savepoint so its rows are part of
    // the normal withdrawal transaction.
    {
        OperationError savepointReleaseError;

        if (!journalRepository.releaseWithdrawalLedgerSavepoint(
                &savepointReleaseError))
            return rollbackFailure(
                QStringLiteral("LEDGER_SAVEPOINT_RELEASE_FAILED"),
                safeError(
                    savepointReleaseError,
                    QStringLiteral("Withdrawal ledger savepoint could not be released")),
                transactionId, transactionNumber);
    }

    // Record the customer-facing withdrawal entry. For a fee-bearing
    // withdrawal the SOURCE entry amount is the actual customer debit
    // (principal + fee); transaction.amount remains the principal.
    {
        OperationError entryError;
        const bool appended = feeBearing
            ? transactionRepository.appendSourceEntryWithFee(
                  transactionId,
                  accountId,
                  amount,
                  feeDecision.amount,
                  account.currencyId,
                  description,
                  &entryError)
            : transactionRepository.appendSourceEntry(
                  transactionId,
                  accountId,
                  amount,
                  account.currencyId,
                  description,
                  &entryError);

        if (!appended)
        {
            return rollbackFailure(
                QStringLiteral("TRANSACTION_ENTRY_CREATE_FAILED"),
                safeError(
                    entryError,
                    QStringLiteral("Transaction entry could not be created")),
                transactionId, transactionNumber);
        }
    }

    if (feeBearing) {
        OperationError feeError;

        if (!transactionRepository.appendTransactionFee(
                transactionId,
                QStringLiteral("WITHDRAWAL_FEE"),
                feeDecision.amount,
                account.currencyId,
                revenueLedgerAccountId,
                &feeError))
            return rollbackFailure(
                QStringLiteral("TRANSACTION_FEE_CREATE_FAILED"),
                safeError(
                    feeError,
                    QStringLiteral("Transaction fee could not be created")),
                transactionId, transactionNumber);
    }

    const QString ledgerDescription = description.isEmpty()
        ? QStringLiteral("Customer withdrawal")
        : description;

    qint64 journalId = 0;
    {
        OperationError journalError;
        const JournalCreateResult journalResult =
            journalRepository.createDraft(
                transactionId, ledgerDescription, &journalError);

        if (journalResult.status != JournalCreateResult::Status::Created)
            return rollbackFailure(
                QStringLiteral("JOURNAL_CREATE_FAILED"),
                safeError(
                    journalError,
                    QStringLiteral("Journal could not be created")),
                transactionId, transactionNumber);

        journalId = journalResult.journalId;
    }

    {
        OperationError entriesError;
        const bool created = feeBearing
            ? journalRepository.createWithdrawalEntriesWithFee(
                  journalId,
                  settlementLedgerAccountId,
                  account.customerLedgerAccountId,
                  revenueLedgerAccountId,
                  accountId,
                  account.currencyId,
                  amount,
                  feeDecision.amount,
                  ledgerDescription,
                  QStringLiteral("Withdrawal fee"),
                  &entriesError)
            : journalRepository.createWithdrawalEntries(
                  journalId,
                  settlementLedgerAccountId,
                  account.customerLedgerAccountId,
                  accountId,
                  account.currencyId,
                  amount,
                  ledgerDescription,
                  &entriesError);

        if (!created)
            return rollbackFailure(
                QStringLiteral("JOURNAL_ENTRY_CREATE_FAILED"),
                safeError(
                    entriesError,
                    QStringLiteral("Journal entries could not be created")),
                transactionId, transactionNumber);
    }

    // Verify that the journal has exactly two balanced lines.
    {
        const JournalBalanceReadResult check =
            journalRepository.readJournalBalance(journalId);

        if (check.status == JournalBalanceReadResult::Status::Failed)
            return rollbackFailure(
                QStringLiteral("JOURNAL_BALANCE_CHECK_FAILED"),
                safeError(
                    check.error,
                    QStringLiteral("Journal balance check failed")),
                transactionId, transactionNumber);

        if (check.entryCount != (feeBearing ? 3 : 2) ||
            !check.debitEqualsCredit)
            return rollbackFailure(
                QStringLiteral("JOURNAL_NOT_BALANCED"),
                QStringLiteral("Journal debit and credit totals do not match"),
                transactionId, transactionNumber);
    }

    // Withdrawal decreases the customer's deposit liability and availability.
    // The same effective overdraft limit used for the funds decision is used
    // here, so the cached available_balance reflects the policy limit.
    {
        OperationError balanceUpdateError;
        const bool updated = feeBearing
            ? balanceRepository.applyWithdrawalDecrementWithFee(
                  accountId,
                  amount,
                  feeDecision.amount,
                  account.activeHolds,
                  overdraftLimit.effectiveLimit,
                  &balanceUpdateError)
            : balanceRepository.applyWithdrawalDecrement(
                  accountId,
                  amount,
                  account.activeHolds,
                  overdraftLimit.effectiveLimit,
                  &balanceUpdateError);

        if (!updated)
            return rollbackFailure(
                QStringLiteral("ACCOUNT_BALANCE_UPDATE_FAILED"),
                safeError(
                    balanceUpdateError,
                    QStringLiteral("Account balance update failed")),
                transactionId, transactionNumber);
    }

    // Update ledger totals atomically.
    {
        OperationError ledgerUpdateError;
        const LedgerBalanceUpdateOutcome outcome = feeBearing
            ? journalRepository.applyWithdrawalLedgerDeltasWithFee(
                  settlementLedgerAccountId,
                  account.customerLedgerAccountId,
                  revenueLedgerAccountId,
                  amount,
                  feeDecision.amount,
                  &ledgerUpdateError)
            : journalRepository.applyWithdrawalLedgerDeltas(
                  settlementLedgerAccountId,
                  account.customerLedgerAccountId,
                  amount,
                  &ledgerUpdateError);

        if (outcome == LedgerBalanceUpdateOutcome::PrepareFailed)
            return rollbackFailure(
                QStringLiteral("LEDGER_BALANCE_PREPARE_FAILED"),
                safeError(
                    ledgerUpdateError,
                    QStringLiteral("Ledger balance update could not be prepared")),
                transactionId, transactionNumber);

        if (outcome == LedgerBalanceUpdateOutcome::UpdateFailed)
            return rollbackFailure(
                QStringLiteral("LEDGER_BALANCE_UPDATE_FAILED"),
                safeError(
                    ledgerUpdateError,
                    QStringLiteral("Ledger balance update failed")),
                transactionId, transactionNumber);
    }

    // Only post a journal after checking its balance.
    {
        const JournalPostResult postResult =
            journalRepository.postIfBalanced(journalId);

        if (postResult.status == JournalPostResult::Status::Failed)
            return rollbackFailure(
                QStringLiteral("JOURNAL_POST_FAILED"),
                safeError(
                    postResult.error,
                    QStringLiteral("Journal could not be posted")),
                transactionId, transactionNumber);

        if (postResult.status == JournalPostResult::Status::NotPosted)
            return rollbackFailure(
                QStringLiteral("JOURNAL_POST_FAILED"),
                safeError(
                    postResult.error,
                    QStringLiteral("Journal is unbalanced or could not be posted")),
                transactionId, transactionNumber);
    }

    QString completionError;
    if (!transactionService.complete(
            transactionId,
            QStringLiteral("WITHDRAWAL_COMPLETED"),
            QStringLiteral("Withdrawal completed"),
            &completionError))
        return rollbackFailure(
            QStringLiteral("TRANSACTION_COMPLETE_FAILED"),
            completionError, transactionId, transactionNumber);

    OperationError commitError;
    if (unitOfWork->commit(&commitError) != CommitOutcome::Committed)
        return failed(
            QStringLiteral("DATABASE_COMMIT_FAILED"),
            safeError(commitError, QStringLiteral("Database commit failed")),
            transactionId, transactionNumber);

    return completed(transactionId, transactionNumber);
}
