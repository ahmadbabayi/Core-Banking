#ifndef TRANSACTIONREPOSITORY_H
#define TRANSACTIONREPOSITORY_H

#include "../../application/contracts/itransactionrepository.h"

#include <QSqlDatabase>

class TransactionRepository : public ITransactionRepository
{
public:
    explicit TransactionRepository(const QSqlDatabase& database);

    bool acquireApiIdempotencyLock(
        const QString& idempotencyKey,
        OperationError* error
    ) override;

    TransactionLookupResult findByIdempotencyKeyForUpdate(
        const QString& idempotencyKey
    ) override;

    TransactionLookupResult findById(qint64 transactionId) override;

    TransactionLookupResult findByIdForUpdate(qint64 transactionId) override;

    TransactionLookupResult findSuccessfulReversalForTransaction(
        qint64 originalTransactionId
    ) override;

    TransactionFeeLookupResult findFeeForTransaction(
        qint64 transactionId
    ) override;

    AccountEntryListResult findAccountEntries(
        qint64 accountId,
        const QDateTime& from,
        const QDateTime& to
    ) override;

    qint64 createInitiated(
        const Transaction& transaction,
        OperationError* error
    ) override;

    qint64 createInitiatedWithActor(
        const Transaction& transaction,
        const AccessControl::ActorContext& actor,
        OperationError* error
    ) override;

    bool appendDestinationEntry(
        qint64 transactionId,
        qint64 accountId,
        const QString& amount,
        qint64 currencyId,
        const QString& description,
        OperationError* error
    ) override;

    bool appendSourceEntry(
        qint64 transactionId,
        qint64 accountId,
        const QString& amount,
        qint64 currencyId,
        const QString& description,
        OperationError* error
    ) override;

    bool appendSourceEntryWithFee(
        qint64 transactionId,
        qint64 accountId,
        const QString& principal,
        const QString& fee,
        qint64 currencyId,
        const QString& description,
        OperationError* error
    ) override;

    bool appendTransactionFee(
        qint64 transactionId,
        const QString& feeType,
        const QString& amount,
        qint64 currencyId,
        qint64 ledgerAccountId,
        OperationError* error
    ) override;

    bool updateStatus(
        qint64 transactionId,
        Transaction::Status expectedStatus,
        Transaction::Status nextStatus,
        const QString& resultCode,
        const QString& resultMessage,
        OperationError* error
    ) override;

private:
    qint64 insertTransaction(
        const Transaction& transaction,
        const AccessControl::ActorContext* actor,
        OperationError* error);

    QSqlDatabase db;
};

#endif // TRANSACTIONREPOSITORY_H
