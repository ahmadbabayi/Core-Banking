#include "feeservice.h"

#include <QRegularExpression>

namespace {

bool normalizePositiveDecimal(const QString& input, QString* normalized)
{
    const QString value = input.trimmed();
    static const QRegularExpression pattern(
        QStringLiteral("^(?:0|[1-9][0-9]*)(?:\\.[0-9]{1,8})?$"));

    if (!pattern.match(value).hasMatch() ||
        !value.contains(QRegularExpression(QStringLiteral("[1-9]")))) {
        return false;
    }

    QString decimal = value;
    if (decimal.contains('.')) {
        while (decimal.endsWith('0'))
            decimal.chop(1);
        if (decimal.endsWith('.'))
            decimal.chop(1);
    }

    *normalized = decimal;
    return true;
}

bool isLedgerCode(const QString& value)
{
    static const QRegularExpression pattern(QStringLiteral("^[0-9]{8}$"));
    return pattern.match(value).hasMatch();
}

} // namespace

FeeService::FeeService() = default;

FeeService::FeeService(qint64 currencyId,
                       const QString& fixedFeeAmount,
                       const QString& revenueLedgerAccountCode)
    : m_enabled(true),
      m_currencyId(currencyId),
      m_amount(fixedFeeAmount.trimmed()),
      m_revenueLedgerAccountCode(revenueLedgerAccountCode.trimmed())
{
    QString normalized;
    m_valid = m_currencyId > 0 &&
              normalizePositiveDecimal(m_amount, &normalized) &&
              isLedgerCode(m_revenueLedgerAccountCode);

    if (m_valid)
        m_amount = normalized;
}

bool FeeService::isEnabled() const
{
    return m_enabled;
}

WithdrawalFeeDecision FeeService::evaluate(qint64 accountCurrencyId) const
{
    WithdrawalFeeDecision decision;

    if (!m_enabled) {
        decision.status = WithdrawalFeeDecision::Status::Disabled;
        return decision;
    }

    if (!m_valid) {
        decision.status = WithdrawalFeeDecision::Status::InvalidConfiguration;
        decision.errorCode = QStringLiteral("FEE_CONFIGURATION_INVALID");
        decision.errorMessage =
            QStringLiteral("Withdrawal fee configuration is invalid");
        return decision;
    }

    if (accountCurrencyId != m_currencyId) {
        decision.status = WithdrawalFeeDecision::Status::CurrencyMismatch;
        decision.errorCode = QStringLiteral("FEE_CURRENCY_MISMATCH");
        decision.errorMessage =
            QStringLiteral("Withdrawal fee currency does not match the account currency");
        return decision;
    }

    decision.status = WithdrawalFeeDecision::Status::Applicable;
    decision.amount = m_amount;
    decision.revenueLedgerAccountCode = m_revenueLedgerAccountCode;
    return decision;
}
