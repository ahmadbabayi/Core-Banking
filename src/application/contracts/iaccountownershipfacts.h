#ifndef COREBANKING_IACCOUNTOWNERSHIPFACTS_H
#define COREBANKING_IACCOUNTOWNERSHIPFACTS_H

#include "actorcontext.h"

#include <QtGlobal>

namespace AccessControl {

enum class OwnershipFact
{
    Owns,
    DoesNotOwn,
    Unavailable
};

// Authoritative source for "does this principal own this account?".
// Implementations must derive ownership from authoritative account/customer
// data, never from request-supplied roles or identifiers. Unavailable means
// the fact could not be established; callers must fail closed.
class IAccountOwnershipFacts
{
public:
    virtual ~IAccountOwnershipFacts() = default;

    virtual OwnershipFact ownership(qint64 accountId,
                                    const PrincipalRef& principal) = 0;
};

} // namespace AccessControl

#endif // COREBANKING_IACCOUNTOWNERSHIPFACTS_H
