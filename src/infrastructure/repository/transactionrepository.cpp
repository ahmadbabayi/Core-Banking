#include "transactionrepository.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace
{

void setError(
    OperationError* error,
    PersistenceErrorCode code,
    const QString& message)
{
    if (error != nullptr)
    {
        error->code = code;
        error->message = message;
    }
}

PersistenceErrorCode classifySqlError(const QSqlError& error)
{
    const QString nativeCode = error.nativeErrorCode();

    if (nativeCode.startsWith(QStringLiteral("23505")))
        return PersistenceErrorCode::Conflict;

    if (nativeCode.startsWith(QStringLiteral("23503")) ||
        nativeCode.startsWith(QStringLiteral("23514")) ||
        nativeCode.startsWith(QStringLiteral("23502")))
    {
        return PersistenceErrorCode::ConstraintViolation;
    }

    return PersistenceErrorCode::QueryFailed;
}

QString typeToString(Transaction::Type type)
{
    switch (type)
    {
    case Transaction::Type::DEPOSIT:
        return QStringLiteral("DEPOSIT");

    case Transaction::Type::WITHDRAWAL:
        return QStringLiteral("WITHDRAWAL");

    case Transaction::Type::TRANSFER:
        return QStringLiteral("TRANSFER");

    case Transaction::Type::PAYMENT:
        return QStringLiteral("PAYMENT");

    case Transaction::Type::FEE:
        return QStringLiteral("FEE");

    case Transaction::Type::REVERSAL:
        return QStringLiteral("REVERSAL");
    }

    return QString();
}

QString statusToString(Transaction::Status status)
{
    switch (status)
    {
    case Transaction::Status::INITIATED:
        return QStringLiteral("INITIATED");

    case Transaction::Status::PROCESSING:
        return QStringLiteral("PROCESSING");

    case Transaction::Status::COMPLETED:
        return QStringLiteral("COMPLETED");

    case Transaction::Status::REJECTED:
        return QStringLiteral("REJECTED");

    case Transaction::Status::FAILED:
        return QStringLiteral("FAILED");

    case Transaction::Status::CANCELLED:
        return QStringLiteral("CANCELLED");

    case Transaction::Status::REVERSED:
        return QStringLiteral("REVERSED");
    }

    return QString();
}

QString channelToString(Transaction::Channel channel)
{
    switch (channel)
    {
    case Transaction::Channel::BRANCH:
        return QStringLiteral("BRANCH");

    case Transaction::Channel::ATM:
        return QStringLiteral("ATM");

    case Transaction::Channel::MOBILE:
        return QStringLiteral("MOBILE");

    case Transaction::Channel::INTERNET:
        return QStringLiteral("INTERNET");

    case Transaction::Channel::API:
        return QStringLiteral("API");

    case Transaction::Channel::SYSTEM:
        return QStringLiteral("SYSTEM");
    }

    return QString();
}

QString principalKindToString(AccessControl::PrincipalKind kind)
{
    switch (kind)
    {
    case AccessControl::PrincipalKind::Person:
        return QStringLiteral("PERSON");

    case AccessControl::PrincipalKind::Service:
        return QStringLiteral("SERVICE");
    }

    return QString();
}

bool principalKindFromString(
    const QString& value,
    AccessControl::PrincipalKind* kind)
{
    if (kind == nullptr)
        return false;

    if (value == QStringLiteral("PERSON"))
        *kind = AccessControl::PrincipalKind::Person;
    else if (value == QStringLiteral("SERVICE"))
        *kind = AccessControl::PrincipalKind::Service;
    else
        return false;

    return true;
}

bool typeFromString(const QString& value, Transaction::Type* type)
{
    if (type == nullptr)
        return false;

    if (value == QStringLiteral("DEPOSIT"))
        *type = Transaction::Type::DEPOSIT;
    else if (value == QStringLiteral("WITHDRAWAL"))
        *type = Transaction::Type::WITHDRAWAL;
    else if (value == QStringLiteral("TRANSFER"))
        *type = Transaction::Type::TRANSFER;
    else if (value == QStringLiteral("PAYMENT"))
        *type = Transaction::Type::PAYMENT;
    else if (value == QStringLiteral("FEE"))
        *type = Transaction::Type::FEE;
    else if (value == QStringLiteral("REVERSAL"))
        *type = Transaction::Type::REVERSAL;
    else
        return false;

    return true;
}

bool statusFromString(const QString& value, Transaction::Status* status)
{
    if (status == nullptr)
        return false;

    if (value == QStringLiteral("INITIATED"))
        *status = Transaction::Status::INITIATED;
    else if (value == QStringLiteral("PROCESSING"))
        *status = Transaction::Status::PROCESSING;
    else if (value == QStringLiteral("COMPLETED"))
        *status = Transaction::Status::COMPLETED;
    else if (value == QStringLiteral("REJECTED"))
        *status = Transaction::Status::REJECTED;
    else if (value == QStringLiteral("FAILED"))
        *status = Transaction::Status::FAILED;
    else if (value == QStringLiteral("CANCELLED"))
        *status = Transaction::Status::CANCELLED;
    else if (value == QStringLiteral("REVERSED"))
        *status = Transaction::Status::REVERSED;
    else
        return false;

    return true;
}

bool channelFromString(const QString& value, Transaction::Channel* channel)
{
    if (channel == nullptr)
        return false;

    if (value == QStringLiteral("BRANCH"))
        *channel = Transaction::Channel::BRANCH;
    else if (value == QStringLiteral("ATM"))
        *channel = Transaction::Channel::ATM;
    else if (value == QStringLiteral("MOBILE"))
        *channel = Transaction::Channel::MOBILE;
    else if (value == QStringLiteral("INTERNET"))
        *channel = Transaction::Channel::INTERNET;
    else if (value == QStringLiteral("API"))
        *channel = Transaction::Channel::API;
    else if (value == QStringLiteral("SYSTEM"))
        *channel = Transaction::Channel::SYSTEM;
    else
        return false;

    return true;
}

bool transactionFromQuery(
    const QSqlQuery& query,
    std::optional<Transaction>* transaction,
    OperationError* error,
    std::optional<AccessControl::PrincipalRef>* actor = nullptr)
{
    if (transaction == nullptr)
    {
        setError(error, PersistenceErrorCode::InvalidState,
              QStringLiteral("Transaction destination is null"));
        return false;
    }

    const qint64 id = query.value(QStringLiteral("id")).toLongLong();
    if (id <= 0)
    {
        setError(error, PersistenceErrorCode::InvalidState,
              QStringLiteral("Transaction row has an invalid id"));
        return false;
    }

    Transaction::Type type;
    if (!typeFromString(
            query.value(QStringLiteral("transaction_type")).toString(),
            &type))
    {
        setError(error, PersistenceErrorCode::InvalidState,
              QStringLiteral("Transaction row has an unknown type"));
        return false;
    }

    Transaction::Status status;
    if (!statusFromString(
            query.value(QStringLiteral("status")).toString(),
            &status))
    {
        setError(error, PersistenceErrorCode::InvalidState,
              QStringLiteral("Transaction row has an unknown status"));
        return false;
    }

    Transaction::Channel channel;
    if (!channelFromString(
            query.value(QStringLiteral("channel")).toString(),
            &channel))
    {
        setError(error, PersistenceErrorCode::InvalidState,
              QStringLiteral("Transaction row has an unknown channel"));
        return false;
    }

    const QVariant reverseValue =
        query.value(QStringLiteral("reverses_transaction_id"));
    const qint64 reversesTransactionId =
        reverseValue.isNull() ? 0 : reverseValue.toLongLong();

    transaction->emplace(
        id,
        query.value(QStringLiteral("transaction_number")).toString(),
        type,
        status,
        channel,
        query.value(QStringLiteral("amount")).toString(),
        query.value(QStringLiteral("currency_id")).toLongLong(),
        reversesTransactionId,
        query.value(QStringLiteral("initiated_at")).toDateTime(),
        query.value(QStringLiteral("completed_at")).toDateTime(),
        query.value(QStringLiteral("description")).toString(),
        query.value(QStringLiteral("reference_number")).toString(),
        query.value(QStringLiteral("idempotency_key")).toString(),
        query.value(QStringLiteral("request_fingerprint")).toString(),
        query.value(QStringLiteral("result_code")).toString(),
        query.value(QStringLiteral("result_message")).toString(),
        query.value(QStringLiteral("created_at")).toDateTime(),
        query.value(QStringLiteral("updated_at")).toDateTime()
    );

    if (actor != nullptr)
    {
        const QVariant namespaceValue =
            query.value(QStringLiteral("actor_identity_namespace"));
        const QVariant kindValue =
            query.value(QStringLiteral("actor_kind"));
        const QVariant idValue =
            query.value(QStringLiteral("actor_id"));

        if (namespaceValue.isNull() && kindValue.isNull() && idValue.isNull())
        {
            *actor = std::nullopt;
        }
        else
        {
            AccessControl::PrincipalKind kind;
            if (!principalKindFromString(kindValue.toString(), &kind))
            {
                setError(error, PersistenceErrorCode::InvalidState,
                      QStringLiteral("Transaction row has an unknown actor kind"));
                return false;
            }

            *actor = AccessControl::PrincipalRef{
                namespaceValue.toString(), kind, idValue.toString()};
        }
    }

    return true;
}

TransactionLookupResult failedLookup(
    PersistenceErrorCode code,
    const QString& message)
{
    TransactionLookupResult result;
    result.status = TransactionLookupResult::Status::Failed;
    result.error.code = code;
    result.error.message = message;
    return result;
}

TransactionLookupResult findTransaction(
    QSqlDatabase& db,
    const QString& sql,
    const QString& bindName,
    const QVariant& bindValue,
    bool readActor = false)
{
    QSqlQuery query(db);
    query.prepare(sql);
    query.bindValue(bindName, bindValue);

    if (!query.exec())
        return failedLookup(
            classifySqlError(query.lastError()),
            QStringLiteral("Transaction lookup failed"));

    if (!query.next())
    {
        TransactionLookupResult result;
        result.status = TransactionLookupResult::Status::NotFound;
        return result;
    }

    std::optional<Transaction> transaction;
    std::optional<AccessControl::PrincipalRef> actor;
    OperationError parseError;

    if (!transactionFromQuery(
            query, &transaction, &parseError,
            readActor ? &actor : nullptr))
        return failedLookup(parseError.code, parseError.message);

    TransactionLookupResult result;
    result.status = TransactionLookupResult::Status::Found;
    result.transaction = transaction;
    result.actor = actor;
    return result;
}

} // namespace

TransactionRepository::TransactionRepository(const QSqlDatabase& database)
    : db(database)
{
}

bool TransactionRepository::acquireApiIdempotencyLock(
    const QString& idempotencyKey,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT pg_advisory_xact_lock(hashtextextended(:key, 0))"));
    query.bindValue(":key", QStringLiteral("API:") + idempotencyKey);

    if (!query.exec() || !query.next())
    {
        setError(
            error,
            classifySqlError(query.lastError()),
            QStringLiteral("Idempotency lock could not be acquired"));
        return false;
    }

    return true;
}

TransactionLookupResult TransactionRepository::findByIdempotencyKeyForUpdate(
    const QString& idempotencyKey)
{
    return findTransaction(
        db,
        QStringLiteral(
            "SELECT id, transaction_number, transaction_type, status, channel, "
            "       amount, currency_id, reverses_transaction_id, initiated_at, "
            "       completed_at, description, reference_number, created_at, "
            "       updated_at, idempotency_key, request_fingerprint, "
            "       result_code, result_message, "
            "       actor_identity_namespace, actor_kind, actor_id "
            "FROM transaction "
            "WHERE channel = 'API' AND idempotency_key = :key "
            "FOR UPDATE"),
        QStringLiteral(":key"),
        idempotencyKey,
        true);
}

TransactionLookupResult TransactionRepository::findById(qint64 transactionId)
{
    return findTransaction(
        db,
        QStringLiteral(
            "SELECT id, transaction_number, transaction_type, status, channel, "
            "       amount, currency_id, reverses_transaction_id, initiated_at, "
            "       completed_at, description, reference_number, created_at, "
            "       updated_at, idempotency_key, request_fingerprint, "
            "       result_code, result_message "
            "FROM transaction "
            "WHERE id = :id"),
        QStringLiteral(":id"),
        transactionId);
}

TransactionLookupResult TransactionRepository::findByIdForUpdate(
    qint64 transactionId)
{
    return findTransaction(
        db,
        QStringLiteral(
            "SELECT id, transaction_number, transaction_type, status, channel, "
            "       amount, currency_id, reverses_transaction_id, initiated_at, "
            "       completed_at, description, reference_number, created_at, "
            "       updated_at, idempotency_key, request_fingerprint, "
            "       result_code, result_message "
            "FROM transaction "
            "WHERE id = :id "
            "FOR UPDATE"),
        QStringLiteral(":id"),
        transactionId);
}

TransactionLookupResult TransactionRepository::findSuccessfulReversalForTransaction(
    qint64 originalTransactionId)
{
    return findTransaction(
        db,
        QStringLiteral(
            "SELECT id, transaction_number, transaction_type, status, channel, "
            "       amount, currency_id, reverses_transaction_id, initiated_at, "
            "       completed_at, description, reference_number, created_at, "
            "       updated_at, idempotency_key, request_fingerprint, "
            "       result_code, result_message "
            "FROM transaction "
            "WHERE transaction_type = 'REVERSAL' "
            "  AND reverses_transaction_id = :id "
            "  AND status = 'COMPLETED' "
            "ORDER BY id "
            "LIMIT 1"),
        QStringLiteral(":id"),
        originalTransactionId);
}

TransactionFeeLookupResult TransactionRepository::findFeeForTransaction(
    qint64 transactionId)
{
    TransactionFeeLookupResult result;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT 1 FROM transaction_fee "
            "WHERE transaction_id = :transaction_id "
            "LIMIT 1"));
    query.bindValue(QStringLiteral(":transaction_id"), transactionId);

    if (!query.exec())
    {
        result.status = TransactionFeeLookupResult::Status::Failed;
        result.error.code = classifySqlError(query.lastError());
        result.error.message = QStringLiteral("Transaction fee lookup failed");
        return result;
    }

    result.status = query.next()
        ? TransactionFeeLookupResult::Status::HasFees
        : TransactionFeeLookupResult::Status::NoFees;
    return result;
}

AccountEntryListResult TransactionRepository::findAccountEntries(
    qint64 accountId,
    const QDateTime& from,
    const QDateTime& to)
{
    AccountEntryListResult result;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT t.id, t.transaction_number, t.transaction_type, t.status, "
            "       t.completed_at, te.entry_type, te.amount, te.currency_id "
            "FROM transaction_entry te "
            "JOIN transaction t ON t.id = te.transaction_id "
            "WHERE te.account_id = :account_id "
            "  AND t.completed_at >= :from "
            "  AND t.completed_at < :to "
            "ORDER BY t.completed_at, t.id, te.sequence_no"));
    query.bindValue(QStringLiteral(":account_id"), accountId);
    query.bindValue(QStringLiteral(":from"), from);
    query.bindValue(QStringLiteral(":to"), to);

    if (!query.exec())
    {
        result.status = AccountEntryListResult::Status::Failed;
        result.error.code = classifySqlError(query.lastError());
        result.error.message =
            QStringLiteral("Account entries lookup failed");
        return result;
    }

    while (query.next())
    {
        AccountEntryRow row;
        row.transactionId = query.value(QStringLiteral("id")).toLongLong();
        row.transactionNumber =
            query.value(QStringLiteral("transaction_number")).toString();

        Transaction::Type type;
        if (!typeFromString(
                query.value(QStringLiteral("transaction_type")).toString(),
                &type))
        {
            result.status = AccountEntryListResult::Status::Failed;
            result.error.code = PersistenceErrorCode::InvalidState;
            result.error.message =
                QStringLiteral("Transaction row has an unknown type");
            result.rows.clear();
            return result;
        }
        row.type = type;

        Transaction::Status status;
        if (!statusFromString(
                query.value(QStringLiteral("status")).toString(),
                &status))
        {
            result.status = AccountEntryListResult::Status::Failed;
            result.error.code = PersistenceErrorCode::InvalidState;
            result.error.message =
                QStringLiteral("Transaction row has an unknown status");
            result.rows.clear();
            return result;
        }
        row.status = status;

        const QString entryType =
            query.value(QStringLiteral("entry_type")).toString();
        row.entryType =
            entryType == QStringLiteral("DESTINATION")
                ? TransactionEntry::Type::DESTINATION
                : TransactionEntry::Type::SOURCE;

        row.amount = query.value(QStringLiteral("amount")).toString();
        row.currencyId =
            query.value(QStringLiteral("currency_id")).toLongLong();
        row.occurredAt =
            query.value(QStringLiteral("completed_at")).toDateTime();

        result.rows.append(row);
    }

    result.status = AccountEntryListResult::Status::Found;
    return result;
}

qint64 TransactionRepository::createInitiated(
    const Transaction& transaction,
    OperationError* error)
{
    return insertTransaction(transaction, nullptr, error);
}

qint64 TransactionRepository::createInitiatedWithActor(
    const Transaction& transaction,
    const AccessControl::ActorContext& actor,
    OperationError* error)
{
    return insertTransaction(transaction, &actor, error);
}

qint64 TransactionRepository::insertTransaction(
    const Transaction& transaction,
    const AccessControl::ActorContext* actor,
    OperationError* error)
{
    const QString type = typeToString(transaction.getType());
    const QString status = statusToString(transaction.getStatus());
    const QString channel = channelToString(transaction.getChannel());

    if (type.isEmpty() || status.isEmpty() || channel.isEmpty())
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Transaction enum value is not supported"));
        return 0;
    }

    const bool withActor = actor != nullptr;

    QString columns =
        QStringLiteral(
            "INSERT INTO \"transaction\" ("
            "    transaction_number, "
            "    transaction_type, "
            "    status, "
            "    channel, "
            "    amount, "
            "    currency_id, "
            "    reverses_transaction_id, "
            "    description, "
            "    reference_number, "
            "    idempotency_key, "
            "    request_fingerprint");

    QString values =
        QStringLiteral(
            "    :transaction_number, "
            "    :transaction_type, "
            "    :status, "
            "    :channel, "
            "    :amount, "
            "    :currency_id, "
            "    :reverses_transaction_id, "
            "    :description, "
            "    :reference_number, "
            "    :idempotency_key, "
            "    :request_fingerprint");

    if (withActor)
    {
        columns += QStringLiteral(
            ", actor_identity_namespace, actor_kind, actor_id");
        values += QStringLiteral(
            ", :actor_identity_namespace, :actor_kind, :actor_id");
    }

    columns += QStringLiteral(") VALUES (") + values +
               QStringLiteral(") RETURNING id");

    QSqlQuery query(db);
    query.prepare(columns);

    query.bindValue(
        QStringLiteral(":transaction_number"),
        transaction.getTransactionNumber());
    query.bindValue(QStringLiteral(":transaction_type"), type);
    query.bindValue(QStringLiteral(":status"), status);
    query.bindValue(QStringLiteral(":channel"), channel);
    query.bindValue(QStringLiteral(":amount"), transaction.getAmount());
    query.bindValue(
        QStringLiteral(":currency_id"),
        transaction.getCurrencyId());

    if (transaction.getReversesTransactionId() > 0)
    {
        query.bindValue(
            QStringLiteral(":reverses_transaction_id"),
            transaction.getReversesTransactionId());
    }
    else
    {
        query.bindValue(
            QStringLiteral(":reverses_transaction_id"),
            QVariant());
    }

    if (transaction.getDescription().isEmpty())
        query.bindValue(QStringLiteral(":description"), QVariant());
    else
        query.bindValue(
            QStringLiteral(":description"),
            transaction.getDescription());

    if (transaction.getReferenceNumber().isEmpty())
        query.bindValue(QStringLiteral(":reference_number"), QVariant());
    else
        query.bindValue(
            QStringLiteral(":reference_number"),
            transaction.getReferenceNumber());

    if (transaction.getIdempotencyKey().isEmpty())
        query.bindValue(QStringLiteral(":idempotency_key"), QVariant());
    else
        query.bindValue(
            QStringLiteral(":idempotency_key"),
            transaction.getIdempotencyKey());

    if (transaction.getRequestFingerprint().isEmpty())
        query.bindValue(QStringLiteral(":request_fingerprint"), QVariant());
    else
        query.bindValue(
            QStringLiteral(":request_fingerprint"),
            transaction.getRequestFingerprint());

    if (withActor)
    {
        query.bindValue(
            QStringLiteral(":actor_identity_namespace"),
            actor->actor().identityNamespace);
        query.bindValue(
            QStringLiteral(":actor_kind"),
            principalKindToString(actor->actor().kind));
        query.bindValue(
            QStringLiteral(":actor_id"),
            actor->actor().id);
    }

    if (!query.exec() || !query.next())
    {
        setError(
            error,
            classifySqlError(query.lastError()),
            QStringLiteral("Transaction insert failed"));
        return 0;
    }

    const qint64 transactionId = query.value(0).toLongLong();

    if (transactionId <= 0)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Transaction insert did not return an id"));
        return 0;
    }

    return transactionId;
}

bool TransactionRepository::appendDestinationEntry(
    qint64 transactionId,
    qint64 accountId,
    const QString& amount,
    qint64 currencyId,
    const QString& description,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        "INSERT INTO transaction_entry "
        " (transaction_id, account_id, entry_type, amount, currency_id, "
        "  sequence_no, description) "
        "VALUES (:transaction_id, :account_id, 'DESTINATION', :amount, "
        " :currency_id, 1, :description)");

    query.bindValue(":transaction_id", transactionId);
    query.bindValue(":account_id", accountId);
    query.bindValue(":amount", amount);
    query.bindValue(":currency_id", currencyId);
    query.bindValue(
        ":description",
        description.isEmpty()
            ? QVariant(QStringLiteral("Customer deposit"))
            : QVariant(description));

    if (!query.exec())
    {
        setError(
            error,
            classifySqlError(query.lastError()),
            QStringLiteral("Transaction entry insert failed"));
        return false;
    }

    return true;
}

bool TransactionRepository::appendSourceEntry(
    qint64 transactionId,
    qint64 accountId,
    const QString& amount,
    qint64 currencyId,
    const QString& description,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        "INSERT INTO transaction_entry "
        " (transaction_id, account_id, entry_type, amount, currency_id, "
        "  sequence_no, description) "
        "VALUES (:transaction_id, :account_id, 'SOURCE', :amount, "
        " :currency_id, 1, :description)");

    query.bindValue(QStringLiteral(":transaction_id"), transactionId);
    query.bindValue(QStringLiteral(":account_id"), accountId);
    query.bindValue(QStringLiteral(":amount"), amount);
    query.bindValue(QStringLiteral(":currency_id"), currencyId);
    query.bindValue(
        QStringLiteral(":description"),
        description.isEmpty()
            ? QVariant(QStringLiteral("Customer withdrawal"))
            : QVariant(description));

    if (!query.exec())
    {
        setError(
            error,
            classifySqlError(query.lastError()),
            QStringLiteral("Transaction entry insert failed"));
        return false;
    }

    return true;
}

bool TransactionRepository::appendSourceEntryWithFee(
    qint64 transactionId,
    qint64 accountId,
    const QString& principal,
    const QString& fee,
    qint64 currencyId,
    const QString& description,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO transaction_entry "
            " (transaction_id, account_id, entry_type, amount, currency_id, "
            "  sequence_no, description) "
            "VALUES (:transaction_id, :account_id, 'SOURCE', "
            "        (CAST(:principal AS NUMERIC) + CAST(:fee AS NUMERIC)), "
            "        :currency_id, 1, :description)"));

    query.bindValue(QStringLiteral(":transaction_id"), transactionId);
    query.bindValue(QStringLiteral(":account_id"), accountId);
    query.bindValue(QStringLiteral(":principal"), principal);
    query.bindValue(QStringLiteral(":fee"), fee);
    query.bindValue(QStringLiteral(":currency_id"), currencyId);
    query.bindValue(
        QStringLiteral(":description"),
        description.isEmpty()
            ? QVariant(QStringLiteral("Customer withdrawal"))
            : QVariant(description));

    if (!query.exec())
    {
        setError(
            error,
            classifySqlError(query.lastError()),
            QStringLiteral("Transaction entry insert failed"));
        return false;
    }

    return true;
}

bool TransactionRepository::appendTransactionFee(
    qint64 transactionId,
    const QString& feeType,
    const QString& amount,
    qint64 currencyId,
    qint64 ledgerAccountId,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO transaction_fee "
            " (transaction_id, fee_type, amount, currency_id, ledger_account_id) "
            "VALUES (:transaction_id, :fee_type, :amount, :currency_id, "
            "        :ledger_account_id)"));

    query.bindValue(QStringLiteral(":transaction_id"), transactionId);
    query.bindValue(QStringLiteral(":fee_type"), feeType);
    query.bindValue(QStringLiteral(":amount"), amount);
    query.bindValue(QStringLiteral(":currency_id"), currencyId);
    query.bindValue(
        QStringLiteral(":ledger_account_id"), ledgerAccountId);

    if (!query.exec())
    {
        setError(
            error,
            classifySqlError(query.lastError()),
            QStringLiteral("Transaction fee insert failed"));
        return false;
    }

    return true;
}

bool TransactionRepository::updateStatus(
    qint64 transactionId,
    Transaction::Status expectedStatus,
    Transaction::Status nextStatus,
    const QString& resultCode,
    const QString& resultMessage,
    OperationError* error)
{
    const QString expected = statusToString(expectedStatus);
    const QString next = statusToString(nextStatus);

    if (expected.isEmpty() || next.isEmpty())
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Transaction status is not supported"));
        return false;
    }

    const bool setResult =
        nextStatus == Transaction::Status::COMPLETED ||
        nextStatus == Transaction::Status::REJECTED ||
        nextStatus == Transaction::Status::FAILED ||
        nextStatus == Transaction::Status::CANCELLED ||
        nextStatus == Transaction::Status::REVERSED;

    const bool setCompletedAt =
        nextStatus == Transaction::Status::COMPLETED ||
        nextStatus == Transaction::Status::REJECTED ||
        nextStatus == Transaction::Status::FAILED ||
        nextStatus == Transaction::Status::CANCELLED;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "UPDATE transaction "
            "SET status = :next_status, "
            "    result_code = CASE WHEN :set_result "
            "                        THEN :result_code ELSE result_code END, "
            "    result_message = CASE WHEN :set_result "
            "                           THEN :result_message ELSE result_message END, "
            "    completed_at = CASE WHEN :set_completed_at "
            "                         THEN CURRENT_TIMESTAMP ELSE completed_at END, "
            "    updated_at = CURRENT_TIMESTAMP "
            "WHERE id = :id AND status = :expected_status"));

    query.bindValue(QStringLiteral(":next_status"), next);
    query.bindValue(QStringLiteral(":set_result"), setResult);
    query.bindValue(
        QStringLiteral(":result_code"),
        resultCode.isEmpty() ? QVariant() : QVariant(resultCode));
    query.bindValue(
        QStringLiteral(":result_message"),
        resultMessage.isEmpty() ? QVariant() : QVariant(resultMessage));
    query.bindValue(QStringLiteral(":set_completed_at"), setCompletedAt);
    query.bindValue(QStringLiteral(":id"), transactionId);
    query.bindValue(QStringLiteral(":expected_status"), expected);

    if (!query.exec())
    {
        setError(
            error,
            classifySqlError(query.lastError()),
            QStringLiteral("Transaction status update failed"));
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Transaction status transition was rejected"));
        return false;
    }

    return true;
}
