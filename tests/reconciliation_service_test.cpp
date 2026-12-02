#include "../src/application/reconciliationservice.h"
#include "../src/application/contracts/ireconciliationrepository.h"
#include "../src/infrastructure/repository/reconciliationjsonparser.h"

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include <iostream>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const char* name)
{
    if (!condition)
    {
        ++failures;
        std::cerr << "FAIL: " << name << '\n';
    }
    else
    {
        std::cout << "ok: " << name << '\n';
    }
}

class FakeReconciliationRepository : public IReconciliationRepository
{
public:
    ReconciliationSnapshotResult readSnapshot(qint64 transactionId) override
    {
        ++calls;
        lastTransactionId = transactionId;
        return result;
    }

    ReconciliationSnapshotResult result;
    int calls = 0;
    qint64 lastTransactionId = 0;
};

ReconciliationTransactionRow makeTx(
    qint64 id,
    const QString& type,
    const QString& status,
    const QString& amount,
    qint64 currencyId,
    qint64 reversesTransactionId = 0)
{
    ReconciliationTransactionRow row;
    row.id = id;
    row.type = type;
    row.status = status;
    row.amount = amount;
    row.currencyId = currencyId;
    row.reversesTransactionId = reversesTransactionId;
    return row;
}

ReconciliationEntryRow makeEntry(
    qint64 transactionId,
    qint64 accountId,
    const QString& entryType,
    const QString& amount,
    qint64 currencyId,
    int sequenceNo)
{
    ReconciliationEntryRow row;
    row.transactionId = transactionId;
    row.accountId = accountId;
    row.entryType = entryType;
    row.amount = amount;
    row.currencyId = currencyId;
    row.sequenceNo = sequenceNo;
    return row;
}

ReconciliationFeeRow makeFee(
    qint64 transactionId,
    const QString& feeType,
    const QString& amount,
    qint64 currencyId,
    qint64 ledgerAccountId)
{
    ReconciliationFeeRow row;
    row.transactionId = transactionId;
    row.feeType = feeType;
    row.amount = amount;
    row.currencyId = currencyId;
    row.ledgerAccountId = ledgerAccountId;
    return row;
}

ReconciliationJournalRow makeJournal(
    qint64 id,
    qint64 transactionId,
    const QString& status)
{
    ReconciliationJournalRow row;
    row.id = id;
    row.transactionId = transactionId;
    row.status = status;
    return row;
}

ReconciliationLinkedReversalRow makeLinked(qint64 id, const QString& status)
{
    ReconciliationLinkedReversalRow row;
    row.id = id;
    row.status = status;
    return row;
}

ReconciliationJournalLineRow makeLine(
    qint64 journalId,
    int sequenceNo,
    qint64 ledgerAccountId,
    qint64 accountId,
    qint64 currencyId,
    const QString& debit,
    const QString& credit)
{
    ReconciliationJournalLineRow row;
    row.journalId = journalId;
    row.sequenceNo = sequenceNo;
    row.ledgerAccountId = ledgerAccountId;
    row.accountId = accountId;
    row.currencyId = currencyId;
    row.debitAmount = debit;
    row.creditAmount = credit;
    return row;
}

QJsonObject parseObject(const char* text)
{
    return QJsonDocument::fromJson(QByteArray(text)).object();
}

QJsonArray parseArrayText(const char* text)
{
    return QJsonDocument::fromJson(QByteArray(text)).array();
}

ReconciliationSnapshot depositSnapshot()
{
    ReconciliationSnapshot snapshot;
    snapshot.target = makeTx(1, "DEPOSIT", "COMPLETED", "100.00", 1);
    snapshot.targetEntries.append(
        makeEntry(1, 10, "DESTINATION", "100.00", 1, 1));
    snapshot.targetJournals.append(makeJournal(100, 1, "POSTED"));
    snapshot.targetJournalLines.append(
        makeLine(100, 1, 500, 0, 1, "100.00", "0"));
    snapshot.targetJournalLines.append(
        makeLine(100, 2, 600, 10, 1, "0", "100.00"));
    return snapshot;
}

ReconciliationSnapshot withdrawalSnapshot()
{
    ReconciliationSnapshot snapshot;
    snapshot.target = makeTx(2, "WITHDRAWAL", "COMPLETED", "50.00", 1);
    snapshot.targetEntries.append(makeEntry(2, 10, "SOURCE", "50.00", 1, 1));
    snapshot.targetJournals.append(makeJournal(101, 2, "POSTED"));
    snapshot.targetJournalLines.append(
        makeLine(101, 1, 600, 10, 1, "50.00", "0"));
    snapshot.targetJournalLines.append(
        makeLine(101, 2, 500, 0, 1, "0", "50.00"));
    return snapshot;
}

ReconciliationSnapshot withdrawalWithFeeSnapshot()
{
    ReconciliationSnapshot snapshot;
    snapshot.target = makeTx(3, "WITHDRAWAL", "COMPLETED", "100.00", 1);
    snapshot.targetEntries.append(makeEntry(3, 10, "SOURCE", "105.00", 1, 1));
    snapshot.targetFees.append(makeFee(3, "SERVICE", "5.00", 1, 700));
    snapshot.targetJournals.append(makeJournal(102, 3, "POSTED"));
    snapshot.targetJournalLines.append(
        makeLine(102, 1, 600, 10, 1, "105.00", "0"));
    snapshot.targetJournalLines.append(
        makeLine(102, 2, 500, 0, 1, "0", "100.00"));
    snapshot.targetJournalLines.append(
        makeLine(102, 3, 700, 0, 1, "0", "5.00"));
    return snapshot;
}

ReconciliationSnapshot transferSnapshot()
{
    ReconciliationSnapshot snapshot;
    snapshot.target = makeTx(4, "TRANSFER", "COMPLETED", "200.00", 1);
    snapshot.targetEntries.append(makeEntry(4, 10, "SOURCE", "200.00", 1, 1));
    snapshot.targetEntries.append(
        makeEntry(4, 11, "DESTINATION", "200.00", 1, 2));
    snapshot.targetJournals.append(makeJournal(103, 4, "POSTED"));
    snapshot.targetJournalLines.append(
        makeLine(103, 1, 600, 10, 1, "200.00", "0"));
    snapshot.targetJournalLines.append(
        makeLine(103, 2, 610, 11, 1, "0", "200.00"));
    return snapshot;
}

// Original deposit (id 1) plus its COMPLETED reversal (id 5).
ReconciliationSnapshot depositReversalSnapshot()
{
    ReconciliationSnapshot snapshot;
    snapshot.target = makeTx(5, "REVERSAL", "COMPLETED", "100.00", 1, 1);
    snapshot.targetEntries.append(makeEntry(5, 10, "SOURCE", "100.00", 1, 1));
    snapshot.targetJournals.append(makeJournal(105, 5, "POSTED"));
    snapshot.targetJournalLines.append(
        makeLine(105, 1, 500, 0, 1, "0", "100.00"));
    snapshot.targetJournalLines.append(
        makeLine(105, 2, 600, 10, 1, "100.00", "0"));

    snapshot.hasOriginal = true;
    snapshot.original = makeTx(1, "DEPOSIT", "REVERSED", "100.00", 1);
    snapshot.originalEntries.append(
        makeEntry(1, 10, "DESTINATION", "100.00", 1, 1));
    snapshot.originalJournals.append(makeJournal(100, 1, "POSTED"));
    snapshot.originalJournalLines.append(
        makeLine(100, 1, 500, 0, 1, "100.00", "0"));
    snapshot.originalJournalLines.append(
        makeLine(100, 2, 600, 10, 1, "0", "100.00"));
    return snapshot;
}

// Original withdrawal (id 2) plus its COMPLETED reversal (id 6).
ReconciliationSnapshot withdrawalReversalSnapshot()
{
    ReconciliationSnapshot snapshot;
    snapshot.target = makeTx(6, "REVERSAL", "COMPLETED", "50.00", 1, 2);
    snapshot.targetEntries.append(
        makeEntry(6, 10, "DESTINATION", "50.00", 1, 1));
    snapshot.targetJournals.append(makeJournal(106, 6, "POSTED"));
    snapshot.targetJournalLines.append(
        makeLine(106, 1, 600, 10, 1, "0", "50.00"));
    snapshot.targetJournalLines.append(
        makeLine(106, 2, 500, 0, 1, "50.00", "0"));

    snapshot.hasOriginal = true;
    snapshot.original = makeTx(2, "WITHDRAWAL", "REVERSED", "50.00", 1);
    snapshot.originalEntries.append(
        makeEntry(2, 10, "SOURCE", "50.00", 1, 1));
    snapshot.originalJournals.append(makeJournal(101, 2, "POSTED"));
    snapshot.originalJournalLines.append(
        makeLine(101, 1, 600, 10, 1, "50.00", "0"));
    snapshot.originalJournalLines.append(
        makeLine(101, 2, 500, 0, 1, "0", "50.00"));
    return snapshot;
}

ReconciliationResult run(const ReconciliationSnapshot& snapshot)
{
    FakeReconciliationRepository repository;
    repository.result.status = ReconciliationSnapshotResult::Status::Found;
    repository.result.snapshot = snapshot;
    ReconciliationService service(repository);
    return service.reconcile(snapshot.target.id);
}

bool hasCode(const ReconciliationResult& result, const QString& code)
{
    for (const ReconciliationDiscrepancy& discrepancy : result.discrepancies)
    {
        if (discrepancy.code == code)
            return true;
    }
    return false;
}

void expectStatus(
    const ReconciliationResult& result,
    ReconciliationResult::Status status,
    const char* name)
{
    check(result.status == status, name);
}

void expectCode(
    const ReconciliationResult& result,
    const QString& code,
    const char* name)
{
    check(hasCode(result, code), name);
}

} // namespace

int main()
{
    // --- valid posting shapes ---------------------------------------------
    expectStatus(run(depositSnapshot()), ReconciliationResult::Status::Clean,
                 "clean deposit");
    expectStatus(run(withdrawalSnapshot()),
                 ReconciliationResult::Status::Clean,
                 "clean withdrawal without fee");
    expectStatus(run(withdrawalWithFeeSnapshot()),
                 ReconciliationResult::Status::Clean,
                 "clean withdrawal with fee");
    expectStatus(run(transferSnapshot()), ReconciliationResult::Status::Clean,
                 "clean transfer");
    expectStatus(run(depositReversalSnapshot()),
                 ReconciliationResult::Status::Clean,
                 "clean deposit reversal (SOURCE entry)");
    expectStatus(run(withdrawalReversalSnapshot()),
                 ReconciliationResult::Status::Clean,
                 "clean withdrawal reversal (DESTINATION entry)");

    // --- balanced but wrong journal amounts --------------------------------
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetJournalLines[0].debitAmount = "50.00";
        snapshot.targetJournalLines[1].creditAmount = "50.00";
        const ReconciliationResult result = run(snapshot);
        expectStatus(result, ReconciliationResult::Status::DiscrepanciesFound,
                     "balanced-but-wrong amount is found");
        expectCode(result, QStringLiteral("JOURNAL_AMOUNT_MISMATCH"),
                   "balanced-but-wrong amount code");
        check(!hasCode(result, QStringLiteral("JOURNAL_UNBALANCED")),
              "balanced-but-wrong journal is still balanced");
    }

    // --- fee mismatches and duplicates ------------------------------------
    {
        ReconciliationSnapshot snapshot = withdrawalWithFeeSnapshot();
        snapshot.targetJournalLines[2].creditAmount = "4.00";
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("FEE_AMOUNT_MISMATCH"),
                   "fee amount mismatch vs revenue line");
    }
    {
        ReconciliationSnapshot snapshot = withdrawalWithFeeSnapshot();
        snapshot.targetJournalLines[2].ledgerAccountId = 701;
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("FEE_LEDGER_MISMATCH"),
                   "fee ledger mismatch vs revenue line");
    }
    {
        ReconciliationSnapshot snapshot = withdrawalWithFeeSnapshot();
        snapshot.targetFees.append(makeFee(3, "SERVICE", "5.00", 1, 700));
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("DUPLICATE_FEE"),
                   "duplicate fee rows");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetFees.append(makeFee(1, "SERVICE", "5.00", 1, 700));
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("UNEXPECTED_FEE"),
                   "fee on a deposit is unexpected");
    }

    // --- missing / duplicate journals -------------------------------------
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetJournals.clear();
        snapshot.targetJournalLines.clear();
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("MISSING_JOURNAL"),
                   "missing journal");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetJournals.append(makeJournal(999, 1, "POSTED"));
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("DUPLICATE_JOURNAL"),
                   "duplicate journal");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetJournals[0].status = "DRAFT";
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("JOURNAL_NOT_POSTED"),
                   "draft journal on effective transaction");
    }

    // --- transaction-entry shape and journal-line shape -------------------
    {
        ReconciliationSnapshot snapshot = transferSnapshot();
        snapshot.targetEntries.removeLast();
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("MISSING_TRANSACTION_ENTRY"),
                   "missing transfer entry");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetEntries[0].entryType = "SOURCE";
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("ENTRY_SHAPE_MISMATCH"),
                   "wrong deposit entry direction");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetEntries[0].amount = "99.00";
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("ENTRY_AMOUNT_MISMATCH"),
                   "wrong entry amount");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetEntries[0].currencyId = 2;
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("ENTRY_CURRENCY_MISMATCH"),
                   "wrong entry currency");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetJournalLines[1].accountId = 99;
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("JOURNAL_ACCOUNT_LINK_MISMATCH"),
                   "journal customer account does not match entry");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetJournalLines[0].debitAmount = "0";
        snapshot.targetJournalLines[0].creditAmount = "100.00";
        snapshot.targetJournalLines[1].debitAmount = "100.00";
        snapshot.targetJournalLines[1].creditAmount = "0";
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("JOURNAL_DIRECTION_MISMATCH"),
                   "deposit journal direction is swapped");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetJournalLines[0].currencyId = 2;
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("JOURNAL_CURRENCY_MISMATCH"),
                   "journal line currency mismatch");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetJournalLines[0].debitAmount = "90.00";
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("JOURNAL_UNBALANCED"),
                   "unbalanced journal");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetJournalLines.append(
            makeLine(100, 3, 700, 0, 1, "0", "1.00"));
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("JOURNAL_LINE_COUNT_MISMATCH"),
                   "unexpected extra journal line");
    }

    // --- reversal rules ----------------------------------------------------
    {
        ReconciliationSnapshot snapshot = depositReversalSnapshot();
        snapshot.targetJournalLines[0].debitAmount = "100.00";
        snapshot.targetJournalLines[0].creditAmount = "0";
        snapshot.targetJournalLines[1].debitAmount = "0";
        snapshot.targetJournalLines[1].creditAmount = "100.00";
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("REVERSAL_LINES_NOT_SWAPPED"),
                   "reversal lines not swapped");
    }
    {
        ReconciliationSnapshot snapshot = depositReversalSnapshot();
        snapshot.targetEntries[0].accountId = 77;
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("ENTRY_ACCOUNT_MISMATCH"),
                   "reversal entry account differs from original");
    }
    {
        ReconciliationSnapshot snapshot = depositReversalSnapshot();
        snapshot.originalEntries.clear();
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("REVERSAL_ORIGINAL_ENTRY_MISSING"),
                   "reversal original entry missing");
    }
    {
        ReconciliationSnapshot snapshot = depositReversalSnapshot();
        snapshot.hasOriginal = false;
        const ReconciliationResult result = run(snapshot);
        expectStatus(result, ReconciliationResult::Status::DiscrepanciesFound,
                     "missing reversal original is a discrepancy");
        expectCode(result, QStringLiteral("REVERSAL_ORIGINAL_MISSING"),
                   "missing reversal original code");
    }
    {
        ReconciliationSnapshot snapshot = depositReversalSnapshot();
        snapshot.original.status = "COMPLETED";
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("REVERSAL_ORIGINAL_STATUS_INVALID"),
                   "original not marked REVERSED");
    }
    {
        ReconciliationSnapshot snapshot = depositReversalSnapshot();
        snapshot.original.amount = "99.00";
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("REVERSAL_AMOUNT_MISMATCH"),
                   "reversal amount differs from original");
    }
    {
        ReconciliationSnapshot snapshot = depositReversalSnapshot();
        snapshot.originalJournals.clear();
        snapshot.originalJournalLines.clear();
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("ORIGINAL_JOURNAL_MISSING"),
                   "original journal missing");
    }
    {
        ReconciliationSnapshot snapshot = depositReversalSnapshot();
        snapshot.originalJournals.append(makeJournal(998, 1, "POSTED"));
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("ORIGINAL_JOURNAL_DUPLICATE"),
                   "original journal duplicate");
    }
    {
        ReconciliationSnapshot snapshot = depositReversalSnapshot();
        snapshot.originalFees.append(makeFee(1, "SERVICE", "5.00", 1, 700));
        const ReconciliationResult result = run(snapshot);
        expectCode(result,
                   QStringLiteral("REVERSAL_OF_FEE_BEARING_ORIGINAL"),
                   "reversal of a fee-bearing original");
    }
    {
        // The original is loaded by id even though only the reversal id is
        // reconciled; the fake proves the service never depends on scope.
        ReconciliationSnapshot snapshot = depositReversalSnapshot();
        check(snapshot.target.id == 5 && snapshot.original.id == 1,
              "reversal original is a different id than the target");
        expectStatus(run(snapshot), ReconciliationResult::Status::Clean,
                     "reversal original outside selected id still checked");
    }
    {
        ReconciliationSnapshot snapshot = depositReversalSnapshot();
        snapshot.original.type = "TRANSFER";
        const ReconciliationResult result = run(snapshot);
        expectStatus(result, ReconciliationResult::Status::Unsupported,
                     "unsupported reversal original type");
        check(result.code == QStringLiteral("REVERSAL_ORIGINAL_TYPE_UNSUPPORTED"),
              "unsupported reversal original type code");
    }

    // --- linked reversals on a REVERSED original ---------------------------
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.target.status = "REVERSED";
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("MISSING_LINKED_REVERSAL"),
                   "reversed original with no linked reversal");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.target.status = "REVERSED";
        snapshot.linkedReversals.append(makeLinked(5, "COMPLETED"));
        snapshot.linkedReversals.append(makeLinked(6, "COMPLETED"));
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("DUPLICATE_LINKED_REVERSAL"),
                   "reversed original with duplicate linked reversals");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.target.status = "REVERSED";
        snapshot.linkedReversals.append(makeLinked(5, "COMPLETED"));
        expectStatus(run(snapshot), ReconciliationResult::Status::Clean,
                     "reversed original with one linked reversal");
    }

    // --- non-effective statuses -------------------------------------------
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.target.status = "REJECTED";
        snapshot.targetEntries.clear();
        snapshot.targetJournals.clear();
        snapshot.targetJournalLines.clear();
        expectStatus(run(snapshot), ReconciliationResult::Status::Clean,
                     "rejected row without postings is clean");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.target.status = "REJECTED";
        const ReconciliationResult result = run(snapshot);
        expectCode(result,
                   QStringLiteral("UNEXPECTED_POSTED_JOURNAL_ON_NON_EFFECTIVE"),
                   "rejected row with a POSTED journal is flagged");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.target.status = "FAILED";
        snapshot.targetJournals[0].status = "DRAFT";
        expectStatus(run(snapshot), ReconciliationResult::Status::Clean,
                     "failed row with only a DRAFT journal is clean");
    }

    // --- unsupported inputs ------------------------------------------------
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.target.type = "PAYMENT";
        const ReconciliationResult result = run(snapshot);
        expectStatus(result, ReconciliationResult::Status::Unsupported,
                     "payment type is unsupported");
        check(result.code == QStringLiteral("UNSUPPORTED_TRANSACTION_TYPE"),
              "payment type code");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.target.type = "FEE";
        const ReconciliationResult result = run(snapshot);
        expectStatus(result, ReconciliationResult::Status::Unsupported,
                     "fee type is unsupported");
    }
    {
        ReconciliationSnapshot snapshot = transferSnapshot();
        snapshot.target.status = "REVERSED";
        const ReconciliationResult result = run(snapshot);
        expectStatus(result, ReconciliationResult::Status::Unsupported,
                     "reversed transfer is unsupported");
        check(result.code == QStringLiteral("UNSUPPORTED_TRANSFER_REVERSED"),
              "reversed transfer code");
    }
    {
        ReconciliationSnapshot snapshot = depositReversalSnapshot();
        snapshot.target.status = "REVERSED";
        const ReconciliationResult result = run(snapshot);
        expectStatus(result, ReconciliationResult::Status::Unsupported,
                     "reversed reversal is unsupported");
        check(result.code == QStringLiteral("UNSUPPORTED_REVERSAL_REVERSED"),
              "reversed reversal code");
    }

    // --- invalid input / not found / read failure --------------------------
    {
        FakeReconciliationRepository repository;
        ReconciliationService service(repository);
        const ReconciliationResult result = service.reconcile(0);
        expectStatus(result, ReconciliationResult::Status::InvalidInput,
                     "zero transaction id is invalid input");
        check(repository.calls == 0,
              "invalid input does not call the repository");
    }
    {
        FakeReconciliationRepository repository;
        repository.result.status =
            ReconciliationSnapshotResult::Status::NotFound;
        ReconciliationService service(repository);
        const ReconciliationResult result = service.reconcile(42);
        expectStatus(result, ReconciliationResult::Status::NotFound,
                     "missing transaction is not found");
    }
    {
        FakeReconciliationRepository repository;
        repository.result.status =
            ReconciliationSnapshotResult::Status::Failed;
        ReconciliationService service(repository);
        const ReconciliationResult result = service.reconcile(42);
        expectStatus(result, ReconciliationResult::Status::ReadFailed,
                     "read failure is distinct from clean");
        check(result.code == QStringLiteral("RECONCILIATION_READ_FAILED"),
              "read failure code");
        check(result.discrepancies.isEmpty(),
              "read failure carries no partial discrepancies");
    }

    // --- exact decimal / smallest unit ------------------------------------
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.target.amount = "100.00000000";
        snapshot.targetEntries[0].amount = "100.00000000";
        snapshot.targetJournalLines[0].debitAmount = "100.00000000";
        snapshot.targetJournalLines[1].creditAmount = "100.00000000";
        expectStatus(run(snapshot), ReconciliationResult::Status::Clean,
                     "trailing-zero decimals compare equal");
    }
    {
        ReconciliationSnapshot snapshot = depositSnapshot();
        snapshot.targetJournalLines[1].creditAmount = "100.00000001";
        const ReconciliationResult result = run(snapshot);
        expectCode(result, QStringLiteral("JOURNAL_AMOUNT_MISMATCH"),
                   "smallest-unit journal difference is detected");
    }
    {
        ReconciliationSnapshot snapshot = withdrawalWithFeeSnapshot();
        snapshot.target.amount = "100.00000000";
        snapshot.targetFees[0].amount = "0.00000001";
        snapshot.targetEntries[0].amount = "100.00000001";
        snapshot.targetJournalLines[0].debitAmount = "100.00000001";
        snapshot.targetJournalLines[1].creditAmount = "100.00000000";
        snapshot.targetJournalLines[2].creditAmount = "0.00000001";
        expectStatus(run(snapshot), ReconciliationResult::Status::Clean,
                     "smallest-unit fee addition is exact");
    }

    // --- strict JSON parser (no DB access) --------------------------------
    {
        ReconciliationTransactionRow lower;
        ReconciliationTransactionRow upper;
        const bool lowerOk = reconciliation_json::parseTransaction(
            parseObject(
                "{\"id\":\"9007199254740992\","
                "\"transaction_type\":\"DEPOSIT\",\"status\":\"COMPLETED\","
                "\"amount_text\":\"100.00\",\"currency_id\":\"1\","
                "\"reverses_transaction_id\":null}"),
            &lower);
        const bool upperOk = reconciliation_json::parseTransaction(
            parseObject(
                "{\"id\":\"9007199254740993\","
                "\"transaction_type\":\"DEPOSIT\",\"status\":\"COMPLETED\","
                "\"amount_text\":\"100.00\",\"currency_id\":\"1\","
                "\"reverses_transaction_id\":null}"),
            &upper);
        check(lowerOk, "parser accepts text id 2^53");
        check(upperOk, "parser accepts text id 2^53+1");
        check(lower.id == Q_INT64_C(9007199254740992),
              "parser preserves id 2^53 exactly");
        check(upper.id == Q_INT64_C(9007199254740993),
              "parser preserves id 2^53+1 exactly");
        check(lower.id != upper.id,
              "adjacent ids above 2^53 remain distinct");
        check(upper.reversesTransactionId == 0,
              "parser maps explicit null nullable id to 0");
    }
    {
        ReconciliationTransactionRow tx;
        const bool ok = reconciliation_json::parseTransaction(
            parseObject(
                "{\"id\":\"1\",\"transaction_type\":\"DEPOSIT\","
                "\"status\":\"COMPLETED\",\"amount_text\":\"100.00\","
                "\"currency_id\":\"1\"}"),
            &tx);
        check(!ok, "parser rejects a missing nullable key");
    }
    {
        ReconciliationTransactionRow tx;
        const bool ok = reconciliation_json::parseTransaction(
            parseObject(
                "{\"id\":1,\"transaction_type\":\"DEPOSIT\","
                "\"status\":\"COMPLETED\",\"amount_text\":\"100.00\","
                "\"currency_id\":\"1\",\"reverses_transaction_id\":null}"),
            &tx);
        check(!ok, "parser rejects a numeric id instead of text");
    }
    {
        ReconciliationTransactionRow tx;
        const bool ok = reconciliation_json::parseTransaction(
            parseObject(
                "{\"id\":\"99999999999999999999999\","
                "\"transaction_type\":\"DEPOSIT\",\"status\":\"COMPLETED\","
                "\"amount_text\":\"100.00\",\"currency_id\":\"1\","
                "\"reverses_transaction_id\":null}"),
            &tx);
        check(!ok, "parser rejects an out-of-range id");
    }
    {
        ReconciliationTransactionRow tx;
        const bool ok = reconciliation_json::parseTransaction(
            parseObject(
                "{\"id\":\"1\",\"transaction_type\":\"DEPOSIT\","
                "\"status\":\"COMPLETED\",\"amount_text\":\"1e5\","
                "\"currency_id\":\"1\",\"reverses_transaction_id\":null}"),
            &tx);
        check(!ok, "parser rejects invalid monetary text");
    }
    {
        ReconciliationTransactionRow tx;
        const bool ok = reconciliation_json::parseTransaction(
            parseObject(
                "{\"id\":\"1\",\"transaction_type\":\"DEPOSIT\","
                "\"status\":\"COMPLETED\",\"amount_text\":\"\\u0661\\u0662\","
                "\"currency_id\":\"1\",\"reverses_transaction_id\":null}"),
            &tx);
        check(!ok, "parser rejects non-ASCII digits");
    }
    {
        ReconciliationTransactionRow tx;
        const bool ok = reconciliation_json::parseTransaction(
            parseObject(
                "{\"id\":\"1\",\"transaction_type\":\"DEPOSIT\","
                "\"status\":\"COMPLETED\",\"amount_text\":\"1.\","
                "\"currency_id\":\"1\",\"reverses_transaction_id\":null}"),
            &tx);
        check(!ok, "parser rejects a trailing decimal point");
    }
    {
        ReconciliationTransactionRow tx;
        const bool ok = reconciliation_json::parseTransaction(
            parseObject(
                "{\"id\":\"1\",\"transaction_type\":\"PAYMENT\","
                "\"status\":\"COMPLETED\",\"amount_text\":\"100.00\","
                "\"currency_id\":\"1\",\"reverses_transaction_id\":null}"),
            &tx);
        check(ok, "parser accepts a well-formed out-of-scope posting");
    }
    {
        QList<ReconciliationEntryRow> entries;
        const bool ok = reconciliation_json::parseEntries(
            parseArrayText("[]"), &entries);
        check(ok && entries.isEmpty(),
              "parser accepts an empty child array as empty data");
    }
    {
        QList<ReconciliationEntryRow> entries;
        const bool ok = reconciliation_json::parseEntries(
            parseArrayText(
                "[{\"transaction_id\":\"1\",\"account_id\":\"10\","
                "\"entry_type\":\"DESTINATION\",\"amount_text\":\"1.00\","
                "\"currency_id\":\"1\"}]"),
            &entries);
        check(!ok, "parser rejects an entry missing sequence_no");
    }
    {
        QList<ReconciliationJournalLineRow> lines;
        const bool ok = reconciliation_json::parseJournalLines(
            parseArrayText(
                "[{\"journal_id\":\"100\",\"sequence_no\":\"1\","
                "\"ledger_account_id\":\"500\",\"account_id\":null,"
                "\"currency_id\":\"1\",\"debit_text\":\"0\","
                "\"credit_text\":\"100.00\"}]"),
            &lines);
        check(ok && lines.size() == 1 && lines.at(0).accountId == 0,
              "parser accepts explicit null for nullable account id");
    }

    if (failures == 0)
        std::cout << "All reconciliation service tests passed\n";
    else
        std::cout << failures << " reconciliation service test(s) failed\n";

    return failures == 0 ? 0 : 1;
}
