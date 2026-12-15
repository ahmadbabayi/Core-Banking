#ifndef COREBANKING_IACCESSTOKENVALIDATOR_H
#define COREBANKING_IACCESSTOKENVALIDATOR_H

#include <QString>

#include <optional>

namespace AccessControl {

// The only identity facts a validated access token may contribute to Core.
// It deliberately carries no roles, scopes, customer identifiers, or
// authorization decisions.
struct ValidatedAccessToken
{
    QString issuer;
    QString subject;
};

enum class AccessTokenValidationError
{
    None,
    MalformedToken,
    UnsupportedAlgorithm,
    UnknownKey,
    InvalidSignature,
    WrongIssuer,
    WrongAudience,
    WrongAuthorizedParty,
    MissingSubject,
    InvalidExpiration,
    ExpiredToken,
    NotYetValid,
    IssuedInFuture,
    IdTokenRejected
};

struct AccessTokenValidationResult
{
    std::optional<ValidatedAccessToken> token;
    AccessTokenValidationError error = AccessTokenValidationError::MalformedToken;

    bool ok() const { return token.has_value(); }
};

// Validates a Bearer JWT against explicitly configured trust material.
// Implementations must fail closed and must never fetch keys or URLs supplied
// by the token. Validation is not authentication of a person, does not imply
// ownership of any account, and does not grant deposit authorization.
class IAccessTokenValidator
{
public:
    virtual ~IAccessTokenValidator() = default;

    virtual AccessTokenValidationResult validate(const QString& bearerToken) const = 0;
};

} // namespace AccessControl

#endif // COREBANKING_IACCESSTOKENVALIDATOR_H
