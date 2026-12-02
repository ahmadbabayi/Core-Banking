#include "reconciliationservice.h"

#include <QVector>

#include <algorithm>

namespace
{

// --- exact decimal helpers -------------------------------------------------
// Amounts arrive as PostgreSQL NUMERIC text. They are compared and added as
// decimal strings so no value ever passes through a float or a fixed-width
// scaled integer.

QString stripLeadingSign(const QString& raw)
{
    QString s = raw.trimmed();
    if (s.startsWith(QLatin1Char('+')))
        s = s.mid(1);
    return s;
}

// Canonical form: no leading zeros in the integer part, no trailing zeros in
// the fractional part, no "-0".
QString normalizeDecimal(const QString& raw)
{
    QString s = stripLeadingSign(raw);
    bool negative = false;
    if (s.startsWith(QLatin1Char('-')))
    {
        negative = true;
        s = s.mid(1);
    }

    const int dot = s.indexOf(QLatin1Char('.'));
    QString integerPart = dot < 0 ? s : s.left(dot);
    QString fractionPart = dot < 0 ? QString() : s.mid(dot + 1);

    int firstNonZero = 0;
    while (firstNonZero + 1 < integerPart.size() &&
           integerPart.at(firstNonZero) == QLatin1Char('0'))
        ++firstNonZero;
    integerPart = integerPart.mid(firstNonZero);
    if (integerPart.isEmpty())
        integerPart = QStringLiteral("0");

    int fractionEnd = fractionPart.size();
    while (fractionEnd > 0 &&
           fractionPart.at(fractionEnd - 1) == QLatin1Char('0'))
        --fractionEnd;
    fractionPart = fractionPart.left(fractionEnd);

    QString result = fractionPart.isEmpty()
        ? integerPart
        : integerPart + QLatin1Char('.') + fractionPart;

    if (negative && result != QStringLiteral("0"))
        result.prepend(QLatin1Char('-'));

    return result;
}

bool decimalEquals(const QString& a, const QString& b)
{
    return normalizeDecimal(a) == normalizeDecimal(b);
}

QString addDigits(const QString& a, const QString& b)
{
    int i = a.size() - 1;
    int j = b.size() - 1;
    int carry = 0;
    QString result;

    while (i >= 0 || j >= 0 || carry != 0)
    {
        int sum = carry;
        if (i >= 0)
            sum += a.at(i--).digitValue();
        if (j >= 0)
            sum += b.at(j--).digitValue();
        carry = sum / 10;
        result.prepend(
            QChar(static_cast<ushort>(QLatin1Char('0').unicode() +
                                      (sum % 10))));
    }

    return result;
}

// Adds two non-negative decimal strings exactly.
QString decimalAdd(const QString& a, const QString& b)
{
    const QString left = stripLeadingSign(a);
    const QString right = stripLeadingSign(b);

    const int leftDot = left.indexOf(QLatin1Char('.'));
    const int rightDot = right.indexOf(QLatin1Char('.'));

    QString leftInteger = leftDot < 0 ? left : left.left(leftDot);
    QString leftFraction = leftDot < 0 ? QString() : left.mid(leftDot + 1);
    QString rightInteger = rightDot < 0 ? right : right.left(rightDot);
    QString rightFraction = rightDot < 0 ? QString() : right.mid(rightDot + 1);

    if (leftInteger.isEmpty())
        leftInteger = QStringLiteral("0");
    if (rightInteger.isEmpty())
        rightInteger = QStringLiteral("0");

    const int scale = qMax(leftFraction.size(), rightFraction.size());
    leftFraction = leftFraction.leftJustified(scale, QLatin1Char('0'), true);
    rightFraction = rightFraction.leftJustified(scale, QLatin1Char('0'), true);

    QString sumInteger = addDigits(leftInteger, rightInteger);
    QString sumFraction = addDigits(leftFraction, rightFraction);

    if (sumFraction.size() > scale)
    {
        const QString carry = sumFraction.left(sumFraction.size() - scale);
        sumFraction = sumFraction.mid(sumFraction.size() - scale);
        sumInteger = addDigits(sumInteger, carry);
    }

    const QString combined = sumFraction.isEmpty()
        ? sumInteger
        : sumInteger + QLatin1Char('.') + sumFraction;

    return normalizeDecimal(combined);
}

// --- rule helpers ----------------------------------------------------------

void addDiscrepancy(
    ReconciliationResult& result,
    const QString& code,
    qint64 transactionId,
    qint64 journalId = 0,
    int sequenceNo = 0)
{
    ReconciliationDiscrepancy discrepancy;
    discrepancy.code = code;
    discrepancy.transactionId = transactionId;
    discrepancy.journalId = journalId;
    discrepancy.sequenceNo = sequenceNo;
    result.discrepancies.append(discrepancy);
}

bool isKnownStatus(const QString& status)
{
    return status == QStringLiteral("INITIATED") ||
           status == QStringLiteral("PROCESSING") ||
           status == QStringLiteral("COMPLETED") ||
           status == QStringLiteral("REJECTED") ||
           status == QStringLiteral("FAILED") ||
           status == QStringLiteral("CANCELLED") ||
           status == QStringLiteral("REVERSED");
}

bool isEffective(const QString& type, const QString& status)
{
    if (status == QStringLiteral("COMPLETED"))
        return true;

    if (status == QStringLiteral("REVERSED"))
        return type == QStringLiteral("DEPOSIT") ||
               type == QStringLiteral("WITHDRAWAL");

    return false;
}

const ReconciliationEntryRow* findEntry(
    const QList<ReconciliationEntryRow>& entries,
    const QString& entryType,
    int sequenceNo)
{
    for (const ReconciliationEntryRow& entry : entries)
    {
        if (entry.entryType == entryType && entry.sequenceNo == sequenceNo)
            return &entry;
    }
    return nullptr;
}

const ReconciliationJournalLineRow* findLineBySequence(
    const QList<ReconciliationJournalLineRow>& lines,
    int sequenceNo)
{
    for (const ReconciliationJournalLineRow& line : lines)
    {
        if (line.sequenceNo == sequenceNo)
            return &line;
    }
    return nullptr;
}

struct ExpectedLine
{
    int sequenceNo = 0;
    qint64 ledgerAccountId = -1; // -1 means "do not check ledger identity"
    qint64 accountId = 0;        // 0 means SQL NULL expected
    QString debit;               // exact decimal text
    QString credit;              // exact decimal text
};

void checkEntryCount(
    ReconciliationResult& result,
    const ReconciliationSnapshot& snapshot,
    int expectedCount)
{
    const int actual = snapshot.targetEntries.size();
    if (actual < expectedCount)
        addDiscrepancy(result, QStringLiteral("MISSING_TRANSACTION_ENTRY"),
                       snapshot.target.id);
    else if (actual > expectedCount)
        addDiscrepancy(result, QStringLiteral("UNEXPECTED_TRANSACTION_ENTRY"),
                       snapshot.target.id);
}

void checkEntries(
    ReconciliationResult& result,
    const ReconciliationSnapshot& snapshot,
    bool hasFee,
    const ReconciliationFeeRow& fee)
{
    const ReconciliationTransactionRow& tx = snapshot.target;
    const QList<ReconciliationEntryRow>& entries = snapshot.targetEntries;

    if (tx.type == QStringLiteral("DEPOSIT"))
    {
        checkEntryCount(result, snapshot, 1);
        if (!entries.isEmpty())
        {
            const ReconciliationEntryRow& entry = entries.at(0);
            if (entry.entryType != QStringLiteral("DESTINATION") ||
                entry.sequenceNo != 1)
                addDiscrepancy(result, QStringLiteral("ENTRY_SHAPE_MISMATCH"),
                               tx.id);
            if (!decimalEquals(entry.amount, tx.amount))
                addDiscrepancy(result, QStringLiteral("ENTRY_AMOUNT_MISMATCH"),
                               tx.id);
            if (entry.currencyId != tx.currencyId)
                addDiscrepancy(result, QStringLiteral("ENTRY_CURRENCY_MISMATCH"),
                               tx.id);
        }
        return;
    }

    if (tx.type == QStringLiteral("WITHDRAWAL"))
    {
        checkEntryCount(result, snapshot, 1);
        if (!entries.isEmpty())
        {
            const ReconciliationEntryRow& entry = entries.at(0);
            if (entry.entryType != QStringLiteral("SOURCE") ||
                entry.sequenceNo != 1)
                addDiscrepancy(result, QStringLiteral("ENTRY_SHAPE_MISMATCH"),
                               tx.id);

            const QString expectedAmount = hasFee
                ? decimalAdd(tx.amount, fee.amount)
                : tx.amount;
            if (!decimalEquals(entry.amount, expectedAmount))
                addDiscrepancy(result, QStringLiteral("ENTRY_AMOUNT_MISMATCH"),
                               tx.id);
            if (entry.currencyId != tx.currencyId)
                addDiscrepancy(result, QStringLiteral("ENTRY_CURRENCY_MISMATCH"),
                               tx.id);
        }
        return;
    }

    if (tx.type == QStringLiteral("TRANSFER"))
    {
        checkEntryCount(result, snapshot, 2);
        const ReconciliationEntryRow* source =
            findEntry(entries, QStringLiteral("SOURCE"), 1);
        const ReconciliationEntryRow* destination =
            findEntry(entries, QStringLiteral("DESTINATION"), 2);

        if (source == nullptr || destination == nullptr)
        {
            addDiscrepancy(result, QStringLiteral("ENTRY_SHAPE_MISMATCH"),
                           tx.id);
        }

        if (source != nullptr)
        {
            if (!decimalEquals(source->amount, tx.amount))
                addDiscrepancy(result, QStringLiteral("ENTRY_AMOUNT_MISMATCH"),
                               tx.id);
            if (source->currencyId != tx.currencyId)
                addDiscrepancy(result, QStringLiteral("ENTRY_CURRENCY_MISMATCH"),
                               tx.id);
        }

        if (destination != nullptr)
        {
            if (!decimalEquals(destination->amount, tx.amount))
                addDiscrepancy(result, QStringLiteral("ENTRY_AMOUNT_MISMATCH"),
                               tx.id);
            if (destination->currencyId != tx.currencyId)
                addDiscrepancy(result, QStringLiteral("ENTRY_CURRENCY_MISMATCH"),
                               tx.id);
        }
        return;
    }

    if (tx.type == QStringLiteral("REVERSAL"))
    {
        checkEntryCount(result, snapshot, 1);
        if (entries.isEmpty())
            return;

        const ReconciliationEntryRow& entry = entries.at(0);
        if (entry.sequenceNo != 1)
            addDiscrepancy(result, QStringLiteral("ENTRY_SHAPE_MISMATCH"),
                           tx.id);
        if (entry.currencyId != tx.currencyId)
            addDiscrepancy(result, QStringLiteral("ENTRY_CURRENCY_MISMATCH"),
                           tx.id);

        if (!snapshot.hasOriginal)
            return;

        const ReconciliationTransactionRow& original = snapshot.original;
        if (original.type != QStringLiteral("DEPOSIT") &&
            original.type != QStringLiteral("WITHDRAWAL"))
            return;

        const QString expectedType = original.type == QStringLiteral("WITHDRAWAL")
            ? QStringLiteral("DESTINATION")
            : QStringLiteral("SOURCE");
        if (entry.entryType != expectedType)
            addDiscrepancy(result, QStringLiteral("ENTRY_SHAPE_MISMATCH"),
                           tx.id);
        if (!decimalEquals(entry.amount, original.amount))
            addDiscrepancy(result, QStringLiteral("ENTRY_AMOUNT_MISMATCH"),
                           tx.id);

        // The original business entry keeps its own direction: SOURCE for a
        // withdrawal, DESTINATION for a deposit.
        const QString originalEntryType =
            original.type == QStringLiteral("WITHDRAWAL")
                ? QStringLiteral("SOURCE")
                : QStringLiteral("DESTINATION");
        const ReconciliationEntryRow* originalEntry = findEntry(
            snapshot.originalEntries, originalEntryType, 1);
        if (originalEntry == nullptr)
        {
            // The reversal entry can only be linked to the original customer
            // account through the original entry. Its absence is a posting
            // discrepancy, not a parser failure.
            addDiscrepancy(
                result,
                QStringLiteral("REVERSAL_ORIGINAL_ENTRY_MISSING"),
                tx.id);
        }
        else if (entry.accountId != originalEntry->accountId)
        {
            addDiscrepancy(result, QStringLiteral("ENTRY_ACCOUNT_MISMATCH"),
                           tx.id);
        }
    }
}

void checkJournalLines(
    ReconciliationResult& result,
    const ReconciliationSnapshot& snapshot,
    bool hasFee,
    const ReconciliationFeeRow& fee)
{
    const ReconciliationTransactionRow& tx = snapshot.target;
    const QList<ReconciliationJournalLineRow>& lines =
        snapshot.targetJournalLines;

    QString debitTotal = QStringLiteral("0");
    QString creditTotal = QStringLiteral("0");
    for (const ReconciliationJournalLineRow& line : lines)
    {
        debitTotal = decimalAdd(debitTotal, line.debitAmount);
        creditTotal = decimalAdd(creditTotal, line.creditAmount);
        if (line.currencyId != tx.currencyId)
            addDiscrepancy(result, QStringLiteral("JOURNAL_CURRENCY_MISMATCH"),
                           tx.id, line.journalId, line.sequenceNo);
    }

    if (!decimalEquals(debitTotal, creditTotal))
        addDiscrepancy(result, QStringLiteral("JOURNAL_UNBALANCED"), tx.id);

    // Reversal line shape is checked as a swapped multiset in checkReversal.
    if (tx.type == QStringLiteral("REVERSAL"))
        return;

    QList<ExpectedLine> expected;

    if (tx.type == QStringLiteral("DEPOSIT") &&
        !snapshot.targetEntries.isEmpty())
    {
        const ReconciliationEntryRow& entry = snapshot.targetEntries.at(0);
        expected.append({1, -1, 0, tx.amount, QStringLiteral("0")});
        expected.append({2, -1, entry.accountId, QStringLiteral("0"),
                         tx.amount});
    }
    else if (tx.type == QStringLiteral("WITHDRAWAL") &&
             !snapshot.targetEntries.isEmpty())
    {
        const ReconciliationEntryRow& entry = snapshot.targetEntries.at(0);
        const QString customerAmount = hasFee
            ? decimalAdd(tx.amount, fee.amount)
            : tx.amount;
        expected.append({1, -1, entry.accountId, customerAmount,
                         QStringLiteral("0")});
        expected.append({2, -1, 0, QStringLiteral("0"), tx.amount});
        if (hasFee)
        {
            expected.append({3, fee.ledgerAccountId, 0, QStringLiteral("0"),
                             fee.amount});
        }
    }
    else if (tx.type == QStringLiteral("TRANSFER"))
    {
        const ReconciliationEntryRow* source =
            findEntry(snapshot.targetEntries, QStringLiteral("SOURCE"), 1);
        const ReconciliationEntryRow* destination =
            findEntry(snapshot.targetEntries, QStringLiteral("DESTINATION"), 2);
        if (source != nullptr && destination != nullptr)
        {
            expected.append({1, -1, source->accountId, tx.amount,
                             QStringLiteral("0")});
            expected.append({2, -1, destination->accountId,
                             QStringLiteral("0"), tx.amount});
        }
    }

    if (expected.isEmpty())
        return;

    if (lines.size() != expected.size())
        addDiscrepancy(result, QStringLiteral("JOURNAL_LINE_COUNT_MISMATCH"),
                       tx.id);

    for (const ExpectedLine& expectedLine : expected)
    {
        const ReconciliationJournalLineRow* actual =
            findLineBySequence(lines, expectedLine.sequenceNo);
        if (actual == nullptr)
        {
            addDiscrepancy(result, QStringLiteral("JOURNAL_DIRECTION_MISMATCH"),
                           tx.id, 0, expectedLine.sequenceNo);
            continue;
        }

        if (actual->accountId != expectedLine.accountId)
            addDiscrepancy(result,
                           QStringLiteral("JOURNAL_ACCOUNT_LINK_MISMATCH"),
                           tx.id, actual->journalId, actual->sequenceNo);

        if (expectedLine.ledgerAccountId >= 0 &&
            actual->ledgerAccountId != expectedLine.ledgerAccountId)
            addDiscrepancy(result, QStringLiteral("FEE_LEDGER_MISMATCH"),
                           tx.id, actual->journalId, actual->sequenceNo);

        const bool expectedIsDebit =
            !decimalEquals(expectedLine.debit, QStringLiteral("0"));
        const bool actualIsDebit =
            !decimalEquals(actual->debitAmount, QStringLiteral("0"));

        if (expectedIsDebit != actualIsDebit)
        {
            addDiscrepancy(result, QStringLiteral("JOURNAL_DIRECTION_MISMATCH"),
                           tx.id, actual->journalId, actual->sequenceNo);
            continue;
        }

        const QString& expectedAmount =
            expectedIsDebit ? expectedLine.debit : expectedLine.credit;
        const QString& actualAmount =
            expectedIsDebit ? actual->debitAmount : actual->creditAmount;

        if (!decimalEquals(actualAmount, expectedAmount))
        {
            // A revenue line is the only expected line carrying a ledger
            // identity from the stored fee row; report its amount under the
            // fee-specific code.
            const QString code = expectedLine.ledgerAccountId >= 0
                ? QStringLiteral("FEE_AMOUNT_MISMATCH")
                : QStringLiteral("JOURNAL_AMOUNT_MISMATCH");
            addDiscrepancy(result, code, tx.id, actual->journalId,
                           actual->sequenceNo);
        }
    }
}

void checkReversal(
    ReconciliationResult& result,
    const ReconciliationSnapshot& snapshot)
{
    const ReconciliationTransactionRow& tx = snapshot.target;

    if (tx.reversesTransactionId <= 0 || !snapshot.hasOriginal)
    {
        addDiscrepancy(result, QStringLiteral("REVERSAL_ORIGINAL_MISSING"),
                       tx.id);
        return;
    }

    const ReconciliationTransactionRow& original = snapshot.original;

    if (original.status != QStringLiteral("REVERSED"))
        addDiscrepancy(result,
                       QStringLiteral("REVERSAL_ORIGINAL_STATUS_INVALID"),
                       tx.id);
    if (!decimalEquals(original.amount, tx.amount))
        addDiscrepancy(result, QStringLiteral("REVERSAL_AMOUNT_MISMATCH"),
                       tx.id);
    if (original.currencyId != tx.currencyId)
        addDiscrepancy(result, QStringLiteral("REVERSAL_CURRENCY_MISMATCH"),
                       tx.id);

    bool originalSingleJournal = false;
    if (snapshot.originalJournals.isEmpty())
    {
        addDiscrepancy(result, QStringLiteral("ORIGINAL_JOURNAL_MISSING"),
                       tx.id);
    }
    else if (snapshot.originalJournals.size() > 1)
    {
        addDiscrepancy(result, QStringLiteral("ORIGINAL_JOURNAL_DUPLICATE"),
                       tx.id);
    }
    else
    {
        originalSingleJournal = true;
        if (snapshot.originalJournals.at(0).status != QStringLiteral("POSTED"))
            addDiscrepancy(result,
                           QStringLiteral("ORIGINAL_JOURNAL_NOT_POSTED"),
                           tx.id, snapshot.originalJournals.at(0).id);
    }

    if (!snapshot.originalFees.isEmpty())
        addDiscrepancy(result,
                       QStringLiteral("REVERSAL_OF_FEE_BEARING_ORIGINAL"),
                       tx.id);

    if (!originalSingleJournal || snapshot.targetJournals.size() != 1)
        return;

    const QList<ReconciliationJournalLineRow>& originalLines =
        snapshot.originalJournalLines;
    const QList<ReconciliationJournalLineRow>& targetLines =
        snapshot.targetJournalLines;

    if (originalLines.size() != targetLines.size())
    {
        addDiscrepancy(result, QStringLiteral("JOURNAL_LINE_COUNT_MISMATCH"),
                       tx.id);
        return;
    }

    QVector<bool> used(targetLines.size(), false);
    for (const ReconciliationJournalLineRow& originalLine : originalLines)
    {
        bool matched = false;
        for (int i = 0; i < targetLines.size(); ++i)
        {
            if (used.at(i))
                continue;

            const ReconciliationJournalLineRow& targetLine = targetLines.at(i);
            if (targetLine.ledgerAccountId == originalLine.ledgerAccountId &&
                targetLine.accountId == originalLine.accountId &&
                targetLine.currencyId == originalLine.currencyId &&
                decimalEquals(targetLine.debitAmount,
                              originalLine.creditAmount) &&
                decimalEquals(targetLine.creditAmount,
                              originalLine.debitAmount))
            {
                used[i] = true;
                matched = true;
                break;
            }
        }

        if (!matched)
        {
            addDiscrepancy(result,
                           QStringLiteral("REVERSAL_LINES_NOT_SWAPPED"),
                           tx.id);
            return;
        }
    }
}

void checkLinkedReversals(
    ReconciliationResult& result,
    const ReconciliationSnapshot& snapshot)
{
    int completed = 0;
    for (const ReconciliationLinkedReversalRow& linked :
         snapshot.linkedReversals)
    {
        if (linked.status == QStringLiteral("COMPLETED"))
            ++completed;
    }

    if (snapshot.linkedReversals.size() > 1 || completed > 1)
    {
        addDiscrepancy(result,
                       QStringLiteral("DUPLICATE_LINKED_REVERSAL"),
                       snapshot.target.id);
    }
    else if (completed == 0)
    {
        addDiscrepancy(result, QStringLiteral("MISSING_LINKED_REVERSAL"),
                       snapshot.target.id);
    }
}

void checkEffective(
    ReconciliationResult& result,
    const ReconciliationSnapshot& snapshot)
{
    const ReconciliationTransactionRow& tx = snapshot.target;

    bool singleJournal = false;
    if (snapshot.targetJournals.isEmpty())
    {
        addDiscrepancy(result, QStringLiteral("MISSING_JOURNAL"), tx.id);
    }
    else if (snapshot.targetJournals.size() > 1)
    {
        addDiscrepancy(result, QStringLiteral("DUPLICATE_JOURNAL"), tx.id);
    }
    else
    {
        singleJournal = true;
        if (snapshot.targetJournals.at(0).status != QStringLiteral("POSTED"))
            addDiscrepancy(result, QStringLiteral("JOURNAL_NOT_POSTED"),
                           tx.id, snapshot.targetJournals.at(0).id);
    }

    bool hasFee = false;
    ReconciliationFeeRow fee;
    if (tx.type == QStringLiteral("WITHDRAWAL"))
    {
        if (snapshot.targetFees.size() > 1)
            addDiscrepancy(result, QStringLiteral("DUPLICATE_FEE"), tx.id);
        if (!snapshot.targetFees.isEmpty())
        {
            hasFee = true;
            fee = snapshot.targetFees.at(0);
            if (fee.currencyId != tx.currencyId)
                addDiscrepancy(result, QStringLiteral("FEE_CURRENCY_MISMATCH"),
                               tx.id);
        }
    }
    else if (!snapshot.targetFees.isEmpty())
    {
        addDiscrepancy(result, QStringLiteral("UNEXPECTED_FEE"), tx.id);
    }

    checkEntries(result, snapshot, hasFee, fee);

    if (singleJournal)
        checkJournalLines(result, snapshot, hasFee, fee);

    if (tx.type == QStringLiteral("REVERSAL") &&
        tx.status == QStringLiteral("COMPLETED"))
        checkReversal(result, snapshot);

    if (tx.status == QStringLiteral("REVERSED"))
        checkLinkedReversals(result, snapshot);
}

void checkNonEffective(
    ReconciliationResult& result,
    const ReconciliationSnapshot& snapshot)
{
    for (const ReconciliationJournalRow& journal : snapshot.targetJournals)
    {
        if (journal.status == QStringLiteral("POSTED"))
        {
            addDiscrepancy(
                result,
                QStringLiteral("UNEXPECTED_POSTED_JOURNAL_ON_NON_EFFECTIVE"),
                snapshot.target.id, journal.id);
            return;
        }
    }
}

bool discrepancyLess(
    const ReconciliationDiscrepancy& left,
    const ReconciliationDiscrepancy& right)
{
    if (left.code != right.code)
        return left.code < right.code;
    if (left.transactionId != right.transactionId)
        return left.transactionId < right.transactionId;
    if (left.journalId != right.journalId)
        return left.journalId < right.journalId;
    return left.sequenceNo < right.sequenceNo;
}

} // namespace

ReconciliationService::ReconciliationService(
    IReconciliationRepository& repository)
    : m_repository(repository)
{
}

ReconciliationResult ReconciliationService::reconcile(qint64 transactionId)
{
    ReconciliationResult result;
    result.transactionId = transactionId;

    if (transactionId <= 0)
    {
        result.status = ReconciliationResult::Status::InvalidInput;
        result.code = QStringLiteral("INVALID_TRANSACTION_ID");
        result.message =
            QStringLiteral("transactionId must be a positive integer");
        return result;
    }

    const ReconciliationSnapshotResult snapshotResult =
        m_repository.readSnapshot(transactionId);

    if (snapshotResult.status == ReconciliationSnapshotResult::Status::Failed)
    {
        result.status = ReconciliationResult::Status::ReadFailed;
        result.code = QStringLiteral("RECONCILIATION_READ_FAILED");
        result.message =
            QStringLiteral("Reconciliation snapshot could not be read");
        return result;
    }

    if (snapshotResult.status ==
        ReconciliationSnapshotResult::Status::NotFound)
    {
        result.status = ReconciliationResult::Status::NotFound;
        result.code = QStringLiteral("TRANSACTION_NOT_FOUND");
        result.message = QStringLiteral("Transaction was not found");
        return result;
    }

    const ReconciliationSnapshot& snapshot = snapshotResult.snapshot;
    const ReconciliationTransactionRow& target = snapshot.target;
    const QString& type = target.type;
    const QString& status = target.status;

    if (type != QStringLiteral("DEPOSIT") &&
        type != QStringLiteral("WITHDRAWAL") &&
        type != QStringLiteral("TRANSFER") &&
        type != QStringLiteral("REVERSAL"))
    {
        result.status = ReconciliationResult::Status::Unsupported;
        result.code = QStringLiteral("UNSUPPORTED_TRANSACTION_TYPE");
        result.message =
            QStringLiteral("Transaction type is outside reconciliation v1");
        return result;
    }

    if (!isKnownStatus(status))
    {
        result.status = ReconciliationResult::Status::Unsupported;
        result.code = QStringLiteral("UNSUPPORTED_TRANSACTION_STATUS");
        result.message =
            QStringLiteral("Transaction status is outside reconciliation v1");
        return result;
    }

    if (type == QStringLiteral("TRANSFER") &&
        status == QStringLiteral("REVERSED"))
    {
        result.status = ReconciliationResult::Status::Unsupported;
        result.code = QStringLiteral("UNSUPPORTED_TRANSFER_REVERSED");
        result.message =
            QStringLiteral("A reversed transfer is outside reconciliation v1");
        return result;
    }

    if (type == QStringLiteral("REVERSAL") &&
        status == QStringLiteral("REVERSED"))
    {
        result.status = ReconciliationResult::Status::Unsupported;
        result.code = QStringLiteral("UNSUPPORTED_REVERSAL_REVERSED");
        result.message =
            QStringLiteral("A reversed reversal is outside reconciliation v1");
        return result;
    }

    if (type == QStringLiteral("REVERSAL") &&
        status == QStringLiteral("COMPLETED") &&
        snapshot.hasOriginal &&
        snapshot.original.type != QStringLiteral("DEPOSIT") &&
        snapshot.original.type != QStringLiteral("WITHDRAWAL"))
    {
        result.status = ReconciliationResult::Status::Unsupported;
        result.code = QStringLiteral("REVERSAL_ORIGINAL_TYPE_UNSUPPORTED");
        result.message =
            QStringLiteral("Reversal original type is outside reconciliation v1");
        return result;
    }

    if (isEffective(type, status))
        checkEffective(result, snapshot);
    else
        checkNonEffective(result, snapshot);

    if (result.discrepancies.isEmpty())
    {
        result.status = ReconciliationResult::Status::Clean;
        result.code = QStringLiteral("CLEAN");
        result.message = QStringLiteral("No posting discrepancies found");
        return result;
    }

    std::sort(result.discrepancies.begin(), result.discrepancies.end(),
              discrepancyLess);
    result.status = ReconciliationResult::Status::DiscrepanciesFound;
    result.code = QStringLiteral("DISCREPANCIES_FOUND");
    result.message = QStringLiteral("Posting discrepancies were found");
    return result;
}
