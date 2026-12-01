#ifndef OVERDRAFTPOLICYUNITOFWORK_H
#define OVERDRAFTPOLICYUNITOFWORK_H

#include "../application/contracts/ioverdraftpolicyunitofwork.h"

#include <QSqlDatabase>
#include <QString>

#include <memory>

class OverdraftPolicyRepository;

class OverdraftPolicyUnitOfWork : public IOverdraftPolicyUnitOfWork
{
public:
    explicit OverdraftPolicyUnitOfWork(const QSqlDatabase& database);
    ~OverdraftPolicyUnitOfWork() override;

    OverdraftPolicyUnitOfWork(const OverdraftPolicyUnitOfWork&) = delete;
    OverdraftPolicyUnitOfWork& operator=(const OverdraftPolicyUnitOfWork&) = delete;

    BeginOutcome begin(OperationError* error) override;
    CommitOutcome commit(OperationError* error) override;
    RollbackOutcome rollback(OperationError* error) override;

    IOverdraftPolicyRepository& policies() override;

private:
    enum class State
    {
        NotStarted,
        Active,
        Committed,
        RolledBack,
        RollbackFailed,
        CommitOutcomeUnknown
    };

    void setError(
        OperationError* error,
        PersistenceErrorCode code,
        const QString& message) const;

    QSqlDatabase m_database;
    std::unique_ptr<OverdraftPolicyRepository> m_repository;
    State m_state = State::NotStarted;
    bool m_closeConnectionOnDestruct = false;
};

class OverdraftPolicyUnitOfWorkFactory
    : public IOverdraftPolicyUnitOfWorkFactory
{
public:
    explicit OverdraftPolicyUnitOfWorkFactory(const QSqlDatabase& database);

    bool isConnectionAvailable() const override;
    std::unique_ptr<IOverdraftPolicyUnitOfWork> create() override;

private:
    QSqlDatabase m_database;
};

#endif // OVERDRAFTPOLICYUNITOFWORK_H
