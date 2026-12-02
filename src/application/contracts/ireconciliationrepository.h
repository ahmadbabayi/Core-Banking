#ifndef IRECONCILIATIONREPOSITORY_H
#define IRECONCILIATIONREPOSITORY_H

#include "operationerror.h"

#include <QList>
#include <QString>
#include <QtGlobal>

// Read-only snapshot of one transaction and the records needed to reconcile its
// posting. Every monetary value is an exact NUMERIC text (CAST ... AS TEXT in
// SQL) and is never passed through a float, so no rounding or precision loss can
// occur.
//
// The repository must return all of these rows from ONE consistent database
// snapshot (a single statement). Each child collection is aggregated
// independently, so transaction_entry / transaction_fee / journal /
// journal_entry rows can neither multiply each other nor hide duplicates.
struct ReconciliationTransactionRow
{
    qint64 id = 0;
    QString type;      // DEPOSIT / WITHDRAWAL / TRANSFER / PAYMENT / FEE / REVERSAL
    QString status;    // INITIATED / PROCESSING / COMPLETED / REJECTED / FAILED /
                       // CANCELLED / REVERSED
    QString amount;    // exact decimal text
    qint64 currencyId = 0;
    qint64 reversesTransactionId = 0; // 0 means SQL NULL
};

struct ReconciliationEntryRow
{
    qint64 transactionId = 0;
    qint64 accountId = 0;
    QString entryType; // SOURCE / DESTINATION
    QString amount;    // exact decimal text
    qint64 currencyId = 0;
    int sequenceNo = 0;
};

struct ReconciliationFeeRow
{
    qint64 transactionId = 0;
    QString feeType;
    QString amount; // exact decimal text
    qint64 currencyId = 0;
    qint64 ledgerAccountId = 0;
};

struct ReconciliationJournalRow
{
    qint64 id = 0;
    qint64 transactionId = 0;
    QString status; // DRAFT / POSTED / REVERSED
};

struct ReconciliationJournalLineRow
{
    qint64 journalId = 0;
    int sequenceNo = 0;
    qint64 ledgerAccountId = 0;
    qint64 accountId = 0; // 0 means SQL NULL (settlement / revenue line)
    qint64 currencyId = 0;
    QString debitAmount;  // exact decimal text
    QString creditAmount; // exact decimal text
};

struct ReconciliationLinkedReversalRow
{
    qint64 id = 0;
    QString status;
};

struct ReconciliationSnapshot
{
    ReconciliationTransactionRow target;
    QList<ReconciliationEntryRow> targetEntries;
    QList<ReconciliationFeeRow> targetFees;
    QList<ReconciliationJournalRow> targetJournals;
    QList<ReconciliationJournalLineRow> targetJournalLines;

    // Populated only when the target is a REVERSAL with a reverses_transaction_id.
    // hasOriginal stays false when that dependency row is missing.
    bool hasOriginal = false;
    ReconciliationTransactionRow original;
    QList<ReconciliationEntryRow> originalEntries;
    QList<ReconciliationFeeRow> originalFees;
    QList<ReconciliationJournalRow> originalJournals;
    QList<ReconciliationJournalLineRow> originalJournalLines;

    // Populated only when the target status is REVERSED: every REVERSAL row that
    // points at the target, regardless of status, so duplicates can be detected
    // across all linked rows.
    QList<ReconciliationLinkedReversalRow> linkedReversals;
};

// Found with target.id set means the requested transaction exists. NotFound
// means no such transaction row. Failed is reserved for prepare/exec/read
// errors and must not carry a partial snapshot.
struct ReconciliationSnapshotResult
{
    enum class Status
    {
        Found,
        NotFound,
        Failed
    };

    Status status = Status::Failed;
    OperationError error;
    ReconciliationSnapshot snapshot;
};

// Read-only reconciliation contract, deliberately separate from the financial
// repositories and from the financial UnitOfWork. It performs no writes and
// takes no locks beyond the read snapshot.
class IReconciliationRepository
{
public:
    virtual ~IReconciliationRepository() = default;

    virtual ReconciliationSnapshotResult readSnapshot(
        qint64 transactionId) = 0;
};

#endif // IRECONCILIATIONREPOSITORY_H
