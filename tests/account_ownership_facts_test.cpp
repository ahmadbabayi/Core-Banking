#include "../src/application/contracts/iaccountownershipfacts.h"
#include "../src/application/contracts/ioperatorscopefacts.h"
#include "../src/application/depositauthorizationdecider.h"
#include "../src/infrastructure/repository/accountownershipfactsrepository.h"

#include <QSqlDatabase>
#include <QString>

#include <iostream>

namespace {

using namespace AccessControl;

int failures = 0;

void check(bool condition, const char* name)
{
    if (!condition)
    {
        ++failures;
        std::cerr << "FAIL: " << name << '\n';
    }
    else
    {
        std::cout << "ok: " << name << '\n';
    }
}

class FakeAccountOwnershipFacts : public IAccountOwnershipFacts
{
public:
    OwnershipFact ownership(
        qint64 accountId,
        const PrincipalRef& principal) override
    {
        lastAccountId = accountId;
        lastPrincipal = principal;
        return result;
    }

    OwnershipFact result = OwnershipFact::DoesNotOwn;
    qint64 lastAccountId = 0;
    PrincipalRef lastPrincipal;
};

class FakeOperatorScopeFacts : public IOperatorScopeFacts
{
public:
    OperatorScopeFact scope(qint64, const PrincipalRef&) override
    {
        return result;
    }

    OperatorScopeFact result = OperatorScopeFact::OutOfScope;
};

ActorContext makeActor(PrincipalKind kind)
{
    return ActorContext(
        PrincipalRef{
            QStringLiteral("upstream"),
            kind,
            QStringLiteral("principal-42")},
        std::nullopt,
        QStringLiteral("correlation-1"));
}

void testServicePrincipalNeverOwnsWithoutDatabase()
{
    // An invalid/unopened QSqlDatabase is enough: the adapter must reject a
    // service principal before it attempts a lookup.
    QSqlDatabase unopened;
    AccountOwnershipFactsRepository ownership(unopened);
    FakeOperatorScopeFacts scope;
    DepositAuthorizationDecider decider(ownership, scope);

    check(decider.authorize(
              makeActor(PrincipalKind::Service),
              Deposit{42}) == AuthorizationDecision::Denied,
          "SERVICE principal cannot establish customer ownership");
}

void testLookupFailureIsUnavailable()
{
    // The adapter maps a failed lookup to Unavailable. The decider must keep
    // that distinct from an authoritative denial and fail closed.
    QSqlDatabase unopened;
    AccountOwnershipFactsRepository ownership(unopened);
    FakeOperatorScopeFacts scope;
    DepositAuthorizationDecider decider(ownership, scope);

    check(decider.authorize(
              makeActor(PrincipalKind::Person),
              Deposit{42}) == AuthorizationDecision::Unavailable,
          "ownership lookup failure is Unavailable, not Allowed");
}

void expectDecision(
    DepositAuthorizationDecider& decider,
    FakeAccountOwnershipFacts& ownership,
    OwnershipFact fact,
    AuthorizationDecision expected,
    const char* name)
{
    ownership.result = fact;
    check(decider.authorize(
              makeActor(PrincipalKind::Person),
              Deposit{42}) == expected,
          name);
}

void testDeciderFailsClosedForSimulatedFacts()
{
    FakeAccountOwnershipFacts ownership;
    FakeOperatorScopeFacts scope;
    DepositAuthorizationDecider decider(ownership, scope);

    expectDecision(
        decider,
        ownership,
        OwnershipFact::Owns,
        AuthorizationDecision::Allowed,
        "positive ownership match is allowed");

    expectDecision(
        decider,
        ownership,
        OwnershipFact::DoesNotOwn,
        AuthorizationDecision::Denied,
        "missing binding is denied");

    expectDecision(
        decider,
        ownership,
        OwnershipFact::DoesNotOwn,
        AuthorizationDecision::Denied,
        "revoked binding is denied");

    expectDecision(
        decider,
        ownership,
        OwnershipFact::DoesNotOwn,
        AuthorizationDecision::Denied,
        "inactive principal is denied");

    expectDecision(
        decider,
        ownership,
        OwnershipFact::DoesNotOwn,
        AuthorizationDecision::Denied,
        "inactive customer is denied");

    expectDecision(
        decider,
        ownership,
        OwnershipFact::DoesNotOwn,
        AuthorizationDecision::Denied,
        "wrong account owner is denied");

    expectDecision(
        decider,
        ownership,
        OwnershipFact::Unavailable,
        AuthorizationDecision::Unavailable,
        "lookup failure cannot result in authorization");
}

} // namespace

int main()
{
    testServicePrincipalNeverOwnsWithoutDatabase();
    testLookupFailureIsUnavailable();
    testDeciderFailsClosedForSimulatedFacts();
    return failures == 0 ? 0 : 1;
}
