#include "accountownershipfactsrepository.h"

#include <QSqlQuery>
#include <QVariant>

AccountOwnershipFactsRepository::AccountOwnershipFactsRepository(
    const QSqlDatabase& database)
    : db(database)
{
}

AccessControl::OwnershipFact AccountOwnershipFactsRepository::ownership(
    qint64 accountId,
    const AccessControl::PrincipalRef& principal)
{
    // Only a natural person can own a customer account. A service principal
    // may still be authorized through the separate operator-scope path, but it
    // never establishes customer ownership.
    if (principal.kind != AccessControl::PrincipalKind::Person)
        return AccessControl::OwnershipFact::DoesNotOwn;

    // account_owner.valid_from/valid_to are dates. This uses the database
    // session's CURRENT_DATE and treats valid_to as inclusive, consistent with
    // the existing account-opening writer's CURRENT_DATE. A future approved
    // business timezone must replace this consistently for every reader.
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT EXISTS ("
            "    SELECT 1"
            "    FROM api_principal p"
            "    JOIN api_principal_customer_binding b"
            "      ON b.principal_id = p.id"
            "    JOIN customer c"
            "      ON c.id = b.customer_id"
            "    JOIN account_owner ao"
            "      ON ao.account_id = :account_id"
            "     AND ao.customer_id = c.id"
            "    WHERE p.identity_namespace = :identity_namespace"
            "      AND p.principal_kind = 'PERSON'"
            "      AND p.principal_key = :principal_key"
            "      AND p.status = 'ACTIVE'"
            "      AND b.status = 'ACTIVE'"
            "      AND c.status = 'ACTIVE'"
            "      AND ao.status = 'ACTIVE'"
            "      AND ao.valid_from <= CURRENT_DATE"
            "      AND (ao.valid_to IS NULL OR ao.valid_to >= CURRENT_DATE)"
            ")"));

    query.bindValue(QStringLiteral(":account_id"), accountId);
    query.bindValue(
        QStringLiteral(":identity_namespace"),
        principal.identityNamespace);
    query.bindValue(QStringLiteral(":principal_key"), principal.id);

    if (!query.exec())
        return AccessControl::OwnershipFact::Unavailable;

    if (!query.next())
        return AccessControl::OwnershipFact::Unavailable;

    const QVariant owns = query.value(0);

    if (owns.isNull())
        return AccessControl::OwnershipFact::Unavailable;

    return owns.toBool()
        ? AccessControl::OwnershipFact::Owns
        : AccessControl::OwnershipFact::DoesNotOwn;
}
