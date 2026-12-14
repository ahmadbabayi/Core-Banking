#include "../src/web/testactorcontextresolver.h"

#include <QHostAddress>
#include <iostream>

namespace {

using namespace AccessControl;
using namespace HttpBoundary;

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

RequestIdentityFacts facts(const char* peer)
{
    RequestIdentityFacts f;
    f.peerAddress = QHostAddress(QString::fromLatin1(peer));
    f.authorizationHeader = std::nullopt;
    return f;
}

void testDisabledAdapterReturnsNoIdentity()
{
    TestActorContextResolver resolver(false);
    const ActorResolution result = resolver.resolve(facts("127.0.0.1"));
    check(result.status == ActorResolutionStatus::NoIdentity && !result.actor &&
              !result.isResolved(),
          "disabled adapter returns explicit NoIdentity for a loopback peer");
}

void testLoopbackIpv4ResolvesFixedTestActor()
{
    TestActorContextResolver resolver(true);
    const ActorResolution result = resolver.resolve(facts("127.0.0.1"));

    check(result.status == ActorResolutionStatus::Resolved && result.actor &&
              result.isResolved(),
          "enabled adapter resolves a loopback IPv4 peer without Authorization");

    if (!result.actor)
        return;

    const PrincipalRef& actor = result.actor->actor();
    check(actor.identityNamespace == QStringLiteral("corebanking-development") &&
              actor.kind == PrincipalKind::Person &&
              actor.id == QStringLiteral("test"),
          "resolved actor is the fixed corebanking-development/PERSON/test identity");
    check(!result.actor->callingService(),
          "test actor has no calling service intermediary");
    check(!result.actor->correlationId().isEmpty(),
          "correlation ID is generated server-side and non-empty");
}

void testLoopbackIpv6AndRangeResolve()
{
    TestActorContextResolver resolver(true);

    check(resolver.resolve(facts("::1")).isResolved(),
          "IPv6 loopback ::1 resolves");
    check(resolver.resolve(facts("127.5.6.7")).isResolved(),
          "IPv4 loopback range 127.0.0.0/8 resolves");
    check(resolver.resolve(facts("::ffff:127.0.0.1")).isResolved(),
          "IPv4-mapped loopback resolves");
}

void testNonLoopbackPeersAreRejected()
{
    TestActorContextResolver resolver(true);

    const ActorResolution ipv4 = resolver.resolve(facts("192.168.1.5"));
    check(ipv4.status == ActorResolutionStatus::NoIdentity && !ipv4.actor,
          "non-loopback IPv4 peer returns NoIdentity");

    const ActorResolution ipv6 = resolver.resolve(facts("2001:db8::1"));
    check(ipv6.status == ActorResolutionStatus::NoIdentity && !ipv6.actor,
          "non-loopback IPv6 peer returns NoIdentity");

    RequestIdentityFacts nullPeer;
    nullPeer.authorizationHeader = std::nullopt;
    const ActorResolution nullResult = resolver.resolve(nullPeer);
    check(nullResult.status == ActorResolutionStatus::NoIdentity && !nullResult.actor,
          "missing peer address returns NoIdentity");
}

void testAuthorizationHeaderPresenceBlocksResolution()
{
    TestActorContextResolver resolver(true);

    RequestIdentityFacts withValue = facts("127.0.0.1");
    withValue.authorizationHeader = QByteArray("Bearer something");
    const ActorResolution valueResult = resolver.resolve(withValue);
    check(valueResult.status == ActorResolutionStatus::NoIdentity && !valueResult.actor,
          "present Authorization header returns NoIdentity (never a fallback)");

    RequestIdentityFacts emptyValue = facts("127.0.0.1");
    emptyValue.authorizationHeader = QByteArray();
    const ActorResolution emptyResult = resolver.resolve(emptyValue);
    check(emptyResult.status == ActorResolutionStatus::NoIdentity && !emptyResult.actor,
          "present but empty Authorization header is not treated as absent");

    RequestIdentityFacts spoofedActor = facts("127.0.0.1");
    spoofedActor.authorizationHeader =
        QByteArray("corebanking-development:PERSON:attacker");
    const ActorResolution spoofedResult = resolver.resolve(spoofedActor);
    check(spoofedResult.status == ActorResolutionStatus::NoIdentity && !spoofedResult.actor,
          "actor identity is never taken from the Authorization header");
}

void testCorrelationIdsAreIndependent()
{
    TestActorContextResolver resolver(true);
    const ActorResolution first = resolver.resolve(facts("127.0.0.1"));
    const ActorResolution second = resolver.resolve(facts("127.0.0.1"));

    check(first.actor && second.actor &&
              first.actor->correlationId() != second.actor->correlationId(),
          "each resolution generates an independent correlation ID");
}

} // namespace

int main()
{
    testDisabledAdapterReturnsNoIdentity();
    testLoopbackIpv4ResolvesFixedTestActor();
    testLoopbackIpv6AndRangeResolve();
    testNonLoopbackPeersAreRejected();
    testAuthorizationHeaderPresenceBlocksResolution();
    testCorrelationIdsAreIndependent();

    if (failures == 0)
        std::cout << "ALL CHECKS PASSED\n";
    else
        std::cerr << failures << " CHECK(S) FAILED\n";

    return failures == 0 ? 0 : 1;
}
