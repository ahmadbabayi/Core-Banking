#include "financialidentitygate.h"

#include "apiresponse.h"

namespace HttpBoundary {

FinancialIdentityDecision resolveFinancialIdentity(
    IActorContextResolver* resolver,
    const RequestIdentityFacts& facts)
{
    FinancialIdentityDecision decision;

    // Mode OFF: preserve the legacy transaction behavior and produce no actor.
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
                "A verified actor is required for this transaction")
        };
        return decision;
    }

    decision.actor = resolution.actor;
    return decision;
}

} // namespace HttpBoundary
