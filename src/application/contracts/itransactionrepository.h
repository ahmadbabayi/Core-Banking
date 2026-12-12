#ifndef ITRANSACTIONREPOSITORY_H
#define ITRANSACTIONREPOSITORY_H

#include "../../domain/transaction.h"
#include "../../domain/transactionentry.h"
#include "actorcontext.h"
#include "operationerror.h"

#include <QDateTime>
#include <QList>
#include <QString>
#include <QtGlobal>
#include <optional>

struct TransactionLookupResult
{
    enum class Status
    {
        Found,
        NotFound,
        Failed
    };

    Status status = Status::Failed;
    std::optional<Transaction> transaction;
    // Populated only by lookups that read the actor columns. std::nullopt means
    // the stored row has no actor attribution (legacy or non-actor path).
    std::optional<AccessControl::PrincipalRef> actor;
    OperationError error;
};

struct TransactionFeeLookupResult
{
    enum class Status
    {
        NoFees,
        HasFees,
        Failed
    };

    Status status = Status::Failed;
    OperationError error;
};

// One money movement of one account, joined from transaction_entry and
// transaction. Read-only statement input: only whitelisted fields are carried,
// never idempotency_key, request_fingerprint, result_code/result_message,
// description/reference/channel or counterparty details.
struct AccountEntryRow
{
    qint64 transactionId = 0;
    QString transactionNumber;
    Transaction::Type type = Transaction::Type::DEPOSIT;
    Transaction::Status status = Transaction::Status::INITIATED;
    TransactionEntry::Type entryType = TransactionEntry::Type::SOURCE;
    QString amount;        // entry amount, positive NUMERIC kept as text
    qint64 currencyId = 0; // entry currency
    QDateTime occurredAt;  // transaction.completed_at (settlement time)
};

struct AccountEntryListResult
{
    enum class Status
    {
        Found,
        Failed
    };

    Status status = Status::Failed;
    QList<AccountEntryRow> rows;
    OperationError error;
};

class ITransactionRepository
{
public:
    virtual ~ITransactionRepository() = default;

    virtual bool acquireApiIdempotencyLock(
        const QString& idempotencyKey,
        OperationError* error
    ) = 0;

    virtual TransactionLookupResult findByIdempotencyKeyForUpdate(
        const QString& idempotencyKey
    ) = 0;

    virtual TransactionLookupResult findById(qint64 transactionId) = 0;

    virtual TransactionLookupResult findByIdForUpdate(
        qint64 transactionId
    ) = 0;

    virtual TransactionLookupResult findSuccessfulReversalForTransaction(
        qint64 originalTransactionId
    ) = 0;

    virtual TransactionFeeLookupResult findFeeForTransaction(
        qint64 transactionId
    ) = 0;

    // Read-only, parameterized, no FOR UPDATE. Returns every transaction_entry
    // of the account whose transaction settlement time (completed_at) falls in
    // the half-open window [from, to), joined with the owning transaction and
    // ordered by (completed_at, id, sequence_no). The caller applies the
    // settlement-status/direction business rules.
    virtual AccountEntryListResult findAccountEntries(
        qint64 accountId,
        const QDateTime& from,
        const QDateTime& to
    ) = 0;

    virtual qint64 createInitiated(
        const Transaction& transaction,
        OperationError* error
    ) = 0;

    // Actor-bearing variant of createInitiated. The actor columns are written
    // in the same INSERT as the transaction row. Repositories that do not
    // support attribution fail closed instead of silently dropping the actor.
    virtual qint64 createInitiatedWithActor(
        const Transaction& transaction,
        const AccessControl::ActorContext& actor,
        OperationError* error)
    {
        (void)transaction;
        (void)actor;
        if (error != nullptr)
        {
            error->code = PersistenceErrorCode::InvalidState;
            error->message =
                QStringLiteral("Actor attribution is not supported by this repository");
        }
        return 0;
    }

    virtual bool appendDestinationEntry(
        qint64 transactionId,
        qint64 accountId,
        const QString& amount,
        qint64 currencyId,
        const QString& description,
        OperationError* error
    ) = 0;

    virtual bool appendSourceEntry(
        qint64 transactionId,
        qint64 accountId,
        const QString& amount,
        qint64 currencyId,
        const QString& description,
        OperationError* error
    ) = 0;

    // Fee-bearing withdrawal extension: one SOURCE transaction_entry whose
    // amount is the actual customer debit (principal + fee). Fee-disabled
    // callers never invoke this; an unsupported repository fails closed.
    virtual bool appendSourceEntryWithFee(
        qint64,
        qint64,
        const QString&,
        const QString&,
        qint64,
        const QString&,
        OperationError*)
    {
        return false;
    }

    // Fee-bearing withdrawal extension: one transaction_fee row linked to the
    // original withdrawal transaction. Fee-disabled callers never invoke this.
    virtual bool appendTransactionFee(
        qint64,
        const QString&,
        const QString&,
        qint64,
        qint64,
        OperationError*)
    {
        return false;
    }

    virtual bool updateStatus(
        qint64 transactionId,
        Transaction::Status expectedStatus,
        Transaction::Status nextStatus,
        const QString& resultCode,
        const QString& resultMessage,
        OperationError* error
    ) = 0;
};

#endif // ITRANSACTIONREPOSITORY_H
