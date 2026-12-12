#ifndef COREBANKING_IOPERATORSCOPEFACTS_H
#define COREBANKING_IOPERATORSCOPEFACTS_H

#include "actorcontext.h"

#include <QtGlobal>

namespace AccessControl {

enum class OperatorScopeFact
{
    InScope,
    OutOfScope,
    Unavailable
};

// Authoritative source for a bank operator's assigned scope over an account.
// Implementations must derive scope from authoritative assignment data, never
// from request-supplied roles. Unavailable means the fact could not be
// established; callers must fail closed.
class IOperatorScopeFacts
{
public:
    virtual ~IOperatorScopeFacts() = default;

    virtual OperatorScopeFact scope(qint64 accountId,
                                    const PrincipalRef& principal) = 0;
};

} // namespace AccessControl

#endif // COREBANKING_IOPERATORSCOPEFACTS_H
