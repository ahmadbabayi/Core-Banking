#ifndef CARDSERVICE_H
#define CARDSERVICE_H

#include "contracts/icardrepository.h"

#include <QUuid>

enum class CardLifecycleAction
{
    Block,
    Unblock,
    Cancel
};

// Server-side resolution of a card lookup identifier to its linked account.
struct CardAccountResolution
{
    enum class Status
    {
        Found,
        NotFound,
        Failed
    };

    Status status = Status::Failed;
    qint64 accountId = 0;
    Card::Status cardStatus = Card::Status::ACTIVE;
    OperationError error;
};

// Outcome of a lifecycle change.
//   Changed    - the stored card advanced to the requested status.
//   NotAllowed - the domain rejected the action (repeat, terminal CANCELLED, or
//                an invalid account link); persistence was not attempted.
//   Conflict   - the conditional update matched no rows and a later existence
//                probe found the card (the probe does not read the current
//                status); re-read and re-evaluate instead of retrying the same
//                write.
//   NotFound   - no card has the lookup identifier (or it became unresolvable).
//   Failed     - a lookup or persistence operation failed.
struct CardLifecycleChange
{
    enum class Status
    {
        Changed,
        NotAllowed,
        Conflict,
        NotFound,
        Failed
    };

    Status status = Status::Failed;
    Card::Status cardStatus = Card::Status::ACTIVE;
    OperationError error;
};

// Card lookup and lifecycle change orchestration. No HTTP route is exposed. The
// repository must be bound to the caller's UnitOfWork transaction so that the
// read and the conditional update share one transaction (the contract Stage 03
// shares for card-to-card transfers).
class CardService
{
public:
    explicit CardService(ICardRepository& repository);

    CardService(const CardService&) = delete;
    CardService& operator=(const CardService&) = delete;

    CardAccountResolution resolveAccount(
        const QUuid& lookupId
    );

    CardLifecycleChange changeStatus(
        const QUuid& lookupId,
        CardLifecycleAction action
    );

private:
    ICardRepository& repository;
};

#endif // CARDSERVICE_H
