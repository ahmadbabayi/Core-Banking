#ifndef TRANSACTIONSERVICE_H
#define TRANSACTIONSERVICE_H

#include "../domain/transaction.h"
#include "contracts/actorcontext.h"
#include "contracts/itransactionrepository.h"

#include <QString>
#include <QtGlobal>
#include <optional>

struct ExistingTransactionResult
{
    enum class Status
    {
        NotFound,
        Completed,
        Rejected,
        InProgress,
        Conflict,
        Failed
    };

    Status status = Status::Failed;
    qint64 transactionId = 0;
    QString transactionNumber;
    QString resultCode;
    QString resultMessage;
    // Stored actor attribution of the existing row, when the lookup reads the
    // actor columns. std::nullopt means the row has no actor (legacy).
    std::optional<AccessControl::PrincipalRef> actor;
    QString errorCode;
    QString errorMessage;
};

class TransactionService
{
public:
    explicit TransactionService(ITransactionRepository& repository);

    ExistingTransactionResult lockAndLookup(
        const QString& idempotencyKey,
        Transaction::Type expectedType,
        const QString& expectedFingerprint);

    qint64 createProcessing(
        const QString& transactionNumber,
        Transaction::Type type,
        const QString& amount,
        qint64 currencyId,
        const QString& description,
        const QString& idempotencyKey,
        const QString& requestFingerprint,
        QString* error,
        const std::optional<AccessControl::ActorContext>& actor = std::nullopt);

    bool complete(
        qint64 transactionId,
        const QString& resultCode,
        const QString& resultMessage,
        QString* error);

    bool reject(
        qint64 transactionId,
        const QString& resultCode,
        const QString& resultMessage,
        QString* error);

private:
    ITransactionRepository& m_repository;
};

#endif // TRANSACTIONSERVICE_H
