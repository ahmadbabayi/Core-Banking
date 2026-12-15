#include "../src/application/accesstokenvalidator.h"

#include <QByteArray>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>

#include <iostream>

namespace {

using namespace AccessControl;

const QString kIssuer = QStringLiteral("https://issuer.test/realms/corebanking");
const QString kAudience = QStringLiteral("corebanking-api");
const QString kAuthorizedParty = QStringLiteral("corebanking-web");
const QString kTrustedKid = QStringLiteral("test-key-1");
const QDateTime kNow = QDateTime::fromSecsSinceEpoch(1700000000, Qt::UTC);
const qint64 kNowSeconds = 1700000000;

int failures = 0;

void check(bool condition, const char* name)
{
    if (!condition)
    {
        ++failures;
        std::cerr << "FAIL: " << name << '\n';
    }
    else
    {
        std::cout << "ok: " << name << '\n';
    }
}

EVP_PKEY* generateRsaKey()
{
    EVP_PKEY_CTX* context = EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr);
    if (context == nullptr)
        return nullptr;

    EVP_PKEY* key = nullptr;
    if (EVP_PKEY_keygen_init(context) <= 0 ||
        EVP_PKEY_CTX_set_rsa_keygen_bits(context, 2048) <= 0 ||
        EVP_PKEY_keygen(context, &key) <= 0)
    {
        EVP_PKEY_CTX_free(context);
        return nullptr;
    }

    EVP_PKEY_CTX_free(context);
    return key;
}

QByteArray publicKeyPem(EVP_PKEY* key)
{
    BIO* bio = BIO_new(BIO_s_mem());
    if (bio == nullptr)
        return {};

    PEM_write_bio_PUBKEY(bio, key);

    char* data = nullptr;
    const long length = BIO_get_mem_data(bio, &data);
    const QByteArray pem(data, static_cast<int>(length));
    BIO_free(bio);
    return pem;
}

QByteArray signRs256(const QByteArray& input, EVP_PKEY* key)
{
    QByteArray signature;
    EVP_MD_CTX* context = EVP_MD_CTX_new();
    if (context == nullptr)
        return signature;

    EVP_PKEY_CTX* keyContext = nullptr;
    if (EVP_DigestSignInit(context, &keyContext, EVP_sha256(), nullptr, key) == 1 &&
        keyContext != nullptr &&
        EVP_PKEY_CTX_set_rsa_padding(keyContext, RSA_PKCS1_PADDING) > 0)
    {
        size_t length = 0;
        if (EVP_DigestSign(
                context,
                nullptr,
                &length,
                reinterpret_cast<const unsigned char*>(input.constData()),
                static_cast<size_t>(input.size())) == 1)
        {
            signature.resize(static_cast<int>(length));
            if (EVP_DigestSign(
                    context,
                    reinterpret_cast<unsigned char*>(signature.data()),
                    &length,
                    reinterpret_cast<const unsigned char*>(input.constData()),
                    static_cast<size_t>(input.size())) == 1)
            {
                signature.resize(static_cast<int>(length));
            }
            else
            {
                signature.clear();
            }
        }
    }

    EVP_MD_CTX_free(context);
    return signature;
}

QString base64Url(const QByteArray& input)
{
    return QString::fromLatin1(
        input.toBase64(QByteArray::Base64UrlEncoding |
                       QByteArray::OmitTrailingEquals));
}

QJsonObject makeHeader(const QString& kid = kTrustedKid,
                       const QString& algorithm = QStringLiteral("RS256"))
{
    QJsonObject header;
    header.insert(QStringLiteral("alg"), algorithm);
    header.insert(QStringLiteral("typ"), QStringLiteral("JWT"));
    header.insert(QStringLiteral("kid"), kid);
    return header;
}

QJsonObject makePayload()
{
    QJsonObject payload;
    payload.insert(QStringLiteral("iss"), kIssuer);
    payload.insert(QStringLiteral("aud"), kAudience);
    payload.insert(QStringLiteral("azp"), kAuthorizedParty);
    payload.insert(QStringLiteral("sub"), QStringLiteral("user-123"));
    payload.insert(QStringLiteral("typ"), QStringLiteral("Bearer"));
    payload.insert(QStringLiteral("exp"), static_cast<double>(kNowSeconds + 300));
    payload.insert(QStringLiteral("nbf"), static_cast<double>(kNowSeconds - 10));
    payload.insert(QStringLiteral("iat"), static_cast<double>(kNowSeconds - 10));
    return payload;
}

QString makeJwt(const QJsonObject& header, const QJsonObject& payload, EVP_PKEY* key)
{
    const QByteArray headerBytes =
        QJsonDocument(header).toJson(QJsonDocument::Compact);
    const QByteArray payloadBytes =
        QJsonDocument(payload).toJson(QJsonDocument::Compact);

    const QString signingInput =
        base64Url(headerBytes) + QStringLiteral(".") + base64Url(payloadBytes);
    const QByteArray signature = signRs256(signingInput.toLatin1(), key);

    return signingInput + QStringLiteral(".") + base64Url(signature);
}

AccessTokenValidatorConfig makeConfig(const QByteArray& trustedKeyPem)
{
    AccessTokenValidatorConfig config;
    config.issuer = kIssuer;
    config.audience = kAudience;
    config.authorizedParty = kAuthorizedParty;
    config.trustedPublicKeysPem.insert(kTrustedKid, trustedKeyPem);
    config.clock = [] { return kNow; };
    return config;
}

void expectError(const AccessTokenValidator& validator,
                 const QString& token,
                 AccessTokenValidationError expected,
                 const char* name)
{
    const AccessTokenValidationResult result = validator.validateAt(token, kNow);
    check(!result.ok() && result.error == expected, name);
}

void expectValid(const AccessTokenValidator& validator,
                 const QString& token,
                 const char* name)
{
    const AccessTokenValidationResult result = validator.validateAt(token, kNow);
    check(result.ok() && result.token.has_value() &&
              result.token->issuer == kIssuer &&
              result.token->subject == QStringLiteral("user-123"),
          name);
}

} // namespace

int main()
{
    EVP_PKEY* trustedKey = generateRsaKey();
    EVP_PKEY* otherKey = generateRsaKey();
    if (trustedKey == nullptr || otherKey == nullptr)
    {
        std::cerr << "FAIL: could not generate in-memory RSA test keys\n";
        return 1;
    }

    const QByteArray trustedKeyPem = publicKeyPem(trustedKey);
    const AccessTokenValidator validator(makeConfig(trustedKeyPem));

    // Valid token, raw and with the Bearer scheme prefix.
    expectValid(validator, makeJwt(makeHeader(), makePayload(), trustedKey),
                "valid RS256 token is accepted");
    expectValid(validator,
                QStringLiteral("Bearer ") +
                    makeJwt(makeHeader(), makePayload(), trustedKey),
                "Bearer scheme prefix is accepted");

    // Signature and key selection.
    expectError(validator,
                makeJwt(makeHeader(), makePayload(), otherKey),
                AccessTokenValidationError::InvalidSignature,
                "token signed by an untrusted key is rejected");
    expectError(validator,
                makeJwt(makeHeader(QStringLiteral("unknown-kid")),
                        makePayload(), trustedKey),
                AccessTokenValidationError::UnknownKey,
                "unknown kid is rejected");

    // Token-supplied key URLs must never be consulted.
    {
        QJsonObject header = makeHeader();
        header.insert(QStringLiteral("jku"),
                      QStringLiteral("https://attacker.example/jwks.json"));
        expectValid(validator, makeJwt(header, makePayload(), trustedKey),
                    "jku is ignored when the configured kid is trusted");
    }
    {
        QJsonObject header = makeHeader(QStringLiteral("unknown-kid"));
        header.insert(QStringLiteral("jku"),
                      QStringLiteral("https://attacker.example/jwks.json"));
        expectError(validator, makeJwt(header, makePayload(), trustedKey),
                    AccessTokenValidationError::UnknownKey,
                    "jku cannot introduce an unknown key");
    }

    // Issuer, audience, and authorized party.
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("iss"), QStringLiteral("https://other.test"));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::WrongIssuer,
                    "wrong issuer is rejected");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("aud"), QStringLiteral("other-api"));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::WrongAudience,
                    "wrong string audience is rejected");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("aud"),
                       QJsonArray{QStringLiteral("other-api"), kAudience});
        expectValid(validator, makeJwt(makeHeader(), payload, trustedKey),
                    "audience array containing the API audience is accepted");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("aud"),
                       QJsonArray{QStringLiteral("other-api")});
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::WrongAudience,
                    "audience array without the API audience is rejected");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("azp"), QStringLiteral("other-client"));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::WrongAuthorizedParty,
                    "wrong authorized party is rejected");
    }

    // Subject and expiration.
    {
        QJsonObject payload = makePayload();
        payload.remove(QStringLiteral("sub"));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::MissingSubject,
                    "missing subject is rejected");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("sub"), QStringLiteral("   "));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::MissingSubject,
                    "blank subject is rejected");
    }
    {
        QJsonObject payload = makePayload();
        payload.remove(QStringLiteral("exp"));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::InvalidExpiration,
                    "missing expiration is rejected");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("exp"), QStringLiteral("soon"));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::InvalidExpiration,
                    "non-numeric expiration is rejected");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("exp"), static_cast<double>(kNowSeconds));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::ExpiredToken,
                    "token at the expiration boundary is expired");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("exp"), static_cast<double>(kNowSeconds - 1));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::ExpiredToken,
                    "expired token is rejected");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("exp"), static_cast<double>(kNowSeconds + 1));
        expectValid(validator, makeJwt(makeHeader(), payload, trustedKey),
                    "token just before expiration is accepted");
    }

    // Not-before and issued-at boundaries.
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("nbf"), static_cast<double>(kNowSeconds));
        expectValid(validator, makeJwt(makeHeader(), payload, trustedKey),
                    "token at the not-before boundary is accepted");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("nbf"), static_cast<double>(kNowSeconds + 1));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::NotYetValid,
                    "not-yet-valid token is rejected");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("iat"), static_cast<double>(kNowSeconds));
        expectValid(validator, makeJwt(makeHeader(), payload, trustedKey),
                    "token at the issued-at boundary is accepted");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("iat"), static_cast<double>(kNowSeconds + 1));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::IssuedInFuture,
                    "token issued in the future is rejected");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("nbf"), QStringLiteral("later"));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::MalformedToken,
                    "non-numeric not-before is rejected");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("iat"), QStringLiteral("earlier"));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::MalformedToken,
                    "non-numeric issued-at is rejected");
    }

    // Algorithm.
    expectError(validator,
                makeJwt(makeHeader(kTrustedKid, QStringLiteral("none")),
                        makePayload(), trustedKey),
                AccessTokenValidationError::UnsupportedAlgorithm,
                "alg=none is rejected");
    expectError(validator,
                makeJwt(makeHeader(kTrustedKid, QStringLiteral("HS256")),
                        makePayload(), trustedKey),
                AccessTokenValidationError::UnsupportedAlgorithm,
                "alg=HS256 is rejected");

    // Token type: Keycloak places the access-token marker in the signed
    // payload, not in the JOSE header. The header typ is not proof of type.
    {
        QJsonObject header = makeHeader();
        header.remove(QStringLiteral("typ"));
        expectValid(validator, makeJwt(header, makePayload(), trustedKey),
                    "valid token without JOSE header typ is accepted");
    }
    {
        QJsonObject header = makeHeader();
        header.insert(QStringLiteral("typ"), QStringLiteral("Bearer"));
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("typ"), QStringLiteral("ID"));
        expectError(validator, makeJwt(header, payload, trustedKey),
                    AccessTokenValidationError::IdTokenRejected,
                    "payload typ=ID is rejected even when JOSE header typ=Bearer");
    }
    {
        QJsonObject payload = makePayload();
        payload.remove(QStringLiteral("typ"));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::MalformedToken,
                    "missing payload typ is rejected");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("typ"), 123);
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::MalformedToken,
                    "non-string payload typ is rejected");
    }
    {
        QJsonObject payload = makePayload();
        payload.insert(QStringLiteral("typ"), QStringLiteral("bearer"));
        expectError(validator, makeJwt(makeHeader(), payload, trustedKey),
                    AccessTokenValidationError::MalformedToken,
                    "unexpected payload typ is rejected");
    }
    {
        QJsonObject header = makeHeader();
        header.insert(QStringLiteral("typ"), QStringLiteral("Bearer"));
        QJsonObject payload = makePayload();
        payload.remove(QStringLiteral("typ"));
        expectError(validator, makeJwt(header, payload, trustedKey),
                    AccessTokenValidationError::MalformedToken,
                    "Bearer in the JOSE header alone is not accepted");
    }

    // Malformed tokens.
    expectError(validator, QString(), AccessTokenValidationError::MalformedToken,
                "empty token is rejected");
    expectError(validator, QStringLiteral("not-a-jwt"),
                AccessTokenValidationError::MalformedToken,
                "single-segment token is rejected");
    expectError(validator, QStringLiteral("a.b"),
                AccessTokenValidationError::MalformedToken,
                "two-segment token is rejected");
    expectError(validator, QStringLiteral("!!!.e30.!!!"),
                AccessTokenValidationError::MalformedToken,
                "invalid base64url token is rejected");

    // The injected clock is used by the normal validate() entry point.
    {
        const AccessTokenValidationResult result =
            validator.validate(makeJwt(makeHeader(), makePayload(), trustedKey));
        check(result.ok(), "injected clock is used by validate()");
    }

    EVP_PKEY_free(trustedKey);
    EVP_PKEY_free(otherKey);

    std::cout << (failures == 0 ? "ALL CHECKS PASSED\n" : "CHECKS FAILED\n");
    return failures == 0 ? 0 : 1;
}
