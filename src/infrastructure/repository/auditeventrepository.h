#ifndef COREBANKING_AUDITEVENTREPOSITORY_H
#define COREBANKING_AUDITEVENTREPOSITORY_H

#include "../../application/contracts/iauditeventrepository.h"

#include <QSqlDatabase>

// Appends audit events through the database connection supplied at
// construction. The repository does not own a transaction: callers bind it to
// the business UnitOfWork so the event commits or rolls back with the
// attributed operation.
class AuditEventRepository : public AccessControl::IAuditEventRepository
{
public:
    explicit AuditEventRepository(const QSqlDatabase& database);

    [[nodiscard]] OperationError append(
        const AccessControl::AuditEvent& event) override;

private:
    QSqlDatabase db;
};

#endif // COREBANKING_AUDITEVENTREPOSITORY_H
