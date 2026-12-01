#ifndef IOVERDRAFTPOLICYREPOSITORY_H
#define IOVERDRAFTPOLICYREPOSITORY_H

#include "operationerror.h"

#include <QString>
#include <QtGlobal>

// Read models for the withdrawal-only overdraft policy. All timestamps are
// exact text in the form "YYYY-MM-DD HH24:MI:SS.US+00" (or empty when the
// column is NULL) and all limits are exact decimal text, so no value passes
// through a floating-point type.
struct OverdraftActivationRecord
{
    bool found = false;
    qint64 id = 0;
    qint64 productId = 0;
    QString status;
    QString effectiveFrom;
    QString effectiveTo;
    QString revokedAt;
};

struct OverdraftCapRecord
{
    bool found = false;
    qint64 id = 0;
    qint64 activationId = 0;
    QString limitAmount;
};

struct OverdraftGrantRecord
{
    bool found = false;
    qint64 id = 0;
    qint64 accountId = 0;
    qint64 activationId = 0;
    QString limitAmount;
    QString state;
    QString effectiveFrom;
    QString effectiveTo;
};

// Internal (non-HTTP) write surface for the withdrawal-only overdraft policy.
// Every method is a single SQL statement so the caller can keep the required
// lock order and one transaction per operation. A missing row is reported as
// a successful call with found=false (for reads) or as
// PersistenceErrorCode::NotFound (for locks and guarded updates).
class IOverdraftPolicyRepository
{
public:
    virtual ~IOverdraftPolicyRepository() = default;

    // Pre-lock lookup: resolves which product row to lock for an activation.
    virtual bool findActivationProduct(
        qint64 activationId,
        qint64* productId,
        bool* found,
        OperationError* error
    ) = 0;

    // Locks. Product writes take the product row FOR UPDATE; grant writes take
    // the account row FOR UPDATE and then the product row FOR SHARE.
    virtual bool lockProduct(qint64 productId, OperationError* error) = 0;
    virtual bool lockProductShared(qint64 productId, OperationError* error) = 0;
    virtual bool lockAccount(qint64 accountId, OperationError* error) = 0;

    // Post-lock reads, each in its own statement.
    virtual bool findAccountProduct(
        qint64 accountId,
        qint64* productId,
        bool* found,
        OperationError* error
    ) = 0;
    virtual bool captureTimestamp(
        QString* timestamp,
        OperationError* error
    ) = 0;
    virtual bool readActivation(
        qint64 activationId,
        OverdraftActivationRecord* record,
        OperationError* error
    ) = 0;
    virtual bool readActiveActivation(
        qint64 productId,
        OverdraftActivationRecord* record,
        OperationError* error
    ) = 0;
    virtual bool readCurrentCap(
        qint64 activationId,
        OverdraftCapRecord* record,
        OperationError* error
    ) = 0;
    virtual bool readCurrentGrant(
        qint64 accountId,
        qint64 activationId,
        OverdraftGrantRecord* record,
        OperationError* error
    ) = 0;
    virtual bool compareTimestamps(
        const QString& left,
        const QString& right,
        int* comparison,
        OperationError* error
    ) = 0;

    // Writes. effective_from and created_at are always the same captured
    // decision timestamp. closeExpiredActivation never changes effective_to.
    virtual bool insertActivation(
        qint64 productId,
        const QString& effectiveFrom,
        const QString& effectiveTo,
        const QString& createdBy,
        qint64* newId,
        OperationError* error
    ) = 0;
    virtual bool insertCap(
        qint64 activationId,
        const QString& limitAmount,
        const QString& createdAt,
        const QString& createdBy,
        const QString& changeReason,
        qint64* newId,
        OperationError* error
    ) = 0;
    virtual bool closeExpiredActivation(
        qint64 activationId,
        const QString& revokedAt,
        const QString& revokedBy,
        const QString& reason,
        OperationError* error
    ) = 0;
    virtual bool revokeActivation(
        qint64 activationId,
        const QString& revokedAt,
        const QString& revokedBy,
        const QString& reason,
        OperationError* error
    ) = 0;
    virtual bool supersedeCap(
        qint64 policyId,
        const QString& supersededAt,
        const QString& supersededBy,
        const QString& reason,
        OperationError* error
    ) = 0;
    virtual bool insertGrant(
        qint64 accountId,
        qint64 activationId,
        const QString& limitAmount,
        const QString& effectiveFrom,
        const QString& effectiveTo,
        const QString& createdBy,
        const QString& changeReason,
        qint64* newId,
        OperationError* error
    ) = 0;
    virtual bool supersedeGrant(
        qint64 grantId,
        const QString& supersededAt,
        const QString& supersededBy,
        const QString& reason,
        OperationError* error
    ) = 0;
    virtual bool revokeGrant(
        qint64 grantId,
        const QString& revokedAt,
        const QString& revokedBy,
        const QString& reason,
        OperationError* error
    ) = 0;
};

#endif // IOVERDRAFTPOLICYREPOSITORY_H
