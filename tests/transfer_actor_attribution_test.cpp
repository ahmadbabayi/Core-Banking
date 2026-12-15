// Offline persistence test for transfer actor attribution.
//
// TransferService itself runs against PostgreSQL and cannot be instantiated
// here, but the transfer table is the same "transaction" table used by the
// shared TransactionRepository. This test builds the exact schema columns the
// repository writes and exercises the two insert paths used by the transfer
// flow: createInitiatedWithActor (attributed) and createInitiated (legacy, no
// actor columns).
//
// It proves that attribution is persisted in the same INSERT as the row and
// that the unattributed path leaves all three actor columns NULL. It does not
// execute the PostgreSQL transfer flow; that remains not run.

#include "../src/application/contracts/actorcontext.h"
#include "../src/domain/transaction.h"
#include "../src/infrastructure/repository/transactionrepository.h"

#include <QDateTime>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QString>
#include <QVariant>

#include <iostream>
#include <optional>

namespace {

using namespace AccessControl;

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

QSqlDatabase openDatabase()
{
    QSqlDatabase db = QSqlDatabase::addDatabase(
        QStringLiteral("QSQLITE"),
        QStringLiteral("transfer_actor_attribution_test"));
    db.setDatabaseName(QStringLiteral(":memory:"));

    if (!db.open())
    {
        std::cerr << "FAIL: could not open QSQLITE database\n";
        ++failures;
    }

    return db;
}

bool createSchema(QSqlDatabase& db)
{
    QSqlQuery query(db);
    return query.exec(
        "CREATE TABLE \"transaction\" ("
        " id INTEGER PRIMARY KEY,"
        " transaction_number TEXT,"
        " transaction_type TEXT,"
        " status TEXT,"
        " channel TEXT,"
        " amount TEXT,"
        " currency_id INTEGER,"
        " reverses_transaction_id INTEGER,"
        " description TEXT,"
        " reference_number TEXT,"
        " idempotency_key TEXT,"
        " request_fingerprint TEXT,"
        " actor_identity_namespace TEXT,"
        " actor_kind TEXT,"
        " actor_id TEXT,"
        " created_at TEXT,"
        " updated_at TEXT)");
}

Transaction transferTransaction(const QString& number)
{
    return Transaction(
        0,
        number,
        Transaction::Type::TRANSFER,
        Transaction::Status::INITIATED,
        Transaction::Channel::API,
        QStringLiteral("10"),
        1,
        0,
        QDateTime(),
        QDateTime(),
        QStringLiteral("transfer description"),
        QString(),
        QStringLiteral("key"),
        QStringLiteral("fingerprint"),
        QString(),
        QString(),
        QDateTime(),
        QDateTime());
}

ActorContext testActor()
{
    return ActorContext(
        PrincipalRef{
            QStringLiteral("corebanking-development"),
            PrincipalKind::Person,
            QStringLiteral("test")},
        std::nullopt,
        QStringLiteral("corr-1"));
}

struct ActorColumns
{
    std::optional<QString> identityNamespace;
    std::optional<QString> kind;
    std::optional<QString> id;
};

ActorColumns readActorColumns(QSqlDatabase& db, qint64 id)
{
    ActorColumns columns;

    QSqlQuery query(db);
    query.prepare(
        "SELECT actor_identity_namespace, actor_kind, actor_id "
        "FROM \"transaction\" WHERE id = :id");
    query.bindValue(QStringLiteral(":id"), id);

    if (!query.exec() || !query.next())
    {
        std::cerr << "FAIL: could not read actor columns\n";
        ++failures;
        return columns;
    }

    if (!query.value(0).isNull())
        columns.identityNamespace = query.value(0).toString();
    if (!query.value(1).isNull())
        columns.kind = query.value(1).toString();
    if (!query.value(2).isNull())
        columns.id = query.value(2).toString();

    return columns;
}

void testAttributedInsertPersistsActorColumns()
{
    QSqlDatabase db = openDatabase();

    if (!createSchema(db))
    {
        std::cerr << "FAIL: could not create schema\n";
        ++failures;
        return;
    }

    TransactionRepository repository(db);
    OperationError error;

    const qint64 id = repository.createInitiatedWithActor(
        transferTransaction(QStringLiteral("TRF-ATTR")), testActor(), &error);

    check(id > 0, "attributed transfer insert returns a row id");

    const ActorColumns columns = readActorColumns(db, id);
    check(columns.identityNamespace.has_value() &&
              *columns.identityNamespace == QStringLiteral("corebanking-development"),
          "attributed transfer persists the actor identity namespace");
    check(columns.kind.has_value() && *columns.kind == QStringLiteral("PERSON"),
          "attributed transfer persists the actor kind");
    check(columns.id.has_value() && *columns.id == QStringLiteral("test"),
          "attributed transfer persists the actor id");
}

void testLegacyInsertLeavesActorColumnsNull()
{
    QSqlDatabase db = openDatabase();

    if (!createSchema(db))
    {
        std::cerr << "FAIL: could not create schema\n";
        ++failures;
        return;
    }

    TransactionRepository repository(db);
    OperationError error;

    const qint64 id = repository.createInitiated(
        transferTransaction(QStringLiteral("TRF-LEGACY")), &error);

    check(id > 0, "legacy transfer insert returns a row id");

    const ActorColumns columns = readActorColumns(db, id);
    check(!columns.identityNamespace.has_value(),
          "legacy transfer leaves the identity namespace NULL");
    check(!columns.kind.has_value(),
          "legacy transfer leaves the actor kind NULL");
    check(!columns.id.has_value(),
          "legacy transfer leaves the actor id NULL");
}

} // namespace

int main()
{
    testAttributedInsertPersistsActorColumns();
    testLegacyInsertLeavesActorColumnsNull();

    if (failures == 0)
        std::cout << "ALL CHECKS PASSED\n";
    else
        std::cerr << failures << " CHECK(S) FAILED\n";

    return failures == 0 ? 0 : 1;
}
