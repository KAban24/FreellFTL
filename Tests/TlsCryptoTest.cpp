#include "../protocol/x25519.hpp"
#include "../protocol/ed25519.hpp"
#include "../protocol/x509.hpp"
#include "../core/crypto.hpp"
#include "TlsTestPems.hpp"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

using namespace ftl;
using namespace ftl::protocol;

int gChecks = 0;
int gFailures = 0;

#define CHECK(condition)                                                        \
    do {                                                                        \
        ++gChecks;                                                              \
        if (!(condition)) {                                                     \
            ++gFailures;                                                        \
            std::fprintf(stderr, "CHECK failed %s:%d: %s\n", __FILE__,          \
                         __LINE__, #condition);                                 \
        }                                                                       \
    } while (false)

usize strLen(const char* text) {
    return text == nullptr ? 0 : std::strlen(text);
}

int hexNibble(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

bool hexDecode(const char* hex, u8* out, usize outLen) {
    if (hex == nullptr || out == nullptr || strLen(hex) != outLen * 2u) {
        return false;
    }
    for (usize i = 0; i < outLen; ++i) {
        const int high = hexNibble(hex[i * 2u]);
        const int low = hexNibble(hex[i * 2u + 1u]);
        if (high < 0 || low < 0) {
            return false;
        }
        out[i] = static_cast<u8>((high << 4) | low);
    }
    return true;
}

bool bytesEqualHex(const u8* bytes, usize length, const char* expected) {
    if (bytes == nullptr || expected == nullptr ||
        strLen(expected) != length * 2u) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        const int high = hexNibble(expected[i * 2u]);
        const int low = hexNibble(expected[i * 2u + 1u]);
        if (high < 0 || low < 0) {
            return false;
        }
        if (bytes[i] != static_cast<u8>((high << 4) | low)) {
            return false;
        }
    }
    return true;
}

const char* kCaCertPem = R"(-----BEGIN CERTIFICATE-----
MIIBLzCB4qADAgECAhQuCl6K0tB7y4ArW1YWCSKPh4a6MDAFBgMrZXAwFjEUMBIG
A1UEAwwLRlRMIFRlc3QgQ0EwHhcNMjQwMTAxMDAwMDAwWhcNMzQwMTAxMDAwMDAw
WjAWMRQwEgYDVQQDDAtGVEwgVGVzdCBDQTAqMAUGAytlcAMhAImsv6ABufCFeatC
gRRRnYy0Q7YucYDfyi2vNcDeMGtdo0IwQDAdBgNVHQ4EFgQUkj/4eylXK5NZdTkh
SFV4mT/d4j4wDwYDVR0TAQH/BAUwAwEB/zAOBgNVHQ8BAf8EBAMCAQYwBQYDK2Vw
A0EAmf5ExCeFRiD+/HbGo0XFLa2lFdhdyo7BBwJUryRA9xW9szR4280YfPdzEIzy
IdZz1iq3cVdQLuppqNvfB5/nBA==
-----END CERTIFICATE-----
)";

const char* kCaKeyPem = R"(-----BEGIN PRIVATE KEY-----
MC4CAQAwBQYDK2VwBCIEIFm/d3deUpec8Ued3aWuprwondmdHNCmfUTjNxGYJJ7w
-----END PRIVATE KEY-----
)";

const char* kServerCertPem = R"(-----BEGIN CERTIFICATE-----
MIIBXzCCARGgAwIBAgIUV33jxGkkoWWivwfIGG4/6ZtZrs0wBQYDK2VwMBYxFDAS
BgNVBAMMC0ZUTCBUZXN0IENBMB4XDTI0MDEwMTAwMDAwMFoXDTM0MDEwMTAwMDAw
MFowFDESMBAGA1UEAwwJbG9jYWxob3N0MCowBQYDK2VwAyEAl1mjZVObZZ0MVO5t
aiiKQVY6Wd9nmRxG8cB9HuEzgrijczBxMAkGA1UdEwQCMAAwCwYDVR0PBAQDAgeA
MDsGA1UdEQQ0MDKCCWxvY2FsaG9zdIcEfwAAAYcQAAAAAAAAAAAAAAAAAAAAAYIN
Ki5leGFtcGxlLmNvbTAaBgkrBgEEAYOyAwEEDQwLdW5rbm93bi1leHQwBQYDK2Vw
A0EAojizREAAjGfJmCashLPGuCgUOYJxl9+kjPm1RY8jZfLZ37wCcNMU2htJbapn
6lTgmsuf8JgO3Q7cyXDK9aR1DQ==
-----END CERTIFICATE-----
)";

const char* kServerKeyPem = R"(-----BEGIN PRIVATE KEY-----
MC4CAQAwBQYDK2VwBCIEIMRzx49E4jy9ppdeUuVxDyRT/Ow9M4mQ5krYHxleGVuy
-----END PRIVATE KEY-----
)";

const char* kExpiredCertPem = R"(-----BEGIN CERTIFICATE-----
MIIBCTCBvKADAgECAhRXfePEaSShZaK/B8gYbj/pm1muzjAFBgMrZXAwFjEUMBIG
A1UEAwwLRlRMIFRlc3QgQ0EwHhcNMjAwMTAxMDAwMDAwWhcNMjEwMTAxMDAwMDAw
WjAXMRUwEwYDVQQDDAxleHBpcmVkLnRlc3QwKjAFBgMrZXADIQCA/l+vLpfMw3eG
Hr7nybh78yPAn6QrzayrVQY9y/wyA6MbMBkwFwYDVR0RBBAwDoIMZXhwaXJlZC50
ZXN0MAUGAytlcANBAJB8ZKKfnAAcoIqP2h5oJOEz+g3VIgh4q2mDdI003ZAiWETc
YsyzTzYDKDQIIjUY65iv86uGUZS2eHAugGKg7Ac=
-----END CERTIFICATE-----
)";

const char* kFutureCertPem = R"(-----BEGIN CERTIFICATE-----
MIIBCzCBvqADAgECAhRXfePEaSShZaK/B8gYbj/pm1muzzAFBgMrZXAwFjEUMBIG
A1UEAwwLRlRMIFRlc3QgQ0EwIhgPMjA1MDAxMDEwMDAwMDBaGA8yMDUxMDEwMTAw
MDAwMFowFjEUMBIGA1UEAwwLZnV0dXJlLnRlc3QwKjAFBgMrZXADIQA4KpPZZMnt
PejJpyKLTf5NWcoS6Qe7TcjJJmRLAfZ0i6MaMBgwFgYDVR0RBA8wDYILZnV0dXJl
LnRlc3QwBQYDK2VwA0EAIy2x/vhucG1+lyOh+E3cWc1E4B/SgS6zuvnTiyR/CJqW
bseZCsj0Y93FYjiN95di3CcP7a9omg8vzQXG7aR7Dw==
-----END CERTIFICATE-----
)";

void testX25519() {
    using namespace ftl::protocol::x25519;
    static_assert(kKeySize == 32);
    static_assert(kSharedSize == 32);

    u8 aliceSecret[32];
    u8 alicePublic[32];
    u8 bobSecret[32];
    u8 bobPublic[32];
    u8 expectedPublic[32];
    u8 expectedShared[32];
    u8 out[32];
    CHECK(hexDecode("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a",
                    aliceSecret, 32));
    CHECK(hexDecode("8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a",
                    expectedPublic, 32));
    CHECK(publicFromSecret(aliceSecret, out));
    CHECK(std::memcmp(out, expectedPublic, 32) == 0);

    CHECK(hexDecode("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb",
                    bobSecret, 32));
    CHECK(hexDecode("de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f",
                    expectedPublic, 32));
    CHECK(publicFromSecret(bobSecret, out));
    CHECK(std::memcmp(out, expectedPublic, 32) == 0);
    CHECK(publicFromSecret(bobSecret, bobPublic));
    CHECK(publicFromSecret(aliceSecret, alicePublic));
    CHECK(hexDecode("4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742",
                    expectedShared, 32));
    CHECK(sharedSecret(aliceSecret, bobPublic, out));
    CHECK(std::memcmp(out, expectedShared, 32) == 0);
    CHECK(sharedSecret(bobSecret, alicePublic, out));
    CHECK(std::memcmp(out, expectedShared, 32) == 0);

    u8 k[32] = {};
    u8 u[32] = {};
    k[0] = 9;
    u[0] = 9;
    for (int i = 0; i < 1000; ++i) {
        u8 next[32];
        CHECK(sharedSecret(k, u, next));
        u8 oldK[32];
        std::memcpy(oldK, k, 32);
        std::memcpy(k, next, 32);
        std::memcpy(u, oldK, 32);
        if (i == 0) {
            CHECK(bytesEqualHex(k, 32,
                                "422c8e7a6227d7bca1350b3e2bb7279f7897b87bb6854b783c60e80311ae3079"));
        }
    }
    CHECK(bytesEqualHex(k, 32,
                        "684cf59ba83309552800ef566f2f4d3c1c3887c49360e3875f2eb94d99532c51"));

    u8 zero[32] = {};
    std::memset(out, 0xAA, 32);
    CHECK(!sharedSecret(aliceSecret, zero, out));
    bool outZero = true;
    for (usize i = 0; i < 32; ++i) {
        if (out[i] != 0) {
            outZero = false;
        }
    }
    CHECK(outZero);
    CHECK(!isValidPublic(zero));

    u8 lowOrder[7][32] = {};
    lowOrder[1][0] = 1;
    CHECK(hexDecode("e0eb7a7c3b41b8ae1656e3faf19fc46ada098deb9c32b1fd866205165f49b800",
                    lowOrder[2], 32));
    CHECK(hexDecode("5f9c95bca3508c24b1d0b1559c83ef5b04445cc4581c8e86d8224eddd09f1157",
                    lowOrder[3], 32));
    std::memset(lowOrder[4], 0xFF, 32);
    lowOrder[4][0] = 0xEC;
    lowOrder[4][31] = 0x7F;
    std::memset(lowOrder[5], 0xFF, 32);
    lowOrder[5][0] = 0xED;
    lowOrder[5][31] = 0x7F;
    std::memset(lowOrder[6], 0xFF, 32);
    lowOrder[6][0] = 0xEE;
    lowOrder[6][31] = 0x7F;
    for (usize i = 0; i < 7; ++i) {
        CHECK(!isValidPublic(lowOrder[i]));
        CHECK(!sharedSecret(aliceSecret, lowOrder[i], out));
    }
    CHECK(isValidPublic(alicePublic));
    CHECK(isValidPublic(bobPublic));

    u8 generatedSecret[32];
    u8 generatedPublic[32];
    CHECK(generate(generatedSecret, generatedPublic));
    CHECK((generatedSecret[0] & 0x07u) == 0);
    CHECK((generatedSecret[31] & 0x80u) == 0);
    CHECK((generatedSecret[31] & 0x40u) != 0);
    CHECK(isValidPublic(generatedPublic));
    CHECK(publicFromSecret(generatedSecret, out));
    CHECK(std::memcmp(out, generatedPublic, 32) == 0);
    CHECK(!generate(nullptr, generatedPublic));
    CHECK(!generate(generatedSecret, nullptr));
    CHECK(!publicFromSecret(nullptr, out));
    CHECK(!sharedSecret(nullptr, bobPublic, out));
    CHECK(!isValidPublic(nullptr));
}

void testEd25519() {
    using namespace ftl::protocol::ed25519;
    static_assert(kSeedSize == 32);
    static_assert(kPublicKeySize == 32);
    static_assert(kSignatureSize == 64);

    struct vector {
        const char* seed;
        const char* publicKey;
        const char* message;
        const char* signature;
    };
    static const vector vectors[3] = {
        {"9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60",
         "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",
         "",
         "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e06522490155"
         "5fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b"},
        {"4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb",
         "3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c",
         "72",
         "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da"
         "085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00"},
        {"c5aa8df43f9f837bedb7442f31dcb7b166d38535076f094b85ce3a2e0b4458f7",
         "fc51cd8e6218a1a38da47ed00230f0580816ed13ba3303ac5deb911548908025",
         "af82",
         "6291d657deec24024827e69c3abe01a30ce548a284743a445e3680d7db5ac3ac"
         "18ff9b538d16f290ae67f760984dc6594a7c15e9716ed28dc027beceea1ec40a"}
    };

    u8 publicKey[32];
    u8 derivedPublic[32];
    u8 seed[32];
    u8 signature[64];
    u8 expected[64];
    u8 message[1024];
    for (usize index = 0; index < 3; ++index) {
        CHECK(hexDecode(vectors[index].seed, seed, 32));
        CHECK(hexDecode(vectors[index].publicKey, publicKey, 32));
        CHECK(hexDecode(vectors[index].signature, expected, 64));
        CHECK(publicFromSeed(seed, derivedPublic));
        CHECK(std::memcmp(derivedPublic, publicKey, 32) == 0);
        const usize messageLen = strLen(vectors[index].message) / 2u;
        if (messageLen == 0) {
            CHECK(hexDecode(vectors[index].message, message, 0));
        } else {
            CHECK(hexDecode(vectors[index].message, message, messageLen));
        }
        const u8* messagePtr = messageLen == 0 ? nullptr : message;
        CHECK(sign(seed, messagePtr, messageLen, signature));
        CHECK(std::memcmp(signature, expected, 64) == 0);
        CHECK(verify(publicKey, messagePtr, messageLen, expected));
        CHECK(sign(seed, messagePtr, messageLen, signature));
        CHECK(std::memcmp(signature, expected, 64) == 0);

        u8 badSignature[64];
        std::memcpy(badSignature, expected, 64);
        badSignature[17] ^= 0x20u;
        CHECK(!verify(publicKey, messagePtr, messageLen, badSignature));
        std::memcpy(badSignature, expected, 64);
        badSignature[63] ^= 0x80u;
        CHECK(!verify(publicKey, messagePtr, messageLen, badSignature));
        if (messageLen != 0) {
            u8 badMessage[8] = {};
            std::memcpy(badMessage, message, messageLen);
            badMessage[0] ^= 0x01u;
            CHECK(!verify(publicKey, badMessage, messageLen, expected));
        }
    }

    u8 wrongPublic[32];
    CHECK(hexDecode("d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",
                    wrongPublic, 32));
    CHECK(hexDecode(vectors[1].publicKey, publicKey, 32));
    CHECK(hexDecode(vectors[1].seed, seed, 32));
    CHECK(hexDecode(vectors[1].signature, expected, 64));
    message[0] = 0x72;
    CHECK(!verify(wrongPublic, message, 1, expected));

    CHECK(hexDecode(vectors[0].seed, seed, 32));
    CHECK(hexDecode(vectors[0].publicKey, publicKey, 32));
    for (usize i = 0; i < 1023; ++i) {
        message[i] = static_cast<u8>((i * 37u + 11u) & 0xFFu);
    }
    CHECK(sign(seed, message, 1023, signature));
    CHECK(bytesEqualHex(
        signature, 64,
        "2cb8aa9d5534e1966f4a6867b5d99b079de8acc64c07b140208abaa8135876c0"
        "91abfc938ea4ac870b3e42ffd6943899fade734e622ff59ef24341e60133c409"));
    CHECK(verify(publicKey, message, 1023, signature));
    message[512] ^= 0x01u;
    CHECK(!verify(publicKey, message, 1023, signature));
    message[512] ^= 0x01u;
    CHECK(verify(publicKey, message, 1023, signature));

    u8 sAtLimit[64];
    std::memcpy(sAtLimit, expected, 64);
    CHECK(hexDecode(vectors[0].signature, expected, 64));
    std::memcpy(sAtLimit, expected, 64);
    CHECK(hexDecode("edd3f55c1a631258d69cf7a2def9de1400000000000000000000000000000010",
                    sAtLimit + 32, 32));
    CHECK(!verify(publicKey, nullptr, 0, sAtLimit));

    u8 nonCanonicalR[64];
    std::memcpy(nonCanonicalR, expected, 64);
    std::memset(nonCanonicalR, 0xFF, 32);
    CHECK(!verify(publicKey, nullptr, 0, nonCanonicalR));
    u8 nonCanonicalPublic[32];
    std::memset(nonCanonicalPublic, 0xFF, 32);
    CHECK(!verify(nonCanonicalPublic, nullptr, 0, expected));
    u8 identityPublic[32] = {};
    identityPublic[0] = 1;
    CHECK(!verify(identityPublic, nullptr, 0, expected));

    CHECK(!sign(nullptr, message, 1, signature));
    CHECK(!sign(seed, nullptr, 1, signature));
    CHECK(!sign(seed, message, 1023, nullptr));
    CHECK(!verify(nullptr, message, 1, expected));
    CHECK(!verify(publicKey, nullptr, 1, expected));
    CHECK(!verify(publicKey, message, 1, nullptr));
    CHECK(!publicFromSeed(nullptr, publicKey));
    CHECK(!publicFromSeed(seed, nullptr));
}

void testPem() {
    using namespace ftl::protocol::x509;
    u8 der[2048];
    usize derLen = 0;
    CHECK(pemDecode(kCaCertPem, strLen(kCaCertPem), "CERTIFICATE", der,
                    sizeof(der), &derLen));
    CHECK(derLen > 200 && derLen < 512);

    u8 der2[2048];
    usize derLen2 = 0;
    CHECK(loadCertificatePem(kServerCertPem, strLen(kServerCertPem), der2,
                             sizeof(der2), &derLen2));
    CHECK(derLen2 > 200 && derLen2 < 512);
    CHECK(!pemDecode(kCaCertPem, strLen(kCaCertPem), "PRIVATE KEY", der,
                     sizeof(der), &derLen2));
    CHECK(derLen2 == 0);
    CHECK(!pemDecode(kCaCertPem, strLen(kCaCertPem), "CERTIFICATE", der,
                     derLen - 1, &derLen2));
    CHECK(!pemDecode(kCaCertPem, strLen(kCaCertPem), "CERTIFICATE", nullptr,
                     sizeof(der), &derLen2));
    CHECK(!pemDecode(nullptr, 0, "CERTIFICATE", der, sizeof(der), &derLen2));
    CHECK(!pemDecode(kCaCertPem, 20, "CERTIFICATE", der, sizeof(der),
                     &derLen2));

    const char* smallPem =
        "-----BEGIN X-----\r\nQUJD\r\n-----END X-----\r\n";
    u8 smallOut[8] = {};
    usize smallLen = 0;
    CHECK(pemDecode(smallPem, strLen(smallPem), "X", smallOut,
                    sizeof(smallOut), &smallLen));
    CHECK(smallLen == 3 && smallOut[0] == 'A' && smallOut[1] == 'B' &&
          smallOut[2] == 'C');

    const char* badPem = "-----BEGIN X-----\nAB==\n-----END X-----\n";
    CHECK(!pemDecode(badPem, strLen(badPem), "X", smallOut, sizeof(smallOut),
                     &smallLen));
    const char* badChar = "-----BEGIN X-----\nQU!D\n-----END X-----\n";
    CHECK(!pemDecode(badChar, strLen(badChar), "X", smallOut, sizeof(smallOut),
                     &smallLen));
    const char* noEnd = "-----BEGIN X-----\nQUJD\n";
    CHECK(!pemDecode(noEnd, strLen(noEnd), "X", smallOut, sizeof(smallOut),
                     &smallLen));
    const char* badPad = "-----BEGIN X-----\nA===\n-----END X-----\n";
    CHECK(!pemDecode(badPad, strLen(badPad), "X", smallOut, sizeof(smallOut),
                     &smallLen));
    const char* oneByte = "-----BEGIN X-----\nAA==\n-----END X-----\n";
    CHECK(pemDecode(oneByte, strLen(oneByte), "X", smallOut, sizeof(smallOut),
                    &smallLen));
    CHECK(smallLen == 1 && smallOut[0] == 0);

    std::string crlf;
    const char* caText = kCaCertPem;
    const usize caLength = strLen(caText);
    for (usize i = 0; i < caLength; ++i) {
        if (caText[i] == '\n') {
            crlf += "\r\n\t";
        } else {
            crlf.push_back(caText[i]);
        }
    }
    CHECK(pemDecode(crlf.c_str(), crlf.size(), "CERTIFICATE", der,
                    sizeof(der), &derLen2));
    CHECK(derLen2 == derLen);
    u8 derCa[2048];
    usize derCaLen = 0;
    CHECK(pemDecode(kCaCertPem, caLength, "CERTIFICATE", derCa,
                    sizeof(derCa), &derCaLen));
    CHECK(derLen2 == derCaLen && std::memcmp(der, derCa, derLen2) == 0);
}

void testX509() {
    using namespace ftl::protocol::x509;
    using namespace ftl::protocol;

    u8 caScratch[2048];
    x509Certificate ca;
    CHECK(ca.parsePem(kCaCertPem, strLen(kCaCertPem), caScratch,
                      sizeof(caScratch)));
    CHECK(ca.ed25519);
    CHECK(ca.signatureEd25519);
    CHECK(ca.der == caScratch);
    CHECK(ca.derLen > 200);
    CHECK(ca.tbs != nullptr && ca.tbsLen > 100);
    CHECK(ca.signature != nullptr && ca.signatureLen == 64);
    CHECK(ca.notBefore == 1704067200);
    CHECK(ca.notAfter == 2019686400);
    CHECK(!ca.hasSan);
    CHECK(ca.hasCommonName && ca.commonNameLen == 11);
    CHECK(ca.hasBasicConstraints && ca.isCa);
    CHECK(!ca.hasPathLenConstraint && ca.pathLenConstraint == 0);
    CHECK(ca.hasKeyUsage);
    CHECK(!ca.keyUsageDigitalSignature);
    CHECK(ca.keyUsageKeyCertSign);
    CHECK(ca.keyUsageCrlSign);
    CHECK(ca.verifySelfSigned());
    CHECK(ca.isValidAt(ca.notBefore));
    CHECK(ca.isValidAt(ca.notAfter));
    CHECK(!ca.isValidAt(ca.notBefore - 1));
    CHECK(!ca.isValidAt(ca.notAfter + 1));
    CHECK(ca.matchesHost("FTL Test CA", 11));
    CHECK(ca.matchesHost("ftl test ca", 11));
    CHECK(!ca.matchesHost("FTL Test CB", 11));
    CHECK(!ca.matchesHost("", 0));
    CHECK(!ca.matchesHost(nullptr, 3));

    u8 caSeed[32];
    CHECK(loadPrivateKeyEd25519Pem(kCaKeyPem, strLen(kCaKeyPem), caSeed));
    u8 caPublic[32];
    CHECK(ed25519::publicFromSeed(caSeed, caPublic));
    CHECK(std::memcmp(caPublic, ca.publicKey, 32) == 0);

    u8 serverScratch[2048];
    x509Certificate server;
    CHECK(server.parsePem(kServerCertPem, strLen(kServerCertPem),
                          serverScratch, sizeof(serverScratch)));
    CHECK(server.ed25519);
    CHECK(server.signatureEd25519);
    CHECK(server.notBefore == 1704067200);
    CHECK(server.notAfter == 2019686400);
    CHECK(server.hasSan);
    CHECK(server.sanDerLen == 52);
    CHECK(server.hasCommonName && server.commonNameLen == 9);
    CHECK(std::memcmp(server.commonName, "localhost", 9) == 0);
    CHECK(server.hasBasicConstraints && !server.isCa);
    CHECK(server.hasKeyUsage);
    CHECK(server.keyUsageDigitalSignature);
    CHECK(!server.keyUsageKeyCertSign);
    CHECK(!server.keyUsageCrlSign);
    CHECK(server.verifySignature(ca.publicKey));
    CHECK(!server.verifySignature(server.publicKey));
    CHECK(!server.verifySelfSigned());
    CHECK(!ca.verifySignature(server.publicKey));

    u8 serverSeed[32];
    CHECK(loadPrivateKeyEd25519Pem(kServerKeyPem, strLen(kServerKeyPem),
                                   serverSeed));
    u8 serverPublic[32];
    CHECK(ed25519::publicFromSeed(serverSeed, serverPublic));
    CHECK(std::memcmp(serverPublic, server.publicKey, 32) == 0);

    u8 rawSeed[32];
    CHECK(loadPrivateKeyEd25519Pem(kServerKeyPem, strLen(kServerKeyPem),
                                   rawSeed));
    char rawB64[128] = {};
    usize rawB64Len = 0;
    CHECK(ftl::crypto::Base64Encode(rawSeed, 32, rawB64, sizeof(rawB64),
                                    &rawB64Len));
    char rawPem[256] = {};
    const char* rawHeader = "-----BEGIN ED25519 PRIVATE KEY-----\n";
    const char* rawFooter = "\n-----END ED25519 PRIVATE KEY-----\n";
    usize rawPos = 0;
    for (usize i = 0; i < strLen(rawHeader); ++i) {
        rawPem[rawPos++] = rawHeader[i];
    }
    for (usize i = 0; i < rawB64Len; ++i) {
        rawPem[rawPos++] = rawB64[i];
    }
    for (usize i = 0; i < strLen(rawFooter); ++i) {
        rawPem[rawPos++] = rawFooter[i];
    }
    u8 rawOut[32] = {};
    CHECK(loadPrivateKeyEd25519Pem(rawPem, rawPos, rawOut));
    CHECK(std::memcmp(rawOut, serverSeed, 32) == 0);
    CHECK(!loadPrivateKeyEd25519Pem(kCaCertPem, strLen(kCaCertPem), rawOut));
    CHECK(!loadPrivateKeyEd25519Pem(kServerKeyPem, 40, rawOut));
    CHECK(!loadPrivateKeyEd25519Pem(nullptr, 0, rawOut));
    CHECK(!loadPrivateKeyEd25519Pem(kCaKeyPem, strLen(kCaKeyPem), nullptr));

    CHECK(server.matchesHost("localhost", 9));
    CHECK(server.matchesHost("LOCALHOST", 9));
    CHECK(server.matchesHost("127.0.0.1", 9));
    CHECK(server.matchesHost("::1", 3));
    CHECK(server.matchesHost("0:0:0:0:0:0:0:1", 15));
    CHECK(server.matchesHost("a.example.com", 13));
    CHECK(server.matchesHost("z.example.com", 13));
    CHECK(!server.matchesHost("example.com", 11));
    CHECK(!server.matchesHost("a.b.example.com", 15));
    CHECK(!server.matchesHost("evil.com", 8));
    CHECK(!server.matchesHost("sub.localhost", 13));
    CHECK(!server.matchesHost("localhost.", 10));
    CHECK(!server.matchesHost("127.0.0.2", 9));
    CHECK(!server.matchesHost("2001:db8::1", 11));
    CHECK(!server.matchesHost("*.example.com", 13));

    u8 derCopy[2048];
    usize derCopyLen = 0;
    CHECK(loadCertificatePem(kServerCertPem, strLen(kServerCertPem),
                             derCopy, sizeof(derCopy), &derCopyLen));
    CHECK(derCopyLen == server.derLen);
    CHECK(derCopyLen == 355);
    x509Certificate parsedSpan;
    CHECK(parsedSpan.parseDer(byteSpan(derCopy, derCopyLen)));
    CHECK(parsedSpan.verifySignature(ca.publicKey));
    x509Certificate parsedPtr;
    CHECK(parsedPtr.parseDer(derCopy, derCopyLen));
    CHECK(parsedPtr.verifySignature(ca.publicKey));

    const usize signatureOffset =
        static_cast<usize>(server.signature - server.der);
    const usize tbsOffset = static_cast<usize>(server.tbs - server.der);
    u8 tampered[2048];
    std::memcpy(tampered, derCopy, derCopyLen);
    tampered[signatureOffset + 63u] ^= 0x01u;
    x509Certificate badSig;
    CHECK(badSig.parseDer(tampered, derCopyLen));
    CHECK(!badSig.verifySignature(ca.publicKey));
    CHECK(!badSig.verifySelfSigned());
    std::memcpy(tampered, derCopy, derCopyLen);
    tampered[tbsOffset + server.tbsLen - 1u] ^= 0x01u;
    x509Certificate badTbs;
    CHECK(badTbs.parseDer(tampered, derCopyLen));
    CHECK(!badTbs.verifySignature(ca.publicKey));

    for (usize cut = 0; cut < derCopyLen; cut += 17u) {
        x509Certificate truncated;
        CHECK(!truncated.parseDer(derCopy, cut));
    }
    x509Certificate lastByteCut;
    CHECK(!lastByteCut.parseDer(derCopy, derCopyLen - 1u));
    std::memcpy(tampered, derCopy, derCopyLen);
    tampered[derCopyLen] = 0;
    x509Certificate trailing;
    CHECK(!trailing.parseDer(tampered, derCopyLen + 1u));

    x509Certificate malformed;
    const u8 indefinite[] = {0x30, 0x80, 0x00, 0x00};
    CHECK(!malformed.parseDer(indefinite, sizeof(indefinite)));
    const u8 overflowLen[] = {0x30, 0x84, 0xFF, 0xFF, 0xFF, 0xFF};
    CHECK(!malformed.parseDer(overflowLen, sizeof(overflowLen)));
    const u8 nonMinimal[] = {0x30, 0x81, 0x01, 0x00};
    CHECK(!malformed.parseDer(nonMinimal, sizeof(nonMinimal)));
    const u8 emptySeq[] = {0x30, 0x00};
    CHECK(!malformed.parseDer(emptySeq, sizeof(emptySeq)));
    const u8 highTag[] = {0x1F, 0x01, 0x00};
    CHECK(!malformed.parseDer(highTag, sizeof(highTag)));
    CHECK(!malformed.parseDer(nullptr, 0));
    CHECK(!malformed.parseDer(nullptr, 5));
    CHECK(!malformed.parseDer(derCopy, 0));

    u8 fuzzBuffer[256] = {};
    u32 state = 0x12345678u;
    for (int round = 0; round < 400; ++round) {
        state = state * 1664525u + 1013904223u;
        const usize length = static_cast<usize>(state % 256u);
        for (usize i = 0; i < length; ++i) {
            state = state * 1664525u + 1013904223u;
            fuzzBuffer[i] = static_cast<u8>(state >> 24);
        }
        if (length > 0 && (round % 2) == 0) {
            fuzzBuffer[0] = 0x30;
        }
        x509Certificate fuzzed;
        (void)fuzzed.parseDer(fuzzBuffer, length);
    }
    for (usize round = 0; round < 200; ++round) {
        std::memcpy(tampered, derCopy, derCopyLen);
        const usize position =
            (round * 37u + 11u) % derCopyLen;
        tampered[position] ^= static_cast<u8>(1u << (round % 8u));
        x509Certificate mutated;
        (void)mutated.parseDer(tampered, derCopyLen);
    }
    CHECK(parsedSpan.parseDer(derCopy, derCopyLen));

    u8 expScratch[2048];
    x509Certificate expired;
    CHECK(expired.parsePem(kExpiredCertPem, strLen(kExpiredCertPem),
                           expScratch, sizeof(expScratch)));
    CHECK(expired.notBefore == 1577836800);
    CHECK(expired.notAfter == 1609459200);
    CHECK(!expired.isValidAt(1704067200));
    CHECK(expired.isValidAt(1577836800));
    CHECK(expired.isValidAt(1609459200));
    CHECK(!expired.isValidAt(1577836799));
    CHECK(!expired.isValidAt(1609459201));
    CHECK(expired.verifySignature(ca.publicKey));
    CHECK(!expired.verifySelfSigned());

    u8 futScratch[2048];
    x509Certificate future;
    CHECK(future.parsePem(kFutureCertPem, strLen(kFutureCertPem), futScratch,
                          sizeof(futScratch)));
    CHECK(future.notBefore == 2524608000);
    CHECK(future.notAfter == 2556144000);
    CHECK(!future.isValidAt(1704067200));
    CHECK(future.isValidAt(2524608000));
    CHECK(future.isValidAt(2556144000));
    CHECK(!future.isValidAt(2524607999));
    CHECK(!future.isValidAt(2556144001));
    CHECK(future.verifySignature(ca.publicKey));

    CHECK(!server.parsePem(kServerCertPem, strLen(kServerCertPem),
                           serverScratch, 16));
    CHECK(!server.parsePem(kServerCertPem, strLen(kServerCertPem), nullptr,
                           sizeof(serverScratch)));
    CHECK(!server.parsePem(nullptr, 0, serverScratch, sizeof(serverScratch)));
    std::string broken(kServerCertPem, strLen(kServerCertPem));
    broken[100] = '!';
    u8 badScratch[2048];
    CHECK(!server.parsePem(broken.c_str(), broken.size(), badScratch,
                           sizeof(badScratch)));
    for (usize cut = 1; cut < strLen(kServerCertPem); cut += 53u) {
        CHECK(!server.parsePem(kServerCertPem, cut, badScratch,
                               sizeof(badScratch)));
    }
    CHECK(server.parsePem(kServerCertPem, strLen(kServerCertPem),
                          serverScratch, sizeof(serverScratch)));
}

void testCertificateConstraints() {
    using namespace ftl::protocol::x509;
    auto parse = [](const char* pem, x509Certificate* cert, u8* scratch,
                    usize capacity) -> bool {
        return cert->parsePem(pem, strLen(pem), scratch, capacity);
    };
    u8 scratch[2048];
    x509Certificate root;
    CHECK(parse(rootPathPem, &root, scratch, sizeof(scratch)));
    CHECK(root.hasBasicConstraints && root.isCa);
    CHECK(root.hasPathLenConstraint && root.pathLenConstraint == 0u);
    CHECK(root.hasKeyUsage && root.keyUsageKeyCertSign &&
          root.keyUsageCrlSign);
    x509Certificate inter;
    CHECK(parse(interPathPem, &inter, scratch, sizeof(scratch)));
    CHECK(inter.hasBasicConstraints && inter.isCa);
    CHECK(inter.hasPathLenConstraint && inter.pathLenConstraint == 0u);
    CHECK(inter.hasKeyUsage && inter.keyUsageKeyCertSign);
    x509Certificate leaf;
    CHECK(parse(leafPathPem, &leaf, scratch, sizeof(scratch)));
    CHECK(leaf.hasBasicConstraints && !leaf.isCa);
    CHECK(!leaf.hasPathLenConstraint);
    CHECK(leaf.hasKeyUsage && leaf.keyUsageDigitalSignature);
    CHECK(!leaf.keyUsageKeyCertSign);
    CHECK(leaf.hasEku && leaf.ekuServerAuth);
    CHECK(!leaf.ekuClientAuth && !leaf.ekuAny);
    x509Certificate ekuServerOnly;
    CHECK(parse(serverEkuClientCertPem, &ekuServerOnly, scratch,
                sizeof(scratch)));
    CHECK(ekuServerOnly.hasEku && ekuServerOnly.ekuClientAuth);
    CHECK(!ekuServerOnly.ekuServerAuth && !ekuServerOnly.ekuAny);
    x509Certificate ekuAny;
    CHECK(parse(serverEkuAnyCertPem, &ekuAny, scratch, sizeof(scratch)));
    CHECK(ekuAny.hasEku && ekuAny.ekuAny);
    CHECK(!ekuAny.ekuServerAuth && !ekuAny.ekuClientAuth);
    x509Certificate ekuClient;
    CHECK(parse(clientEkuServerCertPem, &ekuClient, scratch,
                sizeof(scratch)));
    CHECK(ekuClient.hasEku && ekuClient.ekuServerAuth);
    CHECK(!ekuClient.ekuClientAuth && !ekuClient.ekuAny);
    x509Certificate caFalse;
    CHECK(parse(caFalseSignCertPem, &caFalse, scratch, sizeof(scratch)));
    CHECK(caFalse.hasBasicConstraints && !caFalse.isCa);
    CHECK(caFalse.hasKeyUsage && caFalse.keyUsageDigitalSignature &&
          caFalse.keyUsageKeyCertSign);
    x509Certificate caNoSign;
    CHECK(parse(caNoCertSignPem, &caNoSign, scratch, sizeof(scratch)));
    CHECK(caNoSign.hasBasicConstraints && caNoSign.isCa);
    CHECK(caNoSign.hasKeyUsage && caNoSign.keyUsageDigitalSignature);
    CHECK(!caNoSign.keyUsageKeyCertSign);
}

} // namespace

int main() {
    testX25519();
    testEd25519();
    testPem();
    testX509();
    testCertificateConstraints();
    std::printf("TlsCryptoTest: %d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
