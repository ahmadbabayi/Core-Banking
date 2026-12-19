#ifndef ICARDREPOSITORY_H
#define ICARDREPOSITORY_H

#include "../../domain/card.h"
#include "operationerror.h"

#include <QUuid>

// Result of resolving a stored card by its approved opaque lookup identifier
// (public.bank_card.card_lookup_id, a UUID). The linked account is read from
// the stored row, never supplied by the request.
struct CardLookupResult
{
    enum class Status
    {
        Found,
        NotFound,
        Failed
    };

    Status status = Status::Failed;
    qint64 cardId = 0;
    qint64 accountId = 0;
    Card::Status cardStatus = Card::Status::ACTIVE;
    OperationError error;
};

// Result of a conditional lifecycle update.
//   Updated  - the conditional update was applied and changed exactly one row;
//              the stored status equaled expectedStatus at the moment of the
//              update.
//   Conflict - the conditional update matched no rows and a later existence
//              probe found the card. The probe reads existence only, not the
//              current status, so this establishes only that a row with the id
//              still exists; the caller must re-read and re-evaluate, never
//              retry the same blind write.
//   NotFound - the conditional update matched no rows and the existence probe
//              found no card row with the given card id.
//   Failed   - the persistence operation failed, including an update whose row
//              count could not be determined (an unknown count does not
//              establish whether the write took effect).
struct CardStatusUpdateResult
{
    enum class Status
    {
        Updated,
        Conflict,
        NotFound,
        Failed
    };

    Status status = Status::Failed;
    OperationError error;
};

class ICardRepository
{
public:
    virtual ~ICardRepository() = default;

    // Resolve a card lookup identifier to its stored card and linked account.
    virtual CardLookupResult findByLookupId(
        const QUuid& lookupId
    ) = 0;

    // Conditional lifecycle update. nextStatus is applied only if the stored
    // status still equals expectedStatus. It checks the expected current status;
    // it does not detect every intervening transition. Exactly zero affected
    // rows is resolved by an existence probe that reports Conflict (card still
    // exists) or NotFound (card gone); an unknown row count is reported as
    // Failed. A Conflict is the caller's signal to re-read, never to retry the
    // same blind write. Combined with the caller's domain gate and the database
    // guard, this keeps CANCELLED terminal.
    virtual CardStatusUpdateResult applyStatusTransition(
        qint64 cardId,
        Card::Status expectedStatus,
        Card::Status nextStatus
    ) = 0;
};

#endif // ICARDREPOSITORY_H
