#ifndef COREBANKING_DEPOSITIDENTITYGATE_H
#define COREBANKING_DEPOSITIDENTITYGATE_H

#include "actorcontextresolver.h"
#include "httpresponse.h"

#include <optional>

namespace HttpBoundary {

struct DepositIdentityDecision
{
    bool rejected = false;
    HttpResponse response;
    std::optional<AccessControl::ActorContext> actor;
};

// Applies the opt-in development identity mode to POST /api/v1/deposits.
//
// A null resolver means the mode is OFF: the legacy path is preserved, no
// actor is produced, and the request is never rejected here. When a resolver
// is supplied, an identity that cannot be resolved is rejected in this
// function so the deposit controller/service (and therefore any UnitOfWork)
// is never reached. The resolver must rely on the accepted socket peer and
// Authorization-header presence only; a local proxy can still appear as
// loopback, so this mode is for direct local development only.
DepositIdentityDecision resolveDepositIdentity(
    IActorContextResolver* resolver,
    const RequestIdentityFacts& facts);

} // namespace HttpBoundary

#endif // COREBANKING_DEPOSITIDENTITYGATE_H
