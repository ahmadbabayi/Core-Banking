#ifndef CARDREPOSITORY_H
#define CARDREPOSITORY_H

#include "../../application/contracts/icardrepository.h"

#include <QSqlDatabase>
#include <QString>

class CardRepository : public ICardRepository
{
public:
    explicit CardRepository(const QSqlDatabase& database);

    CardLookupResult findByLookupId(
        const QUuid& lookupId
    ) override;

    CardStatusUpdateResult applyStatusTransition(
        qint64 cardId,
        Card::Status expectedStatus,
        Card::Status nextStatus
    ) override;

    // Stored status text mapping. Exposed so the row mapping can be covered by
    // offline tests without a database connection.
    static QString statusToDatabase(Card::Status status);
    static bool statusFromDatabase(
        const QString& value,
        Card::Status& out
    );

private:
    QSqlDatabase db;
};

#endif // CARDREPOSITORY_H
