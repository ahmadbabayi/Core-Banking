#include "../src/domain/card.h"

#include <iostream>
#include <type_traits>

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

void testAccountLink()
{
    const Card first(101, 42);
    const Card second(102, 42);

    check(first.getId() == 101, "card keeps its identifier");
    check(first.getAccountId() == 42, "card is linked to one internal account");
    check(second.getId() == 102, "second card keeps its identifier");
    check(second.getAccountId() == 42,
          "multiple cards may link to the same account");
    check(first.getAccountId() == second.getAccountId(),
          "account link is shared without merging card identity");
}

void testTransitionMatrix()
{
    using Status = Card::Status;

    check(Card::isAllowedTransition(Status::ACTIVE, Status::BLOCKED),
          "ACTIVE -> BLOCKED is allowed");
    check(Card::isAllowedTransition(Status::ACTIVE, Status::CANCELLED),
          "ACTIVE -> CANCELLED is allowed");
    check(!Card::isAllowedTransition(Status::ACTIVE, Status::ACTIVE),
          "ACTIVE -> ACTIVE is not a transition");

    check(Card::isAllowedTransition(Status::BLOCKED, Status::ACTIVE),
          "BLOCKED -> ACTIVE is allowed");
    check(Card::isAllowedTransition(Status::BLOCKED, Status::CANCELLED),
          "BLOCKED -> CANCELLED is allowed");
    check(!Card::isAllowedTransition(Status::BLOCKED, Status::BLOCKED),
          "BLOCKED -> BLOCKED is not a transition");

    check(!Card::isAllowedTransition(Status::CANCELLED, Status::ACTIVE),
          "CANCELLED -> ACTIVE is rejected");
    check(!Card::isAllowedTransition(Status::CANCELLED, Status::BLOCKED),
          "CANCELLED -> BLOCKED is rejected");
    check(!Card::isAllowedTransition(Status::CANCELLED, Status::CANCELLED),
          "CANCELLED -> CANCELLED is rejected");
}

void testBlockAndUnblock()
{
    Card card(201, 7);

    check(card.getStatus() == Card::Status::ACTIVE,
          "new card starts ACTIVE");
    check(card.block(), "ACTIVE card can be blocked");
    check(card.getStatus() == Card::Status::BLOCKED,
          "blocked card reports BLOCKED");
    check(!card.block(), "repeat block is rejected");
    check(card.getStatus() == Card::Status::BLOCKED,
          "repeat block leaves state unchanged");
    check(card.unblock(), "BLOCKED card can be unblocked");
    check(card.getStatus() == Card::Status::ACTIVE,
          "unblocked card reports ACTIVE");
    check(!card.unblock(), "unblock on ACTIVE is rejected");
    check(card.getStatus() == Card::Status::ACTIVE,
          "invalid unblock leaves state unchanged");
}

void testCancellationIsTerminal()
{
    Card activeCard(301, 8);
    check(activeCard.cancel(), "ACTIVE card can be cancelled");
    check(activeCard.getStatus() == Card::Status::CANCELLED,
          "cancelled card reports CANCELLED");
    check(!activeCard.cancel(), "repeat cancel is rejected");
    check(!activeCard.block(), "cancelled card cannot be blocked");
    check(!activeCard.unblock(), "cancelled card cannot be unblocked");
    check(activeCard.getStatus() == Card::Status::CANCELLED,
          "cancelled card remains terminal after invalid actions");

    Card blockedCard(302, 8);
    check(blockedCard.block(), "card can be blocked before cancellation");
    check(blockedCard.cancel(), "BLOCKED card can be cancelled");
    check(blockedCard.getStatus() == Card::Status::CANCELLED,
          "blocked-then-cancelled card reports CANCELLED");
    check(!blockedCard.unblock(),
          "cancelled card cannot return to ACTIVE from BLOCKED");
}

void testTransferEligibility()
{
    Card activeCard(401, 9);
    check(activeCard.isEligibleForCardTransfer(),
          "ACTIVE card is eligible for card transfer");

    Card blockedCard(402, 9, Card::Status::BLOCKED);
    check(!blockedCard.isEligibleForCardTransfer(),
          "BLOCKED card is not eligible for card transfer");

    Card cancelledCard(403, 9, Card::Status::CANCELLED);
    check(!cancelledCard.isEligibleForCardTransfer(),
          "CANCELLED card is not eligible for card transfer");

    check(activeCard.block() && !activeCard.isEligibleForCardTransfer(),
          "blocking removes transfer eligibility");
    check(activeCard.unblock() && activeCard.isEligibleForCardTransfer(),
          "unblocking restores transfer eligibility");
    check(activeCard.cancel() && !activeCard.isEligibleForCardTransfer(),
          "cancelling removes transfer eligibility");
}

void testAccountIdContract()
{
    check(Card::isValidAccountId(1), "positive account id is valid");
    check(!Card::isValidAccountId(0), "zero account id is invalid");
    check(!Card::isValidAccountId(-42), "negative account id is invalid");

    const Card positiveAccount(501, 42);
    check(positiveAccount.hasValidAccountLink(),
          "card with a positive account id has a valid account link");

    Card zeroAccount(502, 0);
    check(!zeroAccount.hasValidAccountLink(),
          "zero account id is rejected at construction");
    check(!zeroAccount.block() &&
          !zeroAccount.unblock() &&
          !zeroAccount.cancel(),
          "card with a zero account link fails closed on every action");
    check(!zeroAccount.isEligibleForCardTransfer(),
          "card with a zero account link is not eligible for card transfer");
    check(zeroAccount.getStatus() == Card::Status::ACTIVE,
          "failed actions leave the zero-linked card status unchanged");

    const Card negativeAccount(503, -7);
    check(!negativeAccount.hasValidAccountLink(),
          "negative account id is rejected at construction");
    check(!negativeAccount.isEligibleForCardTransfer(),
          "card with a negative account link is not eligible for card transfer");
}

void testAccountLinkIsImmutableForLifetime()
{
    static_assert(std::is_copy_constructible<Card>::value,
                  "copy construction must stay available: it preserves the account link");
    static_assert(std::is_move_constructible<Card>::value,
                  "move construction must stay available: it preserves the account link");
    static_assert(!std::is_copy_assignable<Card>::value,
                  "copy assignment must be deleted: it could replace the lifetime account link");
    static_assert(!std::is_move_assignable<Card>::value,
                  "move assignment must be deleted: it could replace the lifetime account link");

    const Card original(601, 42);
    const Card copy(original);

    check(copy.getId() == original.getId(),
          "copy construction preserves card identity");
    check(copy.getAccountId() == original.getAccountId(),
          "copy construction preserves the account link");
    check(copy.hasValidAccountLink() == original.hasValidAccountLink(),
          "copy construction preserves account link validity");
}

void testInvalidLinkCannotTransition()
{
    using Status = Card::Status;

    check(Card::isAllowedTransition(Status::ACTIVE, Status::BLOCKED),
          "static matrix permits ACTIVE -> BLOCKED");
    check(Card::isAllowedTransition(Status::ACTIVE, Status::CANCELLED),
          "static matrix permits ACTIVE -> CANCELLED");

    Card zeroAccount(701, 0);
    check(zeroAccount.getStatus() == Status::ACTIVE,
          "card with a zero account id starts ACTIVE");
    check(!zeroAccount.canTransitionTo(Status::BLOCKED),
          "ACTIVE card with a zero account id cannot move to BLOCKED");
    check(!zeroAccount.canTransitionTo(Status::CANCELLED),
          "ACTIVE card with a zero account id cannot move to CANCELLED");

    Card negativeAccount(702, -5);
    check(negativeAccount.getStatus() == Status::ACTIVE,
          "card with a negative account id starts ACTIVE");
    check(!negativeAccount.canTransitionTo(Status::BLOCKED),
          "ACTIVE card with a negative account id cannot move to BLOCKED");
    check(!negativeAccount.canTransitionTo(Status::CANCELLED),
          "ACTIVE card with a negative account id cannot move to CANCELLED");

    Card validAccount(703, 12);
    check(validAccount.canTransitionTo(Status::BLOCKED) &&
          validAccount.canTransitionTo(Status::CANCELLED),
          "ACTIVE card with a valid account link may transition");
}

} // namespace

int main()
{
    testAccountLink();
    testTransitionMatrix();
    testBlockAndUnblock();
    testCancellationIsTerminal();
    testTransferEligibility();
    testAccountIdContract();
    testAccountLinkIsImmutableForLifetime();
    testInvalidLinkCannotTransition();

    if (failures == 0)
        std::cout << "All card lifecycle tests passed\n";

    return failures == 0 ? 0 : 1;
}
