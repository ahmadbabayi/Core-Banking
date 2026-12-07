#ifndef COREBANKING_ACTORCONTEXTRESOLVER_H
#define COREBANKING_ACTORCONTEXTRESOLVER_H

#include "../application/contracts/actorcontext.h"

#include <QByteArray>
#include <QHostAddress>
#include <optional>

namespace HttpBoundary {

// Facts observed at the HTTP boundary. The peer address must come from the
// accepted socket, never from a forwarded header such as X-Forwarded-For.
//
// authorizationHeader models presence explicitly:
//   - std::nullopt        -> the header was absent
//   - QByteArray()        -> the header was present but empty
//   - any other value     -> the header was present with that value
struct RequestIdentityFacts
{
    QHostAddress peerAddress;
    std::optional<QByteArray> authorizationHeader;
};

enum class ActorResolutionStatus
{
    Resolved,
    NoIdentity
};

// Resolving an identity never authorizes an operation. A Resolved result only
// carries a trustworthy ActorContext; callers must still run
// IAuthorizationDecider before executing anything.
struct ActorResolution
{
    ActorResolutionStatus status = ActorResolutionStatus::NoIdentity;
    std::optional<AccessControl::ActorContext> actor;

    bool isResolved() const { return status == ActorResolutionStatus::Resolved; }
};

class IActorContextResolver
{
public:
    virtual ~IActorContextResolver() = default;

    // Returns NoIdentity explicitly when no trustworthy identity can be
    // established. Implementations must not fall back to a synthetic identity
    // when real authentication fails.
    virtual ActorResolution resolve(const RequestIdentityFacts& facts) = 0;
};

} // namespace HttpBoundary

#endif // COREBANKING_ACTORCONTEXTRESOLVER_H
