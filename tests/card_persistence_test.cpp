// Offline tests for the Stage 02 card persistence slice. No database is
// connected. The QPSQL CardRepository is exercised only through its pure
// status-mapping helpers; lookup and lifecycle semantics are driven through the
// repository contract with a fake, proving what the CardService does with each
// repository outcome (including the terminal-cancellation and conflict
// contract that Stage 03 must share).
//
// The fake supplies a CardStatusUpdateResult; it does not exercise the QPSQL
// conditional-update row count or the zero-row existence probe. PostgreSQL
// behavior (FK, CHECK, the bank_card guard trigger, uuid uniqueness, row
// locking, real conditional-update row counts and unknown-row-count handling)
// is NOT verified here.

#include "../src/application/contracts/icardrepository.h"
#include "../src/application/cardservice.h"
#include "../src/infrastructure/repository/cardrepository.h"

#include <QUuid>

#include <iostream>

namespace {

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

class FakeCardRepository : public ICardRepository
{
public:
    CardLookupResult findByLookupId(const QUuid& lookupId) override
    {
        lastLookupId = lookupId;
        ++lookupCount;
        return lookupResult;
    }

    CardStatusUpdateResult applyStatusTransition(
        qint64 cardId,
        Card::Status expectedStatus,
        Card::Status nextStatus) override
    {
        lastCardId = cardId;
        lastExpected = expectedStatus;
        lastNext = nextStatus;
        ++updateCount;
        return updateResult;
    }

    CardLookupResult lookupResult;
    CardStatusUpdateResult updateResult;

    QUuid lastLookupId;
    qint64 lastCardId = 0;
    Card::Status lastExpected = Card::Status::ACTIVE;
    Card::Status lastNext = Card::Status::ACTIVE;
    int lookupCount = 0;
    int updateCount = 0;
};

const QUuid kLookupId =
    QUuid(QStringLiteral("00000000-0000-4000-8000-000000000001"));

CardLookupResult foundCard(
    qint64 cardId,
    qint64 accountId,
    Card::Status status)
{
    CardLookupResult result;
    result.status = CardLookupResult::Status::Found;
    result.cardId = cardId;
    result.accountId = accountId;
    result.cardStatus = status;
    result.error.code = PersistenceErrorCode::None;
    return result;
}

CardStatusUpdateResult updated()
{
    CardStatusUpdateResult result;
    result.status = CardStatusUpdateResult::Status::Updated;
    result.error.code = PersistenceErrorCode::None;
    return result;
}

CardStatusUpdateResult conflict()
{
    CardStatusUpdateResult result;
    result.status = CardStatusUpdateResult::Status::Conflict;
    result.error.code = PersistenceErrorCode::Conflict;
    result.error.message =
        QStringLiteral("Card status update matched no rows while the card exists");
    return result;
}

void testStatusMapping()
{
    check(CardRepository::statusToDatabase(Card::Status::ACTIVE) ==
          QStringLiteral("ACTIVE"), "ACTIVE maps to its stored text");
    check(CardRepository::statusToDatabase(Card::Status::BLOCKED) ==
          QStringLiteral("BLOCKED"), "BLOCKED maps to its stored text");
    check(CardRepository::statusToDatabase(Card::Status::CANCELLED) ==
          QStringLiteral("CANCELLED"), "CANCELLED maps to its stored text");

    Card::Status status = Card::Status::ACTIVE;
    check(CardRepository::statusFromDatabase(QStringLiteral("BLOCKED"), status) &&
          status == Card::Status::BLOCKED,
          "stored BLOCKED text maps back to BLOCKED");
    check(CardRepository::statusFromDatabase(QStringLiteral("CANCELLED"), status) &&
          status == Card::Status::CANCELLED,
          "stored CANCELLED text maps back to CANCELLED");
    check(!CardRepository::statusFromDatabase(QStringLiteral("UNKNOWN"), status),
          "unknown stored status text is rejected");
}

void testResolveAccount()
{
    FakeCardRepository repository;
    CardService service(repository);

    repository.lookupResult =
        foundCard(501, 42, Card::Status::ACTIVE);
    CardAccountResolution found = service.resolveAccount(kLookupId);
    check(found.status == CardAccountResolution::Status::Found &&
          found.accountId == 42 &&
          found.cardStatus == Card::Status::ACTIVE,
          "found card resolves to its linked account");
    check(repository.lastLookupId == kLookupId,
          "lookup uses the supplied opaque identifier");

    CardLookupResult missing;
    missing.status = CardLookupResult::Status::NotFound;
    repository.lookupResult = missing;
    check(service.resolveAccount(kLookupId).status ==
          CardAccountResolution::Status::NotFound,
          "unknown lookup identifier is NotFound");

    CardLookupResult failed;
    failed.status = CardLookupResult::Status::Failed;
    failed.error.code = PersistenceErrorCode::QueryFailed;
    repository.lookupResult = failed;
    check(service.resolveAccount(kLookupId).status ==
          CardAccountResolution::Status::Failed,
          "lookup failure stays Failed");

    // A stored link that violates the positive-id contract must not resolve.
    repository.lookupResult = foundCard(502, 0, Card::Status::ACTIVE);
    check(service.resolveAccount(kLookupId).status ==
          CardAccountResolution::Status::NotFound,
          "invalid stored account link fails closed");
}

void testSuccessfulTransitions()
{
    FakeCardRepository repository;
    CardService service(repository);
    repository.updateResult = updated();

    repository.lookupResult = foundCard(601, 7, Card::Status::ACTIVE);
    CardLifecycleChange blocked =
        service.changeStatus(kLookupId, CardLifecycleAction::Block);
    check(blocked.status == CardLifecycleChange::Status::Changed &&
          blocked.cardStatus == Card::Status::BLOCKED,
          "ACTIVE card can be blocked");
    check(repository.lastCardId == 601 &&
          repository.lastExpected == Card::Status::ACTIVE &&
          repository.lastNext == Card::Status::BLOCKED,
          "block writes the conditional ACTIVE -> BLOCKED transition");

    repository.lookupResult = foundCard(601, 7, Card::Status::BLOCKED);
    CardLifecycleChange unblocked =
        service.changeStatus(kLookupId, CardLifecycleAction::Unblock);
    check(unblocked.status == CardLifecycleChange::Status::Changed &&
          unblocked.cardStatus == Card::Status::ACTIVE,
          "BLOCKED card can be unblocked");
    check(repository.lastExpected == Card::Status::BLOCKED &&
          repository.lastNext == Card::Status::ACTIVE,
          "unblock writes the conditional BLOCKED -> ACTIVE transition");

    repository.lookupResult = foundCard(601, 7, Card::Status::ACTIVE);
    CardLifecycleChange cancelled =
        service.changeStatus(kLookupId, CardLifecycleAction::Cancel);
    check(cancelled.status == CardLifecycleChange::Status::Changed &&
          cancelled.cardStatus == Card::Status::CANCELLED,
          "ACTIVE card can be cancelled");
    check(repository.lastExpected == Card::Status::ACTIVE &&
          repository.lastNext == Card::Status::CANCELLED,
          "cancel writes the conditional ACTIVE -> CANCELLED transition");
}

void testTerminalCancellationIsNeverOverturned()
{
    FakeCardRepository repository;
    CardService service(repository);
    repository.updateResult = updated();

    repository.lookupResult = foundCard(701, 8, Card::Status::CANCELLED);
    repository.updateCount = 0;

    check(service.changeStatus(kLookupId, CardLifecycleAction::Cancel).status ==
          CardLifecycleChange::Status::NotAllowed,
          "repeat cancel on a terminal card is NotAllowed");
    check(service.changeStatus(kLookupId, CardLifecycleAction::Block).status ==
          CardLifecycleChange::Status::NotAllowed,
          "blocking a cancelled card is NotAllowed");
    check(service.changeStatus(kLookupId, CardLifecycleAction::Unblock).status ==
          CardLifecycleChange::Status::NotAllowed,
          "unblocking a cancelled card is NotAllowed");
    check(repository.updateCount == 0,
          "a terminal card never reaches persistence");
}

void testConditionalUpdateMismatchIsConflictNotRetried()
{
    FakeCardRepository repository;
    CardService service(repository);

    // The caller read ACTIVE, but the conditional UPDATE matched no rows and the
    // later existence probe found the card (the probe does not read the current
    // status). The service reports Conflict and requires a re-read; it must not
    // retry the same write. This drives the fake outcome, not QPSQL row counts.
    repository.lookupResult = foundCard(801, 9, Card::Status::ACTIVE);
    repository.updateResult = conflict();

    const CardLifecycleChange change =
        service.changeStatus(kLookupId, CardLifecycleAction::Cancel);
    check(change.status == CardLifecycleChange::Status::Conflict,
          "a conditional-update mismatch is reported as Conflict");
    check(change.cardStatus == Card::Status::ACTIVE,
          "conflict leaves the observed status unchanged, not falsely CANCELLED");
    check(repository.updateCount == 1,
          "a conflicting update is not retried blindly");
}

void testLookupFailuresAndInvalidLink()
{
    FakeCardRepository repository;
    CardService service(repository);
    repository.updateResult = updated();

    CardLookupResult missing;
    missing.status = CardLookupResult::Status::NotFound;
    repository.lookupResult = missing;
    check(service.changeStatus(kLookupId, CardLifecycleAction::Cancel).status ==
          CardLifecycleChange::Status::NotFound,
          "change on an unknown lookup identifier is NotFound");

    CardLookupResult failed;
    failed.status = CardLookupResult::Status::Failed;
    failed.error.code = PersistenceErrorCode::QueryFailed;
    repository.lookupResult = failed;
    check(service.changeStatus(kLookupId, CardLifecycleAction::Cancel).status ==
          CardLifecycleChange::Status::Failed,
          "change after a lookup failure stays Failed");

    repository.lookupResult = foundCard(901, -1, Card::Status::ACTIVE);
    repository.updateCount = 0;
    check(service.changeStatus(kLookupId, CardLifecycleAction::Block).status ==
          CardLifecycleChange::Status::NotAllowed,
          "an invalid account link fails closed on change");
    check(repository.updateCount == 0,
          "an invalid account link never reaches persistence");
}

} // namespace

int main()
{
    testStatusMapping();
    testResolveAccount();
    testSuccessfulTransitions();
    testTerminalCancellationIsNeverOverturned();
    testConditionalUpdateMismatchIsConflictNotRetried();
    testLookupFailuresAndInvalidLink();

    if (failures == 0)
    {
        std::cout << "All card persistence tests passed\n";
    }

    return failures == 0 ? 0 : 1;
}
