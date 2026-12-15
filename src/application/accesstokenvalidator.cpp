#include "accesstokenvalidator.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>

#include <cmath>

namespace AccessControl {
namespace {

constexpr const char* kAccessTokenType = "Bearer";
constexpr const char* kIdTokenType = "ID";

int base64UrlValue(char c)
{
    if (c >= 'A' && c <= 'Z')
        return c - 'A';
    if (c >= 'a' && c <= 'z')
        return 26 + (c - 'a');
    if (c >= '0' && c <= '9')
        return 52 + (c - '0');
    if (c == '-')
        return 62;
    if (c == '_')
        return 63;
    return -1;
}

// Strict, unpadded base64url decoding. Padding, whitespace, and any other
// character are rejected rather than silently ignored.
bool decodeBase64Url(const QByteArray& input, QByteArray& output)
{
    if (input.isEmpty() || input.size() % 4 == 1)
        return false;

    output.clear();
    int buffer = 0;
    int bits = 0;
    for (char c : input)
    {
        const int value = base64UrlValue(c);
        if (value < 0)
            return false;

        buffer = ((buffer << 6) | value) & 0x3FFF;
        bits += 6;
        if (bits >= 8)
        {
            bits -= 8;
            output.append(static_cast<char>((buffer >> bits) & 0xFF));
        }
    }
    return true;
}

bool parseJsonObject(const QByteArray& bytes, QJsonObject& object)
{
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
        return false;

    object = document.object();
    return true;
}

bool verifyRs256Signature(const QByteArray& signingInput,
                          const QByteArray& signature,
                          const QByteArray& publicKeyPem)
{
    if (signature.isEmpty() || publicKeyPem.isEmpty())
        return false;

    BIO* bio = BIO_new_mem_buf(publicKeyPem.constData(), publicKeyPem.size());
    if (bio == nullptr)
        return false;

    EVP_PKEY* publicKey = PEM_read_bio_PUBKEY(bio, nullptr, nullptr, nullptr);
    BIO_free(bio);
    if (publicKey == nullptr)
        return false;

    bool verified = false;
    EVP_MD_CTX* context = EVP_MD_CTX_new();
    if (context != nullptr)
    {
        EVP_PKEY_CTX* keyContext = nullptr;
        if (EVP_DigestVerifyInit(context, &keyContext, EVP_sha256(), nullptr,
                                 publicKey) == 1 &&
            keyContext != nullptr &&
            EVP_PKEY_base_id(publicKey) == EVP_PKEY_RSA &&
            EVP_PKEY_CTX_set_rsa_padding(keyContext, RSA_PKCS1_PADDING) > 0)
        {
            verified = EVP_DigestVerify(
                           context,
                           reinterpret_cast<const unsigned char*>(signature.constData()),
                           static_cast<size_t>(signature.size()),
                           reinterpret_cast<const unsigned char*>(signingInput.constData()),
                           static_cast<size_t>(signingInput.size())) == 1;
        }
        EVP_MD_CTX_free(context);
    }

    EVP_PKEY_free(publicKey);
    return verified;
}

bool audienceMatches(const QJsonValue& audience, const QString& expected)
{
    if (audience.isString())
        return audience.toString() == expected;

    if (!audience.isArray())
        return false;

    const QJsonArray values = audience.toArray();
    bool found = false;
    for (const QJsonValue& value : values)
    {
        if (!value.isString())
            return false;
        if (value.toString() == expected)
            found = true;
    }
    return found;
}

bool numericDate(const QJsonValue& value, double& result)
{
    if (!value.isDouble())
        return false;

    const double number = value.toDouble();
    if (!std::isfinite(number))
        return false;

    result = number;
    return true;
}

AccessTokenValidationResult failure(AccessTokenValidationError error)
{
    AccessTokenValidationResult result;
    result.error = error;
    return result;
}

AccessTokenValidationResult success(const QString& issuer, const QString& subject)
{
    AccessTokenValidationResult result;
    result.token = ValidatedAccessToken{issuer, subject};
    result.error = AccessTokenValidationError::None;
    return result;
}

} // namespace

AccessTokenValidator::AccessTokenValidator(AccessTokenValidatorConfig config)
    : m_config(std::move(config))
{
}

AccessTokenValidationResult AccessTokenValidator::validate(const QString& bearerToken) const
{
    const QDateTime now = m_config.clock ? m_config.clock() : QDateTime::currentDateTimeUtc();
    return validateAt(bearerToken, now);
}

AccessTokenValidationResult AccessTokenValidator::validateAt(const QString& bearerToken,
                                                             const QDateTime& nowUtc) const
{
    QString token = bearerToken.trimmed();
    if (token.startsWith(QStringLiteral("Bearer "), Qt::CaseInsensitive))
        token = token.mid(7).trimmed();

    if (token.isEmpty())
        return failure(AccessTokenValidationError::MalformedToken);

    const QList<QByteArray> segments = token.toUtf8().split('.');
    if (segments.size() != 3 || segments.at(0).isEmpty() ||
        segments.at(1).isEmpty() || segments.at(2).isEmpty())
    {
        return failure(AccessTokenValidationError::MalformedToken);
    }

    QByteArray headerBytes;
    QByteArray payloadBytes;
    QByteArray signatureBytes;
    if (!decodeBase64Url(segments.at(0), headerBytes) ||
        !decodeBase64Url(segments.at(1), payloadBytes) ||
        !decodeBase64Url(segments.at(2), signatureBytes))
    {
        return failure(AccessTokenValidationError::MalformedToken);
    }

    QJsonObject header;
    QJsonObject payload;
    if (!parseJsonObject(headerBytes, header) ||
        !parseJsonObject(payloadBytes, payload))
    {
        return failure(AccessTokenValidationError::MalformedToken);
    }

    const QJsonValue algorithmValue = header.value(QStringLiteral("alg"));
    if (!algorithmValue.isString() ||
        algorithmValue.toString() != QStringLiteral("RS256"))
    {
        return failure(AccessTokenValidationError::UnsupportedAlgorithm);
    }

    const QJsonValue keyIdValue = header.value(QStringLiteral("kid"));
    if (!keyIdValue.isString() || keyIdValue.toString().trimmed().isEmpty())
        return failure(AccessTokenValidationError::UnknownKey);

    const QString keyId = keyIdValue.toString();
    const auto key = m_config.trustedPublicKeysPem.constFind(keyId);
    if (key == m_config.trustedPublicKeysPem.constEnd())
        return failure(AccessTokenValidationError::UnknownKey);

    // The signature covers the exact received header and payload segments.
    // No key or URL from the token (for example jku) is ever consulted.
    const QByteArray signingInput = segments.at(0) + '.' + segments.at(1);
    if (!verifyRs256Signature(signingInput, signatureBytes, key.value()))
        return failure(AccessTokenValidationError::InvalidSignature);

    // Keycloak places the access-token marker in the signed payload, not in
    // the JOSE header. The header typ must not be treated as proof of token
    // type, so only the verified payload typ is checked here.
    const QJsonValue typeValue = payload.value(QStringLiteral("typ"));
    if (!typeValue.isString())
        return failure(AccessTokenValidationError::MalformedToken);

    const QString type = typeValue.toString();
    if (type == QString::fromLatin1(kIdTokenType))
        return failure(AccessTokenValidationError::IdTokenRejected);
    if (type != QString::fromLatin1(kAccessTokenType))
        return failure(AccessTokenValidationError::MalformedToken);

    const QJsonValue issuerValue = payload.value(QStringLiteral("iss"));
    if (!issuerValue.isString() || issuerValue.toString() != m_config.issuer)
        return failure(AccessTokenValidationError::WrongIssuer);

    if (!audienceMatches(payload.value(QStringLiteral("aud")), m_config.audience))
        return failure(AccessTokenValidationError::WrongAudience);

    const QJsonValue authorizedPartyValue = payload.value(QStringLiteral("azp"));
    if (!authorizedPartyValue.isString() ||
        authorizedPartyValue.toString() != m_config.authorizedParty)
    {
        return failure(AccessTokenValidationError::WrongAuthorizedParty);
    }

    const QJsonValue subjectValue = payload.value(QStringLiteral("sub"));
    if (!subjectValue.isString() || subjectValue.toString().trimmed().isEmpty())
        return failure(AccessTokenValidationError::MissingSubject);

    double expiration = 0.0;
    if (!numericDate(payload.value(QStringLiteral("exp")), expiration))
        return failure(AccessTokenValidationError::InvalidExpiration);

    const double nowSeconds = static_cast<double>(nowUtc.toMSecsSinceEpoch()) / 1000.0;

    // A token is invalid at and after exp.
    if (!(nowSeconds < expiration))
        return failure(AccessTokenValidationError::ExpiredToken);

    const QJsonValue notBeforeValue = payload.value(QStringLiteral("nbf"));
    if (!notBeforeValue.isUndefined())
    {
        double notBefore = 0.0;
        if (!numericDate(notBeforeValue, notBefore))
            return failure(AccessTokenValidationError::MalformedToken);
        if (nowSeconds < notBefore)
            return failure(AccessTokenValidationError::NotYetValid);
    }

    const QJsonValue issuedAtValue = payload.value(QStringLiteral("iat"));
    if (!issuedAtValue.isUndefined())
    {
        double issuedAt = 0.0;
        if (!numericDate(issuedAtValue, issuedAt))
            return failure(AccessTokenValidationError::MalformedToken);
        if (issuedAt > nowSeconds)
            return failure(AccessTokenValidationError::IssuedInFuture);
    }

    return success(m_config.issuer, subjectValue.toString());
}

} // namespace AccessControl
