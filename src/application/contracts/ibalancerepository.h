#ifndef IBALANCEREPOSITORY_H
#define IBALANCEREPOSITORY_H

#include "operationerror.h"

#include <QString>
#include <QtGlobal>

struct BalanceAccountSnapshot
{
    qint64 accountId = 0;
    qint64 currencyId = 0;
    qint64 productId = 0;
    qint64 customerLedgerAccountId = 0;
    QString accountStatus;
    QString productStatus;
    QString customerLedgerStatus;
    QString customerLedgerCategory;
    bool customerLedgerPostable = false;
    qint64 customerLedgerCurrencyId = 0;
    QString activeHolds;
    QString effectiveOverdraftLimit;
    QString ledgerBalance;
    QString minimumBalance;
};

enum class WithdrawalFundsStatus
{
    WithinDepositFunds,
    WithinOverdraftCapacity,
    Insufficient,
    Failed
};

struct WithdrawalFundsResult
{
    WithdrawalFundsStatus status = WithdrawalFundsStatus::Failed;
    OperationError error;
};

// Withdrawal-only overdraft policy. The effective limit is the LEAST of the
// product cap and the account's current, valid grant; if there is no active
// activation or no valid grant the limit is exactly "0". All values are exact
// decimal strings (never routed through a floating-point conversion).
struct WithdrawalOverdraftLimitResult
{
    enum class Status
    {
        Resolved,
        Failed
    };

    Status status = Status::Failed;
    qint64 activationId = 0;
    qint64 policyId = 0;
    qint64 grantId = 0;
    QString productCap;
    QString grantCap;
    QString effectiveLimit = QStringLiteral("0");
    OperationError error;
};

enum class BalanceSnapshotStatus
{
    Found,
    NotFound,
    Failed
};

struct BalanceSnapshotResult
{
    BalanceSnapshotStatus status = BalanceSnapshotStatus::Failed;
    BalanceAccountSnapshot snapshot;
    OperationError error;
};

class IBalanceRepository
{
public:
    virtual ~IBalanceRepository() = default;

    virtual bool lockAccountBalanceRow(
        qint64 accountId,
        OperationError* error
    ) = 0;

    // Withdrawal-only product gate. Must be called after the account row has
    // been locked FOR UPDATE and before the balance/hold locks. It locks the
    // account's product row FOR SHARE so a concurrent product change (which
    // takes product FOR UPDATE) cannot commit between the gate and the policy
    // read. A missing account/product locks nothing and is not an error here;
    // the snapshot load reports the missing state.
    virtual bool lockWithdrawalProductGate(
        qint64 accountId,
        OperationError* error
    ) = 0;

    // Takes exactly one database statement timestamp, in its own statement,
    // after the withdrawal gates are held. The returned text keeps microsecond
    // precision and is bound back as a TIMESTAMPTZ so every overdraft policy
    // predicate in one withdrawal uses the same instant.
    virtual bool captureWithdrawalDecisionTimestamp(
        QString* timestamp,
        OperationError* error
    ) = 0;

    // READ COMMITTED policy read, in a statement separate from the gate
    // acquisition. Resolves the product activation + current cap together with
    // the account's current, valid grant for the given decision timestamp. When
    // there is no active activation/policy, or no valid grant, the effective
    // limit is exactly "0". A database error is reported as Failed.
    virtual WithdrawalOverdraftLimitResult readWithdrawalOverdraftLimit(
        qint64 accountId,
        qint64 productId,
        const QString& decisionTimestamp
    ) = 0;

    virtual BalanceSnapshotResult loadLockedAccountSnapshot(
        qint64 accountId
    ) = 0;

    virtual bool applyDepositIncrement(
        qint64 accountId,
        const QString& amount,
        const QString& activeHolds,
        const QString& effectiveOverdraftLimit,
        OperationError* error
    ) = 0;

    virtual WithdrawalFundsResult checkWithdrawalFunds(
        const QString& amount,
        const QString& ledgerBalance,
        const QString& activeHolds,
        const QString& minimumBalance,
        const QString& effectiveOverdraftLimit
    ) = 0;

    // Fee-bearing withdrawal extension. The deposit funds must cover
    // principal + fee after holds and minimum balance; overdraft capacity is
    // deliberately not consulted. Fee-disabled callers never invoke this.
    // A repository that does not implement it fails closed.
    virtual WithdrawalFundsResult checkWithdrawalFundsWithFee(
        const QString&,
        const QString&,
        const QString&,
        const QString&,
        const QString&)
    {
        WithdrawalFundsResult result;
        result.status = WithdrawalFundsStatus::Failed;
        result.error.code = PersistenceErrorCode::QueryFailed;
        result.error.message =
            QStringLiteral("Fee-bearing withdrawal funds check is not supported");
        return result;
    }

    virtual bool applyWithdrawalDecrement(
        qint64 accountId,
        const QString& amount,
        const QString& activeHolds,
        const QString& effectiveOverdraftLimit,
        OperationError* error
    ) = 0;

    // Fee-bearing withdrawal extension. The customer deposit balance is
    // decremented by principal + fee while the cached available balance keeps
    // the existing effective-overdraft contribution. Fee-disabled callers
    // never invoke this; an unsupported repository fails closed.
    virtual bool applyWithdrawalDecrementWithFee(
        qint64,
        const QString&,
        const QString&,
        const QString&,
        const QString&,
        OperationError*)
    {
        return false;
    }
};

#endif // IBALANCEREPOSITORY_H
