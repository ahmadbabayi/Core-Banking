#ifndef RECONCILIATIONJSONPARSER_H
#define RECONCILIATIONJSONPARSER_H

#include "../../application/contracts/ireconciliationrepository.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QtGlobal>

// Strict parsing of the JSON snapshot produced by the reconciliation SQL.
//
// Every BIGINT identifier is emitted by SQL as text and parsed with
// QString::toLongLong, so no identifier ever passes through a floating-point
// type. A missing key is rejected; an explicit JSON null is accepted only for
// the nullable fields (journal_entry.account_id and
// transaction.reverses_transaction_id). An empty child array is valid data.
namespace reconciliation_json
{

inline bool isAsciiDigit(QChar c)
{
    return c >= QLatin1Char('0') && c <= QLatin1Char('9');
}

// PostgreSQL numeric::text never uses exponents or whitespace. Accept an
// optional leading '-', ASCII digits only, and at most one '.'. When a '.'
// is present, at least one digit must follow it.
inline bool isValidDecimalText(const QString& text)
{
    if (text.isEmpty())
        return false;

    int index = 0;
    if (text.at(0) == QLatin1Char('-'))
    {
        ++index;
        if (index >= text.size())
            return false;
    }

    if (index >= text.size() || !isAsciiDigit(text.at(index)))
        return false;

    bool sawDot = false;
    bool sawFractionDigit = false;
    for (; index < text.size(); ++index)
    {
        const QChar c = text.at(index);
        if (isAsciiDigit(c))
        {
            if (sawDot)
                sawFractionDigit = true;
            continue;
        }
        if (c == QLatin1Char('.') && !sawDot)
        {
            sawDot = true;
            continue;
        }
        return false;
    }

    return !sawDot || sawFractionDigit;
}

inline bool readText(
    const QJsonObject& object, const char* key, QString* out)
{
    const QJsonValue value = object.value(QLatin1String(key));
    if (!value.isString())
        return false;

    *out = value.toString();
    return true;
}

inline bool readRequiredId(
    const QJsonObject& object, const char* key, qint64* out)
{
    const QJsonValue value = object.value(QLatin1String(key));
    if (!value.isString())
        return false;

    bool ok = false;
    const qint64 parsed = value.toString().toLongLong(&ok);
    if (!ok || parsed <= 0)
        return false;

    *out = parsed;
    return true;
}

inline bool readNullableId(
    const QJsonObject& object, const char* key, qint64* out)
{
    const QJsonValue value = object.value(QLatin1String(key));
    if (value.isUndefined())
        return false;
    if (value.isNull())
    {
        *out = 0;
        return true;
    }
    if (!value.isString())
        return false;

    bool ok = false;
    const qint64 parsed = value.toString().toLongLong(&ok);
    if (!ok || parsed <= 0)
        return false;

    *out = parsed;
    return true;
}

inline bool readSequence(
    const QJsonObject& object, const char* key, int* out)
{
    const QJsonValue value = object.value(QLatin1String(key));
    if (!value.isString())
        return false;

    bool ok = false;
    const int parsed = value.toString().toInt(&ok);
    if (!ok || parsed <= 0)
        return false;

    *out = parsed;
    return true;
}

inline bool parseTransaction(
    const QJsonObject& object, ReconciliationTransactionRow* out)
{
    ReconciliationTransactionRow row;
    if (!readRequiredId(object, "id", &row.id))
        return false;
    if (!readText(object, "transaction_type", &row.type))
        return false;
    if (!readText(object, "status", &row.status))
        return false;
    if (!readText(object, "amount_text", &row.amount))
        return false;
    if (!isValidDecimalText(row.amount))
        return false;
    if (!readRequiredId(object, "currency_id", &row.currencyId))
        return false;
    if (!readNullableId(
            object, "reverses_transaction_id", &row.reversesTransactionId))
        return false;

    *out = row;
    return true;
}

inline bool parseEntries(
    const QJsonArray& array, QList<ReconciliationEntryRow>* out)
{
    QList<ReconciliationEntryRow> rows;
    for (const QJsonValue& value : array)
    {
        if (!value.isObject())
            return false;
        const QJsonObject object = value.toObject();

        ReconciliationEntryRow row;
        if (!readRequiredId(object, "transaction_id", &row.transactionId))
            return false;
        if (!readRequiredId(object, "account_id", &row.accountId))
            return false;
        if (!readText(object, "entry_type", &row.entryType))
            return false;
        if (!readText(object, "amount_text", &row.amount))
            return false;
        if (!isValidDecimalText(row.amount))
            return false;
        if (!readRequiredId(object, "currency_id", &row.currencyId))
            return false;
        if (!readSequence(object, "sequence_no", &row.sequenceNo))
            return false;

        rows.append(row);
    }

    *out = rows;
    return true;
}

inline bool parseFees(
    const QJsonArray& array, QList<ReconciliationFeeRow>* out)
{
    QList<ReconciliationFeeRow> rows;
    for (const QJsonValue& value : array)
    {
        if (!value.isObject())
            return false;
        const QJsonObject object = value.toObject();

        ReconciliationFeeRow row;
        if (!readRequiredId(object, "transaction_id", &row.transactionId))
            return false;
        if (!readText(object, "fee_type", &row.feeType))
            return false;
        if (!readText(object, "amount_text", &row.amount))
            return false;
        if (!isValidDecimalText(row.amount))
            return false;
        if (!readRequiredId(object, "currency_id", &row.currencyId))
            return false;
        if (!readRequiredId(
                object, "ledger_account_id", &row.ledgerAccountId))
            return false;

        rows.append(row);
    }

    *out = rows;
    return true;
}

inline bool parseJournals(
    const QJsonArray& array, QList<ReconciliationJournalRow>* out)
{
    QList<ReconciliationJournalRow> rows;
    for (const QJsonValue& value : array)
    {
        if (!value.isObject())
            return false;
        const QJsonObject object = value.toObject();

        ReconciliationJournalRow row;
        if (!readRequiredId(object, "id", &row.id))
            return false;
        if (!readRequiredId(object, "transaction_id", &row.transactionId))
            return false;
        if (!readText(object, "status", &row.status))
            return false;

        rows.append(row);
    }

    *out = rows;
    return true;
}

inline bool parseJournalLines(
    const QJsonArray& array, QList<ReconciliationJournalLineRow>* out)
{
    QList<ReconciliationJournalLineRow> rows;
    for (const QJsonValue& value : array)
    {
        if (!value.isObject())
            return false;
        const QJsonObject object = value.toObject();

        ReconciliationJournalLineRow row;
        if (!readRequiredId(object, "journal_id", &row.journalId))
            return false;
        if (!readSequence(object, "sequence_no", &row.sequenceNo))
            return false;
        if (!readRequiredId(
                object, "ledger_account_id", &row.ledgerAccountId))
            return false;
        if (!readNullableId(object, "account_id", &row.accountId))
            return false;
        if (!readRequiredId(object, "currency_id", &row.currencyId))
            return false;
        if (!readText(object, "debit_text", &row.debitAmount))
            return false;
        if (!isValidDecimalText(row.debitAmount))
            return false;
        if (!readText(object, "credit_text", &row.creditAmount))
            return false;
        if (!isValidDecimalText(row.creditAmount))
            return false;

        rows.append(row);
    }

    *out = rows;
    return true;
}

inline bool parseLinkedReversals(
    const QJsonArray& array, QList<ReconciliationLinkedReversalRow>* out)
{
    QList<ReconciliationLinkedReversalRow> rows;
    for (const QJsonValue& value : array)
    {
        if (!value.isObject())
            return false;
        const QJsonObject object = value.toObject();

        ReconciliationLinkedReversalRow row;
        if (!readRequiredId(object, "id", &row.id))
            return false;
        if (!readText(object, "status", &row.status))
            return false;

        rows.append(row);
    }

    *out = rows;
    return true;
}

} // namespace reconciliation_json

#endif // RECONCILIATIONJSONPARSER_H
