#pragma once

// TLS 1.3 (RFC 8446) server/client with X25519, Ed25519, X.509,
// HKDF-SHA256, AES-128-GCM-SHA256 and ChaCha20-Poly1305-SHA256.
// No std/CRT, no exceptions, no RTTI, no virtual dispatch.

#include "../types.hpp"
#include "../utility.hpp"
#include "../cstr.hpp"
#include "../memory.hpp"
#include "../sys.hpp"
#include "../core/span.hpp"
#include "../core/string.hpp"
#include "../core/vector.hpp"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wconversion"
#endif
#include "../core/network.hpp"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
#include "../crypto/aes.hpp"
#include "../crypto/chacha20.hpp"
#include "../crypto/crypto_detail.hpp"
#include "../crypto/random.hpp"
#include "../crypto/sha256.hpp"
#include "dns.hpp"
#include "ed25519.hpp"
#include "x25519.hpp"
#include "x509.hpp"

namespace ftl::protocol::tls {

using byteSpan = ftl::net::ByteSpan;

inline constexpr u16 kTls13Version = 0x0304u;
inline constexpr u16 kLegacyVersion = 0x0303u;
inline constexpr u16 kSuiteAes128GcmSha256 = 0x1301u;
inline constexpr u16 kSuiteChacha20Poly1305Sha256 = 0x1303u;
inline constexpr u16 kGroupX25519 = 0x001du;
inline constexpr u16 kSignatureEd25519 = 0x0807u;
inline constexpr u8 kContentChangeCipherSpec = 20u;
inline constexpr u8 kContentAlert = 21u;
inline constexpr u8 kContentHandshake = 22u;
inline constexpr u8 kContentApplicationData = 23u;
inline constexpr usize kMaxPlaintext = 16384u;
inline constexpr usize kMaxCiphertext = kMaxPlaintext + 256u;
inline constexpr usize kMaxHandshakeMessage = 64u * 1024u;
inline constexpr usize kMaxCertificateBytes = 8192u;
inline constexpr usize kMaxCertificateChain = 8u;
inline constexpr usize kMaxAlpnProtocols = 16u;
inline constexpr usize kMaxAlpnLength = 255u;

enum class tlsError : u8 {
    none = 0,
    needMoreData,
    invalidArgument,
    notInitialized,
    badRecord,
    recordOverflow,
    badHandshake,
    badVersion,
    badCipher,
    badExtension,
    missingExtension,
    badKeyShare,
    badCertificate,
    badSignature,
    badFinished,
    badHostname,
    certificateExpired,
    certificateNotYetValid,
    certificateRequired,
    noApplicationProtocol,
    alertReceived,
    peerClosed,
    unexpectedMessage,
    decodeError,
    badRecordMac,
    notSupported,
    outOfMemory,
    sendFailed,
    recvFailed,
    connectFailed,
    timeout,
    closed,
    internalError,
    timeUnavailable
};

enum class tlsAlert : u8 {
    closeNotify = 0,
    unexpectedMessage = 10,
    badRecordMac = 20,
    recordOverflow = 22,
    handshakeFailure = 40,
    badCertificate = 42,
    unsupportedCertificate = 43,
    certificateRevoked = 44,
    certificateExpired = 45,
    certificateUnknown = 46,
    illegalParameter = 47,
    unknownCa = 48,
    accessDenied = 49,
    decodeError = 50,
    decryptError = 51,
    protocolVersion = 70,
    internalError = 80,
    inappropriateFallback = 86,
    userCanceled = 90,
    missingExtension = 109,
    unsupportedExtension = 110,
    unrecognizedName = 112,
    badCertificateStatusResponse = 113,
    unknownPskIdentity = 115,
    certificateRequired = 116,
    noApplicationProtocol = 120
};

enum class tlsState : u8 {
    idle = 0,
    negotiating,
    handshaked,
    closing,
    closed,
    failed
};

enum class tlsCipherSuite : u16 {
    aes128GcmSha256 = kSuiteAes128GcmSha256,
    chacha20Poly1305Sha256 = kSuiteChacha20Poly1305Sha256
};

struct tlsOutput {
    bool (*write)(void* context, const u8* data, usize length) noexcept = nullptr;
    void* context = nullptr;
    ftl::vector<u8>* buffer = nullptr;

    [[nodiscard]] bool valid() const noexcept {
        return write != nullptr || buffer != nullptr;
    }

    bool emit(const u8* data, usize length) noexcept {
        if (length == 0) {
            return true;
        }
        if (data == nullptr) {
            return false;
        }
        if (write != nullptr) {
            return write(context, data, length);
        }
        if (buffer != nullptr) {
            if (!buffer->reserve(buffer->size() + length)) {
                return false;
            }
            for (usize i = 0; i < length; ++i) {
                if (!buffer->push_back(data[i])) {
                    return false;
                }
            }
            return true;
        }
        return false;
    }

    static tlsOutput toBuffer(ftl::vector<u8>& out) noexcept {
        tlsOutput result;
        result.buffer = &out;
        return result;
    }

    static tlsOutput toCallback(
        bool (*function)(void* context, const u8* data, usize length) noexcept,
        void* callbackContext) noexcept {
        tlsOutput result;
        result.write = function;
        result.context = callbackContext;
        return result;
    }
};

struct tlsCallbacks {
    void (*onData)(void* context, const u8* data, usize length) noexcept = nullptr;
    void (*onHandshake)(void* context) noexcept = nullptr;
    void (*onClose)(void* context) noexcept = nullptr;
    void (*onError)(void* context, tlsError error) noexcept = nullptr;
    void* context = nullptr;
};

namespace detail {

inline constexpr char kKeyLabel[] = "key";
inline constexpr char kIvLabel[] = "iv";
inline constexpr char kFinishedLabel[] = "finished";
inline constexpr char kTrafficUpdateLabel[] = "traffic upd";
inline constexpr char kDerivedLabel[] = "derived";
inline constexpr char kClientHandshakeLabel[] = "c hs traffic";
inline constexpr char kServerHandshakeLabel[] = "s hs traffic";
inline constexpr char kClientApplicationLabel[] = "c ap traffic";
inline constexpr char kServerApplicationLabel[] = "s ap traffic";
inline constexpr char kServerCertificateVerify[] =
    "TLS 1.3, server CertificateVerify";
inline constexpr char kClientCertificateVerify[] =
    "TLS 1.3, client CertificateVerify";

inline bool appendBytes(ftl::vector<u8>& out, const u8* data,
                        usize length) noexcept {
    if (length == 0) {
        return true;
    }
    if (data == nullptr) {
        return false;
    }
    if (!out.reserve(out.size() + length)) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        if (!out.push_back(data[i])) {
            return false;
        }
    }
    return true;
}

inline bool appendU8(ftl::vector<u8>& out, u8 value) noexcept {
    return out.push_back(value);
}

inline bool appendU16(ftl::vector<u8>& out, u16 value) noexcept {
    return out.push_back(static_cast<u8>((value >> 8) & 0xffu)) &&
           out.push_back(static_cast<u8>(value & 0xffu));
}

inline bool appendU24(ftl::vector<u8>& out, u32 value) noexcept {
    return out.push_back(static_cast<u8>((value >> 16) & 0xffu)) &&
           out.push_back(static_cast<u8>((value >> 8) & 0xffu)) &&
           out.push_back(static_cast<u8>(value & 0xffu));
}

inline bool appendVectorU8(ftl::vector<u8>& out, const u8* data,
                           usize length) noexcept {
    if (length > 255u) {
        return false;
    }
    return appendU8(out, static_cast<u8>(length)) &&
           appendBytes(out, data, length);
}

inline bool appendVectorU16(ftl::vector<u8>& out, const u8* data,
                            usize length) noexcept {
    if (length > 65535u) {
        return false;
    }
    return appendU16(out, static_cast<u16>(length)) &&
           appendBytes(out, data, length);
}

inline bool appendVectorU24(ftl::vector<u8>& out, const u8* data,
                            usize length) noexcept {
    if (length > 0xFFFFFFu) {
        return false;
    }
    return appendU24(out, static_cast<u32>(length)) &&
           appendBytes(out, data, length);
}

struct reader {
    const u8* data = nullptr;
    usize length = 0;
    usize position = 0;

    reader() noexcept = default;
    reader(const u8* input, usize inputLength) noexcept
        : data(input), length(inputLength), position(0) {}

    [[nodiscard]] usize remaining() const noexcept {
        return position <= length ? length - position : 0u;
    }
    [[nodiscard]] bool empty() const noexcept {
        return position >= length;
    }

    bool readU8(u8* out) noexcept {
        if (out == nullptr || remaining() < 1u) {
            return false;
        }
        *out = data[position];
        ++position;
        return true;
    }
    bool readU16(u16* out) noexcept {
        if (out == nullptr || remaining() < 2u) {
            return false;
        }
        *out = static_cast<u16>(
            (static_cast<u16>(data[position]) << 8) |
            static_cast<u16>(data[position + 1u]));
        position += 2u;
        return true;
    }
    bool readU24(u32* out) noexcept {
        if (out == nullptr || remaining() < 3u) {
            return false;
        }
        *out = (static_cast<u32>(data[position]) << 16) |
               (static_cast<u32>(data[position + 1u]) << 8) |
               static_cast<u32>(data[position + 2u]);
        position += 3u;
        return true;
    }
    bool readBytes(const u8** out, usize count) noexcept {
        if (out == nullptr || count > remaining()) {
            return false;
        }
        *out = data + position;
        position += count;
        return true;
    }
    bool readVectorU8(const u8** out, usize* outLength) noexcept {
        u8 count = 0;
        if (out == nullptr || outLength == nullptr || !readU8(&count)) {
            return false;
        }
        if (!readBytes(out, static_cast<usize>(count))) {
            return false;
        }
        *outLength = static_cast<usize>(count);
        return true;
    }
    bool readVectorU16(const u8** out, usize* outLength) noexcept {
        u16 count = 0;
        if (out == nullptr || outLength == nullptr || !readU16(&count)) {
            return false;
        }
        if (!readBytes(out, static_cast<usize>(count))) {
            return false;
        }
        *outLength = static_cast<usize>(count);
        return true;
    }
    bool readVectorU24(const u8** out, usize* outLength) noexcept {
        u32 count = 0;
        if (out == nullptr || outLength == nullptr || !readU24(&count)) {
            return false;
        }
        if (!readBytes(out, static_cast<usize>(count))) {
            return false;
        }
        *outLength = static_cast<usize>(count);
        return true;
    }
};

inline bool constantTimeEqual(const u8* left, const u8* right,
                              usize length) noexcept {
    if (length == 0) {
        return true;
    }
    if (left == nullptr || right == nullptr) {
        return false;
    }
    u8 diff = 0;
    for (usize i = 0; i < length; ++i) {
        diff = static_cast<u8>(diff | static_cast<u8>(left[i] ^ right[i]));
    }
    return diff == 0;
}

inline void secureZero(void* data, usize length) noexcept {
    if (data == nullptr || length == 0) {
        return;
    }
    ftl::sf::detail::CryptoSecureZero(data, length);
}

inline bool hkdfExpandLabel(const u8 secret[32], const char* label,
                            usize labelLength, const u8* context,
                            usize contextLength, u8* out,
                            usize outLength) noexcept {
    if (secret == nullptr || label == nullptr || out == nullptr ||
        labelLength > 64u || contextLength > 64u) {
        return false;
    }
    if (context == nullptr && contextLength != 0) {
        return false;
    }
    if (outLength == 0 || outLength > 65535u) {
        return false;
    }
    u8 info[128];
    usize position = 0;
    info[position++] = static_cast<u8>((outLength >> 8) & 0xffu);
    info[position++] = static_cast<u8>(outLength & 0xffu);
    const usize fullLabelLength = 6u + labelLength;
    if (fullLabelLength > 255u) {
        return false;
    }
    info[position++] = static_cast<u8>(fullLabelLength);
    const char prefix[6] = {'t', 'l', 's', '1', '3', ' '};
    for (usize i = 0; i < 6u; ++i) {
        info[position++] = static_cast<u8>(prefix[i]);
    }
    for (usize i = 0; i < labelLength; ++i) {
        info[position++] = static_cast<u8>(label[i]);
    }
    info[position++] = static_cast<u8>(contextLength);
    for (usize i = 0; i < contextLength; ++i) {
        info[position++] = context[i];
    }
    const bool ok = ftl::sf::HkdfSha256Expand(secret, 32, info, position, out,
                                              outLength);
    secureZero(info, sizeof(info));
    return ok;
}

inline bool deriveSecret(const u8 secret[32], const char* label,
                         usize labelLength, const u8 transcriptHash[32],
                         u8 out[32]) noexcept {
    return hkdfExpandLabel(secret, label, labelLength, transcriptHash, 32, out,
                           32);
}

inline bool emptyTranscriptHash(u8 out[32]) noexcept {
    return ftl::sf::Sha256Digest(nullptr, 0, out);
}

inline bool hmacSha256(const u8 key[32], const u8 data[32],
                       u8 out[32]) noexcept {
    return ftl::sf::HmacSha256::Compute(key, 32, data, 32, out);
}

inline bool computeFinishedVerifyData(const u8 trafficSecret[32],
                                      const u8 transcriptHash[32],
                                      u8 out[32]) noexcept {
    u8 finishedKey[32];
    if (!hkdfExpandLabel(trafficSecret, kFinishedLabel, 8, nullptr, 0,
                         finishedKey, 32)) {
        return false;
    }
    const bool ok = hmacSha256(finishedKey, transcriptHash, out);
    secureZero(finishedKey, sizeof(finishedKey));
    return ok;
}

inline bool updateTrafficSecret(const u8 secret[32], u8 out[32]) noexcept {
    return hkdfExpandLabel(secret, kTrafficUpdateLabel, 11, nullptr, 0, out,
                           32);
}

inline bool buildCertificateVerifyContent(bool server, const u8 hash[32],
                                          u8 out[130],
                                          usize* outLength) noexcept {
    if (hash == nullptr || out == nullptr || outLength == nullptr) {
        return false;
    }
    usize position = 0;
    for (usize i = 0; i < 64u; ++i) {
        out[position++] = 0x20u;
    }
    const char* text = server ? kServerCertificateVerify
                              : kClientCertificateVerify;
    usize textLength = 0;
    while (text[textLength] != '\0') {
        ++textLength;
    }
    for (usize i = 0; i < textLength; ++i) {
        out[position++] = static_cast<u8>(text[i]);
    }
    out[position++] = 0u;
    for (usize i = 0; i < 32u; ++i) {
        out[position++] = hash[i];
    }
    *outLength = position;
    return true;
}

inline bool equalBytes(const u8* left, usize leftLength, const u8* right,
                       usize rightLength) noexcept {
    if (leftLength != rightLength) {
        return false;
    }
    for (usize i = 0; i < leftLength; ++i) {
        if (left[i] != right[i]) {
            return false;
        }
    }
    return true;
}

inline bool findSubstring(const char* text, usize textLength,
                          const char* needle, usize needleLength,
                          usize start, usize* position) noexcept {
    if (text == nullptr || needle == nullptr || position == nullptr ||
        needleLength == 0 || needleLength > textLength) {
        return false;
    }
    const usize limit = textLength - needleLength;
    for (usize i = start; i <= limit; ++i) {
        bool match = true;
        for (usize j = 0; j < needleLength; ++j) {
            if (text[i + j] != needle[j]) {
                match = false;
                break;
            }
        }
        if (match) {
            *position = i;
            return true;
        }
    }
    return false;
}

inline bool parseCertificatePemBlocks(
    const char* pem, usize pemLength,
    ftl::vector<ftl::vector<u8>>& out) noexcept {
    if (pem == nullptr || pemLength == 0) {
        return false;
    }
    static constexpr char kBegin[] = "-----BEGIN CERTIFICATE-----";
    static constexpr char kEnd[] = "-----END CERTIFICATE-----";
    const usize beginLength = sizeof(kBegin) - 1u;
    const usize endLength = sizeof(kEnd) - 1u;
    usize searchFrom = 0;
    usize found = 0;
    bool any = false;
    while (findSubstring(pem, pemLength, kBegin, beginLength, searchFrom,
                         &found)) {
        const usize blockStart = found;
        usize endPosition = 0;
        if (!findSubstring(pem, pemLength, kEnd, endLength,
                           blockStart + beginLength, &endPosition)) {
            return false;
        }
        const usize blockEnd = endPosition + endLength;
        u8 der[kMaxCertificateBytes];
        usize derLength = 0;
        if (!x509::loadCertificatePem(pem + blockStart, blockEnd - blockStart,
                                      der, sizeof(der), &derLength)) {
            return false;
        }
        x509::x509Certificate parsed;
        if (!parsed.parseDer(der, derLength) || !parsed.ed25519) {
            return false;
        }
        ftl::vector<u8> item;
        if (!item.reserve(derLength)) {
            return false;
        }
        for (usize i = 0; i < derLength; ++i) {
            if (!item.push_back(der[i])) {
                return false;
            }
        }
        if (!out.push_back(ftl::Move(item))) {
            return false;
        }
        any = true;
        searchFrom = blockEnd;
    }
    return any;
}

inline bool parseAlpnList(const u8* data, usize length,
                          ftl::vector<ftl::string>* out) noexcept {
    if (data == nullptr || length < 2u) {
        return false;
    }
    reader top(data, length);
    const u8* list = nullptr;
    usize listLength = 0;
    if (!top.readVectorU16(&list, &listLength) || !top.empty()) {
        return false;
    }
    reader items(list, listLength);
    usize count = 0;
    while (!items.empty()) {
        const u8* name = nullptr;
        usize nameLength = 0;
        if (!items.readVectorU8(&name, &nameLength) || nameLength == 0) {
            return false;
        }
        if (out != nullptr) {
            if (out->size() >= kMaxAlpnProtocols) {
                return false;
            }
            ftl::string protocol;
            if (!protocol.append(reinterpret_cast<const char*>(name),
                                 nameLength)) {
                return false;
            }
            if (!out->push_back(ftl::Move(protocol))) {
                return false;
            }
        }
        ++count;
        if (count > 64u) {
            return false;
        }
    }
    return count != 0;
}

inline bool chooseAlpn(const ftl::vector<ftl::string>& serverList,
                       const ftl::vector<ftl::string>& clientList,
                       const char*& selectedData,
                       usize& selectedLength) noexcept {
    selectedData = nullptr;
    selectedLength = 0;
    for (usize i = 0; i < serverList.size(); ++i) {
        for (usize j = 0; j < clientList.size(); ++j) {
            if (serverList[i].size() == clientList[j].size() &&
                equalBytes(
                    reinterpret_cast<const u8*>(serverList[i].data()),
                    serverList[i].size(),
                    reinterpret_cast<const u8*>(clientList[j].data()),
                    clientList[j].size())) {
                selectedData = serverList[i].data();
                selectedLength = serverList[i].size();
                return true;
            }
        }
    }
    return false;
}

inline bool isIpLiteral(const char* host) noexcept {
    if (host == nullptr || host[0] == '\0') {
        return false;
    }
    ftl::net::Address address;
    if (ftl::net::ParseIpv4(host, &address)) {
        return true;
    }
    if (ftl::net::ParseIpv6(host, &address)) {
        return true;
    }
    return false;
}

inline bool nowUnixSeconds(i64* out) noexcept {
    if (out == nullptr) {
        return false;
    }
    ftl::sys::Timespec timestamp{};
    if (ftl::sys::ClockGettimeRaw(ftl::sys::ClockRealtime, &timestamp) != 0) {
        return false;
    }
    *out = timestamp.Seconds;
    return true;
}

inline bool parseCertificateDerBlob(
    const ftl::vector<ftl::vector<u8>>& chain, usize index,
    x509::x509Certificate* out) noexcept {
    if (out == nullptr || index >= chain.size() || chain[index].size() == 0) {
        return false;
    }
    out->reset();
    return out->parseDer(chain[index].data(), chain[index].size());
}

inline bool issuerMeetsConstraints(
    const x509::x509Certificate& issuer) noexcept {
    if (!issuer.hasBasicConstraints || !issuer.isCa) {
        return false;
    }
    if (issuer.hasKeyUsage && !issuer.keyUsageKeyCertSign) {
        return false;
    }
    return true;
}

inline bool ekuAllowsPurpose(const x509::x509Certificate& certificate,
                             bool forServerLeaf) noexcept {
    if (!certificate.hasEku) {
        return true;
    }
    if (forServerLeaf) {
        return certificate.ekuServerAuth || certificate.ekuAny;
    }
    return certificate.ekuClientAuth || certificate.ekuAny;
}

inline bool verifyCertificateChain(
    const ftl::vector<ftl::vector<u8>>& chain,
    const ftl::vector<ftl::vector<u8>>& anchors,
    const ftl::vector<u8>& pinnedKeys, const char* host, bool checkHostname,
    i64 now, u8 leafPublicKey[32], bool forServerLeaf,
    tlsError* error) noexcept {
    if (error != nullptr) {
        *error = tlsError::badCertificate;
    }
    if (leafPublicKey == nullptr || chain.size() == 0 ||
        chain.size() > kMaxCertificateChain) {
        return false;
    }
    x509::x509Certificate leaf;
    if (!parseCertificateDerBlob(chain, 0, &leaf) || !leaf.ed25519 ||
        !leaf.signatureEd25519) {
        return false;
    }
    if (leaf.hasKeyUsage && !leaf.keyUsageDigitalSignature) {
        return false;
    }
    if (!ekuAllowsPurpose(leaf, forServerLeaf)) {
        return false;
    }
    for (usize i = 0; i < 32u; ++i) {
        leafPublicKey[i] = leaf.publicKey[i];
    }
    if (now < leaf.notBefore) {
        if (error != nullptr) {
            *error = tlsError::certificateNotYetValid;
        }
        return false;
    }
    if (now > leaf.notAfter) {
        if (error != nullptr) {
            *error = tlsError::certificateExpired;
        }
        return false;
    }
    if (checkHostname && host != nullptr) {
        const usize hostLength = ftl::cstr::Len(host);
        if (hostLength == 0 || !leaf.matchesHost(host, hostLength)) {
            if (error != nullptr) {
                *error = tlsError::badHostname;
            }
            return false;
        }
    }
    const usize pinnedCount = pinnedKeys.size() / 32u;
    for (usize i = 0; i < pinnedCount; ++i) {
        if (equalBytes(leaf.publicKey, 32u, pinnedKeys.data() + i * 32u,
                       32u)) {
            if (error != nullptr) {
                *error = tlsError::none;
            }
            return true;
        }
    }
    for (usize i = 0; i + 1u < chain.size(); ++i) {
        x509::x509Certificate current;
        x509::x509Certificate issuer;
        if (!parseCertificateDerBlob(chain, i, &current) ||
            !parseCertificateDerBlob(chain, i + 1u, &issuer) ||
            !current.ed25519 || !issuer.ed25519 ||
            !issuer.signatureEd25519) {
            return false;
        }
        if (now < issuer.notBefore) {
            if (error != nullptr) {
                *error = tlsError::certificateNotYetValid;
            }
            return false;
        }
        if (now > issuer.notAfter) {
            if (error != nullptr) {
                *error = tlsError::certificateExpired;
            }
            return false;
        }
        if (!issuerMeetsConstraints(issuer) ||
            !ekuAllowsPurpose(issuer, forServerLeaf)) {
            return false;
        }
        if (issuer.hasPathLenConstraint &&
            static_cast<u64>(i) >
                static_cast<u64>(issuer.pathLenConstraint)) {
            return false;
        }
        if (!current.verifySignature(issuer.publicKey)) {
            return false;
        }
    }
    const ftl::vector<u8>& lastDer = chain[chain.size() - 1u];
    x509::x509Certificate last;
    if (!parseCertificateDerBlob(chain, chain.size() - 1u, &last) ||
        !last.ed25519 || !last.signatureEd25519) {
        return false;
    }
    for (usize i = 0; i < anchors.size(); ++i) {
        if (anchors[i].size() == lastDer.size() &&
            equalBytes(anchors[i].data(), anchors[i].size(), lastDer.data(),
                       lastDer.size())) {
            if (error != nullptr) {
                *error = tlsError::none;
            }
            return true;
        }
        x509::x509Certificate anchor;
        if (!anchor.parseDer(anchors[i].data(), anchors[i].size()) ||
            !anchor.ed25519) {
            continue;
        }
        if (!issuerMeetsConstraints(anchor) ||
            !ekuAllowsPurpose(anchor, forServerLeaf)) {
            continue;
        }
        if (anchor.hasPathLenConstraint) {
            const u64 below = chain.size() > 1u
                                  ? static_cast<u64>(chain.size() - 1u)
                                  : 0u;
            if (below > static_cast<u64>(anchor.pathLenConstraint)) {
                continue;
            }
        }
        if (last.verifySignature(anchor.publicKey)) {
            if (error != nullptr) {
                *error = tlsError::none;
            }
            return true;
        }
    }
    if (error != nullptr) {
        *error = tlsError::badCertificate;
    }
    return false;
}

struct keyState {
    bool active = false;
    tlsCipherSuite suite = tlsCipherSuite::aes128GcmSha256;
    u8 iv[12] = {};
    u64 sequence = 0;
    ftl::sf::Aes128Gcm aes;
    ftl::sf::ChaCha20Poly1305 chacha;

    void clear() noexcept {
        active = false;
        sequence = 0;
        for (usize i = 0; i < 12u; ++i) {
            iv[i] = 0;
        }
        aes.Zeroize();
        chacha.Zeroize();
    }

    bool install(tlsCipherSuite selected, const u8 secret[32]) noexcept {
        clear();
        if (secret == nullptr) {
            return false;
        }
        usize keyLength = 16u;
        if (selected == tlsCipherSuite::chacha20Poly1305Sha256) {
            keyLength = 32u;
        } else if (selected != tlsCipherSuite::aes128GcmSha256) {
            return false;
        }
        u8 key[32] = {};
        if (!hkdfExpandLabel(secret, kKeyLabel, 3, nullptr, 0, key,
                             keyLength)) {
            return false;
        }
        if (!hkdfExpandLabel(secret, kIvLabel, 2, nullptr, 0, iv, 12)) {
            secureZero(key, sizeof(key));
            return false;
        }
        bool ok = false;
        if (selected == tlsCipherSuite::aes128GcmSha256) {
            ok = aes.Init(key, keyLength);
        } else {
            ok = chacha.Init(key, keyLength);
        }
        secureZero(key, sizeof(key));
        if (!ok) {
            clear();
            return false;
        }
        suite = selected;
        sequence = 0;
        active = true;
        return true;
    }

    void makeNonce(u8 nonce[12]) const noexcept {
        for (usize i = 0; i < 12u; ++i) {
            nonce[i] = iv[i];
        }
        u64 value = sequence;
        for (usize i = 0; i < 8u; ++i) {
            nonce[11u - i] = static_cast<u8>(nonce[11u - i] ^
                                             static_cast<u8>(value & 0xffu));
            value >>= 8;
        }
    }

    bool seal(const u8 aad[5], const u8* plaintext, usize plaintextLength,
              ftl::vector<u8>* out) noexcept {
        if (!active || out == nullptr || sequence == 0xFFFFFFFFFFFFFFFFull) {
            return false;
        }
        if (plaintextLength != 0 && plaintext == nullptr) {
            return false;
        }
        u8 nonce[12];
        makeNonce(nonce);
        const usize oldSize = out->size();
        if (!out->resize(oldSize + plaintextLength + 16u)) {
            return false;
        }
        u8* destination = out->data() + oldSize;
        u8 tag[16] = {};
        bool ok = false;
        if (suite == tlsCipherSuite::aes128GcmSha256) {
            ok = aes.Seal(nonce, 12, aad, 5, plaintext, plaintextLength,
                          destination, tag);
        } else {
            ok = chacha.Seal(nonce, aad, 5, plaintext, plaintextLength,
                             destination, tag);
        }
        if (!ok) {
            (void)out->resize(oldSize);
            return false;
        }
        for (usize i = 0; i < 16u; ++i) {
            destination[plaintextLength + i] = tag[i];
        }
        ++sequence;
        return true;
    }

    bool open(const u8 aad[5], const u8* ciphertext, usize ciphertextLength,
              ftl::vector<u8>* plaintext) noexcept {
        if (!active || plaintext == nullptr || ciphertext == nullptr ||
            ciphertextLength < 16u) {
            return false;
        }
        const usize contentLength = ciphertextLength - 16u;
        u8 nonce[12];
        makeNonce(nonce);
        plaintext->clear();
        if (!plaintext->resize(contentLength)) {
            return false;
        }
        const u8* tag = ciphertext + contentLength;
        u8* destination = plaintext->data();
        bool ok = false;
        if (suite == tlsCipherSuite::aes128GcmSha256) {
            ok = aes.Open(nonce, 12, aad, 5, ciphertext, contentLength, tag,
                          destination);
        } else {
            ok = chacha.Open(nonce, aad, 5, ciphertext, contentLength, tag,
                             destination);
        }
        if (!ok) {
            plaintext->clear();
            return false;
        }
        ++sequence;
        return true;
    }
};

} // namespace detail

class tlsServerContext {
public:
    struct settings {
        tlsServerContext* owner = nullptr;

        settings() noexcept = default;
        explicit settings(tlsServerContext* value) noexcept : owner(value) {}

        settings& certPem(const char* pem, usize length = 0) noexcept {
            if (owner != nullptr) {
                (void)owner->setCertificatePem(pem, length);
            }
            return *this;
        }
        settings& certDer(const u8* der, usize length) noexcept {
            if (owner != nullptr) {
                (void)owner->setCertificateDer(der, length);
            }
            return *this;
        }
        settings& addCertPem(const char* pem, usize length = 0) noexcept {
            if (owner != nullptr) {
                (void)owner->addCertificatePem(pem, length);
            }
            return *this;
        }
        settings& addCertDer(const u8* der, usize length) noexcept {
            if (owner != nullptr) {
                (void)owner->addCertificateDer(der, length);
            }
            return *this;
        }
        settings& privateKeyPem(const char* pem, usize length = 0) noexcept {
            if (owner != nullptr) {
                (void)owner->setPrivateKeyPem(pem, length);
            }
            return *this;
        }
        settings& privateKey(const u8 seed[32]) noexcept {
            if (owner != nullptr) {
                (void)owner->setPrivateKey(seed);
            }
            return *this;
        }
        settings& alpn(const char* protocol) noexcept {
            if (owner != nullptr) {
                (void)owner->setAlpn(protocol);
            }
            return *this;
        }
        settings& addAlpn(const char* protocol) noexcept {
            if (owner != nullptr) {
                (void)owner->addAlpn(protocol);
            }
            return *this;
        }
        settings& verifyClient(bool enabled) noexcept {
            if (owner != nullptr) {
                (void)owner->setVerifyClient(enabled);
            }
            return *this;
        }
        settings& clientCaPem(const char* pem, usize length = 0) noexcept {
            if (owner != nullptr) {
                (void)owner->setClientCaPem(pem, length);
            }
            return *this;
        }
        settings& clientCaDer(const u8* der, usize length) noexcept {
            if (owner != nullptr) {
                (void)owner->setClientCaDer(der, length);
            }
            return *this;
        }
    };

    tlsServerContext() noexcept : set(this) {}
    ~tlsServerContext() noexcept {
        detail::secureZero(keySeed_, sizeof(keySeed_));
    }
    tlsServerContext(const tlsServerContext&) = delete;
    tlsServerContext& operator=(const tlsServerContext&) = delete;

    settings set;

    bool certPem(const char* pem, usize length = 0) noexcept {
        return setCertificatePem(pem, length);
    }
    bool certDer(const u8* der, usize length) noexcept {
        return setCertificateDer(der, length);
    }
    bool privateKeyPem(const char* pem, usize length = 0) noexcept {
        return setPrivateKeyPem(pem, length);
    }
    bool alpn(const char* protocol) noexcept { return setAlpn(protocol); }

    bool setCertificatePem(const char* pem, usize length = 0) noexcept {
        certChain_.clear();
        error_ = tlsError::none;
        const usize actualLength = length != 0 ? length : ftl::cstr::Len(pem);
        if (!detail::parseCertificatePemBlocks(pem, actualLength,
                                               certChain_)) {
            certChain_.clear();
            error_ = tlsError::invalidArgument;
            return false;
        }
        return true;
    }

    bool addCertificatePem(const char* pem, usize length = 0) noexcept {
        const usize actualLength = length != 0 ? length : ftl::cstr::Len(pem);
        if (!detail::parseCertificatePemBlocks(pem, actualLength,
                                               certChain_)) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        return true;
    }

    bool setCertificateDer(const u8* der, usize length) noexcept {
        certChain_.clear();
        return addCertificateDer(der, length);
    }

    bool addCertificateDer(const u8* der, usize length) noexcept {
        error_ = tlsError::none;
        if (der == nullptr || length == 0 || length > kMaxCertificateBytes ||
            certChain_.size() >= kMaxCertificateChain) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        x509::x509Certificate parsed;
        if (!parsed.parseDer(der, length) || !parsed.ed25519) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        ftl::vector<u8> item;
        if (!item.reserve(length)) {
            error_ = tlsError::outOfMemory;
            return false;
        }
        for (usize i = 0; i < length; ++i) {
            if (!item.push_back(der[i])) {
                error_ = tlsError::outOfMemory;
                return false;
            }
        }
        if (!certChain_.push_back(ftl::Move(item))) {
            error_ = tlsError::outOfMemory;
            return false;
        }
        return true;
    }

    bool setPrivateKeyPem(const char* pem, usize length = 0) noexcept {
        error_ = tlsError::none;
        const usize actualLength = length != 0 ? length : ftl::cstr::Len(pem);
        u8 seed[32];
        if (!x509::loadPrivateKeyEd25519Pem(pem, actualLength, seed)) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        const bool ok = applyPrivateKey(seed);
        detail::secureZero(seed, sizeof(seed));
        return ok;
    }

    bool setPrivateKey(const u8 seed[32]) noexcept {
        error_ = tlsError::none;
        if (seed == nullptr) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        return applyPrivateKey(seed);
    }

    bool setAlpn(const char* protocol) noexcept {
        alpn_.clear();
        if (protocol == nullptr || protocol[0] == '\0') {
            return true;
        }
        return addAlpn(protocol);
    }

    bool addAlpn(const char* protocol) noexcept {
        if (protocol == nullptr || protocol[0] == '\0' ||
            alpn_.size() >= kMaxAlpnProtocols) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        const usize length = ftl::cstr::Len(protocol);
        if (length > kMaxAlpnLength) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        ftl::string item;
        if (!item.append(protocol, length)) {
            error_ = tlsError::outOfMemory;
            return false;
        }
        if (!alpn_.push_back(ftl::Move(item))) {
            error_ = tlsError::outOfMemory;
            return false;
        }
        return true;
    }

    bool setVerifyClient(bool enabled) noexcept {
        verifyClient_ = enabled;
        return true;
    }

    bool setClientCaPem(const char* pem, usize length = 0) noexcept {
        clientCas_.clear();
        const usize actualLength = length != 0 ? length : ftl::cstr::Len(pem);
        if (!detail::parseCertificatePemBlocks(pem, actualLength,
                                               clientCas_)) {
            clientCas_.clear();
            error_ = tlsError::invalidArgument;
            return false;
        }
        return true;
    }

    bool setClientCaDer(const u8* der, usize length) noexcept {
        clientCas_.clear();
        error_ = tlsError::none;
        if (der == nullptr || length == 0 || length > kMaxCertificateBytes) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        x509::x509Certificate parsed;
        if (!parsed.parseDer(der, length) || !parsed.ed25519) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        ftl::vector<u8> item;
        if (!item.reserve(length)) {
            error_ = tlsError::outOfMemory;
            return false;
        }
        for (usize i = 0; i < length; ++i) {
            if (!item.push_back(der[i])) {
                error_ = tlsError::outOfMemory;
                return false;
            }
        }
        if (!clientCas_.push_back(ftl::Move(item))) {
            error_ = tlsError::outOfMemory;
            return false;
        }
        return true;
    }

    [[nodiscard]] bool isValid() const noexcept {
        if (certChain_.size() == 0 || certChain_.size() > kMaxCertificateChain ||
            !hasKey_) {
            return false;
        }
        x509::x509Certificate leaf;
        if (!detail::parseCertificateDerBlob(certChain_, 0, &leaf) ||
            !leaf.ed25519 || !leaf.signatureEd25519) {
            return false;
        }
        u8 derivedPublic[32];
        if (!ed25519::publicFromSeed(keySeed_, derivedPublic)) {
            return false;
        }
        return detail::equalBytes(leaf.publicKey, 32, derivedPublic, 32);
    }

    [[nodiscard]] bool ready() const noexcept { return isValid(); }
    [[nodiscard]] tlsError error() const noexcept { return error_; }
    [[nodiscard]] const ftl::vector<ftl::vector<u8>>& certificateChain()
        const noexcept {
        return certChain_;
    }
    [[nodiscard]] const u8* privateKeySeed() const noexcept {
        return keySeed_;
    }
    [[nodiscard]] bool verifyClient() const noexcept {
        return verifyClient_;
    }
    [[nodiscard]] const ftl::vector<ftl::vector<u8>>& clientCas()
        const noexcept {
        return clientCas_;
    }
    [[nodiscard]] const ftl::vector<ftl::string>& alpn() const noexcept {
        return alpn_;
    }

private:
    bool applyPrivateKey(const u8 seed[32]) noexcept {
        for (usize i = 0; i < 32u; ++i) {
            keySeed_[i] = seed[i];
        }
        hasKey_ = true;
        if (certChain_.size() != 0) {
            x509::x509Certificate leaf;
            if (!detail::parseCertificateDerBlob(certChain_, 0, &leaf) ||
                !leaf.ed25519) {
                detail::secureZero(keySeed_, sizeof(keySeed_));
                hasKey_ = false;
                error_ = tlsError::invalidArgument;
                return false;
            }
            u8 derivedPublic[32];
            if (!ed25519::publicFromSeed(keySeed_, derivedPublic) ||
                !detail::equalBytes(leaf.publicKey, 32, derivedPublic, 32)) {
                detail::secureZero(keySeed_, sizeof(keySeed_));
                hasKey_ = false;
                error_ = tlsError::invalidArgument;
                return false;
            }
        }
        return true;
    }

    ftl::vector<ftl::vector<u8>> certChain_;
    ftl::vector<ftl::vector<u8>> clientCas_;
    ftl::vector<ftl::string> alpn_;
    u8 keySeed_[32] = {};
    bool hasKey_ = false;
    bool verifyClient_ = false;
    tlsError error_ = tlsError::none;
};

class tlsClientContext {
public:
    struct settings {
        tlsClientContext* owner = nullptr;

        settings() noexcept = default;
        explicit settings(tlsClientContext* value) noexcept : owner(value) {}

        settings& caPem(const char* pem, usize length = 0) noexcept {
            if (owner != nullptr) {
                (void)owner->setCaPem(pem, length);
            }
            return *this;
        }
        settings& caDer(const u8* der, usize length) noexcept {
            if (owner != nullptr) {
                (void)owner->setCaDer(der, length);
            }
            return *this;
        }
        settings& addCaPem(const char* pem, usize length = 0) noexcept {
            if (owner != nullptr) {
                (void)owner->addCaPem(pem, length);
            }
            return *this;
        }
        settings& verifyPeer(bool enabled) noexcept {
            if (owner != nullptr) {
                (void)owner->setVerifyPeer(enabled);
            }
            return *this;
        }
        settings& verifyHost(bool enabled) noexcept {
            if (owner != nullptr) {
                (void)owner->setVerifyHost(enabled);
            }
            return *this;
        }
        settings& sni(bool enabled) noexcept {
            if (owner != nullptr) {
                owner->sni_ = enabled;
            }
            return *this;
        }
        settings& alpn(const char* protocol) noexcept {
            if (owner != nullptr) {
                (void)owner->setAlpn(protocol);
            }
            return *this;
        }
        settings& addAlpn(const char* protocol) noexcept {
            if (owner != nullptr) {
                (void)owner->addAlpn(protocol);
            }
            return *this;
        }
        settings& clientCertificatePem(const char* certPem, usize certLength,
                                       const char* keyPem,
                                       usize keyLength) noexcept {
            if (owner != nullptr) {
                (void)owner->setClientCertificatePem(certPem, certLength,
                                                     keyPem, keyLength);
            }
            return *this;
        }
        settings& clientCertificatePem(const char* certPem,
                                       const char* keyPem) noexcept {
            if (owner != nullptr) {
                (void)owner->setClientCertificatePem(certPem, keyPem);
            }
            return *this;
        }
        settings& trustedPublicKey(const u8 publicKey[32]) noexcept {
            if (owner != nullptr) {
                (void)owner->addTrustedPublicKey(publicKey);
            }
            return *this;
        }
    };

    tlsClientContext() noexcept : set(this) {}
    ~tlsClientContext() noexcept {
        detail::secureZero(clientKeySeed_, sizeof(clientKeySeed_));
    }
    tlsClientContext(const tlsClientContext&) = delete;
    tlsClientContext& operator=(const tlsClientContext&) = delete;

    settings set;

    bool caPem(const char* pem, usize length = 0) noexcept {
        return setCaPem(pem, length);
    }
    bool caDer(const u8* der, usize length) noexcept {
        return setCaDer(der, length);
    }
    bool alpn(const char* protocol) noexcept { return setAlpn(protocol); }
    bool trustedPublicKey(const u8 publicKey[32]) noexcept {
        return addTrustedPublicKey(publicKey);
    }
    bool clientCertificatePem(const char* certPem, const char* keyPem) noexcept {
        return setClientCertificatePem(certPem, keyPem);
    }

    bool setCaPem(const char* pem, usize length = 0) noexcept {
        trustAnchors_.clear();
        return addCaPem(pem, length);
    }

    bool addCaPem(const char* pem, usize length = 0) noexcept {
        const usize actualLength = length != 0 ? length : ftl::cstr::Len(pem);
        if (!detail::parseCertificatePemBlocks(pem, actualLength,
                                               trustAnchors_)) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        return true;
    }

    bool setCaDer(const u8* der, usize length) noexcept {
        trustAnchors_.clear();
        return addCaDer(der, length);
    }

    bool addCaDer(const u8* der, usize length) noexcept {
        error_ = tlsError::none;
        if (der == nullptr || length == 0 || length > kMaxCertificateBytes) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        x509::x509Certificate parsed;
        if (!parsed.parseDer(der, length) || !parsed.ed25519) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        ftl::vector<u8> item;
        if (!item.reserve(length)) {
            error_ = tlsError::outOfMemory;
            return false;
        }
        for (usize i = 0; i < length; ++i) {
            if (!item.push_back(der[i])) {
                error_ = tlsError::outOfMemory;
                return false;
            }
        }
        if (!trustAnchors_.push_back(ftl::Move(item))) {
            error_ = tlsError::outOfMemory;
            return false;
        }
        return true;
    }

    bool addTrustedPublicKey(const u8 publicKey[32]) noexcept {
        if (publicKey == nullptr || trustedKeys_.size() / 32u >= 16u) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        for (usize i = 0; i < 32u; ++i) {
            if (!trustedKeys_.push_back(publicKey[i])) {
                error_ = tlsError::outOfMemory;
                return false;
            }
        }
        return true;
    }

    bool clearTrust() noexcept {
        trustAnchors_.clear();
        trustedKeys_.clear();
        return true;
    }

    bool setVerifyPeer(bool enabled) noexcept {
        verifyPeer_ = enabled;
        return true;
    }

    bool setVerifyHost(bool enabled) noexcept {
        verifyHost_ = enabled;
        return true;
    }

    bool setSni(bool enabled) noexcept {
        sni_ = enabled;
        return true;
    }

    [[nodiscard]] bool sni() const noexcept { return sni_; }
    [[nodiscard]] bool verifyServerName() const noexcept { return verifyHost_; }

    bool setAlpn(const char* protocol) noexcept {
        alpn_.clear();
        if (protocol == nullptr || protocol[0] == '\0') {
            return true;
        }
        return addAlpn(protocol);
    }

    bool addAlpn(const char* protocol) noexcept {
        if (protocol == nullptr || protocol[0] == '\0' ||
            alpn_.size() >= kMaxAlpnProtocols) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        const usize length = ftl::cstr::Len(protocol);
        if (length > kMaxAlpnLength) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        ftl::string item;
        if (!item.append(protocol, length)) {
            error_ = tlsError::outOfMemory;
            return false;
        }
        if (!alpn_.push_back(ftl::Move(item))) {
            error_ = tlsError::outOfMemory;
            return false;
        }
        return true;
    }

    bool setClientCertificatePem(const char* certPem, usize certLength,
                                 const char* keyPem,
                                 usize keyLength) noexcept {
        clientCertChain_.clear();
        error_ = tlsError::none;
        const usize actualCertLength =
            certLength != 0 ? certLength : ftl::cstr::Len(certPem);
        if (!detail::parseCertificatePemBlocks(certPem, actualCertLength,
                                               clientCertChain_)) {
            clientCertChain_.clear();
            error_ = tlsError::invalidArgument;
            return false;
        }
        const usize actualKeyLength =
            keyLength != 0 ? keyLength : ftl::cstr::Len(keyPem);
        u8 seed[32];
        if (!x509::loadPrivateKeyEd25519Pem(keyPem, actualKeyLength, seed)) {
            clientCertChain_.clear();
            error_ = tlsError::invalidArgument;
            return false;
        }
        x509::x509Certificate leaf;
        u8 derivedPublic[32];
        const bool valid =
            detail::parseCertificateDerBlob(clientCertChain_, 0, &leaf) &&
            leaf.ed25519 && ed25519::publicFromSeed(seed, derivedPublic) &&
            detail::equalBytes(leaf.publicKey, 32, derivedPublic, 32);
        if (!valid) {
            detail::secureZero(seed, sizeof(seed));
            clientCertChain_.clear();
            error_ = tlsError::invalidArgument;
            return false;
        }
        for (usize i = 0; i < 32u; ++i) {
            clientKeySeed_[i] = seed[i];
        }
        detail::secureZero(seed, sizeof(seed));
        hasClientCert_ = true;
        return true;
    }

    bool setClientCertificatePem(const char* certPem,
                                 const char* keyPem) noexcept {
        return setClientCertificatePem(
            certPem, certPem != nullptr ? ftl::cstr::Len(certPem) : 0u,
            keyPem, keyPem != nullptr ? ftl::cstr::Len(keyPem) : 0u);
    }

    [[nodiscard]] bool verifyPeer() const noexcept { return verifyPeer_; }
    [[nodiscard]] bool verifyHost() const noexcept { return verifyHost_; }
    [[nodiscard]] bool hasClientCertificate() const noexcept {
        return hasClientCert_;
    }
    [[nodiscard]] const u8* clientKeySeed() const noexcept {
        return clientKeySeed_;
    }
    [[nodiscard]] const ftl::vector<ftl::vector<u8>>&
    clientCertificateChain() const noexcept {
        return clientCertChain_;
    }
    [[nodiscard]] const ftl::vector<ftl::string>& alpn() const noexcept {
        return alpn_;
    }
    [[nodiscard]] const ftl::vector<ftl::vector<u8>>& trustAnchors()
        const noexcept {
        return trustAnchors_;
    }
    [[nodiscard]] const ftl::vector<u8>& trustedKeys() const noexcept {
        return trustedKeys_;
    }
    [[nodiscard]] tlsError error() const noexcept { return error_; }
    [[nodiscard]] bool isValid() const noexcept {
        if (verifyPeer_ && trustAnchors_.size() == 0 &&
            trustedKeys_.size() == 0) {
            return false;
        }
        return true;
    }

private:
    ftl::vector<ftl::vector<u8>> trustAnchors_;
    ftl::vector<u8> trustedKeys_;
    ftl::vector<ftl::string> alpn_;
    ftl::vector<ftl::vector<u8>> clientCertChain_;
    u8 clientKeySeed_[32] = {};
    bool hasClientCert_ = false;
    bool verifyPeer_ = true;
    bool verifyHost_ = true;
    bool sni_ = true;
    tlsError error_ = tlsError::none;
};

namespace detail {

class tlsEngine {
public:
    tlsEngine() noexcept = default;
    ~tlsEngine() noexcept { reset(); }
    tlsEngine(const tlsEngine&) = delete;
    tlsEngine& operator=(const tlsEngine&) = delete;

    bool initServer(const tlsServerContext& context) noexcept {
        reset();
        if (!context.isValid()) {
            return setError(tlsError::invalidArgument);
        }
        server_ = true;
        serverContext_ = &context;
        state_ = tlsState::idle;
        phase_ = phase::waitClientHello;
        return true;
    }

    bool initClient(const tlsClientContext& context) noexcept {
        reset();
        if (!context.isValid()) {
            return setError(tlsError::invalidArgument);
        }
        client_ = true;
        clientContext_ = &context;
        state_ = tlsState::idle;
        phase_ = phase::idle;
        return true;
    }

    void reset() noexcept {
        readKeys_.clear();
        writeKeys_.clear();
        server_ = false;
        client_ = false;
        handshaked_ = false;
        started_ = false;
        closeSent_ = false;
        peerClosed_ = false;
        readClosed_ = false;
        fatalAlertSent_ = false;
        gotAlert_ = false;
        lastAlert_ = tlsAlert::closeNotify;
        error_ = tlsError::none;
        state_ = tlsState::idle;
        phase_ = phase::idle;
        serverContext_ = nullptr;
        clientContext_ = nullptr;
        suite_ = tlsCipherSuite::aes128GcmSha256;
        sink_ = tlsOutput();
        callbacks_ = tlsCallbacks();
        raw_.clear();
        rawOffset_ = 0;
        handshakeBuffer_.clear();
        handshakeOffset_ = 0;
        recordPlain_.clear();
        appData_.clear();
        appOffset_ = 0;
        host_.clear();
        serverName_.clear();
        selectedAlpn_.clear();
        peerChain_.clear();
        transcript_.Init();
        detail::secureZero(handshakeSecret_, sizeof(handshakeSecret_));
        detail::secureZero(clientHsSecret_, sizeof(clientHsSecret_));
        detail::secureZero(serverHsSecret_, sizeof(serverHsSecret_));
        detail::secureZero(clientAppSecret_, sizeof(clientAppSecret_));
        detail::secureZero(serverAppSecret_, sizeof(serverAppSecret_));
        detail::secureZero(readTrafficSecret_, sizeof(readTrafficSecret_));
        detail::secureZero(writeTrafficSecret_, sizeof(writeTrafficSecret_));
        detail::secureZero(clientKeySecret_, sizeof(clientKeySecret_));
        detail::secureZero(clientRandom_, sizeof(clientRandom_));
        detail::secureZero(sessionId_, sizeof(sessionId_));
        detail::secureZero(peerPublicKey_, sizeof(peerPublicKey_));
        detail::secureZero(clientPeerPublicKey_, sizeof(clientPeerPublicKey_));
        detail::secureZero(clientKeyPublic_, sizeof(clientKeyPublic_));
        detail::secureZero(peerSessionId_, sizeof(peerSessionId_));
        peerSessionLength_ = 0;
        changeCipherSpecCount_ = 0;
        gotServerHello_ = false;
        gotEncryptedExtensions_ = false;
        gotCertificateRequest_ = false;
        gotServerCertificate_ = false;
        gotServerCertificateVerify_ = false;
        gotServerFinished_ = false;
        gotClientHello_ = false;
        gotClientCertificate_ = false;
        gotClientCertificateVerify_ = false;
        gotClientFinished_ = false;
        clientCanUseCertificate_ = false;
        verifyClientRequested_ = false;
    }

    void setOutput(tlsOutput output) noexcept { sink_ = output; }
    void setCallbacks(const tlsCallbacks& callbacks) noexcept {
        callbacks_ = callbacks;
    }
    [[nodiscard]] tlsState state() const noexcept { return state_; }
    [[nodiscard]] tlsError error() const noexcept { return error_; }
    [[nodiscard]] bool isHandshaked() const noexcept { return handshaked_; }
    [[nodiscard]] bool isClosed() const noexcept {
        return state_ != tlsState::failed &&
               (peerClosed_ || state_ == tlsState::closed);
    }
    [[nodiscard]] bool failed() const noexcept {
        return state_ == tlsState::failed;
    }
    [[nodiscard]] bool alertReceived() const noexcept { return gotAlert_; }
    [[nodiscard]] tlsAlert lastAlert() const noexcept { return lastAlert_; }
    [[nodiscard]] tlsCipherSuite cipherSuite() const noexcept {
        return suite_;
    }
    [[nodiscard]] const ftl::string& selectedAlpn() const noexcept {
        return selectedAlpn_;
    }
    [[nodiscard]] const ftl::string& serverName() const noexcept {
        return serverName_;
    }
    [[nodiscard]] usize available() const noexcept {
        return appOffset_ <= appData_.size() ? appData_.size() - appOffset_
                                             : 0u;
    }

    usize read(u8* out, usize capacity) noexcept {
        if (out == nullptr || capacity == 0) {
            return 0;
        }
        usize count = available();
        if (count > capacity) {
            count = capacity;
        }
        for (usize i = 0; i < count; ++i) {
            out[i] = appData_[appOffset_ + i];
        }
        appOffset_ += count;
        compactAppData();
        return count;
    }

    usize read(ftl::vector<u8>& out) noexcept {
        const usize count = available();
        if (count == 0) {
            return 0;
        }
        if (!out.reserve(out.size() + count)) {
            return 0;
        }
        for (usize i = 0; i < count; ++i) {
            if (!out.push_back(appData_[appOffset_ + i])) {
                break;
            }
        }
        appOffset_ += count;
        compactAppData();
        return count;
    }

    void clearAppData() noexcept {
        appData_.clear();
        appOffset_ = 0;
    }

    bool write(byteSpan plaintext, tlsOutput& output) noexcept {
        if (!handshaked_ || state_ == tlsState::failed ||
            state_ == tlsState::closed || state_ == tlsState::closing ||
            closeSent_) {
            return false;
        }
        if (plaintext.Length != 0 && plaintext.Data == nullptr) {
            return false;
        }
        usize offset = 0;
        while (offset < plaintext.Length) {
            usize chunk = plaintext.Length - offset;
            if (chunk > kMaxPlaintext) {
                chunk = kMaxPlaintext;
            }
            if (!emitEncryptedRecord(output, kContentApplicationData,
                                     plaintext.Data + offset, chunk)) {
                return setError(tlsError::sendFailed);
            }
            offset += chunk;
        }
        return true;
    }

    bool write(byteSpan plaintext, ftl::vector<u8>& output) noexcept {
        tlsOutput target = tlsOutput::toBuffer(output);
        return write(plaintext, target);
    }

#if defined(FTL_TLS_TEST_HOOKS)
    bool testSealRecord(u8 contentType, byteSpan content,
                        tlsOutput& output) noexcept {
        if (!writeKeys_.active || !output.valid()) {
            return false;
        }
        return emitEncryptedRecord(output, contentType, content.Data,
                                   content.Length);
    }
#endif

    bool close(tlsOutput* output = nullptr) noexcept {
        if (closeSent_) {
            return true;
        }
        if (state_ == tlsState::failed) {
            return false;
        }
        tlsOutput target = output != nullptr ? *output : sink_;
        if (!target.valid()) {
            return false;
        }
        const u8 payload[2] = {1u, static_cast<u8>(tlsAlert::closeNotify)};
        const bool ok =
            emitRecord(target, kContentAlert, payload, sizeof(payload));
        closeSent_ = true;
        if (!ok) {
            return false;
        }
        if (handshaked_) {
            state_ = tlsState::closing;
        } else {
            state_ = tlsState::closed;
        }
        if (callbacks_.onClose != nullptr) {
            callbacks_.onClose(callbacks_.context);
        }
        return true;
    }

    bool start(const char* host) noexcept {
        if (!client_ || clientContext_ == nullptr || started_) {
            return setError(tlsError::invalidArgument);
        }
        if (host == nullptr || !sink_.valid()) {
            return setError(tlsError::invalidArgument);
        }
        const usize hostLength = ftl::cstr::Len(host);
        if (hostLength == 0 || hostLength > 255u) {
            return setError(tlsError::invalidArgument);
        }
        host_.clear();
        if (!host_.append(host, hostLength)) {
            return setError(tlsError::outOfMemory);
        }
        return sendClientHello();
    }

    usize feed(byteSpan input) noexcept {
        if (state_ == tlsState::failed) {
            return 0;
        }
        if (input.Length != 0 && input.Data == nullptr) {
            (void)fail(tlsError::invalidArgument);
            return 0;
        }
        if (input.Length == 0) {
            return 0;
        }
        if (!raw_.reserve(raw_.size() + input.Length)) {
            (void)fail(tlsError::outOfMemory);
            return 0;
        }
        for (usize i = 0; i < input.Length; ++i) {
            if (!raw_.push_back(input.Data[i])) {
                (void)fail(tlsError::outOfMemory);
                return 0;
            }
        }
        (void)processRawRecords();
        if (state_ != tlsState::failed) {
            compactRaw();
        }
        return input.Length;
    }

private:
    enum class phase : u8 {
        idle = 0,
        waitClientHello,
        waitServerHello,
        waitEncryptedExtensions,
        waitServerAuth,
        waitServerFinished,
        waitClientAuth,
        waitClientFinished,
        established
    };

    bool setError(tlsError value) noexcept {
        if (error_ == tlsError::none || value == tlsError::outOfMemory) {
            error_ = value;
        }
        return false;
    }

    static tlsAlert alertForError(tlsError value) noexcept {
        switch (value) {
        case tlsError::badVersion:
            return tlsAlert::protocolVersion;
        case tlsError::badCipher:
        case tlsError::badKeyShare:
            return tlsAlert::handshakeFailure;
        case tlsError::badExtension:
            return tlsAlert::unsupportedExtension;
        case tlsError::missingExtension:
            return tlsAlert::missingExtension;
        case tlsError::badCertificate:
            return tlsAlert::badCertificate;
        case tlsError::certificateExpired:
        case tlsError::certificateNotYetValid:
            return tlsAlert::certificateExpired;
        case tlsError::badHostname:
            return tlsAlert::badCertificate;
        case tlsError::badSignature:
        case tlsError::badFinished:
            return tlsAlert::decryptError;
        case tlsError::certificateRequired:
            return tlsAlert::certificateRequired;
        case tlsError::noApplicationProtocol:
            return tlsAlert::noApplicationProtocol;
        case tlsError::unexpectedMessage:
            return tlsAlert::unexpectedMessage;
        case tlsError::decodeError:
        case tlsError::badHandshake:
            return tlsAlert::decodeError;
        case tlsError::badRecord:
        case tlsError::badRecordMac:
            return tlsAlert::badRecordMac;
        case tlsError::recordOverflow:
            return tlsAlert::recordOverflow;
        default:
            return tlsAlert::internalError;
        }
    }

    bool fail(tlsError value) noexcept {
        if (state_ == tlsState::failed) {
            return false;
        }
        if (!fatalAlertSent_ && sink_.valid()) {
            const u8 code = static_cast<u8>(alertForError(value));
            const u8 payload[2] = {2u, code};
            (void)emitRecord(sink_, kContentAlert, payload, sizeof(payload));
            fatalAlertSent_ = true;
        }
        error_ = value;
        state_ = tlsState::failed;
        if (callbacks_.onError != nullptr) {
            callbacks_.onError(callbacks_.context, value);
        }
        return false;
    }

    bool emitRecord(tlsOutput& target, u8 contentType, const u8* data,
                    usize length) noexcept {
        if (!target.valid()) {
            return false;
        }
        if (length != 0 && data == nullptr) {
            return false;
        }
        if (writeKeys_.active && contentType != kContentChangeCipherSpec) {
            return emitEncryptedRecord(target, contentType, data, length);
        }
        if (length > kMaxPlaintext) {
            return false;
        }
        u8 header[5];
        header[0] = contentType;
        header[1] = static_cast<u8>((kLegacyVersion >> 8) & 0xffu);
        header[2] = static_cast<u8>(kLegacyVersion & 0xffu);
        header[3] = static_cast<u8>((length >> 8) & 0xffu);
        header[4] = static_cast<u8>(length & 0xffu);
        if (!target.emit(header, sizeof(header))) {
            return false;
        }
        return length == 0 || target.emit(data, length);
    }

    bool emitEncryptedRecord(tlsOutput& target, u8 innerType, const u8* data,
                             usize length) noexcept {
        if (!target.valid() || !writeKeys_.active ||
            length > kMaxPlaintext) {
            return false;
        }
        if (length != 0 && data == nullptr) {
            return false;
        }
        ftl::vector<u8> inner;
        if (!inner.reserve(length + 1u)) {
            return false;
        }
        for (usize i = 0; i < length; ++i) {
            if (!inner.push_back(data[i])) {
                return false;
            }
        }
        if (!inner.push_back(innerType)) {
            return false;
        }
        const usize cipherLength = inner.size() + 16u;
        u8 header[5];
        header[0] = kContentApplicationData;
        header[1] = static_cast<u8>((kLegacyVersion >> 8) & 0xffu);
        header[2] = static_cast<u8>(kLegacyVersion & 0xffu);
        header[3] = static_cast<u8>((cipherLength >> 8) & 0xffu);
        header[4] = static_cast<u8>(cipherLength & 0xffu);
        ftl::vector<u8> record;
        if (!record.reserve(5u + cipherLength)) {
            return false;
        }
        for (usize i = 0; i < sizeof(header); ++i) {
            if (!record.push_back(header[i])) {
                return false;
            }
        }
        if (!writeKeys_.seal(header, inner.data(), inner.size(), &record)) {
            return false;
        }
        return target.emit(record.data(), record.size());
    }

    void compactRaw() noexcept {
        if (rawOffset_ == 0) {
            return;
        }
        if (rawOffset_ >= raw_.size()) {
            raw_.clear();
            rawOffset_ = 0;
            return;
        }
        const usize remaining = raw_.size() - rawOffset_;
        for (usize i = 0; i < remaining; ++i) {
            raw_[i] = raw_[rawOffset_ + i];
        }
        (void)raw_.resize(remaining);
        rawOffset_ = 0;
    }

    void compactAppData() noexcept {
        if (appOffset_ == 0) {
            return;
        }
        if (appOffset_ >= appData_.size()) {
            appData_.clear();
            appOffset_ = 0;
            return;
        }
        const usize remaining = appData_.size() - appOffset_;
        for (usize i = 0; i < remaining; ++i) {
            appData_[i] = appData_[appOffset_ + i];
        }
        (void)appData_.resize(remaining);
        appOffset_ = 0;
    }

    void compactHandshake() noexcept {
        if (handshakeOffset_ == 0) {
            return;
        }
        if (handshakeOffset_ >= handshakeBuffer_.size()) {
            handshakeBuffer_.clear();
            handshakeOffset_ = 0;
            return;
        }
        const usize remaining = handshakeBuffer_.size() - handshakeOffset_;
        for (usize i = 0; i < remaining; ++i) {
            handshakeBuffer_[i] = handshakeBuffer_[handshakeOffset_ + i];
        }
        (void)handshakeBuffer_.resize(remaining);
        handshakeOffset_ = 0;
    }

    bool updateTranscript(const u8* data, usize length) noexcept {
        return transcript_.Update(data, length);
    }

    bool transcriptHash(u8 out[32]) const noexcept {
        ftl::sf::Sha256 copy = transcript_;
        return copy.Final(out);
    }

    bool processRawRecords() noexcept {
        for (;;) {
            const usize available = raw_.size() - rawOffset_;
            if (available == 0) {
                return true;
            }
            if (readClosed_) {
                (void)fail(tlsError::unexpectedMessage);
                return false;
            }
            if (available < 5u) {
                return true;
            }
            const u8* header = raw_.data() + rawOffset_;
            const u8 type = header[0];
            const u16 version = static_cast<u16>(
                (static_cast<u16>(header[1]) << 8) |
                static_cast<u16>(header[2]));
            const usize payloadLength = static_cast<usize>(
                (static_cast<usize>(header[3]) << 8) |
                static_cast<usize>(header[4]));
            if (payloadLength > kMaxCiphertext) {
                (void)fail(tlsError::recordOverflow);
                return false;
            }
            if (available < 5u + payloadLength) {
                return true;
            }
            const bool encryptedRecord =
                readKeys_.active && type == kContentApplicationData;
            if (version != kLegacyVersion) {
                if (!(version == 0x0301u && !readKeys_.active &&
                      type == kContentHandshake)) {
                    (void)fail(tlsError::badVersion);
                    return false;
                }
            }
            if (type != kContentChangeCipherSpec && type != kContentAlert &&
                type != kContentHandshake &&
                type != kContentApplicationData) {
                (void)fail(tlsError::unexpectedMessage);
                return false;
            }
            if (payloadLength > kMaxPlaintext && !encryptedRecord) {
                (void)fail(tlsError::recordOverflow);
                return false;
            }
            const u8* payload = header + 5;
            const bool ok = encryptedRecord
                                ? processEncryptedRecord(header, payload,
                                                         payloadLength)
                                : processPlaintextRecord(type, payload,
                                                         payloadLength);
            if (!ok) {
                return false;
            }
            rawOffset_ += 5u + payloadLength;
            if (rawOffset_ >= raw_.size()) {
                raw_.clear();
                rawOffset_ = 0;
            }
        }
    }

    bool processPlaintextRecord(u8 type, const u8* payload,
                                usize length) noexcept {
        if (type == kContentChangeCipherSpec) {
            if (length != 1u || payload[0] != 1u) {
                return fail(tlsError::unexpectedMessage);
            }
            if (changeCipherSpecCount_ >= 4u) {
                return fail(tlsError::unexpectedMessage);
            }
            ++changeCipherSpecCount_;
            return true;
        }
        if (readKeys_.active) {
            return fail(tlsError::unexpectedMessage);
        }
        if (type == kContentAlert) {
            return handleAlert(payload, length);
        }
        if (type == kContentHandshake) {
            return handleHandshakeBytes(payload, length);
        }
        return fail(tlsError::unexpectedMessage);
    }

    bool processEncryptedRecord(const u8 header[5], const u8* payload,
                                usize length) noexcept {
        if (readClosed_) {
            return fail(tlsError::unexpectedMessage);
        }
        if (!readKeys_.open(header, payload, length, &recordPlain_)) {
            return fail(tlsError::badRecordMac);
        }
        if (recordPlain_.size() == 0) {
            return fail(tlsError::unexpectedMessage);
        }
        usize index = recordPlain_.size();
        while (index > 0 && recordPlain_[index - 1u] == 0u) {
            --index;
        }
        if (index == 0) {
            return fail(tlsError::unexpectedMessage);
        }
        const u8 innerType = recordPlain_[index - 1u];
        const usize contentLength = index - 1u;
        const u8* content = recordPlain_.data();
        if (innerType == kContentHandshake) {
            return handleHandshakeBytes(content, contentLength);
        }
        if (innerType == kContentAlert) {
            return handleAlert(content, contentLength);
        }
        if (innerType == kContentApplicationData) {
            if (!handshaked_) {
                return fail(tlsError::unexpectedMessage);
            }
            if (contentLength == 0) {
                return true;
            }
            if (!appData_.reserve(appData_.size() + contentLength)) {
                return fail(tlsError::outOfMemory);
            }
            for (usize i = 0; i < contentLength; ++i) {
                if (!appData_.push_back(content[i])) {
                    return fail(tlsError::outOfMemory);
                }
            }
            if (callbacks_.onData != nullptr) {
                callbacks_.onData(callbacks_.context, content, contentLength);
            }
            return true;
        }
        return fail(tlsError::unexpectedMessage);
    }

    bool handleAlert(const u8* payload, usize length) noexcept {
        if (length != 2u) {
            return fail(tlsError::decodeError);
        }
        const u8 description = payload[1];
        lastAlert_ = static_cast<tlsAlert>(description);
        gotAlert_ = true;
        if (description == static_cast<u8>(tlsAlert::closeNotify)) {
            readClosed_ = true;
            peerClosed_ = true;
            if (handshaked_) {
                state_ = tlsState::closed;
                if (!closeSent_ && sink_.valid()) {
                    const u8 reply[2] = {
                        1u, static_cast<u8>(tlsAlert::closeNotify)};
                    (void)emitRecord(sink_, kContentAlert, reply,
                                     sizeof(reply));
                    closeSent_ = true;
                }
                if (callbacks_.onClose != nullptr) {
                    callbacks_.onClose(callbacks_.context);
                }
                return true;
            }
            error_ = tlsError::peerClosed;
            state_ = tlsState::failed;
            return false;
        }
        error_ = tlsError::alertReceived;
        state_ = tlsState::failed;
        if (callbacks_.onError != nullptr) {
            callbacks_.onError(callbacks_.context, tlsError::alertReceived);
        }
        return false;
    }

    bool handleHandshakeBytes(const u8* data, usize length) noexcept {
        if (length == 0) {
            return true;
        }
        if (data == nullptr) {
            return fail(tlsError::decodeError);
        }
        if (!handshakeBuffer_.reserve(handshakeBuffer_.size() + length)) {
            return fail(tlsError::outOfMemory);
        }
        for (usize i = 0; i < length; ++i) {
            if (!handshakeBuffer_.push_back(data[i])) {
                return fail(tlsError::outOfMemory);
            }
        }
        for (;;) {
            const usize available =
                handshakeBuffer_.size() - handshakeOffset_;
            if (available < 4u) {
                break;
            }
            const u8* message = handshakeBuffer_.data() + handshakeOffset_;
            const u8 messageType = message[0];
            const usize bodyLength =
                (static_cast<usize>(message[1]) << 16) |
                (static_cast<usize>(message[2]) << 8) |
                static_cast<usize>(message[3]);
            if (bodyLength > kMaxHandshakeMessage) {
                return fail(tlsError::decodeError);
            }
            const usize totalLength = 4u + bodyLength;
            if (available < totalLength) {
                break;
            }
            if (!processHandshakeMessage(messageType, message + 4u, bodyLength,
                                         message, totalLength)) {
                return false;
            }
            handshakeOffset_ += totalLength;
            compactHandshake();
            if (state_ == tlsState::failed) {
                return false;
            }
        }
        return true;
    }

    bool sendHandshakeMessage(u8 messageType, const ftl::vector<u8>& body,
                              bool hashMessage = true) noexcept {
        ftl::vector<u8> message;
        if (!message.reserve(4u + body.size())) {
            return fail(tlsError::outOfMemory);
        }
        if (!message.push_back(messageType) ||
            !message.push_back(
                static_cast<u8>((body.size() >> 16) & 0xffu)) ||
            !message.push_back(static_cast<u8>((body.size() >> 8) & 0xffu)) ||
            !message.push_back(static_cast<u8>(body.size() & 0xffu))) {
            return fail(tlsError::outOfMemory);
        }
        for (usize i = 0; i < body.size(); ++i) {
            if (!message.push_back(body[i])) {
                return fail(tlsError::outOfMemory);
            }
        }
        if (hashMessage && !updateTranscript(message.data(), message.size())) {
            return fail(tlsError::internalError);
        }
        usize offset = 0;
        while (offset < message.size()) {
            usize chunk = message.size() - offset;
            if (chunk > kMaxPlaintext) {
                chunk = kMaxPlaintext;
            }
            if (!emitRecord(sink_, kContentHandshake, message.data() + offset,
                            chunk)) {
                return fail(tlsError::sendFailed);
            }
            offset += chunk;
        }
        return true;
    }

    bool sendClientHello() noexcept {
        started_ = true;
        if (!ftl::sf::SecureRandom::Fill(clientRandom_, 32) ||
            !ftl::sf::SecureRandom::Fill(sessionId_, sizeof(sessionId_))) {
            return fail(tlsError::internalError);
        }
        if (!x25519::generate(clientKeySecret_, clientKeyPublic_)) {
            return fail(tlsError::internalError);
        }
        ftl::vector<u8> extensions;
        if (clientContext_->sni() && !isIpLiteral(host_.c_str())) {
            ftl::vector<u8> sni;
            const usize hostLength = host_.size();
            if (hostLength > 65535u - 5u) {
                return fail(tlsError::invalidArgument);
            }
            const u8* hostBytes = reinterpret_cast<const u8*>(host_.c_str());
            if (!detail::appendU16(sni,
                                   static_cast<u16>(hostLength + 3u)) ||
                !detail::appendU8(sni, 0u) ||
                !detail::appendU16(sni, static_cast<u16>(hostLength)) ||
                !detail::appendBytes(sni, hostBytes, hostLength)) {
                return fail(tlsError::outOfMemory);
            }
            if (!detail::appendU16(extensions, 0u) ||
                !detail::appendU16(extensions,
                                   static_cast<u16>(sni.size())) ||
                !detail::appendBytes(extensions, sni.data(), sni.size())) {
                return fail(tlsError::outOfMemory);
            }
        }
        {
            const u8 groups[4] = {0x00u, 0x02u, 0x00u, 0x1du};
            if (!detail::appendU16(extensions, 10u) ||
                !detail::appendU16(extensions, 4u) ||
                !detail::appendBytes(extensions, groups, sizeof(groups))) {
                return fail(tlsError::outOfMemory);
            }
        }
        {
            const u8 sigs[4] = {0x00u, 0x02u, 0x08u, 0x07u};
            if (!detail::appendU16(extensions, 13u) ||
                !detail::appendU16(extensions, 4u) ||
                !detail::appendBytes(extensions, sigs, sizeof(sigs))) {
                return fail(tlsError::outOfMemory);
            }
        }
        {
            const u8 versions[3] = {0x02u, 0x03u, 0x04u};
            if (!detail::appendU16(extensions, 43u) ||
                !detail::appendU16(extensions, 3u) ||
                !detail::appendBytes(extensions, versions,
                                     sizeof(versions))) {
                return fail(tlsError::outOfMemory);
            }
        }
        if (clientContext_->alpn().size() != 0) {
            ftl::vector<u8> list;
            for (usize i = 0; i < clientContext_->alpn().size(); ++i) {
                const ftl::string& protocol = clientContext_->alpn()[i];
                if (!detail::appendU8(list, static_cast<u8>(protocol.size())) ||
                    !detail::appendBytes(
                        list, reinterpret_cast<const u8*>(protocol.data()),
                        protocol.size())) {
                    return fail(tlsError::outOfMemory);
                }
            }
            ftl::vector<u8> extension;
            if (!detail::appendU16(extension,
                                   static_cast<u16>(list.size())) ||
                !detail::appendBytes(extension, list.data(), list.size())) {
                return fail(tlsError::outOfMemory);
            }
            if (!detail::appendU16(extensions, 16u) ||
                !detail::appendU16(
                    extensions, static_cast<u16>(extension.size())) ||
                !detail::appendBytes(extensions, extension.data(),
                                     extension.size())) {
                return fail(tlsError::outOfMemory);
            }
        }
        {
            ftl::vector<u8> share;
            if (!detail::appendU16(share, 36u) ||
                !detail::appendU16(share, kGroupX25519) ||
                !detail::appendU16(share, 32u) ||
                !detail::appendBytes(share, clientKeyPublic_, 32u)) {
                return fail(tlsError::outOfMemory);
            }
            if (!detail::appendU16(extensions, 51u) ||
                !detail::appendU16(extensions,
                                   static_cast<u16>(share.size())) ||
                !detail::appendBytes(extensions, share.data(),
                                     share.size())) {
                return fail(tlsError::outOfMemory);
            }
        }
        ftl::vector<u8> body;
        if (!detail::appendU16(body, kLegacyVersion) ||
            !detail::appendBytes(body, clientRandom_, 32u) ||
            !detail::appendVectorU8(body, sessionId_, sizeof(sessionId_)) ||
            !detail::appendU16(body, 4u) ||
            !detail::appendU16(body, kSuiteAes128GcmSha256) ||
            !detail::appendU16(body, kSuiteChacha20Poly1305Sha256) ||
            !detail::appendU8(body, 1u) || !detail::appendU8(body, 0u) ||
            !detail::appendU16(body, static_cast<u16>(extensions.size())) ||
            !detail::appendBytes(body, extensions.data(),
                                 extensions.size())) {
            return fail(tlsError::outOfMemory);
        }
        if (!sendHandshakeMessage(1u, body)) {
            return false;
        }
        phase_ = phase::waitServerHello;
        state_ = tlsState::negotiating;
        return true;
    }

    bool deriveHandshakeSecrets(const u8 shared[32]) noexcept {
        u8 emptyHash[32];
        if (!detail::emptyTranscriptHash(emptyHash)) {
            return false;
        }
        u8 earlySecret[32];
        u8 zeroIkm[32] = {};
        if (!ftl::sf::HkdfSha256Extract(nullptr, 0, zeroIkm, 32,
                                        earlySecret)) {
            detail::secureZero(zeroIkm, sizeof(zeroIkm));
            return false;
        }
        detail::secureZero(zeroIkm, sizeof(zeroIkm));
        u8 derived[32];
        if (!detail::deriveSecret(earlySecret, detail::kDerivedLabel, 7,
                                  emptyHash, derived)) {
            detail::secureZero(earlySecret, sizeof(earlySecret));
            return false;
        }
        detail::secureZero(earlySecret, sizeof(earlySecret));
        if (!ftl::sf::HkdfSha256Extract(derived, 32, shared, 32,
                                        handshakeSecret_)) {
            detail::secureZero(derived, sizeof(derived));
            return false;
        }
        detail::secureZero(derived, sizeof(derived));
        u8 hash[32];
        if (!transcriptHash(hash)) {
            return false;
        }
        const bool ok =
            detail::deriveSecret(handshakeSecret_,
                                 detail::kClientHandshakeLabel, 12, hash,
                                 clientHsSecret_) &&
            detail::deriveSecret(handshakeSecret_,
                                 detail::kServerHandshakeLabel, 12, hash,
                                 serverHsSecret_);
        detail::secureZero(hash, sizeof(hash));
        return ok;
    }

    bool deriveApplicationSecrets() noexcept {
        u8 emptyHash[32];
        if (!detail::emptyTranscriptHash(emptyHash)) {
            return false;
        }
        u8 derived[32];
        if (!detail::deriveSecret(handshakeSecret_, detail::kDerivedLabel, 7,
                                  emptyHash, derived)) {
            return false;
        }
        u8 masterSecret[32];
        u8 zeroIkm[32] = {};
        const bool extracted = ftl::sf::HkdfSha256Extract(
            derived, 32, zeroIkm, 32, masterSecret);
        detail::secureZero(zeroIkm, sizeof(zeroIkm));
        detail::secureZero(derived, sizeof(derived));
        if (!extracted) {
            return false;
        }
        u8 hash[32];
        if (!transcriptHash(hash)) {
            detail::secureZero(masterSecret, sizeof(masterSecret));
            return false;
        }
        const bool ok =
            detail::deriveSecret(masterSecret,
                                 detail::kClientApplicationLabel, 12, hash,
                                 clientAppSecret_) &&
            detail::deriveSecret(masterSecret,
                                 detail::kServerApplicationLabel, 12, hash,
                                 serverAppSecret_);
        detail::secureZero(masterSecret, sizeof(masterSecret));
        detail::secureZero(hash, sizeof(hash));
        return ok;
    }

    bool parseServerHello(const u8* body, usize bodyLength,
                          const u8* fullMessage,
                          usize fullLength) noexcept {
        reader input(body, bodyLength);
        u16 legacyVersion = 0;
        const u8* random = nullptr;
        if (!input.readU16(&legacyVersion) ||
            !input.readBytes(&random, 32u)) {
            return fail(tlsError::decodeError);
        }
        if (legacyVersion != kLegacyVersion) {
            return fail(tlsError::badVersion);
        }
        static constexpr u8 kHrrRandom[32] = {
            0xcf, 0x21, 0xad, 0x74, 0xe5, 0x9a, 0x61, 0x11,
            0xbe, 0x1d, 0x8c, 0x02, 0x1e, 0x65, 0xb8, 0x91,
            0xc2, 0xa2, 0x11, 0x16, 0x7a, 0xbb, 0x8c, 0x5e,
            0x07, 0x9e, 0x09, 0xe2, 0xc8, 0xa8, 0x33, 0x9c};
        if (detail::equalBytes(random, 32u, kHrrRandom, 32u)) {
            return fail(tlsError::notSupported);
        }
        const u8* session = nullptr;
        usize sessionLength = 0;
        if (!input.readVectorU8(&session, &sessionLength) ||
            sessionLength != sizeof(sessionId_) ||
            !detail::equalBytes(session, sessionLength, sessionId_,
                                sizeof(sessionId_))) {
            return fail(tlsError::decodeError);
        }
        u16 cipher = 0;
        u8 compression = 0;
        if (!input.readU16(&cipher) || !input.readU8(&compression)) {
            return fail(tlsError::decodeError);
        }
        if (cipher != kSuiteAes128GcmSha256 &&
            cipher != kSuiteChacha20Poly1305Sha256) {
            return fail(tlsError::badCipher);
        }
        if (compression != 0u) {
            return fail(tlsError::decodeError);
        }
        const u8* extensionBlock = nullptr;
        usize extensionLength = 0;
        if (!input.readVectorU16(&extensionBlock, &extensionLength) ||
            !input.empty()) {
            return fail(tlsError::decodeError);
        }
        reader extensions(extensionBlock, extensionLength);
        bool sawVersion = false;
        bool sawKeyShare = false;
        u8 serverShare[32] = {};
        u16 seenTypes[8] = {};
        usize seenCount = 0;
        while (!extensions.empty()) {
            u16 type = 0;
            const u8* data = nullptr;
            usize dataLength = 0;
            if (!extensions.readU16(&type) ||
                !extensions.readVectorU16(&data, &dataLength)) {
                return fail(tlsError::decodeError);
            }
            for (usize i = 0; i < seenCount; ++i) {
                if (seenTypes[i] == type) {
                    return fail(tlsError::badExtension);
                }
            }
            if (seenCount < 8u) {
                seenTypes[seenCount++] = type;
            }
            if (type == 43u) {
                if (sawVersion || dataLength != 2u) {
                    return fail(tlsError::badExtension);
                }
                const u16 version = static_cast<u16>(
                    (static_cast<u16>(data[0]) << 8) |
                    static_cast<u16>(data[1]));
                if (version != kTls13Version) {
                    return fail(tlsError::badVersion);
                }
                sawVersion = true;
            } else if (type == 51u) {
                if (sawKeyShare) {
                    return fail(tlsError::badKeyShare);
                }
                reader share(data, dataLength);
                u16 group = 0;
                const u8* key = nullptr;
                usize keyLength = 0;
                if (!share.readU16(&group) ||
                    !share.readVectorU16(&key, &keyLength) || !share.empty()) {
                    return fail(tlsError::badKeyShare);
                }
                if (group != kGroupX25519 || keyLength != 32u ||
                    !x25519::isValidPublic(key)) {
                    return fail(tlsError::badKeyShare);
                }
                for (usize i = 0; i < 32u; ++i) {
                    serverShare[i] = key[i];
                }
                sawKeyShare = true;
            } else {
                return fail(tlsError::badExtension);
            }
        }
        if (!sawVersion) {
            return fail(tlsError::badVersion);
        }
        if (!sawKeyShare) {
            return fail(tlsError::badExtension);
        }
        suite_ = static_cast<tlsCipherSuite>(cipher);
        if (!updateTranscript(fullMessage, fullLength)) {
            return fail(tlsError::internalError);
        }
        u8 shared[32] = {};
        if (!x25519::sharedSecret(clientKeySecret_, serverShare, shared)) {
            return fail(tlsError::badKeyShare);
        }
        const bool ok = deriveHandshakeSecrets(shared);
        detail::secureZero(shared, sizeof(shared));
        if (!ok) {
            return fail(tlsError::internalError);
        }
        if (!writeKeys_.install(suite_, clientHsSecret_) ||
            !readKeys_.install(suite_, serverHsSecret_)) {
            return fail(tlsError::internalError);
        }
        gotServerHello_ = true;
        phase_ = phase::waitEncryptedExtensions;
        return true;
    }

    bool parseServerExtensions(const u8* body, usize bodyLength) noexcept {
        reader input(body, bodyLength);
        const u8* extensionBlock = nullptr;
        usize extensionLength = 0;
        if (!input.readVectorU16(&extensionBlock, &extensionLength) ||
            !input.empty()) {
            return fail(tlsError::decodeError);
        }
        reader extensions(extensionBlock, extensionLength);
        u16 seenTypes[8] = {};
        usize seenCount = 0;
        while (!extensions.empty()) {
            u16 type = 0;
            const u8* data = nullptr;
            usize dataLength = 0;
            if (!extensions.readU16(&type) ||
                !extensions.readVectorU16(&data, &dataLength)) {
                return fail(tlsError::decodeError);
            }
            for (usize i = 0; i < seenCount; ++i) {
                if (seenTypes[i] == type) {
                    return fail(tlsError::badExtension);
                }
            }
            if (seenCount < 8u) {
                seenTypes[seenCount++] = type;
            }
            if (type == 16u) {
                if (clientContext_->alpn().size() == 0) {
                    return fail(tlsError::badExtension);
                }
                reader listReader(data, dataLength);
                const u8* list = nullptr;
                usize listLength = 0;
                if (!listReader.readVectorU16(&list, &listLength) ||
                    !listReader.empty()) {
                    return fail(tlsError::decodeError);
                }
                reader names(list, listLength);
                const u8* name = nullptr;
                usize nameLength = 0;
                if (!names.readVectorU8(&name, &nameLength) ||
                    nameLength == 0 || !names.empty()) {
                    return fail(tlsError::decodeError);
                }
                bool matched = false;
                for (usize i = 0; i < clientContext_->alpn().size(); ++i) {
                    const ftl::string& protocol = clientContext_->alpn()[i];
                    if (protocol.size() == nameLength &&
                        detail::equalBytes(
                            reinterpret_cast<const u8*>(protocol.data()),
                            protocol.size(), name, nameLength)) {
                        matched = true;
                        selectedAlpn_.clear();
                        if (!selectedAlpn_.append(
                                reinterpret_cast<const char*>(name),
                                nameLength)) {
                            return fail(tlsError::outOfMemory);
                        }
                        break;
                    }
                }
                if (!matched) {
                    return fail(tlsError::badExtension);
                }
            } else if (type == 0u) {
                if (dataLength != 0) {
                    return fail(tlsError::badExtension);
                }
            } else if (type == 10u || type == 11u || type == 13u) {
                reader listReader(data, dataLength);
                const u8* list = nullptr;
                usize listLength = 0;
                if (!listReader.readVectorU16(&list, &listLength) ||
                    !listReader.empty() || (listLength % 2u) != 0) {
                    return fail(tlsError::decodeError);
                }
            } else if (type == 28u) {
                if (dataLength != 2u) {
                    return fail(tlsError::decodeError);
                }
            } else {
                return fail(tlsError::badExtension);
            }
        }
        return true;
    }

    bool parsePeerCertificateChain(const u8* body, usize bodyLength,
                                   ftl::vector<ftl::vector<u8>>& chainOut)
        noexcept {
        reader input(body, bodyLength);
        const u8* context = nullptr;
        usize contextLength = 0;
        if (!input.readVectorU8(&context, &contextLength)) {
            return fail(tlsError::decodeError);
        }
        if (contextLength != 0) {
            return fail(tlsError::badHandshake);
        }
        const u8* list = nullptr;
        usize listLength = 0;
        if (!input.readVectorU24(&list, &listLength) || !input.empty()) {
            return fail(tlsError::decodeError);
        }
        reader entries(list, listLength);
        chainOut.clear();
        while (!entries.empty()) {
            const u8* cert = nullptr;
            usize certLength = 0;
            const u8* certExtensions = nullptr;
            usize certExtensionsLength = 0;
            if (!entries.readVectorU24(&cert, &certLength) ||
                certLength == 0 || certLength > kMaxCertificateBytes ||
                !entries.readVectorU16(&certExtensions,
                                       &certExtensionsLength)) {
                return fail(tlsError::decodeError);
            }
            (void)certExtensions;
            (void)certExtensionsLength;
            if (chainOut.size() >= kMaxCertificateChain) {
                return fail(tlsError::badCertificate);
            }
            ftl::vector<u8> item;
            if (!item.reserve(certLength)) {
                return fail(tlsError::outOfMemory);
            }
            for (usize i = 0; i < certLength; ++i) {
                if (!item.push_back(cert[i])) {
                    return fail(tlsError::outOfMemory);
                }
            }
            if (!chainOut.push_back(ftl::Move(item))) {
                return fail(tlsError::outOfMemory);
            }
        }
        return true;
    }

    bool verifyServerCertificates(const u8* body,
                                  usize bodyLength) noexcept {
        if (clientContext_ == nullptr) {
            return fail(tlsError::internalError);
        }
        ftl::vector<ftl::vector<u8>> chain;
        if (!parsePeerCertificateChain(body, bodyLength, chain)) {
            return false;
        }
        if (chain.size() == 0) {
            return fail(tlsError::badCertificate);
        }
        peerChain_.clear();
        for (usize i = 0; i < chain.size(); ++i) {
            if (!peerChain_.push_back(ftl::Move(chain[i]))) {
                return fail(tlsError::outOfMemory);
            }
        }
        if (!clientContext_->verifyPeer()) {
            x509::x509Certificate leaf;
            if (!detail::parseCertificateDerBlob(peerChain_, 0, &leaf) ||
                !leaf.ed25519) {
                return fail(tlsError::badCertificate);
            }
            for (usize i = 0; i < 32u; ++i) {
                peerPublicKey_[i] = leaf.publicKey[i];
            }
            return true;
        }
        i64 now = 0;
        if (!detail::nowUnixSeconds(&now)) {
            return fail(tlsError::timeUnavailable);
        }
        tlsError verifyError = tlsError::badCertificate;
        const bool checkHost = clientContext_->verifyHost();
        const char* host = checkHost ? host_.c_str() : nullptr;
        if (!detail::verifyCertificateChain(
                peerChain_, clientContext_->trustAnchors(),
                clientContext_->trustedKeys(), host, checkHost, now,
                peerPublicKey_, true, &verifyError)) {
            return fail(verifyError == tlsError::none ? tlsError::badCertificate
                                                      : verifyError);
        }
        return true;
    }

    bool verifyCertificateVerifyMessage(bool serverCertificate, const u8* body,
                                        usize bodyLength) noexcept {
        reader input(body, bodyLength);
        u16 algorithm = 0;
        const u8* signature = nullptr;
        usize signatureLength = 0;
        if (!input.readU16(&algorithm) ||
            !input.readVectorU16(&signature, &signatureLength) ||
            !input.empty()) {
            return fail(tlsError::decodeError);
        }
        if (algorithm != kSignatureEd25519 || signatureLength != 64u) {
            return fail(tlsError::badSignature);
        }
        u8 hash[32];
        if (!transcriptHash(hash)) {
            return fail(tlsError::internalError);
        }
        u8 content[130];
        usize contentLength = 0;
        if (!detail::buildCertificateVerifyContent(
                serverCertificate, hash, content, &contentLength)) {
            return fail(tlsError::internalError);
        }
        const u8* publicKey =
            serverCertificate ? peerPublicKey_ : clientPeerPublicKey_;
        if (!ed25519::verify(publicKey, content, contentLength, signature)) {
            return fail(tlsError::badSignature);
        }
        return true;
    }

    bool parseCertificateRequest(const u8* body, usize bodyLength) noexcept {
        reader input(body, bodyLength);
        const u8* context = nullptr;
        usize contextLength = 0;
        const u8* extensionBlock = nullptr;
        usize extensionLength = 0;
        if (!input.readVectorU8(&context, &contextLength) ||
            !input.readVectorU16(&extensionBlock, &extensionLength) ||
            !input.empty()) {
            return fail(tlsError::decodeError);
        }
        if (contextLength != 0) {
            return fail(tlsError::notSupported);
        }
        (void)context;
        reader extensions(extensionBlock, extensionLength);
        bool hasSignatureAlgorithms = false;
        bool allowsEd25519 = false;
        while (!extensions.empty()) {
            u16 type = 0;
            const u8* data = nullptr;
            usize dataLength = 0;
            if (!extensions.readU16(&type) ||
                !extensions.readVectorU16(&data, &dataLength)) {
                return fail(tlsError::decodeError);
            }
            if (type == 13u) {
                hasSignatureAlgorithms = true;
                reader algorithms(data, dataLength);
                const u8* list = nullptr;
                usize listLength = 0;
                if (!algorithms.readVectorU16(&list, &listLength) ||
                    !algorithms.empty() || (listLength % 2u) != 0) {
                    return fail(tlsError::decodeError);
                }
                for (usize i = 0; i + 1u < listLength; i += 2u) {
                    const u16 value = static_cast<u16>(
                        (static_cast<u16>(list[i]) << 8) |
                        static_cast<u16>(list[i + 1u]));
                    if (value == kSignatureEd25519) {
                        allowsEd25519 = true;
                    }
                }
            }
        }
        if (!hasSignatureAlgorithms) {
            return fail(tlsError::missingExtension);
        }
        gotCertificateRequest_ = true;
        clientCanUseCertificate_ =
            allowsEd25519 && clientContext_->hasClientCertificate();
        return true;
    }

    bool parseServerFinished(const u8* body, usize bodyLength,
                             const u8* fullMessage,
                             usize fullLength) noexcept {
        if (bodyLength != 32u || body == nullptr) {
            return fail(tlsError::decodeError);
        }
        u8 hash[32];
        if (!transcriptHash(hash)) {
            return fail(tlsError::internalError);
        }
        u8 expected[32];
        if (!detail::computeFinishedVerifyData(serverHsSecret_, hash,
                                               expected)) {
            return fail(tlsError::internalError);
        }
        const bool valid = detail::constantTimeEqual(expected, body, 32u);
        detail::secureZero(expected, sizeof(expected));
        if (!valid) {
            return fail(tlsError::badFinished);
        }
        if (!updateTranscript(fullMessage, fullLength)) {
            return fail(tlsError::internalError);
        }
        if (!deriveApplicationSecrets()) {
            return fail(tlsError::internalError);
        }
        if (!readKeys_.install(suite_, serverAppSecret_)) {
            return fail(tlsError::internalError);
        }
        gotServerFinished_ = true;
        phase_ = phase::waitServerFinished;
        return sendClientFinished();
    }

    bool sendClientFinished() noexcept {
        if (gotCertificateRequest_) {
            ftl::vector<u8> body;
            if (!detail::appendU8(body, 0u)) {
                return fail(tlsError::outOfMemory);
            }
            ftl::vector<u8> entries;
            if (clientCanUseCertificate_) {
                const auto& chain =
                    clientContext_->clientCertificateChain();
                for (usize i = 0; i < chain.size(); ++i) {
                    if (!detail::appendU24(
                            entries, static_cast<u32>(chain[i].size())) ||
                        !detail::appendBytes(entries, chain[i].data(),
                                             chain[i].size()) ||
                        !detail::appendU16(entries, 0u)) {
                        return fail(tlsError::outOfMemory);
                    }
                }
            }
            if (!detail::appendU24(body, static_cast<u32>(entries.size())) ||
                !detail::appendBytes(body, entries.data(), entries.size())) {
                return fail(tlsError::outOfMemory);
            }
            if (!sendHandshakeMessage(11u, body)) {
                return false;
            }
            if (clientCanUseCertificate_) {
                u8 hash[32];
                if (!transcriptHash(hash)) {
                    return fail(tlsError::internalError);
                }
                u8 content[130];
                usize contentLength = 0;
                if (!detail::buildCertificateVerifyContent(
                        false, hash, content, &contentLength)) {
                    return fail(tlsError::internalError);
                }
                u8 signature[64];
                if (!ed25519::sign(clientContext_->clientKeySeed(), content,
                                   contentLength, signature)) {
                    return fail(tlsError::internalError);
                }
                ftl::vector<u8> verifyBody;
                if (!detail::appendU16(verifyBody, kSignatureEd25519) ||
                    !detail::appendU16(verifyBody, 64u) ||
                    !detail::appendBytes(verifyBody, signature, 64u)) {
                    return fail(tlsError::outOfMemory);
                }
                if (!sendHandshakeMessage(15u, verifyBody)) {
                    return false;
                }
            }
        }
        u8 hash[32];
        if (!transcriptHash(hash)) {
            return fail(tlsError::internalError);
        }
        u8 verifyData[32];
        if (!detail::computeFinishedVerifyData(clientHsSecret_, hash,
                                               verifyData)) {
            return fail(tlsError::internalError);
        }
        ftl::vector<u8> finishedBody;
        if (!detail::appendBytes(finishedBody, verifyData, 32u)) {
            return fail(tlsError::outOfMemory);
        }
        if (!sendHandshakeMessage(20u, finishedBody)) {
            return false;
        }
        if (!writeKeys_.install(suite_, clientAppSecret_)) {
            return fail(tlsError::internalError);
        }
        for (usize i = 0; i < 32u; ++i) {
            readTrafficSecret_[i] = serverAppSecret_[i];
            writeTrafficSecret_[i] = clientAppSecret_[i];
        }
        handshaked_ = true;
        phase_ = phase::established;
        state_ = tlsState::handshaked;
        if (callbacks_.onHandshake != nullptr) {
            callbacks_.onHandshake(callbacks_.context);
        }
        return true;
    }

    bool handleKeyUpdate(const u8* body, usize bodyLength) noexcept {
        if (bodyLength != 1u || body == nullptr) {
            return fail(tlsError::decodeError);
        }
        if (body[0] > 1u) {
            return fail(tlsError::badHandshake);
        }
        const bool requestUpdate = body[0] == 1u;
        u8 nextRead[32];
        if (!detail::updateTrafficSecret(readTrafficSecret_, nextRead)) {
            return fail(tlsError::internalError);
        }
        for (usize i = 0; i < 32u; ++i) {
            readTrafficSecret_[i] = nextRead[i];
        }
        detail::secureZero(nextRead, sizeof(nextRead));
        if (!readKeys_.install(suite_, readTrafficSecret_)) {
            return fail(tlsError::internalError);
        }
        if (requestUpdate) {
            ftl::vector<u8> bodyOut;
            if (!detail::appendU8(bodyOut, 0u)) {
                return fail(tlsError::outOfMemory);
            }
            if (!sendHandshakeMessage(24u, bodyOut, false)) {
                return false;
            }
            u8 nextWrite[32];
            if (!detail::updateTrafficSecret(writeTrafficSecret_, nextWrite)) {
                return fail(tlsError::internalError);
            }
            for (usize i = 0; i < 32u; ++i) {
                writeTrafficSecret_[i] = nextWrite[i];
            }
            detail::secureZero(nextWrite, sizeof(nextWrite));
            if (!writeKeys_.install(suite_, writeTrafficSecret_)) {
                return fail(tlsError::internalError);
            }
        }
        return true;
    }

    bool parseServerHelloMessage(const u8* body, usize bodyLength,
                                 const u8* full, usize fullLength) noexcept {
        if (gotServerHello_) {
            return fail(tlsError::unexpectedMessage);
        }
        return parseServerHello(body, bodyLength, full, fullLength);
    }

    bool handleClientHandshakeMessage(u8 type, const u8* body,
                                      usize bodyLength, const u8* full,
                                      usize fullLength) noexcept {
        if (!gotServerHello_) {
            if (type != 2u) {
                return fail(tlsError::unexpectedMessage);
            }
            return parseServerHelloMessage(body, bodyLength, full,
                                           fullLength);
        }
        if (handshaked_) {
            if (type == 4u) {
                return true;
            }
            if (type == 24u) {
                return handleKeyUpdate(body, bodyLength);
            }
            return fail(tlsError::unexpectedMessage);
        }
        if (phase_ == phase::waitEncryptedExtensions) {
            if (type != 8u) {
                return fail(tlsError::unexpectedMessage);
            }
            if (!parseServerExtensions(body, bodyLength)) {
                return false;
            }
            if (!updateTranscript(full, fullLength)) {
                return fail(tlsError::internalError);
            }
            gotEncryptedExtensions_ = true;
            phase_ = phase::waitServerAuth;
            return true;
        }
        if (phase_ == phase::waitServerAuth) {
            if (type == 13u) {
                if (gotCertificateRequest_ || gotServerCertificate_ ||
                    gotServerCertificateVerify_) {
                    return fail(tlsError::unexpectedMessage);
                }
                if (!parseCertificateRequest(body, bodyLength)) {
                    return false;
                }
                if (!updateTranscript(full, fullLength)) {
                    return fail(tlsError::internalError);
                }
                return true;
            }
            if (type == 11u) {
                if (gotServerCertificate_) {
                    return fail(tlsError::unexpectedMessage);
                }
                if (!verifyServerCertificates(body, bodyLength)) {
                    return false;
                }
                if (!updateTranscript(full, fullLength)) {
                    return fail(tlsError::internalError);
                }
                gotServerCertificate_ = true;
                return true;
            }
            if (type == 15u) {
                if (!gotServerCertificate_ || gotServerCertificateVerify_) {
                    return fail(tlsError::unexpectedMessage);
                }
                if (!verifyCertificateVerifyMessage(true, body,
                                                    bodyLength)) {
                    return false;
                }
                if (!updateTranscript(full, fullLength)) {
                    return fail(tlsError::internalError);
                }
                gotServerCertificateVerify_ = true;
                return true;
            }
            if (type == 20u) {
                if (!gotServerCertificate_ ||
                    !gotServerCertificateVerify_) {
                    return fail(tlsError::unexpectedMessage);
                }
                return parseServerFinished(body, bodyLength, full, fullLength);
            }
            return fail(tlsError::unexpectedMessage);
        }
        return fail(tlsError::unexpectedMessage);
    }

    bool parseClientHello(const u8* body, usize bodyLength,
                          const u8* fullMessage,
                          usize fullLength) noexcept {
        reader input(body, bodyLength);
        u16 legacyVersion = 0;
        const u8* random = nullptr;
        if (!input.readU16(&legacyVersion) ||
            !input.readBytes(&random, 32u)) {
            return fail(tlsError::decodeError);
        }
        if (legacyVersion != kLegacyVersion) {
            return fail(tlsError::badVersion);
        }
        (void)random;
        const u8* session = nullptr;
        usize sessionLength = 0;
        if (!input.readVectorU8(&session, &sessionLength) ||
            sessionLength > 32u) {
            return fail(tlsError::decodeError);
        }
        for (usize i = 0; i < sessionLength; ++i) {
            peerSessionId_[i] = session[i];
        }
        peerSessionLength_ = sessionLength;
        const u8* suites = nullptr;
        usize suitesLength = 0;
        if (!input.readVectorU16(&suites, &suitesLength) ||
            suitesLength < 2u || (suitesLength % 2u) != 0) {
            return fail(tlsError::decodeError);
        }
        bool hasAes128 = false;
        bool hasChacha = false;
        for (usize i = 0; i + 1u < suitesLength; i += 2u) {
            const u16 value = static_cast<u16>(
                (static_cast<u16>(suites[i]) << 8) |
                static_cast<u16>(suites[i + 1u]));
            if (value == kSuiteAes128GcmSha256) {
                hasAes128 = true;
            } else if (value == kSuiteChacha20Poly1305Sha256) {
                hasChacha = true;
            }
        }
        if (!hasAes128 && !hasChacha) {
            return fail(tlsError::badCipher);
        }
        const u8* compression = nullptr;
        usize compressionLength = 0;
        if (!input.readVectorU8(&compression, &compressionLength) ||
            compressionLength == 0) {
            return fail(tlsError::decodeError);
        }
        bool hasNull = false;
        for (usize i = 0; i < compressionLength; ++i) {
            if (compression[i] == 0u) {
                hasNull = true;
            }
        }
        if (!hasNull) {
            return fail(tlsError::badHandshake);
        }
        const u8* extensionBlock = nullptr;
        usize extensionLength = 0;
        if (!input.readVectorU16(&extensionBlock, &extensionLength) ||
            !input.empty()) {
            return fail(tlsError::decodeError);
        }
        reader extensions(extensionBlock, extensionLength);
        bool sawVersion = false;
        bool versionOk = false;
        bool sawSignatureAlgorithms = false;
        bool hasEd25519 = false;
        bool sawKeyShare = false;
        bool hasClientShare = false;
        u8 clientShare[32] = {};
        bool clientOfferedAlpn = false;
        ftl::vector<ftl::string> clientAlpn;
        u16 seenTypes[16] = {};
        usize seenCount = 0;
        while (!extensions.empty()) {
            u16 type = 0;
            const u8* data = nullptr;
            usize dataLength = 0;
            if (!extensions.readU16(&type) ||
                !extensions.readVectorU16(&data, &dataLength)) {
                return fail(tlsError::decodeError);
            }
            for (usize i = 0; i < seenCount; ++i) {
                if (seenTypes[i] == type) {
                    return fail(tlsError::badExtension);
                }
            }
            if (seenCount < 16u) {
                seenTypes[seenCount++] = type;
            }
            if (type == 43u) {
                sawVersion = true;
                reader versions(data, dataLength);
                const u8* list = nullptr;
                usize listLength = 0;
                if (!versions.readVectorU8(&list, &listLength) ||
                    !versions.empty() || (listLength % 2u) != 0) {
                    return fail(tlsError::decodeError);
                }
                for (usize i = 0; i + 1u < listLength; i += 2u) {
                    const u16 value = static_cast<u16>(
                        (static_cast<u16>(list[i]) << 8) |
                        static_cast<u16>(list[i + 1u]));
                    if (value == kTls13Version) {
                        versionOk = true;
                    }
                }
            } else if (type == 10u) {
                reader groups(data, dataLength);
                const u8* list = nullptr;
                usize listLength = 0;
                if (!groups.readVectorU16(&list, &listLength) ||
                    !groups.empty() || (listLength % 2u) != 0) {
                    return fail(tlsError::decodeError);
                }
            } else if (type == 13u) {
                sawSignatureAlgorithms = true;
                reader algorithms(data, dataLength);
                const u8* list = nullptr;
                usize listLength = 0;
                if (!algorithms.readVectorU16(&list, &listLength) ||
                    !algorithms.empty() || (listLength % 2u) != 0) {
                    return fail(tlsError::decodeError);
                }
                for (usize i = 0; i + 1u < listLength; i += 2u) {
                    const u16 value = static_cast<u16>(
                        (static_cast<u16>(list[i]) << 8) |
                        static_cast<u16>(list[i + 1u]));
                    if (value == kSignatureEd25519) {
                        hasEd25519 = true;
                    }
                }
            } else if (type == 16u) {
                clientOfferedAlpn = true;
                clientAlpn.clear();
                if (!detail::parseAlpnList(data, dataLength, &clientAlpn)) {
                    return fail(tlsError::decodeError);
                }
            } else if (type == 51u) {
                sawKeyShare = true;
                reader shares(data, dataLength);
                const u8* list = nullptr;
                usize listLength = 0;
                if (!shares.readVectorU16(&list, &listLength) ||
                    !shares.empty()) {
                    return fail(tlsError::decodeError);
                }
                reader entries(list, listLength);
                while (!entries.empty()) {
                    u16 group = 0;
                    const u8* key = nullptr;
                    usize keyLength = 0;
                    if (!entries.readU16(&group) ||
                        !entries.readVectorU16(&key, &keyLength)) {
                        return fail(tlsError::decodeError);
                    }
                    if (group == kGroupX25519) {
                        if (keyLength != 32u || hasClientShare ||
                            !x25519::isValidPublic(key)) {
                            return fail(tlsError::badKeyShare);
                        }
                        for (usize i = 0; i < 32u; ++i) {
                            clientShare[i] = key[i];
                        }
                        hasClientShare = true;
                    }
                }
            } else if (type == 0u) {
                parseServerName(data, dataLength);
            }
        }
        if (!sawVersion || !versionOk) {
            return fail(tlsError::badVersion);
        }
        if (!sawSignatureAlgorithms) {
            return fail(tlsError::missingExtension);
        }
        if (!hasEd25519) {
            return fail(tlsError::badHandshake);
        }
        if (!sawKeyShare) {
            return fail(tlsError::missingExtension);
        }
        if (!hasClientShare) {
            return fail(tlsError::badKeyShare);
        }
        suite_ = hasAes128 ? tlsCipherSuite::aes128GcmSha256
                           : tlsCipherSuite::chacha20Poly1305Sha256;
        const auto& serverAlpn = serverContext_->alpn();
        if (serverAlpn.size() != 0 && clientOfferedAlpn) {
            const char* selectedData = nullptr;
            usize selectedLength = 0;
            if (!detail::chooseAlpn(serverAlpn, clientAlpn, selectedData,
                                    selectedLength)) {
                return fail(tlsError::noApplicationProtocol);
            }
            selectedAlpn_.clear();
            if (!selectedAlpn_.append(selectedData, selectedLength)) {
                return fail(tlsError::outOfMemory);
            }
        }
        if (!updateTranscript(fullMessage, fullLength)) {
            return fail(tlsError::internalError);
        }
        gotClientHello_ = true;
        verifyClientRequested_ = serverContext_->verifyClient();
        state_ = tlsState::negotiating;
        return sendServerFlight(clientShare);
    }

    void parseServerName(const u8* data, usize length) noexcept {
        reader input(data, length);
        const u8* list = nullptr;
        usize listLength = 0;
        if (!input.readVectorU16(&list, &listLength) || !input.empty() ||
            listLength == 0) {
            return;
        }
        reader names(list, listLength);
        while (!names.empty()) {
            u8 nameType = 0;
            const u8* name = nullptr;
            usize nameLength = 0;
            if (!names.readU8(&nameType) ||
                !names.readVectorU16(&name, &nameLength)) {
                return;
            }
            if (nameType == 0u && nameLength != 0 && nameLength <= 255u) {
                serverName_.clear();
                (void)serverName_.append(
                    reinterpret_cast<const char*>(name), nameLength);
                return;
            }
        }
    }

    bool sendServerFlight(const u8 clientShare[32]) noexcept {
        if (serverContext_ == nullptr) {
            return fail(tlsError::internalError);
        }
        u8 serverSecret[32];
        u8 serverPublic[32];
        if (!x25519::generate(serverSecret, serverPublic)) {
            return fail(tlsError::internalError);
        }
        u8 shared[32];
        if (!x25519::sharedSecret(serverSecret, clientShare, shared)) {
            detail::secureZero(serverSecret, sizeof(serverSecret));
            return fail(tlsError::badKeyShare);
        }
        detail::secureZero(serverSecret, sizeof(serverSecret));
        ftl::vector<u8> serverExtensions;
        if (!detail::appendU16(serverExtensions, 43u) ||
            !detail::appendU16(serverExtensions, 2u) ||
            !detail::appendU16(serverExtensions, kTls13Version)) {
            detail::secureZero(shared, sizeof(shared));
            return fail(tlsError::outOfMemory);
        }
        {
            ftl::vector<u8> share;
            if (!detail::appendU16(share, kGroupX25519) ||
                !detail::appendU16(share, 32u) ||
                !detail::appendBytes(share, serverPublic, 32u)) {
                detail::secureZero(shared, sizeof(shared));
                return fail(tlsError::outOfMemory);
            }
            if (!detail::appendU16(serverExtensions, 51u) ||
                !detail::appendU16(serverExtensions,
                                   static_cast<u16>(share.size())) ||
                !detail::appendBytes(serverExtensions, share.data(),
                                     share.size())) {
                detail::secureZero(shared, sizeof(shared));
                return fail(tlsError::outOfMemory);
            }
        }
        u8 serverRandom[32];
        if (!ftl::sf::SecureRandom::Fill(serverRandom, sizeof(serverRandom))) {
            detail::secureZero(shared, sizeof(shared));
            return fail(tlsError::internalError);
        }
        ftl::vector<u8> helloBody;
        if (!detail::appendU16(helloBody, kLegacyVersion) ||
            !detail::appendBytes(helloBody, serverRandom, sizeof(serverRandom)) ||
            !detail::appendVectorU8(helloBody, peerSessionId_,
                                    peerSessionLength_) ||
            !detail::appendU16(
                helloBody,
                static_cast<u16>(static_cast<u16>(suite_))) ||
            !detail::appendU8(helloBody, 0u) ||
            !detail::appendU16(helloBody,
                               static_cast<u16>(serverExtensions.size())) ||
            !detail::appendBytes(helloBody, serverExtensions.data(),
                                 serverExtensions.size())) {
            detail::secureZero(shared, sizeof(shared));
            return fail(tlsError::outOfMemory);
        }
        if (!sendHandshakeMessage(2u, helloBody)) {
            detail::secureZero(shared, sizeof(shared));
            return false;
        }
        const bool derived = deriveHandshakeSecrets(shared);
        detail::secureZero(shared, sizeof(shared));
        if (!derived) {
            return fail(tlsError::internalError);
        }
        if (!readKeys_.install(suite_, clientHsSecret_) ||
            !writeKeys_.install(suite_, serverHsSecret_)) {
            return fail(tlsError::internalError);
        }
        {
            ftl::vector<u8> extensionBlock;
            if (!selectedAlpn_.empty()) {
                ftl::vector<u8> list;
                if (!detail::appendU8(
                        list, static_cast<u8>(selectedAlpn_.size())) ||
                    !detail::appendBytes(
                        list,
                        reinterpret_cast<const u8*>(selectedAlpn_.data()),
                        selectedAlpn_.size())) {
                    return fail(tlsError::outOfMemory);
                }
                ftl::vector<u8> extData;
                if (!detail::appendU16(extData,
                                       static_cast<u16>(list.size())) ||
                    !detail::appendBytes(extData, list.data(), list.size())) {
                    return fail(tlsError::outOfMemory);
                }
                if (!detail::appendU16(extensionBlock, 16u) ||
                    !detail::appendU16(
                        extensionBlock,
                        static_cast<u16>(extData.size())) ||
                    !detail::appendBytes(extensionBlock, extData.data(),
                                         extData.size())) {
                    return fail(tlsError::outOfMemory);
                }
            }
            ftl::vector<u8> eeBody;
            if (!detail::appendU16(eeBody,
                                   static_cast<u16>(extensionBlock.size())) ||
                !detail::appendBytes(eeBody, extensionBlock.data(),
                                     extensionBlock.size())) {
                return fail(tlsError::outOfMemory);
            }
            if (!sendHandshakeMessage(8u, eeBody)) {
                return false;
            }
        }
        if (verifyClientRequested_) {
            ftl::vector<u8> extensionBlock;
            if (!detail::appendU16(extensionBlock, 13u) ||
                !detail::appendU16(extensionBlock, 4u) ||
                !detail::appendU16(extensionBlock, 2u) ||
                !detail::appendU16(extensionBlock, kSignatureEd25519)) {
                return fail(tlsError::outOfMemory);
            }
            ftl::vector<u8> requestBody;
            if (!detail::appendU8(requestBody, 0u) ||
                !detail::appendU16(
                    requestBody,
                    static_cast<u16>(extensionBlock.size())) ||
                !detail::appendBytes(requestBody, extensionBlock.data(),
                                     extensionBlock.size())) {
                return fail(tlsError::outOfMemory);
            }
            if (!sendHandshakeMessage(13u, requestBody)) {
                return false;
            }
        }
        {
            ftl::vector<u8> entries;
            const auto& chain = serverContext_->certificateChain();
            for (usize i = 0; i < chain.size(); ++i) {
                if (!detail::appendU24(entries,
                                       static_cast<u32>(chain[i].size())) ||
                    !detail::appendBytes(entries, chain[i].data(),
                                         chain[i].size()) ||
                    !detail::appendU16(entries, 0u)) {
                    return fail(tlsError::outOfMemory);
                }
            }
            ftl::vector<u8> certBody;
            if (!detail::appendU8(certBody, 0u) ||
                !detail::appendU24(certBody,
                                   static_cast<u32>(entries.size())) ||
                !detail::appendBytes(certBody, entries.data(),
                                     entries.size())) {
                return fail(tlsError::outOfMemory);
            }
            if (!sendHandshakeMessage(11u, certBody)) {
                return false;
            }
        }
        {
            u8 hash[32];
            if (!transcriptHash(hash)) {
                return fail(tlsError::internalError);
            }
            u8 content[130];
            usize contentLength = 0;
            if (!detail::buildCertificateVerifyContent(true, hash, content,
                                                       &contentLength)) {
                return fail(tlsError::internalError);
            }
            u8 signature[64];
            if (!ed25519::sign(serverContext_->privateKeySeed(), content,
                               contentLength, signature)) {
                return fail(tlsError::internalError);
            }
            ftl::vector<u8> verifyBody;
            if (!detail::appendU16(verifyBody, kSignatureEd25519) ||
                !detail::appendU16(verifyBody, 64u) ||
                !detail::appendBytes(verifyBody, signature, 64u)) {
                return fail(tlsError::outOfMemory);
            }
            if (!sendHandshakeMessage(15u, verifyBody)) {
                return false;
            }
        }
        {
            u8 hash[32];
            if (!transcriptHash(hash)) {
                return fail(tlsError::internalError);
            }
            u8 verifyData[32];
            if (!detail::computeFinishedVerifyData(serverHsSecret_, hash,
                                                   verifyData)) {
                return fail(tlsError::internalError);
            }
            ftl::vector<u8> finishedBody;
            if (!detail::appendBytes(finishedBody, verifyData, 32u)) {
                return fail(tlsError::outOfMemory);
            }
            if (!sendHandshakeMessage(20u, finishedBody)) {
                return false;
            }
        }
        if (!deriveApplicationSecrets()) {
            return fail(tlsError::internalError);
        }
        if (!writeKeys_.install(suite_, serverAppSecret_)) {
            return fail(tlsError::internalError);
        }
        for (usize i = 0; i < 32u; ++i) {
            writeTrafficSecret_[i] = serverAppSecret_[i];
        }
        phase_ = verifyClientRequested_ ? phase::waitClientAuth
                                        : phase::waitClientFinished;
        return true;
    }

    bool verifyClientCertificates(const u8* body,
                                  usize bodyLength) noexcept {
        if (serverContext_ == nullptr) {
            return fail(tlsError::internalError);
        }
        ftl::vector<ftl::vector<u8>> chain;
        if (!parsePeerCertificateChain(body, bodyLength, chain)) {
            return false;
        }
        if (chain.size() == 0) {
            return fail(tlsError::certificateRequired);
        }
        peerChain_.clear();
        for (usize i = 0; i < chain.size(); ++i) {
            if (!peerChain_.push_back(ftl::Move(chain[i]))) {
                return fail(tlsError::outOfMemory);
            }
        }
        i64 now = 0;
        if (!detail::nowUnixSeconds(&now)) {
            return fail(tlsError::timeUnavailable);
        }
        if (serverContext_->clientCas().size() != 0) {
            tlsError verifyError = tlsError::badCertificate;
            const ftl::vector<u8> emptyPinned;
            if (!detail::verifyCertificateChain(
                    peerChain_, serverContext_->clientCas(), emptyPinned,
                    nullptr, false, now, clientPeerPublicKey_, false,
                    &verifyError)) {
                return fail(verifyError == tlsError::none
                                ? tlsError::badCertificate
                                : verifyError);
            }
            return true;
        }
        x509::x509Certificate leaf;
        if (!detail::parseCertificateDerBlob(peerChain_, 0, &leaf) ||
            !leaf.ed25519 || !leaf.signatureEd25519) {
            return fail(tlsError::badCertificate);
        }
        if (now < leaf.notBefore) {
            return fail(tlsError::certificateNotYetValid);
        }
        if (now > leaf.notAfter) {
            return fail(tlsError::certificateExpired);
        }
        if (leaf.hasKeyUsage && !leaf.keyUsageDigitalSignature) {
            return fail(tlsError::badCertificate);
        }
        if (leaf.hasEku && !leaf.ekuClientAuth && !leaf.ekuAny) {
            return fail(tlsError::badCertificate);
        }
        for (usize i = 0; i < 32u; ++i) {
            clientPeerPublicKey_[i] = leaf.publicKey[i];
        }
        return true;
    }

    bool parseClientFinished(const u8* body, usize bodyLength,
                             const u8* fullMessage,
                             usize fullLength) noexcept {
        if (bodyLength != 32u || body == nullptr) {
            return fail(tlsError::decodeError);
        }
        u8 hash[32];
        if (!transcriptHash(hash)) {
            return fail(tlsError::internalError);
        }
        u8 expected[32];
        if (!detail::computeFinishedVerifyData(clientHsSecret_, hash,
                                               expected)) {
            return fail(tlsError::internalError);
        }
        const bool valid = detail::constantTimeEqual(expected, body, 32u);
        detail::secureZero(expected, sizeof(expected));
        if (!valid) {
            return fail(tlsError::badFinished);
        }
        if (!updateTranscript(fullMessage, fullLength)) {
            return fail(tlsError::internalError);
        }
        if (!readKeys_.install(suite_, clientAppSecret_)) {
            return fail(tlsError::internalError);
        }
        for (usize i = 0; i < 32u; ++i) {
            readTrafficSecret_[i] = clientAppSecret_[i];
            writeTrafficSecret_[i] = serverAppSecret_[i];
        }
        gotClientFinished_ = true;
        handshaked_ = true;
        phase_ = phase::established;
        state_ = tlsState::handshaked;
        if (callbacks_.onHandshake != nullptr) {
            callbacks_.onHandshake(callbacks_.context);
        }
        return true;
    }

    bool handleServerHandshakeMessage(u8 type, const u8* body,
                                      usize bodyLength, const u8* full,
                                      usize fullLength) noexcept {
        if (!gotClientHello_) {
            if (type != 1u) {
                return fail(tlsError::unexpectedMessage);
            }
            return parseClientHello(body, bodyLength, full, fullLength);
        }
        if (handshaked_) {
            if (type == 24u) {
                return handleKeyUpdate(body, bodyLength);
            }
            return fail(tlsError::unexpectedMessage);
        }
        if (verifyClientRequested_) {
            if (!gotClientCertificate_) {
                if (type != 11u) {
                    return fail(tlsError::unexpectedMessage);
                }
                if (!verifyClientCertificates(body, bodyLength)) {
                    return false;
                }
                if (!updateTranscript(full, fullLength)) {
                    return fail(tlsError::internalError);
                }
                gotClientCertificate_ = true;
                return true;
            }
            if (!gotClientCertificateVerify_) {
                if (type != 15u) {
                    return fail(tlsError::unexpectedMessage);
                }
                if (!verifyCertificateVerifyMessage(false, body,
                                                    bodyLength)) {
                    return false;
                }
                if (!updateTranscript(full, fullLength)) {
                    return fail(tlsError::internalError);
                }
                gotClientCertificateVerify_ = true;
                return true;
            }
            if (type != 20u || gotClientFinished_) {
                return fail(tlsError::unexpectedMessage);
            }
            return parseClientFinished(body, bodyLength, full, fullLength);
        }
        if (phase_ == phase::waitClientFinished) {
            if (type != 20u || gotClientFinished_) {
                return fail(tlsError::unexpectedMessage);
            }
            return parseClientFinished(body, bodyLength, full, fullLength);
        }
        return fail(tlsError::unexpectedMessage);
    }

    bool processHandshakeMessage(u8 type, const u8* body, usize bodyLength,
                                 const u8* full, usize fullLength) noexcept {
        if (server_) {
            return handleServerHandshakeMessage(type, body, bodyLength, full,
                                                fullLength);
        }
        return handleClientHandshakeMessage(type, body, bodyLength, full,
                                            fullLength);
    }

    // State
    bool server_ = false;
    bool client_ = false;
    bool handshaked_ = false;
    bool started_ = false;
    bool closeSent_ = false;
    bool peerClosed_ = false;
    bool readClosed_ = false;
    bool fatalAlertSent_ = false;
    bool gotAlert_ = false;
    bool gotServerHello_ = false;
    bool gotEncryptedExtensions_ = false;
    bool gotCertificateRequest_ = false;
    bool gotServerCertificate_ = false;
    bool gotServerCertificateVerify_ = false;
    bool gotServerFinished_ = false;
    bool gotClientHello_ = false;
    bool gotClientCertificate_ = false;
    bool gotClientCertificateVerify_ = false;
    bool gotClientFinished_ = false;
    bool clientCanUseCertificate_ = false;
    bool verifyClientRequested_ = false;
    tlsAlert lastAlert_ = tlsAlert::closeNotify;
    tlsError error_ = tlsError::none;
    tlsState state_ = tlsState::idle;
    phase phase_ = phase::idle;
    tlsCipherSuite suite_ = tlsCipherSuite::aes128GcmSha256;
    const tlsServerContext* serverContext_ = nullptr;
    const tlsClientContext* clientContext_ = nullptr;
    tlsOutput sink_;
    tlsCallbacks callbacks_;
    ftl::sf::Sha256 transcript_;
    keyState readKeys_;
    keyState writeKeys_;
    u8 handshakeSecret_[32] = {};
    u8 clientHsSecret_[32] = {};
    u8 serverHsSecret_[32] = {};
    u8 clientAppSecret_[32] = {};
    u8 serverAppSecret_[32] = {};
    u8 readTrafficSecret_[32] = {};
    u8 writeTrafficSecret_[32] = {};
    u8 clientRandom_[32] = {};
    u8 sessionId_[32] = {};
    u8 clientKeySecret_[32] = {};
    u8 clientKeyPublic_[32] = {};
    u8 peerSessionId_[32] = {};
    usize peerSessionLength_ = 0;
    u8 peerPublicKey_[32] = {};
    u8 clientPeerPublicKey_[32] = {};
    u8 changeCipherSpecCount_ = 0;
    ftl::string host_;
    ftl::string serverName_;
    ftl::string selectedAlpn_;
    ftl::vector<u8> raw_;
    usize rawOffset_ = 0;
    ftl::vector<u8> handshakeBuffer_;
    usize handshakeOffset_ = 0;
    ftl::vector<u8> recordPlain_;
    ftl::vector<u8> appData_;
    usize appOffset_ = 0;
    ftl::vector<ftl::vector<u8>> peerChain_;
};

} // namespace detail

class tlsServerSession {
public:
    tlsServerSession() noexcept = default;
    ~tlsServerSession() noexcept = default;
    tlsServerSession(const tlsServerSession&) = delete;
    tlsServerSession& operator=(const tlsServerSession&) = delete;

    bool init(const tlsServerContext& context) noexcept {
        return engine_.initServer(context);
    }
    void reset() noexcept { engine_.reset(); }
    void setOutput(tlsOutput output) noexcept { engine_.setOutput(output); }
    void setCallbacks(const tlsCallbacks& callbacks) noexcept {
        engine_.setCallbacks(callbacks);
    }
    usize feed(byteSpan input) noexcept { return engine_.feed(input); }
    usize feed(byteSpan input, tlsOutput output) noexcept {
        engine_.setOutput(output);
        return engine_.feed(input);
    }
    bool write(byteSpan plaintext, tlsOutput& output) noexcept {
        return engine_.write(plaintext, output);
    }
    bool write(byteSpan plaintext, ftl::vector<u8>& output) noexcept {
        return engine_.write(plaintext, output);
    }
#if defined(FTL_TLS_TEST_HOOKS)
    bool testSealRecord(u8 contentType, byteSpan content,
                        tlsOutput& output) noexcept {
        return engine_.testSealRecord(contentType, content, output);
    }
#endif
    bool close(tlsOutput* output = nullptr) noexcept {
        return engine_.close(output);
    }
    [[nodiscard]] bool isHandshaked() const noexcept {
        return engine_.isHandshaked();
    }
    [[nodiscard]] tlsState state() const noexcept { return engine_.state(); }
    [[nodiscard]] tlsError error() const noexcept { return engine_.error(); }
    [[nodiscard]] tlsAlert lastAlert() const noexcept {
        return engine_.lastAlert();
    }
    [[nodiscard]] bool alertReceived() const noexcept {
        return engine_.alertReceived();
    }
    [[nodiscard]] bool isClosed() const noexcept {
        return engine_.isClosed();
    }
    [[nodiscard]] tlsCipherSuite cipherSuite() const noexcept {
        return engine_.cipherSuite();
    }
    [[nodiscard]] const ftl::string& selectedAlpn() const noexcept {
        return engine_.selectedAlpn();
    }
    [[nodiscard]] const ftl::string& serverName() const noexcept {
        return engine_.serverName();
    }
    [[nodiscard]] usize available() const noexcept {
        return engine_.available();
    }
    usize read(u8* out, usize capacity) noexcept {
        return engine_.read(out, capacity);
    }
    usize read(ftl::vector<u8>& out) noexcept { return engine_.read(out); }
    void clearAppData() noexcept { engine_.clearAppData(); }

private:
    detail::tlsEngine engine_;
};

class tlsClientSession {
public:
    tlsClientSession() noexcept = default;
    ~tlsClientSession() noexcept = default;
    tlsClientSession(const tlsClientSession&) = delete;
    tlsClientSession& operator=(const tlsClientSession&) = delete;

    bool init(const tlsClientContext& context) noexcept {
        return engine_.initClient(context);
    }
    void reset() noexcept { engine_.reset(); }
    void setOutput(tlsOutput output) noexcept { engine_.setOutput(output); }
    void setCallbacks(const tlsCallbacks& callbacks) noexcept {
        engine_.setCallbacks(callbacks);
    }
    bool start(const char* host) noexcept { return engine_.start(host); }
    bool start(const char* host, tlsOutput output) noexcept {
        engine_.setOutput(output);
        return engine_.start(host);
    }
    bool start(const tlsClientContext& context, const char* host) noexcept {
        return init(context) && start(host);
    }
    bool start(const tlsClientContext& context, const char* host,
               tlsOutput output) noexcept {
        return init(context) && start(host, output);
    }
    usize feed(byteSpan input) noexcept { return engine_.feed(input); }
    usize feed(byteSpan input, tlsOutput output) noexcept {
        engine_.setOutput(output);
        return engine_.feed(input);
    }
    bool write(byteSpan plaintext, tlsOutput& output) noexcept {
        return engine_.write(plaintext, output);
    }
    bool write(byteSpan plaintext, ftl::vector<u8>& output) noexcept {
        return engine_.write(plaintext, output);
    }
#if defined(FTL_TLS_TEST_HOOKS)
    bool testSealRecord(u8 contentType, byteSpan content,
                        tlsOutput& output) noexcept {
        return engine_.testSealRecord(contentType, content, output);
    }
#endif
    bool close(tlsOutput* output = nullptr) noexcept {
        return engine_.close(output);
    }
    [[nodiscard]] bool isHandshaked() const noexcept {
        return engine_.isHandshaked();
    }
    [[nodiscard]] tlsState state() const noexcept { return engine_.state(); }
    [[nodiscard]] tlsError error() const noexcept { return engine_.error(); }
    [[nodiscard]] tlsAlert lastAlert() const noexcept {
        return engine_.lastAlert();
    }
    [[nodiscard]] bool alertReceived() const noexcept {
        return engine_.alertReceived();
    }
    [[nodiscard]] bool isClosed() const noexcept {
        return engine_.isClosed();
    }
    [[nodiscard]] tlsCipherSuite cipherSuite() const noexcept {
        return engine_.cipherSuite();
    }
    [[nodiscard]] const ftl::string& selectedAlpn() const noexcept {
        return engine_.selectedAlpn();
    }
    [[nodiscard]] usize available() const noexcept {
        return engine_.available();
    }
    usize read(u8* out, usize capacity) noexcept {
        return engine_.read(out, capacity);
    }
    usize read(ftl::vector<u8>& out) noexcept { return engine_.read(out); }
    void clearAppData() noexcept { engine_.clearAppData(); }

private:
    detail::tlsEngine engine_;
};

class tlsClientStream {
public:
    tlsClientStream() noexcept = default;
    ~tlsClientStream() noexcept { closeNow(); }
    tlsClientStream(const tlsClientStream&) = delete;
    tlsClientStream& operator=(const tlsClientStream&) = delete;

    bool connect(const char* host, u16 port, const tlsClientContext& context,
                 i32 timeoutMs = 5000) noexcept {
        error_ = tlsError::none;
        timedOut_ = false;
        if (host == nullptr || host[0] == '\0' || port == 0 || timeoutMs < 1) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        ftl::net::Address address;
        bool resolved = false;
        if (ftl::cstr::Cmp(host, "localhost") == 0) {
            resolved = ftl::net::ParseIpv4("127.0.0.1", &address, port);
        } else if (ftl::net::ParseIpv4(host, &address, port) ||
                   ftl::net::ParseIpv6(host, &address, port)) {
            resolved = true;
        } else {
            ftl::net::Address lookup;
            const dnsError dnsResult = resolver_.resolve(host, &lookup, timeoutMs);
            if (dnsResult == dnsError::ok && lookup.SetPort(port)) {
                address = lookup;
                resolved = true;
            } else if (dnsResult == dnsError::timeout) {
                error_ = tlsError::timeout;
                timedOut_ = true;
                return false;
            }
        }
        if (!resolved) {
            error_ = tlsError::recvFailed;
            return false;
        }
        return connect(address, host, context, timeoutMs);
    }

    bool connect(const ftl::net::Address& address, const char* host,
                 const tlsClientContext& context,
                 i32 timeoutMs = 5000) noexcept {
        error_ = tlsError::none;
        timedOut_ = false;
        if (timeoutMs < 1 || !address.Valid()) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        closeNow();
        timeoutMs_ = timeoutMs;
        ftl::net::TcpStream fresh;
        const ftl::net::SocketResult result =
            ftl::net::TcpStream::Connect(address, &fresh, timeoutMs);
        if (!result.Ok()) {
            if (result.Error == ftl::net::SocketError::Timeout ||
                result.Error == ftl::net::SocketError::WouldBlock) {
                error_ = tlsError::timeout;
                timedOut_ = true;
            } else {
                error_ = tlsError::connectFailed;
            }
            return false;
        }
        stream_ = ftl::Move(fresh);
        open_ = true;
        (void)stream_.SetNoDelay(true);
        (void)stream_.SetRecvTimeoutMs(timeoutMs);
        (void)stream_.SetSendTimeoutMs(timeoutMs);
        if (!session_.init(context)) {
            error_ = tlsError::invalidArgument;
            closeNow();
            return false;
        }
        session_.setOutput(tlsOutput::toCallback(&tlsClientStream::sinkWrite,
                                                 this));
        const char* requestHost = host != nullptr ? host : "localhost";
        if (!session_.start(requestHost)) {
            error_ = session_.error() != tlsError::none ? session_.error()
                                                         : tlsError::internalError;
            closeNow();
            return false;
        }
        while (!session_.isHandshaked()) {
            if (session_.state() == tlsState::failed ||
                session_.error() != tlsError::none) {
                error_ = session_.error() != tlsError::none
                             ? session_.error()
                             : tlsError::internalError;
                closeNow();
                return false;
            }
            const ftl::net::SocketIoResult received = stream_.RecvSome(
                rxScratch_, sizeof(rxScratch_), timeoutMs_);
            if (!received.Ok()) {
                if (received.Error == ftl::net::SocketError::Timeout ||
                    received.Error == ftl::net::SocketError::WouldBlock) {
                    error_ = tlsError::timeout;
                    timedOut_ = true;
                } else {
                    error_ = tlsError::recvFailed;
                }
                closeNow();
                return false;
            }
            if (received.Bytes == 0) {
                error_ = tlsError::closed;
                closeNow();
                return false;
            }
            (void)session_.feed(
                byteSpan(rxScratch_, received.Bytes));
            if (session_.state() == tlsState::failed ||
                (session_.error() != tlsError::none &&
                 !session_.isHandshaked())) {
                error_ = session_.error() != tlsError::none
                             ? session_.error()
                             : tlsError::internalError;
                closeNow();
                return false;
            }
        }
        return true;
    }

    i32 write(const void* data, usize length, i32 timeoutMs = -1) noexcept {
        if (!open_ || !session_.isHandshaked()) {
            error_ = tlsError::closed;
            return -1;
        }
        if (length != 0 && data == nullptr) {
            error_ = tlsError::invalidArgument;
            return -1;
        }
        if (length == 0) {
            return 0;
        }
        if (length > 0x7FFFFFFFu) {
            error_ = tlsError::invalidArgument;
            return -1;
        }
        error_ = tlsError::none;
        sinkTimeout_ = timeoutMs >= 0 ? timeoutMs : timeoutMs_;
        tlsOutput sink = tlsOutput::toCallback(&tlsClientStream::sinkWrite, this);
        if (!session_.write(byteSpan(data, length), sink)) {
            if (error_ == tlsError::none) {
                error_ = session_.error() != tlsError::none
                             ? session_.error()
                             : tlsError::sendFailed;
            }
            return -1;
        }
        return static_cast<i32>(length);
    }

    i32 read(void* out, usize capacity, i32 timeoutMs = -1) noexcept {
        if (!open_) {
            error_ = tlsError::closed;
            return -1;
        }
        if (out == nullptr || capacity == 0) {
            error_ = tlsError::invalidArgument;
            return -1;
        }
        if (capacity > 0x7FFFFFFFu) {
            capacity = 0x7FFFFFFFu;
        }
        const i32 waitMs = timeoutMs >= 0 ? timeoutMs : timeoutMs_;
        for (;;) {
            const usize buffered = session_.read(static_cast<u8*>(out), capacity);
            if (buffered != 0) {
                return static_cast<i32>(buffered);
            }
            if (session_.state() == tlsState::failed) {
                error_ = session_.error() != tlsError::none
                             ? session_.error()
                             : tlsError::internalError;
                return -1;
            }
            if (session_.isClosed()) {
                return 0;
            }
            const ftl::net::SocketIoResult received =
                stream_.RecvSome(rxScratch_, sizeof(rxScratch_), waitMs);
            if (!received.Ok()) {
                if (received.Error == ftl::net::SocketError::Timeout ||
                    received.Error == ftl::net::SocketError::WouldBlock) {
                    error_ = tlsError::timeout;
                    timedOut_ = true;
                } else if (received.Error == ftl::net::SocketError::Closed) {
                    return 0;
                } else {
                    error_ = tlsError::recvFailed;
                }
                return -1;
            }
            if (received.Bytes == 0) {
                return 0;
            }
            (void)session_.feed(byteSpan(rxScratch_, received.Bytes));
            if (session_.state() == tlsState::failed) {
                error_ = session_.error() != tlsError::none
                             ? session_.error()
                             : tlsError::internalError;
                return -1;
            }
        }
    }

    bool close() noexcept {
        if (!open_) {
            return true;
        }
        tlsOutput sink = tlsOutput::toCallback(&tlsClientStream::sinkWrite, this);
        sinkTimeout_ = timeoutMs_;
        (void)session_.close(&sink);
        (void)stream_.Close();
        open_ = false;
        return true;
    }

    void closeNow() noexcept {
        if (open_) {
            (void)stream_.Close();
            open_ = false;
        }
    }

    [[nodiscard]] bool isOpen() const noexcept {
        return open_ && stream_.IsOpen();
    }
    [[nodiscard]] bool handshakeComplete() const noexcept {
        return session_.isHandshaked();
    }
    [[nodiscard]] bool timedOut() const noexcept { return timedOut_; }
    [[nodiscard]] tlsError error() const noexcept {
        if (error_ != tlsError::none) {
            return error_;
        }
        return session_.error();
    }
    [[nodiscard]] tlsClientSession& session() noexcept { return session_; }
    [[nodiscard]] const tlsClientSession& session() const noexcept {
        return session_;
    }

private:
    static bool sinkWrite(void* context, const u8* data,
                          usize length) noexcept {
        tlsClientStream* self = static_cast<tlsClientStream*>(context);
        if (self == nullptr) {
            return false;
        }
        return self->writeRaw(data, length, self->sinkTimeout_);
    }

    bool writeRaw(const u8* data, usize length, i32 timeoutMs) noexcept {
        if (!open_) {
            error_ = tlsError::closed;
            return false;
        }
        const ftl::net::SocketResult result =
            stream_.SendAll(data, length, timeoutMs);
        if (!result.Ok()) {
            if (result.Error == ftl::net::SocketError::Timeout ||
                result.Error == ftl::net::SocketError::WouldBlock) {
                error_ = tlsError::timeout;
                timedOut_ = true;
            } else {
                error_ = tlsError::sendFailed;
            }
            return false;
        }
        return true;
    }

    ftl::net::TcpStream stream_;
    tlsClientSession session_;
    dnsResolver resolver_;
    bool open_ = false;
    bool timedOut_ = false;
    tlsError error_ = tlsError::none;
    i32 timeoutMs_ = 5000;
    i32 sinkTimeout_ = 5000;
    u8 rxScratch_[4096] = {};
};

} // namespace ftl::protocol::tls

namespace ftl::protocol {

using tlsError = tls::tlsError;
using tlsAlert = tls::tlsAlert;
using tlsState = tls::tlsState;
using tlsCipherSuite = tls::tlsCipherSuite;
using tlsOutput = tls::tlsOutput;
using tlsCallbacks = tls::tlsCallbacks;
using tlsServerContext = tls::tlsServerContext;
using tlsClientContext = tls::tlsClientContext;
using tlsServerSession = tls::tlsServerSession;
using tlsClientSession = tls::tlsClientSession;
using tlsClientStream = tls::tlsClientStream;

} // namespace ftl::protocol
