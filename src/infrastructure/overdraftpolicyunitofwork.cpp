#include "overdraftpolicyunitofwork.h"

#include "repository/overdraftpolicyrepository.h"

#include <QDebug>

OverdraftPolicyUnitOfWork::OverdraftPolicyUnitOfWork(
    const QSqlDatabase& database)
    : m_database(database),
      m_repository(std::make_unique<OverdraftPolicyRepository>(m_database))
{
}

OverdraftPolicyUnitOfWork::~OverdraftPolicyUnitOfWork()
{
    if (m_state == State::Active)
    {
        if (m_database.rollback())
        {
            m_state = State::RolledBack;
        }
        else
        {
            m_state = State::RollbackFailed;
            m_closeConnectionOnDestruct = true;
            qWarning()
                << "OverdraftPolicyUnitOfWork: rollback failed during destruction;"
                << "closing shared database connection";
        }
    }

    if (m_closeConnectionOnDestruct ||
        m_state == State::CommitOutcomeUnknown ||
        m_state == State::RollbackFailed)
    {
        m_database.close();
    }
}

BeginOutcome OverdraftPolicyUnitOfWork::begin(OperationError* error)
{
    if (m_state != State::NotStarted)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Overdraft policy unit of work has already been started"));
        return BeginOutcome::AlreadyStarted;
    }

    if (!m_database.isValid() || !m_database.isOpen())
    {
        setError(
            error,
            PersistenceErrorCode::ConnectionUnavailable,
            QStringLiteral("Database connection is not open"));
        return BeginOutcome::ConnectionUnavailable;
    }

    if (!m_database.transaction())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Database transaction could not be started"));
        m_closeConnectionOnDestruct = true;
        return BeginOutcome::Failed;
    }

    m_state = State::Active;
    return BeginOutcome::Started;
}

CommitOutcome OverdraftPolicyUnitOfWork::commit(OperationError* error)
{
    if (m_state != State::Active)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Overdraft policy unit of work is not active"));
        return CommitOutcome::NotActive;
    }

    if (!m_database.commit())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Database commit outcome is unknown"));
        m_state = State::CommitOutcomeUnknown;
        m_closeConnectionOnDestruct = true;
        return CommitOutcome::OutcomeUnknown;
    }

    m_state = State::Committed;
    return CommitOutcome::Committed;
}

RollbackOutcome OverdraftPolicyUnitOfWork::rollback(OperationError* error)
{
    if (m_state == State::CommitOutcomeUnknown)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Commit outcome is unknown; rollback was not attempted"));
        m_closeConnectionOnDestruct = true;
        return RollbackOutcome::UnsafeState;
    }

    if (m_state == State::RollbackFailed)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Rollback already failed; retry was not attempted"));
        m_closeConnectionOnDestruct = true;
        return RollbackOutcome::UnsafeState;
    }

    if (m_state != State::Active)
    {
        setError(
            error,
            PersistenceErrorCode::InvalidState,
            QStringLiteral("Overdraft policy unit of work is not active"));
        return RollbackOutcome::NotActive;
    }

    if (!m_database.rollback())
    {
        setError(
            error,
            PersistenceErrorCode::QueryFailed,
            QStringLiteral("Database transaction could not be rolled back"));
        m_state = State::RollbackFailed;
        m_closeConnectionOnDestruct = true;
        return RollbackOutcome::Failed;
    }

    m_state = State::RolledBack;
    return RollbackOutcome::RolledBack;
}

IOverdraftPolicyRepository& OverdraftPolicyUnitOfWork::policies()
{
    return *m_repository;
}

void OverdraftPolicyUnitOfWork::setError(
    OperationError* error,
    PersistenceErrorCode code,
    const QString& message) const
{
    if (error != nullptr)
    {
        error->code = code;
        error->message = message;
    }
}

OverdraftPolicyUnitOfWorkFactory::OverdraftPolicyUnitOfWorkFactory(
    const QSqlDatabase& database)
    : m_database(database)
{
}

bool OverdraftPolicyUnitOfWorkFactory::isConnectionAvailable() const
{
    return m_database.isValid() && m_database.isOpen();
}

std::unique_ptr<IOverdraftPolicyUnitOfWork>
OverdraftPolicyUnitOfWorkFactory::create()
{
    return std::make_unique<OverdraftPolicyUnitOfWork>(m_database);
}
