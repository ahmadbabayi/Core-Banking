#include "testactorcontextresolver.h"

#include <QUuid>

namespace HttpBoundary {

namespace {

constexpr const char* kActorIdentityNamespace = "corebanking-development";
constexpr const char* kActorId = "test";

QString newCorrelationId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

} // namespace

TestActorContextResolver::TestActorContextResolver(bool enabled)
    : m_enabled(enabled)
{
}

AccessControl::PrincipalRef TestActorContextResolver::fixedActor()
{
    return {QString::fromLatin1(kActorIdentityNamespace),
            AccessControl::PrincipalKind::Person,
            QString::fromLatin1(kActorId)};
}

bool TestActorContextResolver::isLoopbackPeer(const QHostAddress& peerAddress)
{
    if (peerAddress.isNull())
        return false;

    // QHostAddress::isLoopback covers the IPv4 loopback range (127.0.0.0/8),
    // IPv6 ::1, and IPv4-mapped loopback addresses.
    return peerAddress.isLoopback();
}

ActorResolution TestActorContextResolver::resolve(const RequestIdentityFacts& facts)
{
    if (!m_enabled)
        return {};

    // Any Authorization header, including an empty one, means real
    // authentication was attempted (or supplied). Never fall back.
    if (facts.authorizationHeader.has_value())
        return {};

    if (!isLoopbackPeer(facts.peerAddress))
        return {};

    return {ActorResolutionStatus::Resolved,
            AccessControl::ActorContext(fixedActor(), std::nullopt,
                                        newCorrelationId())};
}

} // namespace HttpBoundary
