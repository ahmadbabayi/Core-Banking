#include "cardservice.h"

namespace
{

Card::Status targetStatus(CardLifecycleAction action)
{
    switch (action)
    {
    case CardLifecycleAction::Block:
        return Card::Status::BLOCKED;

    case CardLifecycleAction::Unblock:
        return Card::Status::ACTIVE;

    case CardLifecycleAction::Cancel:
        return Card::Status::CANCELLED;
    }

    return Card::Status::ACTIVE;
}

} // namespace

CardService::CardService(ICardRepository& repository)
    : repository(repository)
{
}

CardAccountResolution CardService::resolveAccount(const QUuid& lookupId)
{
    CardAccountResolution resolution;

    const CardLookupResult lookup = repository.findByLookupId(lookupId);

    switch (lookup.status)
    {
    case CardLookupResult::Status::Found:
        if (!Card::isValidAccountId(lookup.accountId))
        {
            // Fail closed: a stored link that violates the positive-id contract
            // is not a usable resolution.
            resolution.status = CardAccountResolution::Status::NotFound;
            resolution.error.code = PersistenceErrorCode::InvalidState;
            resolution.error.message =
                QStringLiteral("Stored card account link is invalid");
            return resolution;
        }

        resolution.status = CardAccountResolution::Status::Found;
        resolution.accountId = lookup.accountId;
        resolution.cardStatus = lookup.cardStatus;
        resolution.error.code = PersistenceErrorCode::None;
        return resolution;

    case CardLookupResult::Status::NotFound:
        resolution.status = CardAccountResolution::Status::NotFound;
        resolution.error = lookup.error;
        return resolution;

    case CardLookupResult::Status::Failed:
        resolution.status = CardAccountResolution::Status::Failed;
        resolution.error = lookup.error;
        return resolution;
    }

    resolution.status = CardAccountResolution::Status::Failed;
    return resolution;
}

CardLifecycleChange CardService::changeStatus(
    const QUuid& lookupId,
    CardLifecycleAction action)
{
    CardLifecycleChange change;

    const CardLookupResult lookup = repository.findByLookupId(lookupId);

    if (lookup.status == CardLookupResult::Status::NotFound)
    {
        change.status = CardLifecycleChange::Status::NotFound;
        change.error = lookup.error;
        return change;
    }

    if (lookup.status == CardLookupResult::Status::Failed)
    {
        change.status = CardLifecycleChange::Status::Failed;
        change.error = lookup.error;
        return change;
    }

    // The domain owns transition legality and the fail-closed account-link
    // rule, so a repeat or terminal CANCELLED action never reaches persistence.
    const Card card(lookup.cardId, lookup.accountId, lookup.cardStatus);
    const Card::Status next = targetStatus(action);

    if (!card.canTransitionTo(next))
    {
        change.status = CardLifecycleChange::Status::NotAllowed;
        change.cardStatus = lookup.cardStatus;
        change.error.code = PersistenceErrorCode::InvalidState;
        change.error.message =
            QStringLiteral("Card lifecycle transition is not allowed");
        return change;
    }

    const CardStatusUpdateResult update =
        repository.applyStatusTransition(
            lookup.cardId,
            lookup.cardStatus,
            next);

    switch (update.status)
    {
    case CardStatusUpdateResult::Status::Updated:
        change.status = CardLifecycleChange::Status::Changed;
        change.cardStatus = next;
        change.error.code = PersistenceErrorCode::None;
        return change;

    case CardStatusUpdateResult::Status::Conflict:
        change.status = CardLifecycleChange::Status::Conflict;
        change.cardStatus = lookup.cardStatus;
        change.error = update.error;
        return change;

    case CardStatusUpdateResult::Status::NotFound:
        change.status = CardLifecycleChange::Status::NotFound;
        change.error = update.error;
        return change;

    case CardStatusUpdateResult::Status::Failed:
        change.status = CardLifecycleChange::Status::Failed;
        change.error = update.error;
        return change;
    }

    change.status = CardLifecycleChange::Status::Failed;
    return change;
}
