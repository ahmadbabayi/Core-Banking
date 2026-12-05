#include "../src/application/contracts/iauditeventrepository.h"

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

class FakeAuthorizationDecider : public IAuthorizationDecider
{
public:
    AuthorizationDecision authorize(const ActorContext& actor,
                                    const ScopedOperation& operation) override
    {
        lastActor = actor;
        lastOperation = operation;
        return decision;
    }

    AuthorizationDecision decision = AuthorizationDecision::Denied;
    std::optional<ActorContext> lastActor;
    std::optional<ScopedOperation> lastOperation;
};

class FakeAuditEventRepository : public IAuditEventRepository
{
public:
    OperationError append(const AuditEvent& event) override
    {
        if (result.isOk())
            lastAppended = event;
        return result;
    }

    OperationError result;
    std::optional<AuditEvent> lastAppended;
};

ActorContext makeActor()
{
    return {{QStringLiteral("staff"), PrincipalKind::Person, QStringLiteral("p-7")},
            PrincipalRef{QStringLiteral("services"), PrincipalKind::Service,
                         QStringLiteral("s-3")},
            QStringLiteral("correlation-1")};
}

void testAuthorizationContract()
{
    FakeAuthorizationDecider fake;
    IAuthorizationDecider& port = fake;
    const ActorContext actor = makeActor();
    const Transfer transfer{11, 22};
    check(port.authorize(actor, transfer) == AuthorizationDecision::Denied,
          "denied decision crosses the port");
    fake.decision = AuthorizationDecision::Unavailable;
    check(port.authorize(actor, transfer) == AuthorizationDecision::Unavailable,
          "unavailable is distinct from denied");
    fake.decision = AuthorizationDecision::Allowed;
    check(port.authorize(actor, transfer) == AuthorizationDecision::Allowed,
          "explicit allowance crosses the port");

    const auto* target = fake.lastOperation ? std::get_if<Transfer>(&*fake.lastOperation)
                                            : nullptr;
    check(target && target->sourceAccountId == 11 && target->destinationAccountId == 22,
          "transfer scope preserves the two account roles");
    check(fake.lastActor && fake.lastActor->actor().id == QStringLiteral("p-7") &&
              fake.lastActor->actor().identityNamespace == QStringLiteral("staff") &&
              fake.lastActor->actor().kind == PrincipalKind::Person &&
              fake.lastActor->callingService() &&
              fake.lastActor->callingService()->id == QStringLiteral("s-3") &&
              fake.lastActor->callingService()->kind == PrincipalKind::Service &&
              fake.lastActor->correlationId() == QStringLiteral("correlation-1"),
          "actor, authenticated intermediary and correlation are separate fields");
}

void testAuditAppendContract()
{
    FakeAuditEventRepository fake;
    IAuditEventRepository& port = fake;
    const AuditEvent event{
        QUuid::fromString(QStringLiteral("{550e8400-e29b-41d4-a716-446655440000}")),
        QDateTime(QDate(2026, 12, 5), QTime(10, 0), Qt::UTC),
        makeActor(),
        ProvinceChange{UpdateProvince{9}, std::nullopt,
                       TextChange{QStringLiteral("Old"), QStringLiteral("New")}}};

    fake.result = {PersistenceErrorCode::QueryFailed, QStringLiteral("fake failure")};
    check(port.append(event).code == PersistenceErrorCode::QueryFailed && !fake.lastAppended,
          "append failure is returned to the caller");
    fake.result = {PersistenceErrorCode::None, {}};
    check(port.append(event).isOk(), "append can succeed without proving a commit");
    const auto* change = fake.lastAppended ? std::get_if<ProvinceChange>(&fake.lastAppended->detail)
                                          : nullptr;
    check(change && change->operation.provinceId == 9 && !change->code && change->name &&
              change->name->before == QStringLiteral("Old") &&
              change->name->after == QStringLiteral("New") &&
              fake.lastAppended->eventId == event.eventId &&
              fake.lastAppended->recordedAtUtc == event.recordedAtUtc,
          "province event carries only the changed field, with event ID and UTC time");
}

} // namespace

int main()
{
    testAuthorizationContract();
    testAuditAppendContract();
    return failures == 0 ? 0 : 1;
}
