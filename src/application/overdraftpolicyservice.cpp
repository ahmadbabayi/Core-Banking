#include "overdraftpolicyservice.h"

#include <QDateTime>
#include <QRegularExpression>

namespace
{

OverdraftPolicyResult rejected(
    const QString& code,
    const QString& message)
{
    OverdraftPolicyResult result;
    result.status = OverdraftPolicyResult::Status::Rejected;
    result.code = code;
    result.message = message;
    return result;
}

OverdraftPolicyResult failed(
    const QString& code,
    const QString& message)
{
    OverdraftPolicyResult result;
    result.status = OverdraftPolicyResult::Status::Failed;
    result.code = code;
    result.message = message;
    return result;
}

// Limits are exact decimal text with at most 8 fractional digits. Zero is
// allowed (a zero cap is a valid, explicit policy). The string is never
// converted to a floating-point type.
bool normalizeLimit(const QString& input, QString* normalized)
{
    const QString value = input.trimmed();
    static const QRegularExpression pattern(
        QStringLiteral("^(?:0|[1-9][0-9]*)(?:\\.[0-9]{1,8})?$"));

    if (!pattern.match(value).hasMatch())
        return false;

    *normalized = value;
    return true;
}

// Requires an ISO-8601 timestamp with an explicit timezone so PostgreSQL can
// cast it to TIMESTAMPTZ without guessing. The exact ordering comparison is
// done by PostgreSQL, not by this function.
bool isValidTimestamp(const QString& input)
{
    const QString value = input.trimmed();

    if (value.isEmpty())
        return false;

    static const QRegularExpression timezone(
        QStringLiteral("(?:Z|[+-][0-9]{2}:?[0-9]{2})$"));

    if (!timezone.match(value).hasMatch())
        return false;

    QDateTime parsed = QDateTime::fromString(value, Qt::ISODateWithMs);

    if (!parsed.isValid())
        parsed = QDateTime::fromString(value, Qt::ISODate);

    return parsed.isValid();
}

bool isValidActor(const QString& input)
{
    const QString value = input.trimmed();
    return !value.isEmpty() && value.size() <= 100;
}

bool isValidReason(const QString& input, int maximumLength)
{
    const QString value = input.trimmed();
    return !value.isEmpty() && value.size() <= maximumLength;
}

// Owns the begin/commit/rollback lifecycle of one operation. The destructor
// rolls back anything that was not explicitly committed, so a failure after a
// row was closed or superseded can never leave a partial change behind.
class TransactionScope
{
public:
    explicit TransactionScope(IOverdraftPolicyUnitOfWork& unitOfWork)
        : m_unitOfWork(unitOfWork)
    {
    }

    ~TransactionScope()
    {
        if (!m_finished)
            m_unitOfWork.rollback(nullptr);
    }

    bool begin(OperationError* error)
    {
        if (m_unitOfWork.begin(error) != BeginOutcome::Started)
        {
            m_finished = true;
            return false;
        }

        return true;
    }

    IOverdraftPolicyRepository& policies()
    {
        return m_unitOfWork.policies();
    }

    OverdraftPolicyResult reject(
        const QString& code,
        const QString& message)
    {
        m_unitOfWork.rollback(nullptr);
        m_finished = true;
        return rejected(code, message);
    }

    OverdraftPolicyResult fail(
        const QString& code,
        const QString& message)
    {
        m_unitOfWork.rollback(nullptr);
        m_finished = true;
        return failed(code, message);
    }

    OverdraftPolicyResult commit(OverdraftPolicyResult result)
    {
        OperationError error;

        if (m_unitOfWork.commit(&error) != CommitOutcome::Committed)
        {
            m_finished = true;
            return failed(
                QStringLiteral("OVERDRAFT_COMMIT_FAILED"),
                error.message);
        }

        m_finished = true;
        return result;
    }

private:
    IOverdraftPolicyUnitOfWork& m_unitOfWork;
    bool m_finished = false;
};

OverdraftPolicyResult completed(
    const QString& code,
    const QString& message,
    qint64 activationId,
    qint64 policyId,
    qint64 grantId,
    const QString& effectiveLimit)
{
    OverdraftPolicyResult result;
    result.status = OverdraftPolicyResult::Status::Completed;
    result.code = code;
    result.message = message;
    result.activationId = activationId;
    result.policyId = policyId;
    result.grantId = grantId;
    result.effectiveLimit = effectiveLimit;
    return result;
}

} // namespace

OverdraftPolicyService::OverdraftPolicyService(
    IOverdraftPolicyUnitOfWorkFactory& unitOfWorkFactory)
    : m_unitOfWorkFactory(unitOfWorkFactory)
{
}

OverdraftPolicyResult OverdraftPolicyService::activateProduct(
    qint64 productId,
    const QString& limit,
    const QString& effectiveTo,
    const QString& createdBy,
    const QString& changeReason)
{
    if (productId <= 0)
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_PRODUCT_ID"),
            QStringLiteral("productId must be a positive integer"));

    QString normalizedLimit;

    if (!normalizeLimit(limit, &normalizedLimit))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_LIMIT"),
            QStringLiteral("limit must be a non-negative decimal with at most 8 fractional digits"));

    if (!isValidActor(createdBy))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_CREATED_BY"),
            QStringLiteral("createdBy must contain 1 to 100 characters"));

    if (!isValidReason(changeReason, 200))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_CHANGE_REASON"),
            QStringLiteral("changeReason must contain 1 to 200 characters"));

    const QString effectiveToValue = effectiveTo.trimmed();

    if (!effectiveToValue.isEmpty() && !isValidTimestamp(effectiveToValue))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_EXPIRY"),
            QStringLiteral("effectiveTo must be an ISO-8601 timestamp with an explicit timezone"));

    if (!m_unitOfWorkFactory.isConnectionAvailable())
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    std::unique_ptr<IOverdraftPolicyUnitOfWork> unitOfWork =
        m_unitOfWorkFactory.create();

    if (!unitOfWork)
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    TransactionScope transaction(*unitOfWork);
    OperationError error;

    if (!transaction.begin(&error))
        return failed(
            QStringLiteral("OVERDRAFT_TRANSACTION_START_FAILED"),
            error.message);

    IOverdraftPolicyRepository& repository = transaction.policies();

    // Product writes take the product row FOR UPDATE.
    if (!repository.lockProduct(productId, &error))
    {
        if (error.code == PersistenceErrorCode::NotFound)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_PRODUCT_NOT_FOUND"),
                QStringLiteral("Product does not exist"));

        return transaction.fail(
            QStringLiteral("OVERDRAFT_PRODUCT_LOCK_FAILED"),
            error.message);
    }

    QString decisionTimestamp;

    if (!repository.captureTimestamp(&decisionTimestamp, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_TIMESTAMP_FAILED"),
            error.message);

    // Current state is read in a separate statement after the lock.
    OverdraftActivationRecord activeActivation;

    if (!repository.readActiveActivation(
            productId, &activeActivation, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACTIVATION_READ_FAILED"),
            error.message);

    if (activeActivation.found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_ALREADY_EXISTS"),
            QStringLiteral("An active overdraft activation already exists for the product; use reactivation after natural expiry"));

    if (!effectiveToValue.isEmpty())
    {
        int comparison = 0;

        if (!repository.compareTimestamps(
                effectiveToValue, decisionTimestamp, &comparison, &error))
            return transaction.fail(
                QStringLiteral("OVERDRAFT_TIMESTAMP_COMPARE_FAILED"),
                error.message);

        if (comparison <= 0)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_INVALID_EXPIRY"),
                QStringLiteral("effectiveTo must be later than the activation start"));
    }

    qint64 activationId = 0;

    if (!repository.insertActivation(
            productId,
            decisionTimestamp,
            effectiveToValue,
            createdBy.trimmed(),
            &activationId,
            &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACTIVATION_INSERT_FAILED"),
            error.message);

    qint64 policyId = 0;

    if (!repository.insertCap(
            activationId,
            normalizedLimit,
            decisionTimestamp,
            createdBy.trimmed(),
            changeReason.trimmed(),
            &policyId,
            &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_CAP_INSERT_FAILED"),
            error.message);

    return transaction.commit(completed(
        QStringLiteral("OVERDRAFT_ACTIVATION_CREATED"),
        QStringLiteral("Overdraft activation created"),
        activationId,
        policyId,
        0,
        normalizedLimit));
}

OverdraftPolicyResult OverdraftPolicyService::reactivateProduct(
    qint64 productId,
    const QString& limit,
    const QString& effectiveTo,
    const QString& createdBy,
    const QString& changeReason,
    const QString& closeReason)
{
    if (productId <= 0)
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_PRODUCT_ID"),
            QStringLiteral("productId must be a positive integer"));

    QString normalizedLimit;

    if (!normalizeLimit(limit, &normalizedLimit))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_LIMIT"),
            QStringLiteral("limit must be a non-negative decimal with at most 8 fractional digits"));

    if (!isValidActor(createdBy))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_CREATED_BY"),
            QStringLiteral("createdBy must contain 1 to 100 characters"));

    if (!isValidReason(changeReason, 200))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_CHANGE_REASON"),
            QStringLiteral("changeReason must contain 1 to 200 characters"));

    if (!isValidReason(closeReason, 200))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_CLOSE_REASON"),
            QStringLiteral("closeReason must contain 1 to 200 characters"));

    const QString effectiveToValue = effectiveTo.trimmed();

    if (!effectiveToValue.isEmpty() && !isValidTimestamp(effectiveToValue))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_EXPIRY"),
            QStringLiteral("effectiveTo must be an ISO-8601 timestamp with an explicit timezone"));

    if (!m_unitOfWorkFactory.isConnectionAvailable())
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    std::unique_ptr<IOverdraftPolicyUnitOfWork> unitOfWork =
        m_unitOfWorkFactory.create();

    if (!unitOfWork)
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    TransactionScope transaction(*unitOfWork);
    OperationError error;

    if (!transaction.begin(&error))
        return failed(
            QStringLiteral("OVERDRAFT_TRANSACTION_START_FAILED"),
            error.message);

    IOverdraftPolicyRepository& repository = transaction.policies();

    if (!repository.lockProduct(productId, &error))
    {
        if (error.code == PersistenceErrorCode::NotFound)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_PRODUCT_NOT_FOUND"),
                QStringLiteral("Product does not exist"));

        return transaction.fail(
            QStringLiteral("OVERDRAFT_PRODUCT_LOCK_FAILED"),
            error.message);
    }

    QString decisionTimestamp;

    if (!repository.captureTimestamp(&decisionTimestamp, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_TIMESTAMP_FAILED"),
            error.message);

    OverdraftActivationRecord activeActivation;

    if (!repository.readActiveActivation(
            productId, &activeActivation, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACTIVATION_READ_FAILED"),
            error.message);

    if (!activeActivation.found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_NOT_FOUND"),
            QStringLiteral("No active overdraft activation exists for the product"));

    // Reactivation is only for a naturally expired activation. An unexpired
    // activation is never displaced implicitly.
    if (activeActivation.effectiveTo.isEmpty())
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_NOT_EXPIRED"),
            QStringLiteral("The active overdraft activation has no expiry and cannot be reactivated"));

    int expiredComparison = 0;

    if (!repository.compareTimestamps(
            activeActivation.effectiveTo,
            decisionTimestamp,
            &expiredComparison,
            &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_TIMESTAMP_COMPARE_FAILED"),
            error.message);

    if (expiredComparison > 0)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_NOT_EXPIRED"),
            QStringLiteral("The active overdraft activation has not naturally expired"));

    if (!effectiveToValue.isEmpty())
    {
        int comparison = 0;

        if (!repository.compareTimestamps(
                effectiveToValue, decisionTimestamp, &comparison, &error))
            return transaction.fail(
                QStringLiteral("OVERDRAFT_TIMESTAMP_COMPARE_FAILED"),
                error.message);

        if (comparison <= 0)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_INVALID_EXPIRY"),
                QStringLiteral("effectiveTo must be later than the activation start"));
    }

    // Close the expired row without touching its original effective_to. The
    // repository UPDATE only sets status/revocation fields and guards on
    // effective_to <= decision timestamp.
    if (!repository.closeExpiredActivation(
            activeActivation.id,
            decisionTimestamp,
            createdBy.trimmed(),
            closeReason.trimmed(),
            &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACTIVATION_CLOSE_FAILED"),
            error.message);

    qint64 activationId = 0;

    if (!repository.insertActivation(
            productId,
            decisionTimestamp,
            effectiveToValue,
            createdBy.trimmed(),
            &activationId,
            &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACTIVATION_INSERT_FAILED"),
            error.message);

    qint64 policyId = 0;

    if (!repository.insertCap(
            activationId,
            normalizedLimit,
            decisionTimestamp,
            createdBy.trimmed(),
            changeReason.trimmed(),
            &policyId,
            &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_CAP_INSERT_FAILED"),
            error.message);

    return transaction.commit(completed(
        QStringLiteral("OVERDRAFT_ACTIVATION_REACTIVATED"),
        QStringLiteral("Overdraft activation reactivated"),
        activationId,
        policyId,
        0,
        normalizedLimit));
}

OverdraftPolicyResult OverdraftPolicyService::revokeActivation(
    qint64 activationId,
    const QString& revokedBy,
    const QString& reason)
{
    if (activationId <= 0)
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_ACTIVATION_ID"),
            QStringLiteral("activationId must be a positive integer"));

    if (!isValidActor(revokedBy))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_REVOKED_BY"),
            QStringLiteral("revokedBy must contain 1 to 100 characters"));

    if (!isValidReason(reason, 200))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_REVOKE_REASON"),
            QStringLiteral("reason must contain 1 to 200 characters"));

    if (!m_unitOfWorkFactory.isConnectionAvailable())
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    std::unique_ptr<IOverdraftPolicyUnitOfWork> unitOfWork =
        m_unitOfWorkFactory.create();

    if (!unitOfWork)
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    TransactionScope transaction(*unitOfWork);
    OperationError error;

    if (!transaction.begin(&error))
        return failed(
            QStringLiteral("OVERDRAFT_TRANSACTION_START_FAILED"),
            error.message);

    IOverdraftPolicyRepository& repository = transaction.policies();

    // Resolve the product to lock, then take the product lock before the
    // authoritative read.
    qint64 productId = 0;
    bool found = false;

    if (!repository.findActivationProduct(
            activationId, &productId, &found, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACTIVATION_READ_FAILED"),
            error.message);

    if (!found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_NOT_FOUND"),
            QStringLiteral("Overdraft activation does not exist"));

    if (!repository.lockProduct(productId, &error))
    {
        if (error.code == PersistenceErrorCode::NotFound)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_PRODUCT_NOT_FOUND"),
                QStringLiteral("Product does not exist"));

        return transaction.fail(
            QStringLiteral("OVERDRAFT_PRODUCT_LOCK_FAILED"),
            error.message);
    }

    QString decisionTimestamp;

    if (!repository.captureTimestamp(&decisionTimestamp, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_TIMESTAMP_FAILED"),
            error.message);

    OverdraftActivationRecord activation;

    if (!repository.readActivation(activationId, &activation, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACTIVATION_READ_FAILED"),
            error.message);

    if (!activation.found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_NOT_FOUND"),
            QStringLiteral("Overdraft activation does not exist"));

    if (activation.status != QStringLiteral("ACTIVE"))
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_NOT_ACTIVE"),
            QStringLiteral("Only an ACTIVE overdraft activation can be revoked"));

    if (!repository.revokeActivation(
            activationId,
            decisionTimestamp,
            revokedBy.trimmed(),
            reason.trimmed(),
            &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACTIVATION_REVOKE_FAILED"),
            error.message);

    return transaction.commit(completed(
        QStringLiteral("OVERDRAFT_ACTIVATION_REVOKED"),
        QStringLiteral("Overdraft activation revoked"),
        activationId,
        0,
        0,
        QString()));
}

OverdraftPolicyResult OverdraftPolicyService::editCap(
    qint64 activationId,
    const QString& limit,
    const QString& createdBy,
    const QString& changeReason,
    const QString& supersedeReason)
{
    if (activationId <= 0)
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_ACTIVATION_ID"),
            QStringLiteral("activationId must be a positive integer"));

    QString normalizedLimit;

    if (!normalizeLimit(limit, &normalizedLimit))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_LIMIT"),
            QStringLiteral("limit must be a non-negative decimal with at most 8 fractional digits"));

    if (!isValidActor(createdBy))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_CREATED_BY"),
            QStringLiteral("createdBy must contain 1 to 100 characters"));

    if (!isValidReason(changeReason, 200))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_CHANGE_REASON"),
            QStringLiteral("changeReason must contain 1 to 200 characters"));

    if (!isValidReason(supersedeReason, 200))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_SUPERSEDE_REASON"),
            QStringLiteral("supersedeReason must contain 1 to 200 characters"));

    if (!m_unitOfWorkFactory.isConnectionAvailable())
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    std::unique_ptr<IOverdraftPolicyUnitOfWork> unitOfWork =
        m_unitOfWorkFactory.create();

    if (!unitOfWork)
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    TransactionScope transaction(*unitOfWork);
    OperationError error;

    if (!transaction.begin(&error))
        return failed(
            QStringLiteral("OVERDRAFT_TRANSACTION_START_FAILED"),
            error.message);

    IOverdraftPolicyRepository& repository = transaction.policies();

    qint64 productId = 0;
    bool found = false;

    if (!repository.findActivationProduct(
            activationId, &productId, &found, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACTIVATION_READ_FAILED"),
            error.message);

    if (!found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_NOT_FOUND"),
            QStringLiteral("Overdraft activation does not exist"));

    if (!repository.lockProduct(productId, &error))
    {
        if (error.code == PersistenceErrorCode::NotFound)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_PRODUCT_NOT_FOUND"),
                QStringLiteral("Product does not exist"));

        return transaction.fail(
            QStringLiteral("OVERDRAFT_PRODUCT_LOCK_FAILED"),
            error.message);
    }

    QString decisionTimestamp;

    if (!repository.captureTimestamp(&decisionTimestamp, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_TIMESTAMP_FAILED"),
            error.message);

    OverdraftActivationRecord activation;

    if (!repository.readActivation(activationId, &activation, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACTIVATION_READ_FAILED"),
            error.message);

    if (!activation.found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_NOT_FOUND"),
            QStringLiteral("Overdraft activation does not exist"));

    if (activation.status != QStringLiteral("ACTIVE"))
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_NOT_ACTIVE"),
            QStringLiteral("A cap can only be edited on an ACTIVE overdraft activation"));

    // A row can still be marked ACTIVE after its scheduled expiry. Reject it
    // before touching any cap version. The comparison runs in PostgreSQL at
    // full precision and treats effective_to == writer timestamp as expired.
    if (!activation.effectiveTo.isEmpty())
    {
        int expiredComparison = 0;

        if (!repository.compareTimestamps(
                activation.effectiveTo,
                decisionTimestamp,
                &expiredComparison,
                &error))
            return transaction.fail(
                QStringLiteral("OVERDRAFT_TIMESTAMP_COMPARE_FAILED"),
                error.message);

        if (expiredComparison <= 0)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_ACTIVATION_EXPIRED"),
                QStringLiteral("A cap cannot be edited on a naturally expired overdraft activation"));
    }

    OverdraftCapRecord currentCap;

    if (!repository.readCurrentCap(activationId, &currentCap, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_CAP_READ_FAILED"),
            error.message);

    if (!currentCap.found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_CAP_NOT_FOUND"),
            QStringLiteral("The overdraft activation has no current cap"));

    if (!repository.supersedeCap(
            currentCap.id,
            decisionTimestamp,
            createdBy.trimmed(),
            supersedeReason.trimmed(),
            &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_CAP_SUPERSEDE_FAILED"),
            error.message);

    // The new cap keeps the same activation id.
    qint64 policyId = 0;

    if (!repository.insertCap(
            activationId,
            normalizedLimit,
            decisionTimestamp,
            createdBy.trimmed(),
            changeReason.trimmed(),
            &policyId,
            &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_CAP_INSERT_FAILED"),
            error.message);

    return transaction.commit(completed(
        QStringLiteral("OVERDRAFT_CAP_UPDATED"),
        QStringLiteral("Overdraft cap updated"),
        activationId,
        policyId,
        0,
        normalizedLimit));
}

OverdraftPolicyResult OverdraftPolicyService::createGrant(
    qint64 accountId,
    qint64 activationId,
    const QString& limit,
    const QString& effectiveTo,
    const QString& createdBy,
    const QString& changeReason)
{
    if (accountId <= 0)
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_ACCOUNT_ID"),
            QStringLiteral("accountId must be a positive integer"));

    if (activationId <= 0)
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_ACTIVATION_ID"),
            QStringLiteral("activationId must be a positive integer"));

    QString normalizedLimit;

    if (!normalizeLimit(limit, &normalizedLimit))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_LIMIT"),
            QStringLiteral("limit must be a non-negative decimal with at most 8 fractional digits"));

    if (!isValidActor(createdBy))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_CREATED_BY"),
            QStringLiteral("createdBy must contain 1 to 100 characters"));

    if (!isValidReason(changeReason, 200))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_CHANGE_REASON"),
            QStringLiteral("changeReason must contain 1 to 200 characters"));

    const QString effectiveToValue = effectiveTo.trimmed();

    if (!effectiveToValue.isEmpty() && !isValidTimestamp(effectiveToValue))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_EXPIRY"),
            QStringLiteral("effectiveTo must be an ISO-8601 timestamp with an explicit timezone"));

    if (!m_unitOfWorkFactory.isConnectionAvailable())
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    std::unique_ptr<IOverdraftPolicyUnitOfWork> unitOfWork =
        m_unitOfWorkFactory.create();

    if (!unitOfWork)
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    TransactionScope transaction(*unitOfWork);
    OperationError error;

    if (!transaction.begin(&error))
        return failed(
            QStringLiteral("OVERDRAFT_TRANSACTION_START_FAILED"),
            error.message);

    IOverdraftPolicyRepository& repository = transaction.policies();

    // Grant writes take the account row FOR UPDATE, then the product row
    // FOR SHARE.
    if (!repository.lockAccount(accountId, &error))
    {
        if (error.code == PersistenceErrorCode::NotFound)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_ACCOUNT_NOT_FOUND"),
                QStringLiteral("Account does not exist"));

        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACCOUNT_LOCK_FAILED"),
            error.message);
    }

    qint64 accountProductId = 0;
    bool found = false;

    if (!repository.findAccountProduct(
            accountId, &accountProductId, &found, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACCOUNT_READ_FAILED"),
            error.message);

    if (!found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACCOUNT_NOT_FOUND"),
            QStringLiteral("Account does not exist"));

    if (!repository.lockProductShared(accountProductId, &error))
    {
        if (error.code == PersistenceErrorCode::NotFound)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_PRODUCT_NOT_FOUND"),
                QStringLiteral("Product does not exist"));

        return transaction.fail(
            QStringLiteral("OVERDRAFT_PRODUCT_LOCK_FAILED"),
            error.message);
    }

    QString decisionTimestamp;

    if (!repository.captureTimestamp(&decisionTimestamp, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_TIMESTAMP_FAILED"),
            error.message);

    OverdraftActivationRecord activation;

    if (!repository.readActivation(activationId, &activation, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACTIVATION_READ_FAILED"),
            error.message);

    if (!activation.found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_NOT_FOUND"),
            QStringLiteral("Overdraft activation does not exist"));

    if (activation.productId != accountProductId)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_PRODUCT_MISMATCH"),
            QStringLiteral("The overdraft activation does not belong to the account product"));

    if (activation.status != QStringLiteral("ACTIVE"))
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_NOT_ACTIVE"),
            QStringLiteral("A grant can only be created on an ACTIVE overdraft activation"));

    if (!activation.effectiveTo.isEmpty())
    {
        int expiredComparison = 0;

        if (!repository.compareTimestamps(
                activation.effectiveTo,
                decisionTimestamp,
                &expiredComparison,
                &error))
            return transaction.fail(
                QStringLiteral("OVERDRAFT_TIMESTAMP_COMPARE_FAILED"),
                error.message);

        if (expiredComparison <= 0)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_ACTIVATION_EXPIRED"),
                QStringLiteral("A grant cannot be created on a naturally expired activation"));
    }

    OverdraftGrantRecord currentGrant;

    if (!repository.readCurrentGrant(
            accountId, activationId, &currentGrant, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_GRANT_READ_FAILED"),
            error.message);

    if (currentGrant.found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_GRANT_ALREADY_EXISTS"),
            QStringLiteral("An active grant already exists for this account and activation; use replacement"));

    if (!effectiveToValue.isEmpty())
    {
        int comparison = 0;

        if (!repository.compareTimestamps(
                effectiveToValue, decisionTimestamp, &comparison, &error))
            return transaction.fail(
                QStringLiteral("OVERDRAFT_TIMESTAMP_COMPARE_FAILED"),
                error.message);

        if (comparison <= 0)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_INVALID_EXPIRY"),
                QStringLiteral("effectiveTo must be later than the grant start"));

        if (!activation.effectiveTo.isEmpty())
        {
            if (!repository.compareTimestamps(
                    effectiveToValue,
                    activation.effectiveTo,
                    &comparison,
                    &error))
                return transaction.fail(
                    QStringLiteral("OVERDRAFT_TIMESTAMP_COMPARE_FAILED"),
                    error.message);

            if (comparison > 0)
                return transaction.reject(
                    QStringLiteral("OVERDRAFT_GRANT_EXPIRY_BEYOND_ACTIVATION"),
                    QStringLiteral("The grant expiry cannot be later than the activation expiry"));
        }
    }
    else if (!activation.effectiveTo.isEmpty())
    {
        // The schema requires a grant expiry that does not exceed the
        // activation expiry when the activation itself expires.
        return transaction.reject(
            QStringLiteral("OVERDRAFT_GRANT_EXPIRY_REQUIRED"),
            QStringLiteral("effectiveTo is required because the activation has an expiry"));
    }

    qint64 grantId = 0;

    if (!repository.insertGrant(
            accountId,
            activationId,
            normalizedLimit,
            decisionTimestamp,
            effectiveToValue,
            createdBy.trimmed(),
            changeReason.trimmed(),
            &grantId,
            &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_GRANT_INSERT_FAILED"),
            error.message);

    return transaction.commit(completed(
        QStringLiteral("OVERDRAFT_GRANT_CREATED"),
        QStringLiteral("Overdraft grant created"),
        activationId,
        0,
        grantId,
        normalizedLimit));
}

OverdraftPolicyResult OverdraftPolicyService::replaceGrant(
    qint64 accountId,
    qint64 activationId,
    const QString& limit,
    const QString& effectiveTo,
    const QString& createdBy,
    const QString& changeReason,
    const QString& supersedeReason)
{
    if (accountId <= 0)
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_ACCOUNT_ID"),
            QStringLiteral("accountId must be a positive integer"));

    if (activationId <= 0)
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_ACTIVATION_ID"),
            QStringLiteral("activationId must be a positive integer"));

    QString normalizedLimit;

    if (!normalizeLimit(limit, &normalizedLimit))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_LIMIT"),
            QStringLiteral("limit must be a non-negative decimal with at most 8 fractional digits"));

    if (!isValidActor(createdBy))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_CREATED_BY"),
            QStringLiteral("createdBy must contain 1 to 100 characters"));

    if (!isValidReason(changeReason, 200))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_CHANGE_REASON"),
            QStringLiteral("changeReason must contain 1 to 200 characters"));

    if (!isValidReason(supersedeReason, 200))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_SUPERSEDE_REASON"),
            QStringLiteral("supersedeReason must contain 1 to 200 characters"));

    const QString effectiveToValue = effectiveTo.trimmed();

    if (!effectiveToValue.isEmpty() && !isValidTimestamp(effectiveToValue))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_EXPIRY"),
            QStringLiteral("effectiveTo must be an ISO-8601 timestamp with an explicit timezone"));

    if (!m_unitOfWorkFactory.isConnectionAvailable())
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    std::unique_ptr<IOverdraftPolicyUnitOfWork> unitOfWork =
        m_unitOfWorkFactory.create();

    if (!unitOfWork)
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    TransactionScope transaction(*unitOfWork);
    OperationError error;

    if (!transaction.begin(&error))
        return failed(
            QStringLiteral("OVERDRAFT_TRANSACTION_START_FAILED"),
            error.message);

    IOverdraftPolicyRepository& repository = transaction.policies();

    if (!repository.lockAccount(accountId, &error))
    {
        if (error.code == PersistenceErrorCode::NotFound)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_ACCOUNT_NOT_FOUND"),
                QStringLiteral("Account does not exist"));

        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACCOUNT_LOCK_FAILED"),
            error.message);
    }

    qint64 accountProductId = 0;
    bool found = false;

    if (!repository.findAccountProduct(
            accountId, &accountProductId, &found, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACCOUNT_READ_FAILED"),
            error.message);

    if (!found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACCOUNT_NOT_FOUND"),
            QStringLiteral("Account does not exist"));

    if (!repository.lockProductShared(accountProductId, &error))
    {
        if (error.code == PersistenceErrorCode::NotFound)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_PRODUCT_NOT_FOUND"),
                QStringLiteral("Product does not exist"));

        return transaction.fail(
            QStringLiteral("OVERDRAFT_PRODUCT_LOCK_FAILED"),
            error.message);
    }

    QString decisionTimestamp;

    if (!repository.captureTimestamp(&decisionTimestamp, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_TIMESTAMP_FAILED"),
            error.message);

    OverdraftActivationRecord activation;

    if (!repository.readActivation(activationId, &activation, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACTIVATION_READ_FAILED"),
            error.message);

    if (!activation.found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_NOT_FOUND"),
            QStringLiteral("Overdraft activation does not exist"));

    if (activation.productId != accountProductId)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_PRODUCT_MISMATCH"),
            QStringLiteral("The overdraft activation does not belong to the account product"));

    if (activation.status != QStringLiteral("ACTIVE"))
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACTIVATION_NOT_ACTIVE"),
            QStringLiteral("A grant can only be replaced on an ACTIVE overdraft activation"));

    if (!activation.effectiveTo.isEmpty())
    {
        int expiredComparison = 0;

        if (!repository.compareTimestamps(
                activation.effectiveTo,
                decisionTimestamp,
                &expiredComparison,
                &error))
            return transaction.fail(
                QStringLiteral("OVERDRAFT_TIMESTAMP_COMPARE_FAILED"),
                error.message);

        if (expiredComparison <= 0)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_ACTIVATION_EXPIRED"),
                QStringLiteral("A grant cannot be replaced on a naturally expired activation"));
    }

    OverdraftGrantRecord currentGrant;

    if (!repository.readCurrentGrant(
            accountId, activationId, &currentGrant, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_GRANT_READ_FAILED"),
            error.message);

    if (!currentGrant.found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_GRANT_NOT_FOUND"),
            QStringLiteral("No active grant exists for this account and activation"));

    if (!effectiveToValue.isEmpty())
    {
        int comparison = 0;

        if (!repository.compareTimestamps(
                effectiveToValue, decisionTimestamp, &comparison, &error))
            return transaction.fail(
                QStringLiteral("OVERDRAFT_TIMESTAMP_COMPARE_FAILED"),
                error.message);

        if (comparison <= 0)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_INVALID_EXPIRY"),
                QStringLiteral("effectiveTo must be later than the grant start"));

        if (!activation.effectiveTo.isEmpty())
        {
            if (!repository.compareTimestamps(
                    effectiveToValue,
                    activation.effectiveTo,
                    &comparison,
                    &error))
                return transaction.fail(
                    QStringLiteral("OVERDRAFT_TIMESTAMP_COMPARE_FAILED"),
                    error.message);

            if (comparison > 0)
                return transaction.reject(
                    QStringLiteral("OVERDRAFT_GRANT_EXPIRY_BEYOND_ACTIVATION"),
                    QStringLiteral("The grant expiry cannot be later than the activation expiry"));
        }
    }
    else if (!activation.effectiveTo.isEmpty())
    {
        return transaction.reject(
            QStringLiteral("OVERDRAFT_GRANT_EXPIRY_REQUIRED"),
            QStringLiteral("effectiveTo is required because the activation has an expiry"));
    }

    if (!repository.supersedeGrant(
            currentGrant.id,
            decisionTimestamp,
            createdBy.trimmed(),
            supersedeReason.trimmed(),
            &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_GRANT_SUPERSEDE_FAILED"),
            error.message);

    qint64 grantId = 0;

    if (!repository.insertGrant(
            accountId,
            activationId,
            normalizedLimit,
            decisionTimestamp,
            effectiveToValue,
            createdBy.trimmed(),
            changeReason.trimmed(),
            &grantId,
            &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_GRANT_INSERT_FAILED"),
            error.message);

    return transaction.commit(completed(
        QStringLiteral("OVERDRAFT_GRANT_REPLACED"),
        QStringLiteral("Overdraft grant replaced"),
        activationId,
        0,
        grantId,
        normalizedLimit));
}

OverdraftPolicyResult OverdraftPolicyService::revokeGrant(
    qint64 accountId,
    qint64 activationId,
    const QString& revokedBy,
    const QString& reason)
{
    if (accountId <= 0)
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_ACCOUNT_ID"),
            QStringLiteral("accountId must be a positive integer"));

    if (activationId <= 0)
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_ACTIVATION_ID"),
            QStringLiteral("activationId must be a positive integer"));

    if (!isValidActor(revokedBy))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_REVOKED_BY"),
            QStringLiteral("revokedBy must contain 1 to 100 characters"));

    if (!isValidReason(reason, 200))
        return rejected(
            QStringLiteral("OVERDRAFT_INVALID_REVOKE_REASON"),
            QStringLiteral("reason must contain 1 to 200 characters"));

    if (!m_unitOfWorkFactory.isConnectionAvailable())
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    std::unique_ptr<IOverdraftPolicyUnitOfWork> unitOfWork =
        m_unitOfWorkFactory.create();

    if (!unitOfWork)
        return failed(
            QStringLiteral("OVERDRAFT_DATABASE_UNAVAILABLE"),
            QStringLiteral("Database connection is not open"));

    TransactionScope transaction(*unitOfWork);
    OperationError error;

    if (!transaction.begin(&error))
        return failed(
            QStringLiteral("OVERDRAFT_TRANSACTION_START_FAILED"),
            error.message);

    IOverdraftPolicyRepository& repository = transaction.policies();

    if (!repository.lockAccount(accountId, &error))
    {
        if (error.code == PersistenceErrorCode::NotFound)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_ACCOUNT_NOT_FOUND"),
                QStringLiteral("Account does not exist"));

        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACCOUNT_LOCK_FAILED"),
            error.message);
    }

    qint64 accountProductId = 0;
    bool found = false;

    if (!repository.findAccountProduct(
            accountId, &accountProductId, &found, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_ACCOUNT_READ_FAILED"),
            error.message);

    if (!found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_ACCOUNT_NOT_FOUND"),
            QStringLiteral("Account does not exist"));

    if (!repository.lockProductShared(accountProductId, &error))
    {
        if (error.code == PersistenceErrorCode::NotFound)
            return transaction.reject(
                QStringLiteral("OVERDRAFT_PRODUCT_NOT_FOUND"),
                QStringLiteral("Product does not exist"));

        return transaction.fail(
            QStringLiteral("OVERDRAFT_PRODUCT_LOCK_FAILED"),
            error.message);
    }

    QString decisionTimestamp;

    if (!repository.captureTimestamp(&decisionTimestamp, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_TIMESTAMP_FAILED"),
            error.message);

    OverdraftGrantRecord currentGrant;

    if (!repository.readCurrentGrant(
            accountId, activationId, &currentGrant, &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_GRANT_READ_FAILED"),
            error.message);

    if (!currentGrant.found)
        return transaction.reject(
            QStringLiteral("OVERDRAFT_GRANT_NOT_FOUND"),
            QStringLiteral("No active grant exists for this account and activation"));

    if (!repository.revokeGrant(
            currentGrant.id,
            decisionTimestamp,
            revokedBy.trimmed(),
            reason.trimmed(),
            &error))
        return transaction.fail(
            QStringLiteral("OVERDRAFT_GRANT_REVOKE_FAILED"),
            error.message);

    return transaction.commit(completed(
        QStringLiteral("OVERDRAFT_GRANT_REVOKED"),
        QStringLiteral("Overdraft grant revoked"),
        activationId,
        0,
        currentGrant.id,
        QString()));
}
