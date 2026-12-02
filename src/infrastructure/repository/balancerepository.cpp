#include "balancerepository.h"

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

} // namespace

BalanceRepository::BalanceRepository(const QSqlDatabase& database)
    : db(database)
{
}

bool BalanceRepository::lockAccountBalanceRow(
    qint64 accountId,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT account_id FROM account_balance "
            "WHERE account_id = :account_id FOR UPDATE"));

    query.bindValue(QStringLiteral(":account_id"), accountId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Account balance row lock failed"));
        return false;
    }

    while (query.next())
    {
    }

    return true;
}

bool BalanceRepository::lockWithdrawalProductGate(
    qint64 accountId,
    OperationError* error)
{
    // Locks only the product row (FOR SHARE OF p); the account row is already
    // locked FOR UPDATE by the caller. A product change takes product FOR
    // UPDATE, so it conflicts with this gate and cannot commit between the gate
    // and the policy read.
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT p.id FROM account a "
            "JOIN product p ON p.id = a.product_id "
            "WHERE a.id = :account_id FOR SHARE OF p"));

    query.bindValue(QStringLiteral(":account_id"), accountId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Withdrawal product gate lock failed"));
        return false;
    }

    while (query.next())
    {
    }

    return true;
}

bool BalanceRepository::captureWithdrawalDecisionTimestamp(
    QString* timestamp,
    OperationError* error)
{
    // statement_timestamp() advances per statement; formatting with US keeps
    // full microsecond precision and the trailing offset makes the text an
    // unambiguous TIMESTAMPTZ literal when it is cast back.
    QSqlQuery query(db);

    if (!query.exec(
            QStringLiteral(
                "SELECT to_char(statement_timestamp() AT TIME ZONE 'UTC', "
                "'YYYY-MM-DD HH24:MI:SS.US') || '+00'")))
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Withdrawal decision timestamp could not be captured"));
        return false;
    }

    if (!query.next())
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Withdrawal decision timestamp could not be captured"));
        return false;
    }

    *timestamp = query.value(0).toString();
    return true;
}

WithdrawalOverdraftLimitResult BalanceRepository::readWithdrawalOverdraftLimit(
    qint64 accountId,
    qint64 productId,
    const QString& decisionTimestamp)
{
    WithdrawalOverdraftLimitResult result;

    // The effective limit is computed by PostgreSQL as an exact NUMERIC and
    // returned as text, so no value passes through a floating-point type.
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT act.id, p.id, g.id, "
            "       p.limit_amount::text, "
            "       g.limit_amount::text, "
            "       (CASE WHEN g.id IS NULL THEN 0::numeric "
            "             ELSE LEAST(p.limit_amount, g.limit_amount) END)::text "
            "  FROM product_overdraft_activation act "
            "  JOIN product_overdraft_policy p "
            "    ON p.activation_id = act.id AND p.superseded_at IS NULL "
            "  LEFT JOIN account_overdraft_grant g "
            "    ON g.account_id = :account_id "
            "   AND g.activation_id = act.id "
            "   AND g.state = 'ACTIVE' "
            "   AND g.effective_from <= CAST(:decision_ts_grant_from AS TIMESTAMPTZ) "
            "   AND (g.effective_to IS NULL OR g.effective_to > CAST(:decision_ts_grant_to AS TIMESTAMPTZ)) "
            "   AND (g.revoked_at   IS NULL OR g.revoked_at   > CAST(:decision_ts_grant_revoked AS TIMESTAMPTZ)) "
            " WHERE act.product_id = :product_id "
            "   AND act.status = 'ACTIVE' "
            "   AND act.effective_from <= CAST(:decision_ts_act_from AS TIMESTAMPTZ) "
            "   AND (act.effective_to IS NULL OR act.effective_to > CAST(:decision_ts_act_to AS TIMESTAMPTZ)) "
            "   AND (act.revoked_at   IS NULL OR act.revoked_at   > CAST(:decision_ts_act_revoked AS TIMESTAMPTZ))"));

    query.bindValue(QStringLiteral(":account_id"), accountId);
    query.bindValue(QStringLiteral(":product_id"), productId);
    query.bindValue(QStringLiteral(":decision_ts_grant_from"), decisionTimestamp);
    query.bindValue(QStringLiteral(":decision_ts_grant_to"), decisionTimestamp);
    query.bindValue(QStringLiteral(":decision_ts_grant_revoked"), decisionTimestamp);
    query.bindValue(QStringLiteral(":decision_ts_act_from"), decisionTimestamp);
    query.bindValue(QStringLiteral(":decision_ts_act_to"), decisionTimestamp);
    query.bindValue(QStringLiteral(":decision_ts_act_revoked"), decisionTimestamp);

    if (!query.exec())
    {
        result.status = WithdrawalOverdraftLimitResult::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Withdrawal overdraft policy could not be read");
        return result;
    }

    result.status = WithdrawalOverdraftLimitResult::Status::Resolved;

    if (!query.next())
    {
        // No active activation/policy: fall back to an effective limit of zero.
        result.effectiveLimit = QStringLiteral("0");
        return result;
    }

    result.activationId = query.value(0).toLongLong();
    result.policyId = query.value(1).toLongLong();
    result.grantId = query.value(2).isNull()
        ? 0
        : query.value(2).toLongLong();
    result.productCap = query.value(3).toString();
    result.grantCap = query.value(4).isNull()
        ? QString()
        : query.value(4).toString();
    result.effectiveLimit = query.value(5).toString();
    return result;
}

BalanceSnapshotResult BalanceRepository::loadLockedAccountSnapshot(
    qint64 accountId)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT "
            " a.id, a.status, a.currency_id, a.product_id, a.ledger_account_id, "
            " COALESCE((SELECT SUM(hs.currently_blocked_amount) "
            "             FROM account_hold_status hs WHERE hs.account_id = a.id), 0), "
            " CASE WHEN COALESCE((SELECT pbr.overdraft_enabled "
            "             FROM product_balance_rule pbr "
            "            WHERE pbr.product_id = a.product_id "
            "              AND pbr.effective_from <= CURRENT_TIMESTAMP "
            "              AND (pbr.effective_to IS NULL OR pbr.effective_to > CURRENT_TIMESTAMP) "
            "            ORDER BY pbr.effective_from DESC LIMIT 1), FALSE) "
            "       AND COALESCE((SELECT o.overdraft_enabled "
            "             FROM account_balance_rule_override o "
            "            WHERE o.account_id = a.id AND o.overdraft_enabled IS NOT NULL "
            "              AND o.effective_from <= CURRENT_TIMESTAMP "
            "              AND (o.effective_to IS NULL OR o.effective_to > CURRENT_TIMESTAMP) "
            "            ORDER BY o.effective_from DESC LIMIT 1), TRUE) "
            " THEN LEAST( "
            "       COALESCE((SELECT pbr.overdraft_limit "
            "             FROM product_balance_rule pbr "
            "            WHERE pbr.product_id = a.product_id "
            "              AND pbr.effective_from <= CURRENT_TIMESTAMP "
            "              AND (pbr.effective_to IS NULL OR pbr.effective_to > CURRENT_TIMESTAMP) "
            "            ORDER BY pbr.effective_from DESC LIMIT 1), 0), "
            "       COALESCE((SELECT o.overdraft_limit "
            "             FROM account_balance_rule_override o "
            "            WHERE o.account_id = a.id AND o.overdraft_enabled IS NOT NULL "
            "              AND o.effective_from <= CURRENT_TIMESTAMP "
            "              AND (o.effective_to IS NULL OR o.effective_to > CURRENT_TIMESTAMP) "
            "            ORDER BY o.effective_from DESC LIMIT 1), "
            "          COALESCE((SELECT pbr.overdraft_limit "
            "             FROM product_balance_rule pbr "
            "            WHERE pbr.product_id = a.product_id "
            "              AND pbr.effective_from <= CURRENT_TIMESTAMP "
            "              AND (pbr.effective_to IS NULL OR pbr.effective_to > CURRENT_TIMESTAMP) "
            "            ORDER BY pbr.effective_from DESC LIMIT 1), 0)) "
            "      ) ELSE 0::NUMERIC END, "
            " CASE WHEN p.status = 'ACTIVE' "
            "           AND p.effective_from <= CURRENT_DATE "
            "           AND (p.effective_to IS NULL OR p.effective_to >= CURRENT_DATE) "
            "      THEN 'ACTIVE' ELSE 'NOT_EFFECTIVE' END, "
            " la.status, la.is_postable, la.currency_id, la.account_category, "
            " b.ledger_balance, "
            " GREATEST( "
            "   COALESCE((SELECT pbr.minimum_balance "
            "             FROM product_balance_rule pbr "
            "            WHERE pbr.product_id = a.product_id "
            "              AND pbr.effective_from <= CURRENT_TIMESTAMP "
            "              AND (pbr.effective_to IS NULL OR pbr.effective_to > CURRENT_TIMESTAMP) "
            "            ORDER BY pbr.effective_from DESC LIMIT 1), 0), "
            "   COALESCE((SELECT o.minimum_balance "
            "             FROM account_balance_rule_override o "
            "            WHERE o.account_id = a.id AND o.minimum_balance IS NOT NULL "
            "              AND o.effective_from <= CURRENT_TIMESTAMP "
            "              AND (o.effective_to IS NULL OR o.effective_to > CURRENT_TIMESTAMP) "
            "            ORDER BY o.effective_from DESC LIMIT 1), 0) "
            " ) "
            "FROM account a "
            "JOIN account_balance b ON b.account_id = a.id "
            "JOIN product p ON p.id = a.product_id "
            "JOIN ledger_account la ON la.id = a.ledger_account_id "
            "WHERE a.id = :account_id "
            "FOR UPDATE OF a, b"));

    query.bindValue(QStringLiteral(":account_id"), accountId);

    BalanceSnapshotResult result;

    if (!query.exec())
    {
        result.status = BalanceSnapshotStatus::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Account balance state could not be loaded");
        return result;
    }

    if (!query.next())
    {
        result.status = BalanceSnapshotStatus::NotFound;
        result.snapshot.accountId = 0;
        return result;
    }

    result.status = BalanceSnapshotStatus::Found;
    BalanceAccountSnapshot& s = result.snapshot;

    s.accountId = query.value(0).toLongLong();
    s.accountStatus = query.value(1).toString();
    s.currencyId = query.value(2).toLongLong();
    s.productId = query.value(3).toLongLong();
    s.customerLedgerAccountId = query.value(4).toLongLong();
    s.activeHolds = query.value(5).toString();
    s.effectiveOverdraftLimit = query.value(6).toString();
    s.productStatus = query.value(7).toString();
    s.customerLedgerStatus = query.value(8).toString();
    s.customerLedgerPostable = query.value(9).toBool();
    s.customerLedgerCurrencyId = query.value(10).toLongLong();
    s.customerLedgerCategory = query.value(11).toString();
    s.ledgerBalance = query.value(12).toString();
    s.minimumBalance = query.value(13).toString();

    return result;
}

bool BalanceRepository::applyDepositIncrement(
    qint64 accountId,
    const QString& amount,
    const QString& activeHolds,
    const QString& effectiveOverdraftLimit,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "UPDATE account_balance SET "
            " ledger_balance = ledger_balance + CAST(:ledger_amount AS NUMERIC), "
            " available_balance = ledger_balance + CAST(:available_amount AS NUMERIC) "
            "   - CAST(:holds AS NUMERIC) + CAST(:overdraft_limit AS NUMERIC), "
            " updated_at = CURRENT_TIMESTAMP "
            "WHERE account_id = :account_id"));

    query.bindValue(QStringLiteral(":ledger_amount"), amount);
    query.bindValue(QStringLiteral(":available_amount"), amount);
    query.bindValue(QStringLiteral(":holds"), activeHolds);
    query.bindValue(
        QStringLiteral(":overdraft_limit"), effectiveOverdraftLimit);
    query.bindValue(QStringLiteral(":account_id"), accountId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Account balance update failed"));
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Account balance update failed"));
        return false;
    }

    return true;
}

WithdrawalFundsResult BalanceRepository::checkWithdrawalFunds(
    const QString& amount,
    const QString& ledgerBalance,
    const QString& activeHolds,
    const QString& minimumBalance,
    const QString& effectiveOverdraftLimit)
{
    WithdrawalFundsResult result;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT CAST(:deposit_amount AS NUMERIC) <= "
            "       CAST(:deposit_balance AS NUMERIC) - CAST(:deposit_holds AS NUMERIC) - CAST(:deposit_minimum AS NUMERIC), "
            "       CAST(:capacity_amount AS NUMERIC) <= "
            "       CAST(:capacity_balance AS NUMERIC) - CAST(:capacity_holds AS NUMERIC) "
            "       + CAST(:overdraft_limit AS NUMERIC) - CAST(:capacity_minimum AS NUMERIC)"));

    query.bindValue(QStringLiteral(":deposit_amount"), amount);
    query.bindValue(QStringLiteral(":deposit_balance"), ledgerBalance);
    query.bindValue(QStringLiteral(":deposit_holds"), activeHolds);
    query.bindValue(QStringLiteral(":deposit_minimum"), minimumBalance);
    query.bindValue(QStringLiteral(":capacity_amount"), amount);
    query.bindValue(QStringLiteral(":capacity_balance"), ledgerBalance);
    query.bindValue(QStringLiteral(":capacity_holds"), activeHolds);
    query.bindValue(QStringLiteral(":capacity_minimum"), minimumBalance);
    query.bindValue(
        QStringLiteral(":overdraft_limit"), effectiveOverdraftLimit);

    if (!query.exec() || !query.next())
    {
        result.status = WithdrawalFundsStatus::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Withdrawal funds check failed");
        return result;
    }

    if (query.value(0).toBool())
        result.status = WithdrawalFundsStatus::WithinDepositFunds;
    else if (query.value(1).toBool())
        result.status = WithdrawalFundsStatus::WithinOverdraftCapacity;
    else
        result.status = WithdrawalFundsStatus::Insufficient;

    return result;
}

WithdrawalFundsResult BalanceRepository::checkWithdrawalFundsWithFee(
    const QString& principal,
    const QString& fee,
    const QString& ledgerBalance,
    const QString& activeHolds,
    const QString& minimumBalance)
{
    WithdrawalFundsResult result;

    // A fee-bearing withdrawal must be covered by deposit funds after holds
    // and minimum balance. Overdraft capacity is intentionally not part of
    // this decision.
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT (CAST(:principal AS NUMERIC) + CAST(:fee AS NUMERIC)) <= "
            "       CAST(:balance AS NUMERIC) - CAST(:holds AS NUMERIC) - CAST(:minimum AS NUMERIC)"));

    query.bindValue(QStringLiteral(":principal"), principal);
    query.bindValue(QStringLiteral(":fee"), fee);
    query.bindValue(QStringLiteral(":balance"), ledgerBalance);
    query.bindValue(QStringLiteral(":holds"), activeHolds);
    query.bindValue(QStringLiteral(":minimum"), minimumBalance);

    if (!query.exec() || !query.next())
    {
        result.status = WithdrawalFundsStatus::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Fee-bearing withdrawal funds check failed");
        return result;
    }

    result.status = query.value(0).toBool()
        ? WithdrawalFundsStatus::WithinDepositFunds
        : WithdrawalFundsStatus::Insufficient;
    return result;
}

bool BalanceRepository::applyWithdrawalDecrement(
    qint64 accountId,
    const QString& amount,
    const QString& activeHolds,
    const QString& effectiveOverdraftLimit,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "UPDATE account_balance SET "
            " ledger_balance = ledger_balance - CAST(:ledger_amount AS NUMERIC), "
            " available_balance = ledger_balance - CAST(:available_amount AS NUMERIC) "
            "   - CAST(:holds AS NUMERIC) + CAST(:overdraft_limit AS NUMERIC), "
            " updated_at = CURRENT_TIMESTAMP "
            "WHERE account_id = :account_id"));

    query.bindValue(QStringLiteral(":ledger_amount"), amount);
    query.bindValue(QStringLiteral(":available_amount"), amount);
    query.bindValue(QStringLiteral(":holds"), activeHolds);
    query.bindValue(
        QStringLiteral(":overdraft_limit"), effectiveOverdraftLimit);
    query.bindValue(QStringLiteral(":account_id"), accountId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Account balance update failed"));
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Account balance update failed"));
        return false;
    }

    return true;
}

bool BalanceRepository::applyWithdrawalDecrementWithFee(
    qint64 accountId,
    const QString& principal,
    const QString& fee,
    const QString& activeHolds,
    const QString& effectiveOverdraftLimit,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "UPDATE account_balance SET "
            " ledger_balance = ledger_balance - "
            "   (CAST(:ledger_principal AS NUMERIC) + CAST(:ledger_fee AS NUMERIC)), "
            " available_balance = ledger_balance - "
            "   (CAST(:available_principal AS NUMERIC) + CAST(:available_fee AS NUMERIC)) "
            "   - CAST(:holds AS NUMERIC) + CAST(:overdraft_limit AS NUMERIC), "
            " updated_at = CURRENT_TIMESTAMP "
            "WHERE account_id = :account_id"));

    query.bindValue(QStringLiteral(":ledger_principal"), principal);
    query.bindValue(QStringLiteral(":ledger_fee"), fee);
    query.bindValue(QStringLiteral(":available_principal"), principal);
    query.bindValue(QStringLiteral(":available_fee"), fee);
    query.bindValue(QStringLiteral(":holds"), activeHolds);
    query.bindValue(
        QStringLiteral(":overdraft_limit"), effectiveOverdraftLimit);
    query.bindValue(QStringLiteral(":account_id"), accountId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Account balance update failed"));
        return false;
    }

    if (query.numRowsAffected() != 1)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Account balance update failed"));
        return false;
    }

    return true;
}