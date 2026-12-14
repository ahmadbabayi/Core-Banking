#ifndef ACCOUNTOWNERSHIPFACTSREPOSITORY_H
#define ACCOUNTOWNERSHIPFACTSREPOSITORY_H

#include "../../application/contracts/iaccountownershipfacts.h"

#include <QSqlDatabase>

// Read-only adapter for the deposit ownership rule. It derives ownership only
// from the trusted PrincipalRef and the persisted principal/customer/account
// ownership records. It never reads a customer identifier from the request.
class AccountOwnershipFactsRepository
    : public AccessControl::IAccountOwnershipFacts
{
public:
    explicit AccountOwnershipFactsRepository(const QSqlDatabase& database);

    AccessControl::OwnershipFact ownership(
        qint64 accountId,
        const AccessControl::PrincipalRef& principal) override;

private:
    QSqlDatabase db;
};

#endif // ACCOUNTOWNERSHIPFACTSREPOSITORY_H
