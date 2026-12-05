#ifndef COREBANKING_ACTORCONTEXT_H
#define COREBANKING_ACTORCONTEXT_H

#include <QString>
#include <optional>
#include <utility>

namespace AccessControl {

enum class PrincipalKind { Person, Service };

struct PrincipalRef
{
    QString identityNamespace;
    PrincipalKind kind;
    QString id;
};

// Construct only at a trusted boundary after verifying the principal(s) and,
// when applicable, the delegation. This value does not authenticate anyone.
class ActorContext
{
public:
    ActorContext(PrincipalRef actor, std::optional<PrincipalRef> callingService,
                 QString correlationId)
        : m_actor(std::move(actor)), m_callingService(std::move(callingService)),
          m_correlationId(std::move(correlationId))
    {}

    const PrincipalRef& actor() const { return m_actor; }
    const std::optional<PrincipalRef>& callingService() const { return m_callingService; }
    const QString& correlationId() const { return m_correlationId; }

private:
    PrincipalRef m_actor;
    std::optional<PrincipalRef> m_callingService;
    QString m_correlationId;
};

} // namespace AccessControl

#endif
