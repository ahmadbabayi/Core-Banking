#ifndef COREBANKING_ACCESSTOKENVALIDATOR_H
#define COREBANKING_ACCESSTOKENVALIDATOR_H

#include "contracts/iaccesstokenvalidator.h"

#include <QByteArray>
#include <QDateTime>
#include <QMap>
#include <QString>

#include <functional>

namespace AccessControl {

// Explicit, local trust configuration. There is intentionally no discovery,
// JWKS URL, issuer metadata URL, or default issuer here.
struct AccessTokenValidatorConfig
{
    QString issuer;
    QString audience;
    QString authorizedParty;
    // kid -> PEM-encoded RSA public key. Only these keys are trusted.
    QMap<QString, QByteArray> trustedPublicKeysPem;
    // Injectable clock so tests can use a deterministic validation time.
    std::function<QDateTime()> clock = [] {
        return QDateTime::currentDateTimeUtc();
    };
};

class AccessTokenValidator : public IAccessTokenValidator
{
public:
    explicit AccessTokenValidator(AccessTokenValidatorConfig config);

    AccessTokenValidationResult validate(const QString& bearerToken) const override;

    // Explicit validation time, useful for deterministic callers and tests.
    AccessTokenValidationResult validateAt(const QString& bearerToken,
                                           const QDateTime& nowUtc) const;

private:
    AccessTokenValidatorConfig m_config;
};

} // namespace AccessControl

#endif // COREBANKING_ACCESSTOKENVALIDATOR_H
