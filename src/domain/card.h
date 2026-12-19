#ifndef CARD_H
#define CARD_H

#include <QtGlobal>

// Stage 01 product assumptions:
// - Each card is linked to exactly one internal account for its lifetime.
//   The positive internal-account-id rule comes from the application
//   contract: the application rejects accountId <= 0 with code
//   INVALID_ACCOUNT_ID and the message "Account ID must be a positive
//   integer" (for example src/web/accountcontroller.cpp and
//   src/application/accountservice.cpp). database/CURRENT_SCHEMA.sql shows
//   public.account.id is a bigint identity that starts at 1, but the schema
//   identity alone does not enforce positivity for an in-memory reference.
//   Construction retains an invalid link and fails closed.
// - An account may have multiple cards; account_id is intentionally not unique.
// - Lifecycle states are ACTIVE, BLOCKED and CANCELLED; CANCELLED is terminal.
// - No expiry policy or PAN is modeled in this stage.
class Card
{
public:
    enum class Status
    {
        ACTIVE,
        BLOCKED,
        CANCELLED
    };

    // A card is linked to the given internal account for its whole lifetime.
    // The constructor records the account-id validity against the project's
    // positive id contract: an invalid link is retained (not rejected) but
    // reported invalid by hasValidAccountLink() and fails closed on every
    // action, including canTransitionTo().
    Card(qint64 id, qint64 accountId, Status status = Status::ACTIVE);

    // Copy/move construction preserve the same account link, so they are safe
    // and remain available.
    Card(const Card&) = default;
    Card(Card&&) = default;

    // Assignment is deleted on purpose: it would replace the lifetime account
    // link of an already-constructed card (including assigning another card
    // that carries the same card id), which the lifetime invariant forbids.
    Card& operator=(const Card&) = delete;
    Card& operator=(Card&&) = delete;

    qint64 getId() const;
    qint64 getAccountId() const;
    Status getStatus() const;

    // True when the card holds a positive internal account link.
    bool hasValidAccountLink() const;

    bool block();
    bool unblock();
    bool cancel();

    bool canTransitionTo(Status next) const;
    static bool isAllowedTransition(Status from, Status to);

    // Internal account id contract: persisted account ids are strictly
    // positive (see the class comment). Zero and negative ids are invalid.
    static bool isValidAccountId(qint64 accountId);

    bool isEligibleForCardTransfer() const;

private:
    qint64 id;
    qint64 accountId;
    Status status;
    bool accountLinkValid;
};

#endif // CARD_H
