#ifndef RECONCILIATIONSERVICE_H
#define RECONCILIATIONSERVICE_H

#include "contracts/ireconciliationrepository.h"

#include <QList>
#include <QString>
#include <QtGlobal>

// One deterministic finding produced by the report-only reconciliation. The
// code is a fixed, stable identifier; the surrounding ids locate the record.
struct ReconciliationDiscrepancy
{
    QString code;
    qint64 transactionId = 0;
    qint64 journalId = 0;
    int sequenceNo = 0;
};

// Report-only result for one transaction_id. Status is deliberately distinct
// for invalid input, not found, unsupported, read failure, clean, and
// discrepancies found. A read failure is never downgraded to Clean.
struct ReconciliationResult
{
    enum class Status
    {
        InvalidInput,
        NotFound,
        Unsupported,
        ReadFailed,
        Clean,
        DiscrepanciesFound
    };

    Status status = Status::ReadFailed;
    QString code;
    QString message;

    qint64 transactionId = 0;
    QList<ReconciliationDiscrepancy> discrepancies;
};

// Internal, report-only reconciliation of one positive transaction_id. It
// reads a single consistent snapshot through IReconciliationRepository and
// never writes, repairs, or infers historical GL identity from current
// mappings, categories, or settings.
class ReconciliationService
{
public:
    explicit ReconciliationService(IReconciliationRepository& repository);

    ReconciliationResult reconcile(qint64 transactionId);

private:
    IReconciliationRepository& m_repository;
};

#endif // RECONCILIATIONSERVICE_H
