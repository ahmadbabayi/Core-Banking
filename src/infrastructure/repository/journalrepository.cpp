#include "journalrepository.h"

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

JournalRepository::JournalRepository(const QSqlDatabase& database)
    : db(database)
{
}

SettlementLedgerLookupResult JournalRepository::findSettlementLedgerForShare(
    const QString& code,
    qint64 currencyId)
{
    SettlementLedgerLookupResult result;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT id FROM ledger_account "
            "WHERE code = :code AND currency_id = :currency_id "
            "  AND account_category = 'ASSET' "
            "  AND status = 'ACTIVE' AND is_postable = TRUE "
            "FOR SHARE"));

    query.bindValue(QStringLiteral(":code"), code);
    query.bindValue(QStringLiteral(":currency_id"), currencyId);

    if (!query.exec())
    {
        result.status = SettlementLedgerLookupResult::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Settlement ledger lookup failed");
        return result;
    }

    if (!query.next())
    {
        result.status = SettlementLedgerLookupResult::Status::NotFound;
        return result;
    }

    result.status = SettlementLedgerLookupResult::Status::Found;
    result.ledgerAccountId = query.value(0).toLongLong();
    return result;
}

SettlementLedgerLookupResult JournalRepository::findSettlementLedgerById(
    qint64 ledgerAccountId,
    qint64 currencyId)
{
    SettlementLedgerLookupResult result;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT id FROM ledger_account "
            "WHERE id = :ledger_account_id AND currency_id = :currency_id "
            "  AND account_category = 'ASSET' "
            "  AND status = 'ACTIVE' AND is_postable = TRUE "
            "FOR SHARE"));

    query.bindValue(
        QStringLiteral(":ledger_account_id"), ledgerAccountId);
    query.bindValue(QStringLiteral(":currency_id"), currencyId);

    if (!query.exec())
    {
        result.status = SettlementLedgerLookupResult::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Historical settlement ledger lookup failed");
        return result;
    }

    if (!query.next())
    {
        result.status = SettlementLedgerLookupResult::Status::NotFound;
        return result;
    }

    result.status = SettlementLedgerLookupResult::Status::Found;
    result.ledgerAccountId = query.value(0).toLongLong();
    return result;
}

WithdrawalLedgerResolution JournalRepository::resolveWithdrawalLedgersForShare(
    const QString& settlementCode,
    const QString& revenueCode,
    qint64 currencyId,
    qint64 customerLedgerAccountId)
{
    WithdrawalLedgerResolution result;

    // One statement locks both ledger_account rows in ascending id order.
    // The revenue branch excludes the customer ledger so a misconfigured code
    // cannot make the revenue ledger equal the customer deposit ledger.
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT id, code, account_category FROM ledger_account "
            "WHERE code IN (:settlement_code_in, :revenue_code_in) "
            "  AND currency_id = :currency_id "
            "  AND status = 'ACTIVE' AND is_postable = TRUE "
            "  AND ("
            "       (code = :settlement_code_match AND account_category = 'ASSET') "
            "    OR (code = :revenue_code_match AND account_category = 'REVENUE' "
            "        AND id <> :customer_ledger) "
            "  ) "
            "ORDER BY id "
            "FOR SHARE"));

    query.bindValue(QStringLiteral(":settlement_code_in"), settlementCode);
    query.bindValue(QStringLiteral(":revenue_code_in"), revenueCode);
    query.bindValue(QStringLiteral(":settlement_code_match"), settlementCode);
    query.bindValue(QStringLiteral(":revenue_code_match"), revenueCode);
    query.bindValue(QStringLiteral(":currency_id"), currencyId);
    query.bindValue(
        QStringLiteral(":customer_ledger"), customerLedgerAccountId);

    if (!query.exec())
    {
        result.status = WithdrawalLedgerResolution::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Withdrawal ledger lookup failed");
        return result;
    }

    while (query.next())
    {
        const qint64 ledgerId = query.value(0).toLongLong();
        const QString code = query.value(1).toString().trimmed();
        const QString category = query.value(2).toString();

        if (code == settlementCode && category == QStringLiteral("ASSET"))
            result.settlementLedgerAccountId = ledgerId;
        else if (code == revenueCode && category == QStringLiteral("REVENUE"))
            result.revenueLedgerAccountId = ledgerId;
    }

    if (result.settlementLedgerAccountId == 0)
    {
        result.status = WithdrawalLedgerResolution::Status::SettlementNotFound;
        return result;
    }

    if (result.revenueLedgerAccountId == 0 ||
        result.revenueLedgerAccountId == result.settlementLedgerAccountId)
    {
        result.status = WithdrawalLedgerResolution::Status::RevenueNotFound;
        return result;
    }

    result.status = WithdrawalLedgerResolution::Status::Found;
    return result;
}

bool JournalRepository::ensureLedgerBalanceRows(
    qint64 customerLedgerAccountId,
    qint64 settlementLedgerAccountId,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO ledger_account_balance "
            " (ledger_account_id, debit_total, credit_total, balance) "
            "SELECT ledger_account_id, 0, 0, 0 "
            "FROM (SELECT DISTINCT "
            "        unnest(ARRAY["
            "          CAST(:customer_ledger AS BIGINT), "
            "          CAST(:settlement_ledger AS BIGINT)"
            "        ]) AS ledger_account_id) x "
            "ORDER BY ledger_account_id "
            "ON CONFLICT (ledger_account_id) DO NOTHING"));

    query.bindValue(
        QStringLiteral(":customer_ledger"), customerLedgerAccountId);
    query.bindValue(
        QStringLiteral(":settlement_ledger"), settlementLedgerAccountId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Ledger balance initialization failed"));
        return false;
    }

    return true;
}

LedgerBalanceLockResult JournalRepository::lockLedgerBalanceRows(
    qint64 customerLedgerAccountId,
    qint64 settlementLedgerAccountId)
{
    LedgerBalanceLockResult result;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT ledger_account_id FROM ledger_account_balance "
            "WHERE ledger_account_id IN ("
            " CAST(:customer_ledger AS BIGINT), "
            " CAST(:settlement_ledger AS BIGINT)) "
            "ORDER BY ledger_account_id FOR UPDATE"));

    query.bindValue(
        QStringLiteral(":customer_ledger"), customerLedgerAccountId);
    query.bindValue(
        QStringLiteral(":settlement_ledger"), settlementLedgerAccountId);

    if (!query.exec())
    {
        result.status = LedgerBalanceLockResult::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Ledger balance rows could not be locked");
        return result;
    }

    int lockedCount = 0;
    while (query.next())
        ++lockedCount;

    result.status = LedgerBalanceLockResult::Status::Locked;
    result.lockedCount = lockedCount;
    return result;
}

bool JournalRepository::ensureLedgerBalanceRowsForWithdrawal(
    qint64 customerLedgerAccountId,
    qint64 settlementLedgerAccountId,
    qint64 revenueLedgerAccountId,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO ledger_account_balance "
            " (ledger_account_id, debit_total, credit_total, balance) "
            "SELECT ledger_account_id, 0, 0, 0 "
            "FROM (SELECT DISTINCT "
            "        unnest(ARRAY["
            "          CAST(:customer_ledger AS BIGINT), "
            "          CAST(:settlement_ledger AS BIGINT), "
            "          CAST(:revenue_ledger AS BIGINT)"
            "        ]) AS ledger_account_id) x "
            "ORDER BY ledger_account_id "
            "ON CONFLICT (ledger_account_id) DO NOTHING"));

    query.bindValue(
        QStringLiteral(":customer_ledger"), customerLedgerAccountId);
    query.bindValue(
        QStringLiteral(":settlement_ledger"), settlementLedgerAccountId);
    query.bindValue(
        QStringLiteral(":revenue_ledger"), revenueLedgerAccountId);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Ledger balance initialization failed"));
        return false;
    }

    return true;
}

LedgerBalanceLockResult JournalRepository::lockLedgerBalanceRowsForWithdrawal(
    qint64 customerLedgerAccountId,
    qint64 settlementLedgerAccountId,
    qint64 revenueLedgerAccountId)
{
    LedgerBalanceLockResult result;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT ledger_account_id FROM ledger_account_balance "
            "WHERE ledger_account_id IN ("
            " CAST(:customer_ledger AS BIGINT), "
            " CAST(:settlement_ledger AS BIGINT), "
            " CAST(:revenue_ledger AS BIGINT)) "
            "ORDER BY ledger_account_id FOR UPDATE"));

    query.bindValue(
        QStringLiteral(":customer_ledger"), customerLedgerAccountId);
    query.bindValue(
        QStringLiteral(":settlement_ledger"), settlementLedgerAccountId);
    query.bindValue(
        QStringLiteral(":revenue_ledger"), revenueLedgerAccountId);

    if (!query.exec())
    {
        result.status = LedgerBalanceLockResult::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Ledger balance rows could not be locked");
        return result;
    }

    int lockedCount = 0;
    while (query.next())
        ++lockedCount;

    result.status = LedgerBalanceLockResult::Status::Locked;
    result.lockedCount = lockedCount;
    return result;
}

WithdrawalLedgerCapacityResult JournalRepository::checkWithdrawalLedgerCapacity(
    qint64 customerLedgerAccountId,
    const QString& amount)
{
    WithdrawalLedgerCapacityResult result;

    // The comparison is evaluated by PostgreSQL in NUMERIC so the decision
    // never passes through a floating-point conversion. A liability ledger
    // must keep debit_total - credit_total <= 0 after the new debit.
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT ((debit_total + CAST(:amount AS NUMERIC)) - credit_total) <= 0, "
            "       debit_total - credit_total "
            "FROM ledger_account_balance "
            "WHERE ledger_account_id = :ledger_account_id"));

    query.bindValue(QStringLiteral(":amount"), amount);
    query.bindValue(
        QStringLiteral(":ledger_account_id"), customerLedgerAccountId);

    if (!query.exec())
    {
        result.status = WithdrawalLedgerCapacityResult::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Withdrawal ledger capacity check failed");
        return result;
    }

    if (!query.next())
    {
        result.status = WithdrawalLedgerCapacityResult::Status::NotFound;
        result.error.code = PersistenceErrorCode::InvalidState;
        result.error.message =
            QStringLiteral("Customer ledger balance row is missing");
        return result;
    }

    result.currentBalance = query.value(1).toString();
    result.status = query.value(0).toBool()
        ? WithdrawalLedgerCapacityResult::Status::WithinLimit
        : WithdrawalLedgerCapacityResult::Status::WouldCrossZero;
    return result;
}

WithdrawalLedgerCapacityResult JournalRepository::checkWithdrawalLedgerCapacityWithFee(
    qint64 customerLedgerAccountId,
    const QString& principal,
    const QString& fee)
{
    WithdrawalLedgerCapacityResult result;

    // The customer deposit ledger carries the full customer debit
    // (principal + fee). The comparison is NUMERIC in PostgreSQL.
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT ((debit_total + CAST(:principal AS NUMERIC) "
            "         + CAST(:fee AS NUMERIC)) - credit_total) <= 0, "
            "       debit_total - credit_total "
            "FROM ledger_account_balance "
            "WHERE ledger_account_id = :ledger_account_id"));

    query.bindValue(QStringLiteral(":principal"), principal);
    query.bindValue(QStringLiteral(":fee"), fee);
    query.bindValue(
        QStringLiteral(":ledger_account_id"), customerLedgerAccountId);

    if (!query.exec())
    {
        result.status = WithdrawalLedgerCapacityResult::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Withdrawal ledger capacity check failed");
        return result;
    }

    if (!query.next())
    {
        result.status = WithdrawalLedgerCapacityResult::Status::NotFound;
        result.error.code = PersistenceErrorCode::InvalidState;
        result.error.message =
            QStringLiteral("Customer ledger balance row is missing");
        return result;
    }

    result.currentBalance = query.value(1).toString();
    result.status = query.value(0).toBool()
        ? WithdrawalLedgerCapacityResult::Status::WithinLimit
        : WithdrawalLedgerCapacityResult::Status::WouldCrossZero;
    return result;
}

bool JournalRepository::beginWithdrawalLedgerSavepoint(OperationError* error)
{
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("SAVEPOINT withdrawal_ledger_guard")))
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Withdrawal ledger savepoint could not be created"));
        return false;
    }
    return true;
}

bool JournalRepository::rollbackWithdrawalLedgerSavepoint(OperationError* error)
{
    QSqlQuery rollback(db);
    if (!rollback.exec(
            QStringLiteral("ROLLBACK TO SAVEPOINT withdrawal_ledger_guard")))
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Withdrawal ledger savepoint could not be rolled back"));
        return false;
    }

    QSqlQuery release(db);
    if (!release.exec(
            QStringLiteral("RELEASE SAVEPOINT withdrawal_ledger_guard")))
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Withdrawal ledger savepoint could not be released"));
        return false;
    }
    return true;
}

bool JournalRepository::releaseWithdrawalLedgerSavepoint(OperationError* error)
{
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("RELEASE SAVEPOINT withdrawal_ledger_guard")))
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Withdrawal ledger savepoint could not be released"));
        return false;
    }
    return true;
}

JournalCreateResult JournalRepository::createDraft(
    qint64 transactionId,
    const QString& description,
    OperationError* error)
{
    JournalCreateResult result;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO journal "
            " (transaction_id, posting_date, value_date, status, description) "
            "VALUES (:transaction_id, CURRENT_DATE, CURRENT_DATE, "
            " 'DRAFT', :description) RETURNING id"));

    query.bindValue(QStringLiteral(":transaction_id"), transactionId);
    query.bindValue(QStringLiteral(":description"), description);

    if (!query.exec() || !query.next())
    {
        result.status = JournalCreateResult::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message = QStringLiteral("Journal could not be created");
        setError(error, result.error.code, result.error.message);
        return result;
    }

    result.status = JournalCreateResult::Status::Created;
    result.journalId = query.value(0).toLongLong();
    return result;
}

bool JournalRepository::createDepositEntries(
    qint64 journalId,
    qint64 settlementLedgerAccountId,
    qint64 customerLedgerAccountId,
    qint64 accountId,
    qint64 currencyId,
    const QString& amount,
    const QString& description,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO journal_entry "
            " (journal_id, sequence_no, ledger_account_id, account_id, "
            "  currency_id, debit_amount, credit_amount, description) "
            "VALUES "
            " (:journal_id, 1, :settlement_ledger, NULL, :currency_id, "
            "  :debit_amount, 0, :cash_description), "
            " (:journal_id, 2, :customer_ledger, :account_id, :currency_id, "
            "  0, :credit_amount, :customer_description)"));

    query.bindValue(QStringLiteral(":journal_id"), journalId);
    query.bindValue(
        QStringLiteral(":settlement_ledger"), settlementLedgerAccountId);
    query.bindValue(
        QStringLiteral(":customer_ledger"), customerLedgerAccountId);
    query.bindValue(QStringLiteral(":currency_id"), currencyId);
    query.bindValue(QStringLiteral(":debit_amount"), amount);
    query.bindValue(QStringLiteral(":credit_amount"), amount);
    query.bindValue(QStringLiteral(":account_id"), accountId);
    query.bindValue(QStringLiteral(":cash_description"), description);
    query.bindValue(QStringLiteral(":customer_description"), description);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Journal entries could not be created"));
        return false;
    }

    return true;
}

bool JournalRepository::createWithdrawalEntries(
    qint64 journalId,
    qint64 settlementLedgerAccountId,
    qint64 customerLedgerAccountId,
    qint64 accountId,
    qint64 currencyId,
    const QString& amount,
    const QString& description,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO journal_entry "
            " (journal_id, sequence_no, ledger_account_id, account_id, "
            "  currency_id, debit_amount, credit_amount, description) "
            "VALUES "
            " (:journal_id, 1, :customer_ledger, :account_id, :currency_id, "
            "  :debit_amount, 0, :customer_description), "
            " (:journal_id, 2, :settlement_ledger, NULL, :currency_id, "
            "  0, :credit_amount, :cash_description)"));

    query.bindValue(QStringLiteral(":journal_id"), journalId);
    query.bindValue(
        QStringLiteral(":customer_ledger"), customerLedgerAccountId);
    query.bindValue(
        QStringLiteral(":settlement_ledger"), settlementLedgerAccountId);
    query.bindValue(QStringLiteral(":currency_id"), currencyId);
    query.bindValue(QStringLiteral(":debit_amount"), amount);
    query.bindValue(QStringLiteral(":credit_amount"), amount);
    query.bindValue(QStringLiteral(":account_id"), accountId);
    query.bindValue(QStringLiteral(":customer_description"), description);
    query.bindValue(QStringLiteral(":cash_description"), description);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Journal entries could not be created"));
        return false;
    }

    return true;
}

bool JournalRepository::createWithdrawalEntriesWithFee(
    qint64 journalId,
    qint64 settlementLedgerAccountId,
    qint64 customerLedgerAccountId,
    qint64 revenueLedgerAccountId,
    qint64 accountId,
    qint64 currencyId,
    const QString& principal,
    const QString& fee,
    const QString& description,
    const QString& feeDescription,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO journal_entry "
            " (journal_id, sequence_no, ledger_account_id, account_id, "
            "  currency_id, debit_amount, credit_amount, description) "
            "VALUES "
            " (:journal_id_1, 1, :customer_ledger, :account_id, :currency_id_1, "
            "  (CAST(:customer_principal AS NUMERIC) + CAST(:customer_fee AS NUMERIC)), 0, "
            "  :customer_description), "
            " (:journal_id_2, 2, :settlement_ledger, NULL, :currency_id_2, "
            "  0, CAST(:settlement_principal AS NUMERIC), :settlement_description), "
            " (:journal_id_3, 3, :revenue_ledger, NULL, :currency_id_3, "
            "  0, CAST(:revenue_fee AS NUMERIC), :fee_description)"));

    query.bindValue(QStringLiteral(":journal_id_1"), journalId);
    query.bindValue(QStringLiteral(":journal_id_2"), journalId);
    query.bindValue(QStringLiteral(":journal_id_3"), journalId);
    query.bindValue(
        QStringLiteral(":customer_ledger"), customerLedgerAccountId);
    query.bindValue(
        QStringLiteral(":settlement_ledger"), settlementLedgerAccountId);
    query.bindValue(
        QStringLiteral(":revenue_ledger"), revenueLedgerAccountId);
    query.bindValue(QStringLiteral(":currency_id_1"), currencyId);
    query.bindValue(QStringLiteral(":currency_id_2"), currencyId);
    query.bindValue(QStringLiteral(":currency_id_3"), currencyId);
    query.bindValue(QStringLiteral(":customer_principal"), principal);
    query.bindValue(QStringLiteral(":customer_fee"), fee);
    query.bindValue(QStringLiteral(":settlement_principal"), principal);
    query.bindValue(QStringLiteral(":revenue_fee"), fee);
    query.bindValue(QStringLiteral(":account_id"), accountId);
    query.bindValue(QStringLiteral(":customer_description"), description);
    query.bindValue(
        QStringLiteral(":settlement_description"), description);
    query.bindValue(QStringLiteral(":fee_description"), feeDescription);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Journal entries could not be created"));
        return false;
    }

    return true;
}

JournalBalanceReadResult JournalRepository::readJournalBalance(
    qint64 journalId)
{
    JournalBalanceReadResult result;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "SELECT COUNT(*), "
            "       COALESCE(SUM(debit_amount), 0) = "
            "       COALESCE(SUM(credit_amount), 0) "
            "FROM journal_entry WHERE journal_id = :journal_id"));

    query.bindValue(QStringLiteral(":journal_id"), journalId);

    if (!query.exec() || !query.next())
    {
        result.status = JournalBalanceReadResult::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Journal balance check failed");
        return result;
    }

    result.status = JournalBalanceReadResult::Status::Read;
    result.entryCount = query.value(0).toInt();
    result.debitEqualsCredit = query.value(1).toBool();
    return result;
}

JournalLinesResult JournalRepository::readPostedJournalLinesForTransaction(
    qint64 transactionId,
    const QString& expectedAmount)
{
    JournalLinesResult result;

    {
        QSqlQuery query(db);
        query.prepare(
            QStringLiteral(
                "SELECT COUNT(*), "
                "       (COALESCE(SUM(je.debit_amount), 0) = "
                "        COALESCE(SUM(je.credit_amount), 0)) AS debit_equals_credit, "
                "       (COALESCE(SUM(je.debit_amount), 0) = CAST(:expected_amount AS NUMERIC) "
                "        AND COALESCE(SUM(je.credit_amount), 0) = "
                "            CAST(:expected_amount AS NUMERIC)) AS totals_match_amount "
                "FROM journal_entry je "
                "JOIN journal j ON j.id = je.journal_id "
                "WHERE j.transaction_id = :transaction_id "
                "  AND j.status = 'POSTED'"));

        query.bindValue(QStringLiteral(":transaction_id"), transactionId);
        query.bindValue(QStringLiteral(":expected_amount"), expectedAmount);

        if (!query.exec() || !query.next())
        {
            result.status = JournalLinesResult::Status::Failed;
            result.error.code = PersistenceErrorCode::QueryFailed;
            result.error.message =
                QStringLiteral("Original journal balance check failed");
            return result;
        }

        result.entryCount = query.value(0).toInt();
        result.debitEqualsCredit = query.value(1).toBool();
        result.totalsMatchAmount = query.value(2).toBool();
    }

    QSqlQuery linesQuery(db);
    linesQuery.prepare(
        QStringLiteral(
            "SELECT je.sequence_no, "
            "       je.ledger_account_id, "
            "       COALESCE(je.account_id, 0) AS account_id, "
            "       je.currency_id, "
            "       je.debit_amount, "
            "       je.credit_amount, "
            "       (je.debit_amount > 0) AS has_debit, "
            "       je.description "
            "FROM journal_entry je "
            "JOIN journal j ON j.id = je.journal_id "
            "WHERE j.transaction_id = :transaction_id "
            "  AND j.status = 'POSTED' "
            "ORDER BY je.sequence_no"));

    linesQuery.bindValue(QStringLiteral(":transaction_id"), transactionId);

    if (!linesQuery.exec())
    {
        result.status = JournalLinesResult::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Original journal lines read failed");
        return result;
    }

    while (linesQuery.next())
    {
        JournalEntryLine line;
        line.sequenceNo = linesQuery.value(0).toInt();
        line.ledgerAccountId = linesQuery.value(1).toLongLong();
        line.accountId = linesQuery.value(2).toLongLong();
        line.currencyId = linesQuery.value(3).toLongLong();
        line.debitAmount = linesQuery.value(4).toString();
        line.creditAmount = linesQuery.value(5).toString();
        line.hasDebit = linesQuery.value(6).toBool();
        line.description = linesQuery.value(7).toString();
        result.lines.append(line);
    }

    if (result.lines.isEmpty())
    {
        result.status = JournalLinesResult::Status::NotFound;
        return result;
    }

    result.status = JournalLinesResult::Status::Found;
    return result;
}

bool JournalRepository::createReversalEntries(
    qint64 journalId,
    const QVector<JournalEntryLine>& lines,
    const QString& description,
    OperationError* error)
{
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "INSERT INTO journal_entry "
            " (journal_id, sequence_no, ledger_account_id, account_id, "
            "  currency_id, debit_amount, credit_amount, description) "
            "VALUES "
            " (:journal_id, :sequence_no, :ledger_account_id, :account_id, "
            "  :currency_id, :debit_amount, :credit_amount, :description)"));

    int sequenceNo = 0;
    for (const JournalEntryLine& line : lines)
    {
        ++sequenceNo;

        query.bindValue(QStringLiteral(":journal_id"), journalId);
        query.bindValue(QStringLiteral(":sequence_no"), sequenceNo);
        query.bindValue(
            QStringLiteral(":ledger_account_id"), line.ledgerAccountId);
        if (line.accountId > 0)
            query.bindValue(QStringLiteral(":account_id"), line.accountId);
        else
            query.bindValue(QStringLiteral(":account_id"), QVariant());
        query.bindValue(QStringLiteral(":currency_id"), line.currencyId);
        // The reversal inverts the original line: debit <-> credit.
        query.bindValue(QStringLiteral(":debit_amount"), line.creditAmount);
        query.bindValue(QStringLiteral(":credit_amount"), line.debitAmount);
        query.bindValue(QStringLiteral(":description"), description);

        if (!query.exec())
        {
            setError(
                error,
                PersistenceErrorCode::QueryFailed,
                QStringLiteral("Reversal journal entries could not be created"));
            return false;
        }
    }

    return true;
}

LedgerBalanceUpdateOutcome JournalRepository::applyLedgerDeltas(
    qint64 settlementLedgerAccountId,
    qint64 customerLedgerAccountId,
    const QString& amount,
    OperationError* error)
{
    QSqlQuery query(db);

    const QString sql =
        "WITH deltas AS ( "
        "  SELECT ledger_account_id, "
        "         SUM(debit_delta) AS debit_delta, "
        "         SUM(credit_delta) AS credit_delta "
        "  FROM (VALUES "
        "    (CAST(:settlement_ledger AS BIGINT), "
        "     CAST(:cash_debit AS NUMERIC), CAST(0 AS NUMERIC)), "
        "    (CAST(:customer_ledger AS BIGINT), "
        "     CAST(0 AS NUMERIC), CAST(:customer_credit AS NUMERIC)) "
        "  ) AS v(ledger_account_id, debit_delta, credit_delta) "
        "  GROUP BY ledger_account_id "
        ") "
        "INSERT INTO ledger_account_balance "
        " (ledger_account_id, debit_total, credit_total, balance, updated_at) "
        "SELECT ledger_account_id, debit_delta, credit_delta, "
        "       debit_delta - credit_delta, CURRENT_TIMESTAMP "
        "FROM deltas "
        "WHERE TRUE "
        "ORDER BY ledger_account_id "
        "ON CONFLICT (ledger_account_id) DO UPDATE SET "
        " debit_total = ledger_account_balance.debit_total + EXCLUDED.debit_total, "
        " credit_total = ledger_account_balance.credit_total + EXCLUDED.credit_total, "
        " balance = ledger_account_balance.balance + EXCLUDED.balance, "
        " updated_at = CURRENT_TIMESTAMP";

    if (!query.prepare(sql))
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Ledger balance update could not be prepared"));
        return LedgerBalanceUpdateOutcome::PrepareFailed;
    }

    query.bindValue(
        QStringLiteral(":settlement_ledger"), settlementLedgerAccountId);
    query.bindValue(
        QStringLiteral(":customer_ledger"), customerLedgerAccountId);
    query.bindValue(QStringLiteral(":cash_debit"), amount);
    query.bindValue(QStringLiteral(":customer_credit"), amount);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Ledger balance update failed"));
        return LedgerBalanceUpdateOutcome::UpdateFailed;
    }

    return LedgerBalanceUpdateOutcome::Updated;
}

LedgerBalanceUpdateOutcome JournalRepository::applyWithdrawalLedgerDeltas(
    qint64 settlementLedgerAccountId,
    qint64 customerLedgerAccountId,
    const QString& amount,
    OperationError* error)
{
    QSqlQuery query(db);

    const QString sql =
        "WITH deltas AS ( "
        "  SELECT ledger_account_id, "
        "         SUM(debit_delta) AS debit_delta, "
        "         SUM(credit_delta) AS credit_delta "
        "  FROM (VALUES "
        "    (CAST(:customer_ledger AS BIGINT), "
        "     CAST(:customer_debit AS NUMERIC), CAST(0 AS NUMERIC)), "
        "    (CAST(:settlement_ledger AS BIGINT), "
        "     CAST(0 AS NUMERIC), CAST(:cash_credit AS NUMERIC)) "
        "  ) AS v(ledger_account_id, debit_delta, credit_delta) "
        "  GROUP BY ledger_account_id "
        ") "
        "INSERT INTO ledger_account_balance "
        " (ledger_account_id, debit_total, credit_total, balance, updated_at) "
        "SELECT ledger_account_id, debit_delta, credit_delta, "
        "       debit_delta - credit_delta, CURRENT_TIMESTAMP "
        "FROM deltas "
        "WHERE TRUE "
        "ORDER BY ledger_account_id "
        "ON CONFLICT (ledger_account_id) DO UPDATE SET "
        " debit_total = ledger_account_balance.debit_total + EXCLUDED.debit_total, "
        " credit_total = ledger_account_balance.credit_total + EXCLUDED.credit_total, "
        " balance = ledger_account_balance.balance + EXCLUDED.balance, "
        " updated_at = CURRENT_TIMESTAMP";

    if (!query.prepare(sql))
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Ledger balance update could not be prepared"));
        return LedgerBalanceUpdateOutcome::PrepareFailed;
    }

    query.bindValue(
        QStringLiteral(":customer_ledger"), customerLedgerAccountId);
    query.bindValue(
        QStringLiteral(":settlement_ledger"), settlementLedgerAccountId);
    query.bindValue(QStringLiteral(":customer_debit"), amount);
    query.bindValue(QStringLiteral(":cash_credit"), amount);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Ledger balance update failed"));
        return LedgerBalanceUpdateOutcome::UpdateFailed;
    }

    return LedgerBalanceUpdateOutcome::Updated;
}

LedgerBalanceUpdateOutcome JournalRepository::applyWithdrawalLedgerDeltasWithFee(
    qint64 settlementLedgerAccountId,
    qint64 customerLedgerAccountId,
    qint64 revenueLedgerAccountId,
    const QString& principal,
    const QString& fee,
    OperationError* error)
{
    QSqlQuery query(db);

    const QString sql =
        "WITH deltas AS ( "
        "  SELECT ledger_account_id, "
        "         SUM(debit_delta) AS debit_delta, "
        "         SUM(credit_delta) AS credit_delta "
        "  FROM (VALUES "
        "    (CAST(:customer_ledger AS BIGINT), "
        "     (CAST(:customer_principal AS NUMERIC) + CAST(:customer_fee AS NUMERIC)), "
        "     CAST(0 AS NUMERIC)), "
        "    (CAST(:settlement_ledger AS BIGINT), "
        "     CAST(0 AS NUMERIC), CAST(:settlement_principal AS NUMERIC)), "
        "    (CAST(:revenue_ledger AS BIGINT), "
        "     CAST(0 AS NUMERIC), CAST(:revenue_fee AS NUMERIC)) "
        "  ) AS v(ledger_account_id, debit_delta, credit_delta) "
        "  GROUP BY ledger_account_id "
        ") "
        "INSERT INTO ledger_account_balance "
        " (ledger_account_id, debit_total, credit_total, balance, updated_at) "
        "SELECT ledger_account_id, debit_delta, credit_delta, "
        "       debit_delta - credit_delta, CURRENT_TIMESTAMP "
        "FROM deltas "
        "WHERE TRUE "
        "ORDER BY ledger_account_id "
        "ON CONFLICT (ledger_account_id) DO UPDATE SET "
        " debit_total = ledger_account_balance.debit_total + EXCLUDED.debit_total, "
        " credit_total = ledger_account_balance.credit_total + EXCLUDED.credit_total, "
        " balance = ledger_account_balance.balance + EXCLUDED.balance, "
        " updated_at = CURRENT_TIMESTAMP";

    if (!query.prepare(sql))
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Ledger balance update could not be prepared"));
        return LedgerBalanceUpdateOutcome::PrepareFailed;
    }

    query.bindValue(
        QStringLiteral(":customer_ledger"), customerLedgerAccountId);
    query.bindValue(
        QStringLiteral(":settlement_ledger"), settlementLedgerAccountId);
    query.bindValue(
        QStringLiteral(":revenue_ledger"), revenueLedgerAccountId);
    query.bindValue(QStringLiteral(":customer_principal"), principal);
    query.bindValue(QStringLiteral(":customer_fee"), fee);
    query.bindValue(QStringLiteral(":settlement_principal"), principal);
    query.bindValue(QStringLiteral(":revenue_fee"), fee);

    if (!query.exec())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Ledger balance update failed"));
        return LedgerBalanceUpdateOutcome::UpdateFailed;
    }

    return LedgerBalanceUpdateOutcome::Updated;
}

JournalPostResult JournalRepository::postIfBalanced(qint64 journalId)
{
    JournalPostResult result;

    QSqlQuery query(db);
    query.prepare(
        QStringLiteral(
            "UPDATE journal j SET "
            " status = 'POSTED', updated_at = CURRENT_TIMESTAMP "
            "WHERE j.id = :journal_id AND j.status = 'DRAFT' "
            "AND (SELECT COUNT(*) FROM journal_entry je "
            "     WHERE je.journal_id = j.id) = 2 "
            "AND (SELECT COALESCE(SUM(je.debit_amount), 0) "
            "     FROM journal_entry je WHERE je.journal_id = j.id) "
            "  = (SELECT COALESCE(SUM(je.credit_amount), 0) "
            "     FROM journal_entry je WHERE je.journal_id = j.id)"));

    query.bindValue(QStringLiteral(":journal_id"), journalId);

    if (!query.exec())
    {
        result.status = JournalPostResult::Status::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message = QStringLiteral("Journal could not be posted");
        return result;
    }

    if (query.numRowsAffected() != 1)
    {
        result.status = JournalPostResult::Status::NotPosted;
        result.error.code = PersistenceErrorCode::InvalidState;
        result.error.message =
            QStringLiteral("Journal is unbalanced or could not be posted");
        return result;
    }

    result.status = JournalPostResult::Status::Posted;
    return result;
}
