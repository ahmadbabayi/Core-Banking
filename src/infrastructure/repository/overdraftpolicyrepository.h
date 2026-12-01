#ifndef OVERDRAFTPOLICYREPOSITORY_H
#define OVERDRAFTPOLICYREPOSITORY_H

#include "../../application/contracts/ioverdraftpolicyrepository.h"

#include <QSqlDatabase>

class OverdraftPolicyRepository : public IOverdraftPolicyRepository
{
public:
    explicit OverdraftPolicyRepository(const QSqlDatabase& database);

    bool findActivationProduct(
        qint64 activationId,
        qint64* productId,
        bool* found,
        OperationError* error) override;

    bool lockProduct(qint64 productId, OperationError* error) override;
    bool lockProductShared(qint64 productId, OperationError* error) override;
    bool lockAccount(qint64 accountId, OperationError* error) override;

    bool findAccountProduct(
        qint64 accountId,
        qint64* productId,
        bool* found,
        OperationError* error) override;
    bool captureTimestamp(
        QString* timestamp,
        OperationError* error) override;
    bool readActivation(
        qint64 activationId,
        OverdraftActivationRecord* record,
        OperationError* error) override;
    bool readActiveActivation(
        qint64 productId,
        OverdraftActivationRecord* record,
        OperationError* error) override;
    bool readCurrentCap(
        qint64 activationId,
        OverdraftCapRecord* record,
        OperationError* error) override;
    bool readCurrentGrant(
        qint64 accountId,
        qint64 activationId,
        OverdraftGrantRecord* record,
        OperationError* error) override;
    bool compareTimestamps(
        const QString& left,
        const QString& right,
        int* comparison,
        OperationError* error) override;

    bool insertActivation(
        qint64 productId,
        const QString& effectiveFrom,
        const QString& effectiveTo,
        const QString& createdBy,
        qint64* newId,
        OperationError* error) override;
    bool insertCap(
        qint64 activationId,
        const QString& limitAmount,
        const QString& createdAt,
        const QString& createdBy,
        const QString& changeReason,
        qint64* newId,
        OperationError* error) override;
    bool closeExpiredActivation(
        qint64 activationId,
        const QString& revokedAt,
        const QString& revokedBy,
        const QString& reason,
        OperationError* error) override;
    bool revokeActivation(
        qint64 activationId,
        const QString& revokedAt,
        const QString& revokedBy,
        const QString& reason,
        OperationError* error) override;
    bool supersedeCap(
        qint64 policyId,
        const QString& supersededAt,
        const QString& supersededBy,
        const QString& reason,
        OperationError* error) override;
    bool insertGrant(
        qint64 accountId,
        qint64 activationId,
        const QString& limitAmount,
        const QString& effectiveFrom,
        const QString& effectiveTo,
        const QString& createdBy,
        const QString& changeReason,
        qint64* newId,
        OperationError* error) override;
    bool supersedeGrant(
        qint64 grantId,
        const QString& supersededAt,
        const QString& supersededBy,
        const QString& reason,
        OperationError* error) override;
    bool revokeGrant(
        qint64 grantId,
        const QString& revokedAt,
        const QString& revokedBy,
        const QString& reason,
        OperationError* error) override;

private:
    QSqlDatabase db;
};

#endif // OVERDRAFTPOLICYREPOSITORY_H
