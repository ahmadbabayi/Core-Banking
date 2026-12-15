#ifndef COREBANKING_FINANCIALIDENTITYGATE_H
#define COREBANKING_FINANCIALIDENTITYGATE_H

#include "actorcontextresolver.h"
#include "httpresponse.h"

#include <optional>

namespace HttpBoundary {

struct FinancialIdentityDecision
{
    bool rejected = false;
    HttpResponse response;
    std::optional<AccessControl::ActorContext> actor;
};

// Applies the opt-in development attribution mode to every route that creates
// a financial transaction (deposit, withdrawal, transfer and reversal).
//
// A null resolver means the mode is OFF: the legacy path is preserved, no
// actor is produced, and the request is never rejected here. When a resolver
// is supplied, an identity that cannot be resolved is rejected in this
// function so the controller/service (and therefore any UnitOfWork) is never
// reached. The resolver must rely on the accepted socket peer and
// Authorization-header presence only; a local proxy can still appear as
// loopback, so this mode is for direct local development only.
//
// The resolved actor is an attribution identity, not an authenticated
// principal. It is persisted with the transaction but does not authorize the
// operation and does not bypass any existing authorization rule.
FinancialIdentityDecision resolveFinancialIdentity(
    IActorContextResolver* resolver,
    const RequestIdentityFacts& facts);

} // namespace HttpBoundary

#endif // COREBANKING_FINANCIALIDENTITYGATE_H
