#include "reconciliationrepository.h"
#include "reconciliationjsonparser.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace
{

const char* const kSnapshotSql =
    "WITH target_tx AS ( "
    "  SELECT id, transaction_type, status, "
    "         amount::text AS amount_text, currency_id, "
    "         reverses_transaction_id "
    "  FROM transaction "
    "  WHERE id = :transaction_id "
    "), "
    "original_tx AS ( "
    "  SELECT t.id, t.transaction_type, t.status, "
    "         t.amount::text AS amount_text, t.currency_id, "
    "         t.reverses_transaction_id "
    "  FROM transaction t "
    "  JOIN target_tx ON t.id = target_tx.reverses_transaction_id "
    "), "
    "target_journals AS ( "
    "  SELECT j.id, j.transaction_id, j.status "
    "  FROM journal j JOIN target_tx ON j.transaction_id = target_tx.id "
    "), "
    "original_journals AS ( "
    "  SELECT j.id, j.transaction_id, j.status "
    "  FROM journal j JOIN original_tx ON j.transaction_id = original_tx.id "
    "), "
    "target_entries AS ( "
    "  SELECT e.transaction_id, e.account_id, e.entry_type, "
    "         e.amount::text AS amount_text, e.currency_id, e.sequence_no "
    "  FROM transaction_entry e JOIN target_tx ON e.transaction_id = target_tx.id "
    "), "
    "original_entries AS ( "
    "  SELECT e.transaction_id, e.account_id, e.entry_type, "
    "         e.amount::text AS amount_text, e.currency_id, e.sequence_no "
    "  FROM transaction_entry e JOIN original_tx ON e.transaction_id = original_tx.id "
    "), "
    "target_fees AS ( "
    "  SELECT f.transaction_id, f.fee_type, f.amount::text AS amount_text, "
    "         f.currency_id, f.ledger_account_id "
    "  FROM transaction_fee f JOIN target_tx ON f.transaction_id = target_tx.id "
    "), "
    "original_fees AS ( "
    "  SELECT f.transaction_id, f.fee_type, f.amount::text AS amount_text, "
    "         f.currency_id, f.ledger_account_id "
    "  FROM transaction_fee f JOIN original_tx ON f.transaction_id = original_tx.id "
    "), "
    "target_lines AS ( "
    "  SELECT je.journal_id, je.sequence_no, je.ledger_account_id, "
    "         je.account_id, je.currency_id, "
    "         je.debit_amount::text AS debit_text, "
    "         je.credit_amount::text AS credit_text "
    "  FROM journal_entry je "
    "  JOIN target_journals tj ON je.journal_id = tj.id "
    "), "
    "original_lines AS ( "
    "  SELECT je.journal_id, je.sequence_no, je.ledger_account_id, "
    "         je.account_id, je.currency_id, "
    "         je.debit_amount::text AS debit_text, "
    "         je.credit_amount::text AS credit_text "
    "  FROM journal_entry je "
    "  JOIN original_journals oj ON je.journal_id = oj.id "
    "), "
    "linked_reversals AS ( "
    "  SELECT r.id, r.status "
    "  FROM transaction r "
    "  JOIN target_tx ON r.reverses_transaction_id = target_tx.id "
    "  WHERE r.transaction_type = 'REVERSAL' "
    ") "
    "SELECT "
    "  (SELECT row_to_json(t) FROM ( "
    "     SELECT id::text AS id, transaction_type, status, "
    "            amount_text, currency_id::text AS currency_id, "
    "            reverses_transaction_id::text AS reverses_transaction_id "
    "     FROM target_tx) t) AS target_json, "
    "  (SELECT row_to_json(o) FROM ( "
    "     SELECT id::text AS id, transaction_type, status, "
    "            amount_text, currency_id::text AS currency_id, "
    "            reverses_transaction_id::text AS reverses_transaction_id "
    "     FROM original_tx) o) AS original_json, "
    "  (SELECT COALESCE(json_agg(row_to_json(e)), '[]'::json) FROM ( "
    "     SELECT transaction_id::text AS transaction_id, "
    "            account_id::text AS account_id, entry_type, amount_text, "
    "            currency_id::text AS currency_id, "
    "            sequence_no::text AS sequence_no "
    "     FROM target_entries) e) AS target_entries_json, "
    "  (SELECT COALESCE(json_agg(row_to_json(e)), '[]'::json) FROM ( "
    "     SELECT transaction_id::text AS transaction_id, "
    "            account_id::text AS account_id, entry_type, amount_text, "
    "            currency_id::text AS currency_id, "
    "            sequence_no::text AS sequence_no "
    "     FROM original_entries) e) AS original_entries_json, "
    "  (SELECT COALESCE(json_agg(row_to_json(f)), '[]'::json) FROM ( "
    "     SELECT transaction_id::text AS transaction_id, fee_type, amount_text, "
    "            currency_id::text AS currency_id, "
    "            ledger_account_id::text AS ledger_account_id "
    "     FROM target_fees) f) AS target_fees_json, "
    "  (SELECT COALESCE(json_agg(row_to_json(f)), '[]'::json) FROM ( "
    "     SELECT transaction_id::text AS transaction_id, fee_type, amount_text, "
    "            currency_id::text AS currency_id, "
    "            ledger_account_id::text AS ledger_account_id "
    "     FROM original_fees) f) AS original_fees_json, "
    "  (SELECT COALESCE(json_agg(row_to_json(j)), '[]'::json) FROM ( "
    "     SELECT id::text AS id, transaction_id::text AS transaction_id, status "
    "     FROM target_journals) j) AS target_journals_json, "
    "  (SELECT COALESCE(json_agg(row_to_json(j)), '[]'::json) FROM ( "
    "     SELECT id::text AS id, transaction_id::text AS transaction_id, status "
    "     FROM original_journals) j) AS original_journals_json, "
    "  (SELECT COALESCE(json_agg(row_to_json(l)), '[]'::json) FROM ( "
    "     SELECT journal_id::text AS journal_id, "
    "            sequence_no::text AS sequence_no, "
    "            ledger_account_id::text AS ledger_account_id, "
    "            account_id::text AS account_id, "
    "            currency_id::text AS currency_id, "
    "            debit_text, credit_text "
    "     FROM target_lines) l) AS target_lines_json, "
    "  (SELECT COALESCE(json_agg(row_to_json(l)), '[]'::json) FROM ( "
    "     SELECT journal_id::text AS journal_id, "
    "            sequence_no::text AS sequence_no, "
    "            ledger_account_id::text AS ledger_account_id, "
    "            account_id::text AS account_id, "
    "            currency_id::text AS currency_id, "
    "            debit_text, credit_text "
    "     FROM original_lines) l) AS original_lines_json, "
    "  (SELECT COALESCE(json_agg(row_to_json(r)), '[]'::json) FROM ( "
    "     SELECT id::text AS id, status FROM linked_reversals) r) "
    "   AS linked_reversals_json";

bool parseArray(const QVariant& value, QJsonArray* out)
{
    QJsonParseError error;
    const QJsonDocument document =
        QJsonDocument::fromJson(value.toString().toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !document.isArray())
        return false;
    *out = document.array();
    return true;
}

ReconciliationSnapshotResult failedResult()
{
    ReconciliationSnapshotResult result;
    result.status = ReconciliationSnapshotResult::Status::Failed;
    result.error.code = PersistenceErrorCode::QueryFailed;
    result.error.message =
        QStringLiteral("Reconciliation snapshot could not be read");
    return result;
}

} // namespace

ReconciliationRepository::ReconciliationRepository(
    const QSqlDatabase& database)
    : db(database)
{
}

ReconciliationSnapshotResult ReconciliationRepository::readSnapshot(
    qint64 transactionId)
{
    QSqlQuery query(db);
    if (!query.prepare(QString::fromUtf8(kSnapshotSql)))
        return failedResult();

    query.bindValue(QStringLiteral(":transaction_id"), transactionId);

    if (!query.exec() || !query.next())
        return failedResult();

    const QVariant targetValue = query.value(0);
    if (targetValue.isNull())
    {
        ReconciliationSnapshotResult result;
        result.status = ReconciliationSnapshotResult::Status::NotFound;
        return result;
    }

    QJsonParseError targetError;
    const QJsonDocument targetDocument =
        QJsonDocument::fromJson(targetValue.toString().toUtf8(), &targetError);
    if (targetError.error != QJsonParseError::NoError ||
        !targetDocument.isObject())
        return failedResult();

    ReconciliationSnapshot snapshot;
    if (!reconciliation_json::parseTransaction(
            targetDocument.object(), &snapshot.target))
        return failedResult();

    const QVariant originalValue = query.value(1);
    if (!originalValue.isNull())
    {
        QJsonParseError originalError;
        const QJsonDocument originalDocument = QJsonDocument::fromJson(
            originalValue.toString().toUtf8(), &originalError);
        if (originalError.error != QJsonParseError::NoError ||
            !originalDocument.isObject())
            return failedResult();
        if (!reconciliation_json::parseTransaction(
                originalDocument.object(), &snapshot.original))
            return failedResult();
        snapshot.hasOriginal = true;
    }

    QJsonArray array;
    if (!parseArray(query.value(2), &array) ||
        !reconciliation_json::parseEntries(array, &snapshot.targetEntries))
        return failedResult();

    if (!parseArray(query.value(3), &array) ||
        !reconciliation_json::parseEntries(array, &snapshot.originalEntries))
        return failedResult();

    if (!parseArray(query.value(4), &array) ||
        !reconciliation_json::parseFees(array, &snapshot.targetFees))
        return failedResult();

    if (!parseArray(query.value(5), &array) ||
        !reconciliation_json::parseFees(array, &snapshot.originalFees))
        return failedResult();

    if (!parseArray(query.value(6), &array) ||
        !reconciliation_json::parseJournals(array, &snapshot.targetJournals))
        return failedResult();

    if (!parseArray(query.value(7), &array) ||
        !reconciliation_json::parseJournals(array, &snapshot.originalJournals))
        return failedResult();

    if (!parseArray(query.value(8), &array) ||
        !reconciliation_json::parseJournalLines(
            array, &snapshot.targetJournalLines))
        return failedResult();

    if (!parseArray(query.value(9), &array) ||
        !reconciliation_json::parseJournalLines(
            array, &snapshot.originalJournalLines))
        return failedResult();

    if (!parseArray(query.value(10), &array) ||
        !reconciliation_json::parseLinkedReversals(
            array, &snapshot.linkedReversals))
        return failedResult();

    ReconciliationSnapshotResult result;
    result.status = ReconciliationSnapshotResult::Status::Found;
    result.snapshot = snapshot;
    return result;
}
