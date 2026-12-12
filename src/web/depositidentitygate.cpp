#include "depositidentitygate.h"

#include "apiresponse.h"

namespace HttpBoundary {

DepositIdentityDecision resolveDepositIdentity(
    IActorContextResolver* resolver,
    const RequestIdentityFacts& facts)
{
    DepositIdentityDecision decision;

    // Mode OFF: preserve the legacy deposit behavior and produce no actor.
    if (resolver == nullptr)
        return decision;

    const ActorResolution resolution = resolver->resolve(facts);

    if (!resolution.isResolved() || !resolution.actor)
    {
        decision.rejected = true;
        decision.response = {
            "401 Unauthorized",
            ApiResponse::error(
                "IDENTITY_REQUIRED",
                "A verified actor is required for this deposit")
        };
        return decision;
    }

    decision.actor = resolution.actor;
    return decision;
}

} // namespace HttpBoundary
