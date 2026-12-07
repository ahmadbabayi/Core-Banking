#ifndef COREBANKING_TESTACTORCONTEXTRESOLVER_H
#define COREBANKING_TESTACTORCONTEXTRESOLVER_H

#include "actorcontextresolver.h"

namespace HttpBoundary {

// Development-only adapter. It is disabled unless explicitly enabled at
// construction and must be replaced by a real authentication adapter before
// it is wired into the HTTP path.
//
// When enabled it returns the fixed synthetic actor
// corebanking-development / PERSON / test only when:
//   - the peer address is a real loopback address (IPv4 or IPv6), and
//   - the Authorization header is absent.
//
// A present Authorization header (even an empty one) or a non-loopback peer
// yields NoIdentity. This adapter is therefore never a fallback for failed
// authentication. The correlation ID is generated server-side; the actor ID
// is never read from the request body or an arbitrary header.
class TestActorContextResolver : public IActorContextResolver
{
public:
    explicit TestActorContextResolver(bool enabled);

    ActorResolution resolve(const RequestIdentityFacts& facts) override;

    static AccessControl::PrincipalRef fixedActor();

    static bool isLoopbackPeer(const QHostAddress& peerAddress);

private:
    bool m_enabled;
};

} // namespace HttpBoundary

#endif // COREBANKING_TESTACTORCONTEXTRESOLVER_H
