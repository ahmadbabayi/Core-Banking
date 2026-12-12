#ifndef COREBANKING_DEPOSITAUTHORIZATIONDECIDER_H
#define COREBANKING_DEPOSITAUTHORIZATIONDECIDER_H

#include "contracts/iaccountownershipfacts.h"
#include "contracts/iauthorizationdecider.h"
#include "contracts/ioperatorscopefacts.h"

namespace AccessControl {

// Deposit authorization rule:
//   - a customer may deposit to an account they own;
//   - a bank operator may deposit to an account within their assigned scope.
//
// Ownership and scope are authoritative facts supplied through ports. This
// decider never grants a blanket allowance, never special-cases the
// development test actor, and never reads a role from the request. If a fact
// source is unavailable and neither rule allows, the decision is Unavailable
// (fail closed). Operations other than Deposit are Unavailable.
class DepositAuthorizationDecider : public IAuthorizationDecider
{
public:
    DepositAuthorizationDecider(IAccountOwnershipFacts& ownership,
                                IOperatorScopeFacts& scope);

    AuthorizationDecision authorize(const ActorContext& actor,
                                    const ScopedOperation& operation) override;

private:
    IAccountOwnershipFacts& m_ownership;
    IOperatorScopeFacts& m_scope;
};

} // namespace AccessControl

#endif // COREBANKING_DEPOSITAUTHORIZATIONDECIDER_H
