#include "card.h"

Card::Card(qint64 id, qint64 accountId, Status status)
    : id(id),
      accountId(accountId),
      status(status),
      accountLinkValid(isValidAccountId(accountId))
{
}

qint64 Card::getId() const
{
    return id;
}

qint64 Card::getAccountId() const
{
    return accountId;
}

Card::Status Card::getStatus() const
{
    return status;
}

bool Card::hasValidAccountLink() const
{
    return accountLinkValid;
}

bool Card::block()
{
    if (!canTransitionTo(Status::BLOCKED))
        return false;

    status = Status::BLOCKED;
    return true;
}

bool Card::unblock()
{
    if (!canTransitionTo(Status::ACTIVE))
        return false;

    status = Status::ACTIVE;
    return true;
}

bool Card::cancel()
{
    if (!canTransitionTo(Status::CANCELLED))
        return false;

    status = Status::CANCELLED;
    return true;
}

bool Card::canTransitionTo(Status next) const
{
    if (!accountLinkValid)
        return false;

    return isAllowedTransition(status, next);
}

bool Card::isAllowedTransition(Status from, Status to)
{
    switch (from)
    {
    case Status::ACTIVE:
        return to == Status::BLOCKED || to == Status::CANCELLED;

    case Status::BLOCKED:
        return to == Status::ACTIVE || to == Status::CANCELLED;

    case Status::CANCELLED:
        return false;
    }

    return false;
}

bool Card::isValidAccountId(qint64 accountId)
{
    return accountId > 0;
}

bool Card::isEligibleForCardTransfer() const
{
    return accountLinkValid && status == Status::ACTIVE;
}
