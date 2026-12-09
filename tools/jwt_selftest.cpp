// Fase 4 self-test: RS256 sign -> verify roundtrip, tamper rejection, alg whitelist.
// Generates a fresh 2048-bit RSA keypair in-process; no external keys needed.
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rsa.h>
#include <openssl/ec.h>
#include <openssl/bio.h>
#include <openssl/bn.h>

#include <cassert>
#include <cstring>
#include <iostream>
#include <string>

#include "Illuminate/Jwt/Jwt.h"
#include "Illuminate/Jwt/JwkSet.h"
#include "Illuminate/Jwt/RefreshToken.h"
#include "Illuminate/Cache/Cache.h"
#include "Illuminate/Cache/Repository.h"

// CHECK() is a no-op under NDEBUG (Release builds). Use CHECK so failures
// actually abort with a message — a passing self-test must mean real checks ran.
#define CHECK(cond) do { if (!(cond)) { std::cerr << "[FAIL] " << #cond << " @" << __LINE__ << "\n"; return 1; } } while (0)

using Illuminate::Jwt::Claims;
using Illuminate::Jwt::JwtBuilder;
using Illuminate::Jwt::JwtException;
using Illuminate::Jwt::JwtParser;
using Illuminate::Jwt::VerifyOptions;
using Illuminate::Support::Value;

static std::string pemPrivateKey(EVP_PKEY* key) {
    BIO* bio = BIO_new(BIO_s_mem());
    PEM_write_bio_PrivateKey(bio, key, nullptr, nullptr, 0, nullptr, nullptr);
    BUF_MEM* buf = nullptr;
    BIO_get_mem_ptr(bio, &buf);
    std::string pem(buf->data, buf->length);
    BIO_free(bio);
    return pem;
}

static std::string pemPublicKey(EVP_PKEY* key) {
    BIO* bio = BIO_new(BIO_s_mem());
    PEM_write_bio_PUBKEY(bio, key);
    BUF_MEM* buf = nullptr;
    BIO_get_mem_ptr(bio, &buf);
    std::string pem(buf->data, buf->length);
    BIO_free(bio);
    return pem;
}

// Extract RSA n/e from key, build a minimal JWKS Value, round-trip via JwkSet.
static Value jwksFromKey(EVP_PKEY* key) {
    RSA* rsa = EVP_PKEY_get1_RSA(key);  // ref-counted; RSA_free below
    const BIGNUM* n = nullptr;
    const BIGNUM* e = nullptr;
    RSA_get0_key(rsa, &n, &e, nullptr);
    auto bnToB64url = [](const BIGNUM* bn) {
        const int len = BN_num_bytes(bn);
        std::string bytes(len, '\0');
        BN_bn2bin(bn, reinterpret_cast<unsigned char*>(&bytes[0]));
        return Illuminate::Hashing::b64urlNoPad(bytes);
    };
    Value jwk = Value::object();
    jwk["kid"] = "test-key-1";
    jwk["kty"] = "RSA";
    jwk["use"] = "sig";
    jwk["alg"] = "RS256";
    jwk["n"] = bnToB64url(n);
    jwk["e"] = bnToB64url(e);
    Value jwks = Value::object();
    jwks["keys"] = Value::array();
    jwks["keys"].push(jwk);
    RSA_free(rsa);
    return jwks;
}

// Extract EC P-256 x/y from key, build a JWKS Value for ES256.
static Value jwksFromEcKey(EVP_PKEY* key) {
    EC_KEY* ec = EVP_PKEY_get1_EC_KEY(key);
    const EC_GROUP* group = EC_KEY_get0_group(ec);
    const EC_POINT* point = EC_KEY_get0_public_key(ec);
    BN_CTX* ctx = BN_CTX_new();
    BIGNUM* x = BN_new();
    BIGNUM* y = BN_new();
    EC_POINT_get_affine_coordinates(group, point, x, y, ctx);
    auto bnToB64url = [](const BIGNUM* bn) {
        const int len = BN_num_bytes(bn);
        std::string bytes(len, '\0');
        BN_bn2bin(bn, reinterpret_cast<unsigned char*>(&bytes[0]));
        return Illuminate::Hashing::b64urlNoPad(bytes);
    };
    Value jwk = Value::object();
    jwk["kid"] = "test-ec-1";
    jwk["kty"] = "EC";
    jwk["use"] = "sig";
    jwk["alg"] = "ES256";
    jwk["crv"] = "P-256";
    jwk["x"] = bnToB64url(x);
    jwk["y"] = bnToB64url(y);
    Value jwks = Value::object();
    jwks["keys"] = Value::array();
    jwks["keys"].push(jwk);
    BN_free(x); BN_free(y); BN_CTX_free(ctx); EC_KEY_free(ec);
    return jwks;
}

int main() {
    // Generate 2048-bit RSA keypair.
    EVP_PKEY* pkey = EVP_PKEY_new();
    BIGNUM* e = BN_new();
    BN_set_word(e, RSA_F4);
    RSA* rsa = RSA_new();
    RSA_generate_key_ex(rsa, 2048, e, nullptr);
    EVP_PKEY_assign_RSA(pkey, rsa);  // pkey owns rsa
    BN_free(e);

    const std::string privPem = pemPrivateKey(pkey);
    const std::string pubPem = pemPublicKey(pkey);

    JwtBuilder builder(privPem);
    Claims claims;
    claims.iss = "https://issuer.example";
    claims.sub = "user-42";
    claims.aud = "api";
    claims.ttl = 900;
    const std::string token = builder.encode(claims, "test-key-1");
    std::cout << "token (head): " << token.substr(0, 40) << "...\n";

    // 1. Verify with trusted PEM, full claim validation.
    VerifyOptions opts;
    opts.issuer = claims.iss;
    opts.audience = claims.aud;
    opts.maxLifetime = 900;
    JwtParser pemParser(pubPem);
    Value payload = pemParser.decode(token, opts);
    CHECK(payload["sub"].toString() == "user-42");
    CHECK(payload["iss"].toString() == claims.iss);
    CHECK(payload["aud"].toString() == claims.aud);
    std::cout << "[PASS] PEM verify + claims\n";

    // 2. JWKS path: resolve via kid.
    const Value jwks = jwksFromKey(pkey);
    Illuminate::Jwt::JwkSet set;
    set.parse(jwks.dump());
    CHECK(set.size() == 1);
    JwtParser jwksParser([&set](const std::string& kid) -> const Value& {
        return set.lookup(kid);
    });
    Value payload2 = jwksParser.decode(token, opts);
    CHECK(payload2["sub"].toString() == "user-42");
    std::cout << "[PASS] JWKS verify via kid\n";

    // 3. Tampered signature rejected. Flip the FIRST signature char (fully
    // significant — the last char has ignored low bits and may not change the
    // decoded signature).
    {
        const auto sigStart = token.rfind('.') + 1;
        std::string tampered = token;
        tampered[sigStart] = (tampered[sigStart] == 'A') ? 'B' : 'A';
        bool threw = false;
        try { pemParser.decode(tampered, opts); }
        catch (const JwtException&) { threw = true; }
        CHECK(threw);
    }
    std::cout << "[PASS] tamper rejected\n";

    // 4. alg-confusion: rewrite header alg to none, expect rejection.
    const auto firstDot = token.find('.');
    const std::string headJson = "{\"alg\":\"none\",\"typ\":\"JWT\",\"kid\":\"test-key-1\"}";
    const std::string forgedHead = Illuminate::Hashing::b64urlNoPad(headJson);
    const std::string forged = forgedHead + token.substr(firstDot);
    bool threw = false;
    try { pemParser.decode(forged, opts); }
    catch (const JwtException&) { threw = true; }
    CHECK(threw);
    std::cout << "[PASS] alg=none rejected\n";

    // 5. Expired token: build with ttl=0 then sleep 1s via negative skew.
    Claims shortLived = claims;
    shortLived.ttl = -5;  // exp in the past
    const std::string expired = builder.encode(shortLived, "test-key-1");
    threw = false;
    try { pemParser.decode(expired, opts); }
    catch (const JwtException&) { threw = true; }
    CHECK(threw);
    std::cout << "[PASS] expired rejected\n";

    // 6. Wrong issuer rejected.
    VerifyOptions badOpts = opts;
    badOpts.issuer = "https://other";
    threw = false;
    try { pemParser.decode(token, badOpts); }
    catch (const JwtException&) { threw = true; }
    CHECK(threw);
    std::cout << "[PASS] iss mismatch rejected\n";

    // 7. JWKS kid not found -> reject (no fallback).
    JwtParser missingKidParser([&set](const std::string& kid) -> const Value& {
        // Force a miss by ignoring kid and returning null from a static.
        static const Value nullValue;
        return nullValue;
    });
    threw = false;
    try { missingKidParser.decode(token, opts); }
    catch (const JwtException&) { threw = true; }
    CHECK(threw);
    std::cout << "[PASS] kid not found rejected (no fallback)\n";

    EVP_PKEY_free(pkey);

    // --- ES256 (EC P-256) ---
    EVP_PKEY* ecKey = EVP_PKEY_new();
    EC_KEY* ec = EC_KEY_new_by_curve_name(NID_X9_62_prime256v1);
    EC_KEY_generate_key(ec);
    EVP_PKEY_assign_EC_KEY(ecKey, ec);

    const std::string ecPrivPem = pemPrivateKey(ecKey);
    const std::string ecPubPem = pemPublicKey(ecKey);

    JwtBuilder ecBuilder(ecPrivPem);
    Claims ecClaims = claims;
    ecClaims.alg = "ES256";
    ecClaims.jti.clear();
    const std::string ecToken = ecBuilder.encode(ecClaims, "test-ec-1");
    std::cout << "ES256 token (head): " << ecToken.substr(0, 40) << "...\n";

    JwtParser ecPemParser(ecPubPem);
    Value ecPayload = ecPemParser.decode(ecToken, opts);
    CHECK(ecPayload["sub"].toString() == "user-42");
    std::cout << "[PASS] ES256 PEM verify + claims\n";

    // ES256 JWKS via kid.
    const Value ecJwks = jwksFromEcKey(ecKey);
    Illuminate::Jwt::JwkSet ecSet;
    ecSet.parse(ecJwks.dump());
    CHECK(ecSet.size() == 1);
    JwtParser ecJwksParser([&ecSet](const std::string& kid) -> const Value& {
        return ecSet.lookup(kid);
    });
    Value ecPayload2 = ecJwksParser.decode(ecToken, opts);
    CHECK(ecPayload2["sub"].toString() == "user-42");
    std::cout << "[PASS] ES256 JWKS verify via kid\n";

    // ES256 tamper rejected (first signature char, fully significant).
    {
        const auto sigStart = ecToken.rfind('.') + 1;
        std::string ecTampered = ecToken;
        ecTampered[sigStart] = (ecTampered[sigStart] == 'A') ? 'B' : 'A';
        bool threw = false;
        try { ecPemParser.decode(ecTampered, opts); }
        catch (const JwtException&) { threw = true; }
        CHECK(threw);
    }
    std::cout << "[PASS] ES256 tamper rejected\n";

    // alg-confusion: present an RS256 token to an EC-keyed expectation path is
    // caught at alg/jwk mismatch when using JWKS (alg must match jwk alg).
    threw = false;
    try { ecJwksParser.decode(token, opts); }  // RS256 token, EC-only jwks
    catch (const JwtException&) { threw = true; }
    CHECK(threw);
    std::cout << "[PASS] RS256 token vs EC JWKS rejected\n";

    EVP_PKEY_free(ecKey);

    // --- Refresh token rotation + reuse detection ---
    // Use the RSA keypair; reset cache so leftover keys don't interfere.
    Illuminate::Cache::setStore(std::make_shared<Illuminate::Cache::ArrayStore>());
    JwtBuilder rsaBuilder(privPem);
    JwtParser rsaParser(pubPem);
    Illuminate::Jwt::CacheRefreshTokenStore store;
    Illuminate::Jwt::RefreshService refresh(rsaBuilder, rsaParser, store, 604800);
    Illuminate::Jwt::VerifyOptions ropts;
    ropts.issuer = "laravelcpp";
    ropts.audience = "api";
    ropts.maxLifetime = 604800;  // refresh tokens live up to the refresh ttl

    const std::string sid = Illuminate::Support::Str::random(12);
    Illuminate::Jwt::TokenPair pair = refresh.issue("user-7", sid, ropts);
    CHECK(!pair.accessToken.empty());
    CHECK(!pair.refreshToken.empty());
    // access token verifies and is type=access
    Value accessPayload = rsaParser.decode(pair.accessToken, ropts);
    CHECK(accessPayload["type"].toString() == "access");
    std::cout << "[PASS] refresh: issue access+refresh\n";

    // Rotate once with the fresh refresh -> new pair, old refresh consumed.
    Illuminate::Jwt::TokenPair pair2 = refresh.rotate(pair.refreshToken, ropts);
    CHECK(pair2.refreshToken != pair.refreshToken);
    std::cout << "[PASS] refresh: rotate\n";

    // Reuse the OLD refresh -> reuse detected, family revoked.
    threw = false;
    try { refresh.rotate(pair.refreshToken, ropts); }
    catch (const JwtException&) { threw = true; }
    CHECK(threw);
    std::cout << "[PASS] refresh: reuse detected -> family revoked\n";

    // Even the NEW (legitimate) refresh now fails — family burned.
    threw = false;
    try { refresh.rotate(pair2.refreshToken, ropts); }
    catch (const JwtException&) { threw = true; }
    CHECK(threw);
    std::cout << "[PASS] refresh: family blocked after reuse\n";

    std::cout << "\nAll JWT self-tests passed.\n";
    return 0;
}
