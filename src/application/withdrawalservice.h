#ifndef WITHDRAWALSERVICE_H
#define WITHDRAWALSERVICE_H

#include "feeservice.h"

#include "contracts/actorcontext.h"

#include <QString>
#include <QtGlobal>
#include <optional>

class ITransactionUnitOfWorkFactory;

struct WithdrawalResult
{
    enum class Status {
        Completed,
        Rejected,
        Failed
    };

    Status status = Status::Failed;
    qint64 transactionId = 0;
    QString transactionNumber;
    QString code;
    QString message;
};

// Debits an active customer account and credits a configured settlement
// asset ledger account. Financial changes are committed atomically.
class WithdrawalService
{
public:
    // Fee-disabled wiring: no fee is charged.
    WithdrawalService(ITransactionUnitOfWorkFactory& unitOfWorkFactory,
                      const QString& settlementLedgerAccountCode);

    // Opt-in fixed withdrawal fee for one currency. The fee is never supplied
    // by the API caller.
    WithdrawalService(ITransactionUnitOfWorkFactory& unitOfWorkFactory,
                      const QString& settlementLedgerAccountCode,
                      const FeeService& feeService);

    WithdrawalResult withdraw(qint64 accountId,
                              const QString& amount,
                              const QString& description,
                              const QString& idempotencyKey,
                              const std::optional<AccessControl::ActorContext>& attribution = std::nullopt);

private:
    ITransactionUnitOfWorkFactory& m_unitOfWorkFactory;
    QString m_settlementLedgerAccountCode;
    FeeService m_feeService;
};

#endif // WITHDRAWALSERVICE_H
