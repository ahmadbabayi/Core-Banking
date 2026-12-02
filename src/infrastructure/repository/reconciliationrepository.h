#ifndef RECONCILIATIONREPOSITORY_H
#define RECONCILIATIONREPOSITORY_H

#include "../../application/contracts/ireconciliationrepository.h"

#include <QSqlDatabase>

// QPSQL implementation of the read-only reconciliation snapshot. All rows for
// the target transaction, its reversal original, and its linked reversals are
// read in ONE parameterized statement, so every check observes a single
// PostgreSQL snapshot. Each child collection is aggregated independently, so
// transaction_entry / transaction_fee / journal / journal_entry rows cannot
// multiply each other or hide duplicates. Monetary values are returned as
// exact NUMERIC text (CAST ... AS TEXT).
class ReconciliationRepository : public IReconciliationRepository
{
public:
    explicit ReconciliationRepository(const QSqlDatabase& database);

    ReconciliationSnapshotResult readSnapshot(qint64 transactionId) override;

private:
    QSqlDatabase db;
};

#endif // RECONCILIATIONREPOSITORY_H
