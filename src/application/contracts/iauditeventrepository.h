#ifndef COREBANKING_IAUDITEVENTREPOSITORY_H
#define COREBANKING_IAUDITEVENTREPOSITORY_H

#include "auditevent.h"
#include "operationerror.h"

namespace AccessControl {

class IAuditEventRepository
{
public:
    virtual ~IAuditEventRepository() = default;

    // Append in the supplied-by-composition persistence scope, without owning
    // its commit. A successful append is not proof of a successful commit.
    // For writes, bind the repository to the business UnitOfWork's transaction.
    // For sensitive reads, the caller must confirm persistence before release.
    [[nodiscard]] virtual OperationError append(const AuditEvent& event) = 0;
};

} // namespace AccessControl

#endif
