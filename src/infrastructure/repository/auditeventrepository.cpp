#include "auditeventrepository.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include <variant>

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

} // namespace

AuditEventRepository::AuditEventRepository(const QSqlDatabase& database)
    : db(database)
{
}

OperationError AuditEventRepository::append(
    const AccessControl::AuditEvent& event)
{
    OperationError error;

    const auto* financial =
        std::get_if<AccessControl::FinancialChange>(&event.detail);

    if (financial == nullptr)
    {
        setError(
            &error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Audit event detail is not a financial change"));
        return error;
    }

    const auto* deposit =
        std::get_if<AccessControl::Deposit>(&financial->operation);

    if (deposit == nullptr)
    {
        setError(
            &error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Audit event operation is not supported"));
        return error;
    }

    QJsonObject changes;
    changes.insert(QStringLiteral("operation"), QStringLiteral("DEPOSIT"));
    changes.insert(
        QStringLiteral("accountId"),
        static_cast<double>(deposit->destinationAccountId));
    changes.insert(
        QStringLiteral("transactionId"),
        static_cast<double>(financial->transactionId));
    if (financial->journalId.has_value())
    {
        changes.insert(
            QStringLiteral("journalId"),
            static_cast<double>(*financial->journalId));
    }

    const QByteArray changesJson =
        QJsonDocument(changes).toJson(QJsonDocument::Compact);

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO audit_event ("
            "    occurred_at, "
            "    event_version, "
            "    actor_identity_namespace, "
            "    actor_kind, "
            "    actor_id, "
            "    calling_service_identity_namespace, "
            "    calling_service_id, "
            "    action, "
            "    resource_type, "
            "    resource_id, "
            "    outcome, "
            "    correlation_id, "
            "    changes"
            ") VALUES ("
            "    CAST(:occurred_at AS timestamptz), "
            "    :event_version, "
            "    :actor_identity_namespace, "
            "    :actor_kind, "
            "    :actor_id, "
            "    :calling_service_identity_namespace, "
            "    :calling_service_id, "
            "    :action, "
            "    :resource_type, "
            "    :resource_id, "
            "    'SUCCEEDED', "
            "    :correlation_id, "
            "    CAST(:changes AS jsonb)"
            ")"));

    query.bindValue(
        QStringLiteral(":occurred_at"),
        event.recordedAtUtc.toUTC().toString(Qt::ISODateWithMs));
    query.bindValue(
        QStringLiteral(":event_version"),
        AccessControl::AuditEvent::schemaVersion);
    query.bindValue(
        QStringLiteral(":actor_identity_namespace"),
        event.actor.actor().identityNamespace);
    query.bindValue(
        QStringLiteral(":actor_kind"),
        principalKindToString(event.actor.actor().kind));
    query.bindValue(
        QStringLiteral(":actor_id"),
        event.actor.actor().id);

    if (event.actor.callingService().has_value())
    {
        query.bindValue(
            QStringLiteral(":calling_service_identity_namespace"),
            event.actor.callingService()->identityNamespace);
        query.bindValue(
            QStringLiteral(":calling_service_id"),
            event.actor.callingService()->id);
    }
    else
    {
        query.bindValue(
            QStringLiteral(":calling_service_identity_namespace"),
            QVariant());
        query.bindValue(
            QStringLiteral(":calling_service_id"),
            QVariant());
    }

    query.bindValue(QStringLiteral(":action"), QStringLiteral("DEPOSIT"));
    query.bindValue(
        QStringLiteral(":resource_type"),
        QStringLiteral("TRANSACTION"));
    query.bindValue(
        QStringLiteral(":resource_id"),
        QString::number(financial->transactionId));

    if (event.actor.correlationId().isEmpty())
        query.bindValue(QStringLiteral(":correlation_id"), QVariant());
    else
        query.bindValue(
            QStringLiteral(":correlation_id"),
            event.actor.correlationId());

    query.bindValue(
        QStringLiteral(":changes"),
        QString::fromUtf8(changesJson));

    if (!query.exec())
    {
        setError(
            &error,
            classifySqlError(query.lastError()),
            QStringLiteral("Audit event insert failed"));
    }

    return error;
}
