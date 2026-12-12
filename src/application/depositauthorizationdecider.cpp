#include "depositauthorizationdecider.h"

#include <variant>

namespace AccessControl {

DepositAuthorizationDecider::DepositAuthorizationDecider(
    IAccountOwnershipFacts& ownership,
    IOperatorScopeFacts& scope)
    : m_ownership(ownership),
      m_scope(scope)
{
}

AuthorizationDecision DepositAuthorizationDecider::authorize(
    const ActorContext& actor,
    const ScopedOperation& operation)
{
    const auto* deposit = std::get_if<Deposit>(&operation);

    if (deposit == nullptr)
        return AuthorizationDecision::Unavailable;

    const PrincipalRef& principal = actor.actor();

    const OwnershipFact ownership =
        m_ownership.ownership(deposit->destinationAccountId, principal);

    if (ownership == OwnershipFact::Owns)
        return AuthorizationDecision::Allowed;

    const OperatorScopeFact scope =
        m_scope.scope(deposit->destinationAccountId, principal);

    if (scope == OperatorScopeFact::InScope)
        return AuthorizationDecision::Allowed;

    // Neither rule allowed. Distinguish an authoritative denial from a fact
    // source that could not answer, so the caller fails closed rather than
    // treating an outage as a denial.
    if (ownership == OwnershipFact::Unavailable ||
        scope == OperatorScopeFact::Unavailable)
        return AuthorizationDecision::Unavailable;

    return AuthorizationDecision::Denied;
}

} // namespace AccessControl
