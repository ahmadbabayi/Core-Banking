#ifndef JOURNALREPOSITORY_H
#define JOURNALREPOSITORY_H

#include "../../application/contracts/ijournalrepository.h"

#include <QSqlDatabase>

class JournalRepository : public IJournalRepository
{
public:
    explicit JournalRepository(const QSqlDatabase& database);

    SettlementLedgerLookupResult findSettlementLedgerForShare(
        const QString& code,
        qint64 currencyId
    ) override;

    SettlementLedgerLookupResult findSettlementLedgerById(
        qint64 ledgerAccountId,
        qint64 currencyId
    ) override;

    WithdrawalLedgerResolution resolveWithdrawalLedgersForShare(
        const QString& settlementCode,
        const QString& revenueCode,
        qint64 currencyId,
        qint64 customerLedgerAccountId
    ) override;

    bool ensureLedgerBalanceRows(
        qint64 customerLedgerAccountId,
        qint64 settlementLedgerAccountId,
        OperationError* error
    ) override;

    bool ensureLedgerBalanceRowsForWithdrawal(
        qint64 customerLedgerAccountId,
        qint64 settlementLedgerAccountId,
        qint64 revenueLedgerAccountId,
        OperationError* error
    ) override;

    LedgerBalanceLockResult lockLedgerBalanceRows(
        qint64 customerLedgerAccountId,
        qint64 settlementLedgerAccountId
    ) override;

    LedgerBalanceLockResult lockLedgerBalanceRowsForWithdrawal(
        qint64 customerLedgerAccountId,
        qint64 settlementLedgerAccountId,
        qint64 revenueLedgerAccountId
    ) override;

    WithdrawalLedgerCapacityResult checkWithdrawalLedgerCapacity(
        qint64 customerLedgerAccountId,
        const QString& amount
    ) override;

    WithdrawalLedgerCapacityResult checkWithdrawalLedgerCapacityWithFee(
        qint64 customerLedgerAccountId,
        const QString& principal,
        const QString& fee
    ) override;

    bool beginWithdrawalLedgerSavepoint(OperationError* error) override;
    bool rollbackWithdrawalLedgerSavepoint(OperationError* error) override;
    bool releaseWithdrawalLedgerSavepoint(OperationError* error) override;

    JournalCreateResult createDraft(
        qint64 transactionId,
        const QString& description,
        OperationError* error
    ) override;

    bool createDepositEntries(
        qint64 journalId,
        qint64 settlementLedgerAccountId,
        qint64 customerLedgerAccountId,
        qint64 accountId,
        qint64 currencyId,
        const QString& amount,
        const QString& description,
        OperationError* error
    ) override;

    bool createWithdrawalEntries(
        qint64 journalId,
        qint64 settlementLedgerAccountId,
        qint64 customerLedgerAccountId,
        qint64 accountId,
        qint64 currencyId,
        const QString& amount,
        const QString& description,
        OperationError* error
    ) override;

    bool createWithdrawalEntriesWithFee(
        qint64 journalId,
        qint64 settlementLedgerAccountId,
        qint64 customerLedgerAccountId,
        qint64 revenueLedgerAccountId,
        qint64 accountId,
        qint64 currencyId,
        const QString& principal,
        const QString& fee,
        const QString& description,
        const QString& feeDescription,
        OperationError* error
    ) override;

    JournalBalanceReadResult readJournalBalance(
        qint64 journalId
    ) override;

    JournalLinesResult readPostedJournalLinesForTransaction(
        qint64 transactionId,
        const QString& expectedAmount
    ) override;

    bool createReversalEntries(
        qint64 journalId,
        const QVector<JournalEntryLine>& lines,
        const QString& description,
        OperationError* error
    ) override;

    LedgerBalanceUpdateOutcome applyLedgerDeltas(
        qint64 settlementLedgerAccountId,
        qint64 customerLedgerAccountId,
        const QString& amount,
        OperationError* error
    ) override;

    LedgerBalanceUpdateOutcome applyWithdrawalLedgerDeltas(
        qint64 settlementLedgerAccountId,
        qint64 customerLedgerAccountId,
        const QString& amount,
        OperationError* error
    ) override;

    LedgerBalanceUpdateOutcome applyWithdrawalLedgerDeltasWithFee(
        qint64 settlementLedgerAccountId,
        qint64 customerLedgerAccountId,
        qint64 revenueLedgerAccountId,
        const QString& principal,
        const QString& fee,
        OperationError* error
    ) override;

    JournalPostResult postIfBalanced(
        qint64 journalId
    ) override;

private:
    QSqlDatabase db;
};

#endif // JOURNALREPOSITORY_H
