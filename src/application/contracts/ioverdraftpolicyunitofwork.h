#ifndef IOVERDRAFTPOLICYUNITOFWORK_H
#define IOVERDRAFTPOLICYUNITOFWORK_H

#include "ioverdraftpolicyrepository.h"
#include "itransactionunitofwork.h"

#include <memory>

// A dedicated unit of work for the internal overdraft-policy write
// operations. It is intentionally separate from ITransactionUnitOfWork so the
// financial services and their fakes are not affected by this internal admin
// surface.
class IOverdraftPolicyUnitOfWork
{
public:
    virtual ~IOverdraftPolicyUnitOfWork() = default;

    virtual BeginOutcome begin(OperationError* error) = 0;
    virtual CommitOutcome commit(OperationError* error) = 0;
    virtual RollbackOutcome rollback(OperationError* error) = 0;

    virtual IOverdraftPolicyRepository& policies() = 0;
};

class IOverdraftPolicyUnitOfWorkFactory
{
public:
    virtual ~IOverdraftPolicyUnitOfWorkFactory() = default;

    virtual bool isConnectionAvailable() const = 0;
    virtual std::unique_ptr<IOverdraftPolicyUnitOfWork> create() = 0;
};

#endif // IOVERDRAFTPOLICYUNITOFWORK_H
