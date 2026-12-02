#ifndef FEESERVICE_H
#define FEESERVICE_H

#include <QString>
#include <QtGlobal>

struct WithdrawalFeeDecision
{
    enum class Status
    {
        Disabled,
        Applicable,
        InvalidConfiguration,
        CurrencyMismatch
    };

    Status status = Status::Disabled;
    QString amount;
    QString revenueLedgerAccountCode;
    QString errorCode;
    QString errorMessage;
};

// Fixed, opt-in withdrawal fee. The service is constructed with an explicit
// positive fee amount and a revenue ledger code for exactly one currency.
// There is no default fee amount, no hardcoded ledger id, and no user-supplied
// fee. An invalid configuration fails closed when evaluate() is called.
class FeeService
{
public:
    // Fee-disabled policy. No amount or revenue ledger code is implied.
    FeeService();

    // Explicit fee policy for one currency. The amount must be a positive
    // exact decimal string with at most 8 decimal places and the revenue
    // ledger code must be an 8-digit ledger code. Invalid configuration is
    // retained and reported by evaluate().
    FeeService(qint64 currencyId,
               const QString& fixedFeeAmount,
               const QString& revenueLedgerAccountCode);

    bool isEnabled() const;

    WithdrawalFeeDecision evaluate(qint64 accountCurrencyId) const;

private:
    bool m_enabled = false;
    bool m_valid = false;
    qint64 m_currencyId = 0;
    QString m_amount;
    QString m_revenueLedgerAccountCode;
};

#endif // FEESERVICE_H
