#include "overdraftpolicyrepository.h"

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

void loadActivationRecord(
    const QSqlQuery& query,
    OverdraftActivationRecord* record)
{
    record->found = true;
    record->id = query.value(0).toLongLong();
    record->productId = query.value(1).toLongLong();
    record->status = query.value(2).toString();
    record->effectiveFrom = query.value(3).isNull()
        ? QString()
        : query.value(3).toString();
    record->effectiveTo = query.value(4).isNull()
        ? QString()
        : query.value(4).toString();
    record->revokedAt = query.value(5).isNull()
        ? QString()
        : query.value(5).toString();
}

// Exact microsecond text with an explicit offset, so it can be bound back as
// an unambiguous TIMESTAMPTZ literal without losing precision.
const char* kTimestampSelect =
    "to_char(%1 AT TIME ZONE 'UTC', 'YYYY-MM-DD HH24:MI:SS.US') || '+00'";

const char* kNullableTimestampSelect =
    "CASE WHEN %1 IS NULL THEN NULL "
    "ELSE to_char(%1 AT TIME ZONE 'UTC', 'YYYY-MM-DD HH24:MI:SS.US') || '+00' END";

QString timestampSelect(const QString& column)
{
    return QString::fromLatin1(kTimestampSelect).arg(column);
}

QString nullableTimestampSelect(const QString& column)
{
    return QString::fromLatin1(kNullableTimestampSelect).arg(column);
}

} // namespace

OverdraftPolicyRepository::OverdraftPolicyRepository(
    const QSqlDatabase& database)
    : db(database)
{
}

bool OverdraftPolicyRepository::findActivationProduct(
    qint64 activationId,
    qint64* productId,
    bool* found,
    OperationError* error)
{
    *found = false;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT product_id FROM product_overdraft_activation "
            "WHERE id = :activation_id"));
    query.bindValue(QStringLiteral(":activation_id"), activationId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Overdraft activation lookup failed"));
        return false;
    }

    if (!query.next())
        return true;

    *productId = query.value(0).toLongLong();
    *found = true;
    return true;
}

bool OverdraftPolicyRepository::lockProduct(
    qint64 productId,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT id FROM product WHERE id = :product_id FOR UPDATE"));
    query.bindValue(QStringLiteral(":product_id"), productId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Product row lock failed"));
        return false;
    }

    if (!query.next())
    {
        setError(
            error,
            PersistenceErrorCode::NotFound,
            QStringLiteral("Product does not exist"));
        return false;
    }

    return true;
}

bool OverdraftPolicyRepository::lockProductShared(
    qint64 productId,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT id FROM product WHERE id = :product_id FOR SHARE"));
    query.bindValue(QStringLiteral(":product_id"), productId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Product row shared lock failed"));
        return false;
    }

    if (!query.next())
    {
        setError(
            error,
            PersistenceErrorCode::NotFound,
            QStringLiteral("Product does not exist"));
        return false;
    }

    return true;
}

bool OverdraftPolicyRepository::lockAccount(
    qint64 accountId,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT id FROM account WHERE id = :account_id FOR UPDATE"));
    query.bindValue(QStringLiteral(":account_id"), accountId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Account row lock failed"));
        return false;
    }

    if (!query.next())
    {
        setError(
            error,
            PersistenceErrorCode::NotFound,
            QStringLiteral("Account does not exist"));
        return false;
    }

    return true;
}

bool OverdraftPolicyRepository::findAccountProduct(
    qint64 accountId,
    qint64* productId,
    bool* found,
    OperationError* error)
{
    *found = false;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT product_id FROM account WHERE id = :account_id"));
    query.bindValue(QStringLiteral(":account_id"), accountId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Account product lookup failed"));
        return false;
    }

    if (!query.next())
        return true;

    *productId = query.value(0).toLongLong();
    *found = true;
    return true;
}

bool OverdraftPolicyRepository::captureTimestamp(
    QString* timestamp,
    OperationError* error)
{
    QSqlQuery query(db);

    if (!query.exec(
            QStringLiteral(
                "SELECT to_char(statement_timestamp() AT TIME ZONE 'UTC', "
                "'YYYY-MM-DD HH24:MI:SS.US') || '+00'")))
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Overdraft decision timestamp could not be captured"));
        return false;
    }

    if (!query.next())
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Overdraft decision timestamp could not be captured"));
        return false;
    }

    *timestamp = query.value(0).toString();
    return true;
}

bool OverdraftPolicyRepository::readActivation(
    qint64 activationId,
    OverdraftActivationRecord* record,
    OperationError* error)
{
    *record = OverdraftActivationRecord();

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT id, product_id, status, %1, %2, %3 "
            "FROM product_overdraft_activation WHERE id = :activation_id")
            .arg(timestampSelect(QStringLiteral("effective_from")))
            .arg(nullableTimestampSelect(QStringLiteral("effective_to")))
            .arg(nullableTimestampSelect(QStringLiteral("revoked_at"))));
    query.bindValue(QStringLiteral(":activation_id"), activationId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Overdraft activation read failed"));
        return false;
    }

    if (!query.next())
        return true;

    loadActivationRecord(query, record);
    return true;
}

bool OverdraftPolicyRepository::readActiveActivation(
    qint64 productId,
    OverdraftActivationRecord* record,
    OperationError* error)
{
    *record = OverdraftActivationRecord();

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT id, product_id, status, %1, %2, %3 "
            "FROM product_overdraft_activation "
            "WHERE product_id = :product_id AND status = 'ACTIVE' "
            "ORDER BY id DESC LIMIT 1")
            .arg(timestampSelect(QStringLiteral("effective_from")))
            .arg(nullableTimestampSelect(QStringLiteral("effective_to")))
            .arg(nullableTimestampSelect(QStringLiteral("revoked_at"))));
    query.bindValue(QStringLiteral(":product_id"), productId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Active overdraft activation read failed"));
        return false;
    }

    if (!query.next())
        return true;

    loadActivationRecord(query, record);
    return true;
}

bool OverdraftPolicyRepository::readCurrentCap(
    qint64 activationId,
    OverdraftCapRecord* record,
    OperationError* error)
{
    *record = OverdraftCapRecord();

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT id, activation_id, limit_amount::text "
            "FROM product_overdraft_policy "
            "WHERE activation_id = :activation_id AND superseded_at IS NULL "
            "ORDER BY id DESC LIMIT 1"));
    query.bindValue(QStringLiteral(":activation_id"), activationId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Current overdraft cap read failed"));
        return false;
    }

    if (!query.next())
        return true;

    record->found = true;
    record->id = query.value(0).toLongLong();
    record->activationId = query.value(1).toLongLong();
    record->limitAmount = query.value(2).toString();
    return true;
}

bool OverdraftPolicyRepository::readCurrentGrant(
    qint64 accountId,
    qint64 activationId,
    OverdraftGrantRecord* record,
    OperationError* error)
{
    *record = OverdraftGrantRecord();

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT id, account_id, activation_id, limit_amount::text, state, "
            "%1, %2 "
            "FROM account_overdraft_grant "
            "WHERE account_id = :account_id "
            "  AND activation_id = :activation_id "
            "  AND state = 'ACTIVE' "
            "ORDER BY id DESC LIMIT 1")
            .arg(timestampSelect(QStringLiteral("effective_from")))
            .arg(nullableTimestampSelect(QStringLiteral("effective_to"))));
    query.bindValue(QStringLiteral(":account_id"), accountId);
    query.bindValue(QStringLiteral(":activation_id"), activationId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Current overdraft grant read failed"));
        return false;
    }

    if (!query.next())
        return true;

    record->found = true;
    record->id = query.value(0).toLongLong();
    record->accountId = query.value(1).toLongLong();
    record->activationId = query.value(2).toLongLong();
    record->limitAmount = query.value(3).toString();
    record->state = query.value(4).toString();
    record->effectiveFrom = query.value(5).isNull()
        ? QString()
        : query.value(5).toString();
    record->effectiveTo = query.value(6).isNull()
        ? QString()
        : query.value(6).toString();
    return true;
}

bool OverdraftPolicyRepository::compareTimestamps(
    const QString& left,
    const QString& right,
    int* comparison,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT CASE "
            "  WHEN CAST(:left_less AS TIMESTAMPTZ) < CAST(:right_less AS TIMESTAMPTZ) THEN -1 "
            "  WHEN CAST(:left_greater AS TIMESTAMPTZ) > CAST(:right_greater AS TIMESTAMPTZ) THEN 1 "
            "  ELSE 0 END"));
    query.bindValue(QStringLiteral(":left_less"), left);
    query.bindValue(QStringLiteral(":right_less"), right);
    query.bindValue(QStringLiteral(":left_greater"), left);
    query.bindValue(QStringLiteral(":right_greater"), right);

    if (!query.exec() || !query.next())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Timestamp comparison failed"));
        return false;
    }

    *comparison = query.value(0).toInt();
    return true;
}

bool OverdraftPolicyRepository::insertActivation(
    qint64 productId,
    const QString& effectiveFrom,
    const QString& effectiveTo,
    const QString& createdBy,
    qint64* newId,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO product_overdraft_activation "
            "(product_id, status, effective_from, effective_to, created_at, created_by) "
            "VALUES (:product_id, 'ACTIVE', "
            "        CAST(:effective_from_value AS TIMESTAMPTZ), "
            "        CAST(:effective_to AS TIMESTAMPTZ), "
            "        CAST(:created_at_value AS TIMESTAMPTZ), "
            "        :created_by) "
            "RETURNING id"));
    query.bindValue(QStringLiteral(":product_id"), productId);
    query.bindValue(QStringLiteral(":effective_from_value"), effectiveFrom);
    query.bindValue(QStringLiteral(":created_at_value"), effectiveFrom);
    query.bindValue(
        QStringLiteral(":effective_to"),
        effectiveTo.isEmpty()
            ? QVariant(QVariant::String)
            : QVariant(effectiveTo));
    query.bindValue(QStringLiteral(":created_by"), createdBy);

    if (!query.exec() || !query.next())
    {
        setError(
            error,
            PersistenceErrorCode::ConstraintViolation,
            QStringLiteral("Overdraft activation insert failed: %1")
                .arg(query.lastError().text()));
        return false;
    }

    *newId = query.value(0).toLongLong();
    return true;
}

bool OverdraftPolicyRepository::insertCap(
    qint64 activationId,
    const QString& limitAmount,
    const QString& createdAt,
    const QString& createdBy,
    const QString& changeReason,
    qint64* newId,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO product_overdraft_policy "
            "(activation_id, limit_amount, created_at, created_by, change_reason) "
            "VALUES (:activation_id, CAST(:limit_amount AS NUMERIC), "
            "        CAST(:created_at AS TIMESTAMPTZ), :created_by, :change_reason) "
            "RETURNING id"));
    query.bindValue(QStringLiteral(":activation_id"), activationId);
    query.bindValue(QStringLiteral(":limit_amount"), limitAmount);
    query.bindValue(QStringLiteral(":created_at"), createdAt);
    query.bindValue(QStringLiteral(":created_by"), createdBy);
    query.bindValue(QStringLiteral(":change_reason"), changeReason);

    if (!query.exec() || !query.next())
    {
        setError(
            error,
            PersistenceErrorCode::ConstraintViolation,
            QStringLiteral("Overdraft cap insert failed: %1")
                .arg(query.lastError().text()));
        return false;
    }

    *newId = query.value(0).toLongLong();
    return true;
}

bool OverdraftPolicyRepository::closeExpiredActivation(
    qint64 activationId,
    const QString& revokedAt,
    const QString& revokedBy,
    const QString& reason,
    OperationError* error)
{
    // Deliberately does not write effective_to: the original scheduled expiry
    // is preserved and only the derived validity end shrinks via revoked_at.
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "UPDATE product_overdraft_activation "
            "SET status = 'REVOKED', "
            "    revoked_at = CAST(:revoked_at_set AS TIMESTAMPTZ), "
            "    revoked_by = :revoked_by, "
            "    revoke_reason = :revoke_reason "
            "WHERE id = :activation_id "
            "  AND status = 'ACTIVE' "
            "  AND effective_to IS NOT NULL "
            "  AND effective_to <= CAST(:revoked_at_guard AS TIMESTAMPTZ)"));
    query.bindValue(QStringLiteral(":revoked_at_set"), revokedAt);
    query.bindValue(QStringLiteral(":revoked_at_guard"), revokedAt);
    query.bindValue(QStringLiteral(":revoked_by"), revokedBy);
    query.bindValue(QStringLiteral(":revoke_reason"), reason);
    query.bindValue(QStringLiteral(":activation_id"), activationId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Expired overdraft activation close failed: %1")
                .arg(query.lastError().text()));
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Expired overdraft activation close affected %1 rows")
                .arg(query.numRowsAffected()));
        return false;
    }

    return true;
}

bool OverdraftPolicyRepository::revokeActivation(
    qint64 activationId,
    const QString& revokedAt,
    const QString& revokedBy,
    const QString& reason,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "UPDATE product_overdraft_activation "
            "SET status = 'REVOKED', "
            "    revoked_at = CAST(:revoked_at AS TIMESTAMPTZ), "
            "    revoked_by = :revoked_by, "
            "    revoke_reason = :revoke_reason "
            "WHERE id = :activation_id AND status = 'ACTIVE'"));
    query.bindValue(QStringLiteral(":revoked_at"), revokedAt);
    query.bindValue(QStringLiteral(":revoked_by"), revokedBy);
    query.bindValue(QStringLiteral(":revoke_reason"), reason);
    query.bindValue(QStringLiteral(":activation_id"), activationId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Overdraft activation revocation failed: %1")
                .arg(query.lastError().text()));
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Overdraft activation revocation affected %1 rows")
                .arg(query.numRowsAffected()));
        return false;
    }

    return true;
}

bool OverdraftPolicyRepository::supersedeCap(
    qint64 policyId,
    const QString& supersededAt,
    const QString& supersededBy,
    const QString& reason,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "UPDATE product_overdraft_policy "
            "SET superseded_at = CAST(:superseded_at AS TIMESTAMPTZ), "
            "    superseded_by = :superseded_by, "
            "    supersede_reason = :supersede_reason "
            "WHERE id = :policy_id AND superseded_at IS NULL"));
    query.bindValue(QStringLiteral(":superseded_at"), supersededAt);
    query.bindValue(QStringLiteral(":superseded_by"), supersededBy);
    query.bindValue(QStringLiteral(":supersede_reason"), reason);
    query.bindValue(QStringLiteral(":policy_id"), policyId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Overdraft cap supersession failed: %1")
                .arg(query.lastError().text()));
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Overdraft cap supersession affected %1 rows")
                .arg(query.numRowsAffected()));
        return false;
    }

    return true;
}

bool OverdraftPolicyRepository::insertGrant(
    qint64 accountId,
    qint64 activationId,
    const QString& limitAmount,
    const QString& effectiveFrom,
    const QString& effectiveTo,
    const QString& createdBy,
    const QString& changeReason,
    qint64* newId,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO account_overdraft_grant "
            "(account_id, activation_id, limit_amount, state, "
            " effective_from, effective_to, created_at, created_by, change_reason) "
            "VALUES (:account_id, :activation_id, CAST(:limit_amount AS NUMERIC), "
            "        'ACTIVE', CAST(:effective_from_value AS TIMESTAMPTZ), "
            "        CAST(:effective_to AS TIMESTAMPTZ), "
            "        CAST(:created_at_value AS TIMESTAMPTZ), "
            "        :created_by, :change_reason) "
            "RETURNING id"));
    query.bindValue(QStringLiteral(":account_id"), accountId);
    query.bindValue(QStringLiteral(":activation_id"), activationId);
    query.bindValue(QStringLiteral(":limit_amount"), limitAmount);
    query.bindValue(QStringLiteral(":effective_from_value"), effectiveFrom);
    query.bindValue(QStringLiteral(":created_at_value"), effectiveFrom);
    query.bindValue(
        QStringLiteral(":effective_to"),
        effectiveTo.isEmpty()
            ? QVariant(QVariant::String)
            : QVariant(effectiveTo));
    query.bindValue(QStringLiteral(":created_by"), createdBy);
    query.bindValue(QStringLiteral(":change_reason"), changeReason);

    if (!query.exec() || !query.next())
    {
        setError(
            error,
            PersistenceErrorCode::ConstraintViolation,
            QStringLiteral("Overdraft grant insert failed: %1")
                .arg(query.lastError().text()));
        return false;
    }

    *newId = query.value(0).toLongLong();
    return true;
}

bool OverdraftPolicyRepository::supersedeGrant(
    qint64 grantId,
    const QString& supersededAt,
    const QString& supersededBy,
    const QString& reason,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "UPDATE account_overdraft_grant "
            "SET state = 'SUPERSEDED', "
            "    superseded_at = CAST(:superseded_at AS TIMESTAMPTZ), "
            "    superseded_by = :superseded_by, "
            "    supersede_reason = :supersede_reason "
            "WHERE id = :grant_id AND state = 'ACTIVE'"));
    query.bindValue(QStringLiteral(":superseded_at"), supersededAt);
    query.bindValue(QStringLiteral(":superseded_by"), supersededBy);
    query.bindValue(QStringLiteral(":supersede_reason"), reason);
    query.bindValue(QStringLiteral(":grant_id"), grantId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Overdraft grant supersession failed: %1")
                .arg(query.lastError().text()));
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Overdraft grant supersession affected %1 rows")
                .arg(query.numRowsAffected()));
        return false;
    }

    return true;
}

bool OverdraftPolicyRepository::revokeGrant(
    qint64 grantId,
    const QString& revokedAt,
    const QString& revokedBy,
    const QString& reason,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "UPDATE account_overdraft_grant "
            "SET state = 'REVOKED', "
            "    revoked_at = CAST(:revoked_at AS TIMESTAMPTZ), "
            "    revoked_by = :revoked_by, "
            "    revoke_reason = :revoke_reason "
            "WHERE id = :grant_id AND state = 'ACTIVE'"));
    query.bindValue(QStringLiteral(":revoked_at"), revokedAt);
    query.bindValue(QStringLiteral(":revoked_by"), revokedBy);
    query.bindValue(QStringLiteral(":revoke_reason"), reason);
    query.bindValue(QStringLiteral(":grant_id"), grantId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Overdraft grant revocation failed: %1")
                .arg(query.lastError().text()));
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Overdraft grant revocation affected %1 rows")
                .arg(query.numRowsAffected()));
        return false;
    }

    return true;
}
