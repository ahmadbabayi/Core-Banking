#include "cardrepository.h"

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

    // 23514 is a CHECK failure; the bank_card guard raises P0001 for an illegal
    // transition or an attempt to leave CANCELLED.
    if (nativeCode.startsWith(QStringLiteral("P0001")))
        return PersistenceErrorCode::InvalidState;

    return PersistenceErrorCode::QueryFailed;
}

} // namespace

CardRepository::CardRepository(const QSqlDatabase& database)
    : db(database)
{
}

QString CardRepository::statusToDatabase(Card::Status status)
{
    switch (status)
    {
    case Card::Status::ACTIVE:
        return QStringLiteral("ACTIVE");

    case Card::Status::BLOCKED:
        return QStringLiteral("BLOCKED");

    case Card::Status::CANCELLED:
        return QStringLiteral("CANCELLED");
    }

    return QString();
}

bool CardRepository::statusFromDatabase(
    const QString& value,
    Card::Status& out)
{
    if (value == QStringLiteral("ACTIVE"))
    {
        out = Card::Status::ACTIVE;
        return true;
    }

    if (value == QStringLiteral("BLOCKED"))
    {
        out = Card::Status::BLOCKED;
        return true;
    }

    if (value == QStringLiteral("CANCELLED"))
    {
        out = Card::Status::CANCELLED;
        return true;
    }

    return false;
}

CardLookupResult CardRepository::findByLookupId(const QUuid& lookupId)
{
    CardLookupResult result;
    result.error.code = PersistenceErrorCode::None;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT id, account_id, status FROM bank_card "
            "WHERE card_lookup_id = CAST(:lookup_id AS uuid)"));
    query.bindValue(
        QStringLiteral(":lookup_id"),
        lookupId.toString(QUuid::WithoutBraces));

    if (!query.exec())
    {
        result.status = CardLookupResult::Status::Failed;
        result.error.code = classifySqlError(query.lastError());
        result.error.message = QStringLiteral("Card lookup failed");
        return result;
    }

    if (!query.next())
    {
        result.status = CardLookupResult::Status::NotFound;
        return result;
    }

    Card::Status cardStatus = Card::Status::ACTIVE;
    if (!statusFromDatabase(query.value(2).toString(), cardStatus))
    {
        result.status = CardLookupResult::Status::Failed;
        result.error.code = PersistenceErrorCode::InvalidState;
        result.error.message = QStringLiteral("Stored card status is unknown");
        return result;
    }

    result.status = CardLookupResult::Status::Found;
    result.cardId = query.value(0).toLongLong();
    result.accountId = query.value(1).toLongLong();
    result.cardStatus = cardStatus;
    return result;
}

CardStatusUpdateResult CardRepository::applyStatusTransition(
    qint64 cardId,
    Card::Status expectedStatus,
    Card::Status nextStatus)
{
    CardStatusUpdateResult result;
    result.error.code = PersistenceErrorCode::None;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "UPDATE bank_card "
            "SET status = :next_status, updated_at = clock_timestamp() "
            "WHERE id = :id AND status = :expected_status"));
    query.bindValue(
        QStringLiteral(":next_status"),
        statusToDatabase(nextStatus));
    query.bindValue(QStringLiteral(":id"), cardId);
    query.bindValue(
        QStringLiteral(":expected_status"),
        statusToDatabase(expectedStatus));

    if (!query.exec())
    {
        result.status = CardStatusUpdateResult::Status::Failed;
        result.error.code = classifySqlError(query.lastError());
        result.error.message = QStringLiteral("Card status update failed");
        return result;
    }

    const int affected = query.numRowsAffected();

    if (affected == 1)
    {
        result.status = CardStatusUpdateResult::Status::Updated;
        return result;
    }

    if (affected > 1)
    {
        result.status = CardStatusUpdateResult::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Card status update affected multiple rows");
        return result;
    }

    if (affected < 0)
    {
        // Negative/unknown row count: the driver did not report how many rows
        // the conditional UPDATE changed, so it is not established whether the
        // write took effect. Report Failed with a generic message. An unknown
        // count is neither Conflict nor NotFound, and the caller must not retry
        // automatically.
        result.status = CardStatusUpdateResult::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Card status update result is unknown");
        return result;
    }

    // Exactly zero rows: the conditional UPDATE matched no rows, so the caller's
    // expected status was not applied. Probe once by id to distinguish a card
    // that is gone from a card that still exists. The probe checks existence
    // only; it does not read the current status.
    QSqlQuery probe(db);
    probe.prepare(
        QStringLiteral("SELECT 1 FROM bank_card WHERE id = :id"));
    probe.bindValue(QStringLiteral(":id"), cardId);

    if (!probe.exec())
    {
        result.status = CardStatusUpdateResult::Status::Failed;
        result.error.code = classifySqlError(probe.lastError());
        result.error.message = QStringLiteral("Card status probe failed");
        return result;
    }

    if (probe.next())
    {
        // The conditional UPDATE matched no rows and this existence probe found
        // the card. The probe does not read the current status, so this only
        // establishes that a row with the id still exists; it does not say which
        // status it holds or which intervening transition occurred. Report
        // Conflict; the caller must re-read and re-evaluate rather than retry
        // blindly.
        result.status = CardStatusUpdateResult::Status::Conflict;
        result.error.code = PersistenceErrorCode::Conflict;
        result.error.message =
            QStringLiteral("Card status update matched no rows while the card exists");
        return result;
    }

    // probe.next() is false. A valid fetch error means the existence check
    // itself failed, so the card's absence is not established; report Failed
    // with the classified code and a generic message instead of NotFound. The
    // raw SQL/driver error text is not exposed.
    if (probe.lastError().isValid())
    {
        result.status = CardStatusUpdateResult::Status::Failed;
        result.error.code = classifySqlError(probe.lastError());
        result.error.message = QStringLiteral("Card status probe failed");
        return result;
    }

    result.status = CardStatusUpdateResult::Status::NotFound;
    result.error.code = PersistenceErrorCode::NotFound;
    result.error.message = QStringLiteral("Card was not found");
    return result;
}
