#ifndef OVERDRAFTPOLICYSERVICE_H
#define OVERDRAFTPOLICYSERVICE_H

#include "contracts/ioverdraftpolicyunitofwork.h"

#include <QString>
#include <QtGlobal>

// Result of one internal overdraft-policy write operation.
//   Completed: the transaction committed.
//   Rejected:  a business/validation rule refused the operation; nothing was
//              committed and the transaction was rolled back.
//   Failed:    a database or infrastructure error occurred; nothing was
//              committed and the transaction was rolled back.
struct OverdraftPolicyResult
{
    enum class Status
    {
        Completed,
        Rejected,
        Failed
    };

    Status status = Status::Failed;
    QString code;
    QString message;
    qint64 activationId = 0;
    qint64 policyId = 0;
    qint64 grantId = 0;
    QString effectiveLimit;
};

// Internal write operations for the withdrawal-only overdraft policy. No HTTP
// route, authentication, role, or privilege is added by this service.
//
// Lock order:
//   * product operations: product FOR UPDATE.
//   * grant operations:   account FOR UPDATE, then product FOR SHARE.
// One database timestamp is captured after the locks and reused for every
// write in the operation. Each operation is one transaction; any failure after
// closing or superseding a row rolls the whole operation back.
class OverdraftPolicyService
{
public:
    explicit OverdraftPolicyService(
        IOverdraftPolicyUnitOfWorkFactory& unitOfWorkFactory);

    // Creates a new ACTIVE activation and its initial cap. Refuses when any
    // ACTIVE activation already exists for the product (including a naturally
    // expired one, which must go through reactivateProduct).
    OverdraftPolicyResult activateProduct(
        qint64 productId,
        const QString& limit,
        const QString& effectiveTo,
        const QString& createdBy,
        const QString& changeReason);

    // Closes a naturally expired ACTIVE activation under the product lock
    // without changing its original effective_to, then inserts a new
    // activation and its initial cap with a new activation id.
    OverdraftPolicyResult reactivateProduct(
        qint64 productId,
        const QString& limit,
        const QString& effectiveTo,
        const QString& createdBy,
        const QString& changeReason,
        const QString& closeReason);

    // Revokes an ACTIVE activation. effective_to is never rewritten.
    OverdraftPolicyResult revokeActivation(
        qint64 activationId,
        const QString& revokedBy,
        const QString& reason);

    // Supersedes the current cap and inserts a new current cap that keeps the
    // same activation id.
    OverdraftPolicyResult editCap(
        qint64 activationId,
        const QString& limit,
        const QString& createdBy,
        const QString& changeReason,
        const QString& supersedeReason);

    // Creates the first ACTIVE grant for (account, activation).
    OverdraftPolicyResult createGrant(
        qint64 accountId,
        qint64 activationId,
        const QString& limit,
        const QString& effectiveTo,
        const QString& createdBy,
        const QString& changeReason);

    // Supersedes the current ACTIVE grant and inserts a replacement.
    OverdraftPolicyResult replaceGrant(
        qint64 accountId,
        qint64 activationId,
        const QString& limit,
        const QString& effectiveTo,
        const QString& createdBy,
        const QString& changeReason,
        const QString& supersedeReason);

    // Revokes the current ACTIVE grant.
    OverdraftPolicyResult revokeGrant(
        qint64 accountId,
        qint64 activationId,
        const QString& revokedBy,
        const QString& reason);

private:
    IOverdraftPolicyUnitOfWorkFactory& m_unitOfWorkFactory;
};

#endif // OVERDRAFTPOLICYSERVICE_H
