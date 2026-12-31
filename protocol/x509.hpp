#pragma once

// Minimal X.509 certificate / PEM / PKCS#8 Ed25519 support for TLS 1.3.
// Bounded DER parser, no heap, no std/CRT.

#include "../types.hpp"
#include "../core/network.hpp"
#include "ed25519.hpp"

namespace ftl::protocol::x509 {

using byteSpan = ftl::net::ByteSpan;

inline constexpr usize kMaxSanBytes = 512;
inline constexpr usize kMaxCommonNameBytes = 255;
inline constexpr usize kMaxDerDepth = 16;
inline constexpr usize kMaxPrivateKeyDerBytes = 512;

inline bool pemDecode(const char* text, usize textLen, const char* label,
                      u8* out, usize outCap, usize* outLen) noexcept;

struct x509Certificate {
    const u8* der = nullptr;
    usize derLen = 0;
    const u8* tbs = nullptr;
    usize tbsLen = 0;
    const u8* signature = nullptr;
    usize signatureLen = 0;
    u8 publicKey[32] = {};
    bool ed25519 = false;
    int64_t notBefore = 0;
    int64_t notAfter = 0;
    bool hasSan = false;
    u8 sanDer[kMaxSanBytes] = {};
    usize sanDerLen = 0;
    bool hasCommonName = false;
    char commonName[kMaxCommonNameBytes + 1] = {};
    usize commonNameLen = 0;
    bool signatureEd25519 = false;
    bool hasBasicConstraints = false;
    bool isCa = false;
    bool hasPathLenConstraint = false;
    u32 pathLenConstraint = 0;
    bool hasKeyUsage = false;
    bool keyUsageDigitalSignature = false;
    bool keyUsageKeyCertSign = false;
    bool keyUsageCrlSign = false;
    bool hasEku = false;
    bool ekuServerAuth = false;
    bool ekuClientAuth = false;
    bool ekuAny = false;

    void reset() noexcept;
    bool parseDer(byteSpan span) noexcept;
    bool parseDer(const u8* data, usize length) noexcept;
    // scratch must outlive this certificate: der/tbs/signature point into it.
    bool parsePem(const char* text, usize len, u8* scratch,
                  usize scratchCap) noexcept;
    bool isValidAt(int64_t unixSeconds) const noexcept;
    bool verifySignature(const u8 issuerPublicKey[32]) const noexcept;
    bool verifySelfSigned() const noexcept;
    bool matchesHost(const char* host, usize hostLen) const noexcept;
};

namespace detail {

inline usize cstrLength(const char* text) noexcept {
    if (text == nullptr) {
        return 0;
    }
    usize length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    return length;
}

inline bool isPemSpace(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

inline bool matchLiteral(const char* text, usize textLen, usize pos,
                         const char* literal, usize literalLen) noexcept {
    if (pos > textLen || literalLen > textLen - pos) {
        return false;
    }
    for (usize i = 0; i < literalLen; ++i) {
        if (text[pos + i] != literal[i]) {
            return false;
        }
    }
    return true;
}

inline int base64Value(char c) noexcept {
    if (c >= 'A' && c <= 'Z') {
        return static_cast<int>(c - 'A');
    }
    if (c >= 'a' && c <= 'z') {
        return static_cast<int>(c - 'a') + 26;
    }
    if (c >= '0' && c <= '9') {
        return static_cast<int>(c - '0') + 52;
    }
    if (c == '+') {
        return 62;
    }
    if (c == '/') {
        return 63;
    }
    return -1;
}

struct derReader {
    const u8* data = nullptr;
    usize length = 0;
    usize offset = 0;
    usize depth = 0;

    bool empty() const noexcept { return offset >= length; }
    usize remaining() const noexcept { return length - offset; }
    u8 peekTag() const noexcept {
        return offset < length ? data[offset] : static_cast<u8>(0);
    }

    bool readAny(u8* tag, const u8** content, usize* contentLen,
                 const u8** full = nullptr, usize* fullLen = nullptr) noexcept {
        if (tag == nullptr || content == nullptr || contentLen == nullptr) {
            return false;
        }
        if (offset >= length) {
            return false;
        }
        const usize start = offset;
        const u8 headerTag = data[offset];
        if ((headerTag & 0x1Fu) == 0x1Fu) {
            return false;
        }
        if (length - offset < 2) {
            return false;
        }
        usize pos = offset + 1;
        const u8 first = data[pos++];
        usize len = 0;
        if ((first & 0x80u) == 0) {
            len = static_cast<usize>(first);
        } else {
            const usize count = static_cast<usize>(first & 0x7Fu);
            if (count == 0 || count > 4) {
                return false;
            }
            if (length - pos < count) {
                return false;
            }
            if (data[pos] == 0) {
                return false;
            }
            for (usize i = 0; i < count; ++i) {
                if (len > (static_cast<usize>(-1) >> 8)) {
                    return false;
                }
                len = (len << 8) | static_cast<usize>(data[pos + i]);
            }
            if (len < 128u) {
                return false;
            }
            pos += count;
        }
        if (len > length - pos) {
            return false;
        }
        *tag = headerTag;
        *content = data + pos;
        *contentLen = len;
        if (full != nullptr) {
            *full = data + start;
        }
        if (fullLen != nullptr) {
            *fullLen = (pos + len) - start;
        }
        offset = pos + len;
        return true;
    }

    bool readElement(u8 expectedTag, const u8** content, usize* contentLen,
                     const u8** full = nullptr,
                     usize* fullLen = nullptr) noexcept {
        if (content == nullptr || contentLen == nullptr) {
            return false;
        }
        u8 gotTag = 0;
        const u8* value = nullptr;
        usize valueLen = 0;
        const u8* fullPtr = nullptr;
        usize fullSize = 0;
        if (!readAny(&gotTag, &value, &valueLen, &fullPtr, &fullSize)) {
            return false;
        }
        if (gotTag != expectedTag) {
            return false;
        }
        *content = value;
        *contentLen = valueLen;
        if (full != nullptr) {
            *full = fullPtr;
        }
        if (fullLen != nullptr) {
            *fullLen = fullSize;
        }
        return true;
    }

    bool readConstructed(u8 expectedTag, derReader* inner,
                         const u8** full = nullptr,
                         usize* fullLen = nullptr) noexcept {
        if (inner == nullptr || (expectedTag & 0x20u) == 0) {
            return false;
        }
        const u8* value = nullptr;
        usize valueLen = 0;
        const u8* fullPtr = nullptr;
        usize fullSize = 0;
        if (!readElement(expectedTag, &value, &valueLen, &fullPtr, &fullSize)) {
            return false;
        }
        if (depth >= kMaxDerDepth) {
            return false;
        }
        inner->data = value;
        inner->length = valueLen;
        inner->offset = 0;
        inner->depth = depth + 1;
        if (full != nullptr) {
            *full = fullPtr;
        }
        if (fullLen != nullptr) {
            *fullLen = fullSize;
        }
        return true;
    }
};

inline bool oidEquals(const u8* oid, usize oidLen, const u8* expected,
                      usize expectedLen) noexcept {
    if (oid == nullptr || oidLen != expectedLen) {
        return false;
    }
    u8 diff = 0;
    for (usize i = 0; i < oidLen; ++i) {
        diff = static_cast<u8>(diff | (oid[i] ^ expected[i]));
    }
    return diff == 0;
}

inline constexpr u8 kEd25519Oid[] = {0x2B, 0x65, 0x70};
inline constexpr u8 kSanOid[] = {0x55, 0x1D, 0x11};
inline constexpr u8 kBasicConstraintsOid[] = {0x55, 0x1D, 0x13};
inline constexpr u8 kKeyUsageOid[] = {0x55, 0x1D, 0x0F};
inline constexpr u8 kEkuOid[] = {0x55, 0x1D, 0x25};
inline constexpr u8 kEkuServerAuthOid[] = {
    0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x01};
inline constexpr u8 kEkuClientAuthOid[] = {
    0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x02};
inline constexpr u8 kEkuAnyOid[] = {0x55, 0x1D, 0x25, 0x00};
inline constexpr u8 kCommonNameOid[] = {0x55, 0x04, 0x03};

inline bool parseOid(derReader& reader, const u8** oid,
                     usize* oidLen) noexcept {
    const u8* value = nullptr;
    usize valueLen = 0;
    if (!reader.readElement(0x06, &value, &valueLen)) {
        return false;
    }
    if (valueLen == 0) {
        return false;
    }
    if (oid != nullptr) {
        *oid = value;
    }
    if (oidLen != nullptr) {
        *oidLen = valueLen;
    }
    return true;
}

inline bool parseAlgorithmIdentifier(derReader& reader,
                                     const u8* expectedOid,
                                     usize expectedOidLen,
                                     bool* isExpected) noexcept {
    derReader algorithm;
    if (!reader.readConstructed(0x30, &algorithm)) {
        return false;
    }
    const u8* oid = nullptr;
    usize oidLen = 0;
    if (!parseOid(algorithm, &oid, &oidLen)) {
        return false;
    }
    const bool expected = oidEquals(oid, oidLen, expectedOid, expectedOidLen);
    if (expected && !algorithm.empty()) {
        return false;
    }
    if (!algorithm.empty()) {
        u8 extraTag = 0;
        const u8* extra = nullptr;
        usize extraLen = 0;
        if (!algorithm.readAny(&extraTag, &extra, &extraLen)) {
            return false;
        }
        if (!algorithm.empty()) {
            return false;
        }
    }
    if (isExpected != nullptr) {
        *isExpected = expected;
    }
    return true;
}

inline bool parseBitString(derReader& reader, const u8** bits,
                           usize* bitsLen, u8* unusedOut = nullptr) noexcept {
    const u8* value = nullptr;
    usize valueLen = 0;
    if (!reader.readElement(0x03, &value, &valueLen)) {
        return false;
    }
    if (valueLen == 0) {
        return false;
    }
    const u8 unused = value[0];
    if (unused > 7u) {
        return false;
    }
    if (unused != 0) {
        if (valueLen == 1) {
            return false;
        }
        const u8 mask = static_cast<u8>((1u << unused) - 1u);
        if ((value[valueLen - 1] & mask) != 0) {
            return false;
        }
    }
    if (bits != nullptr) {
        *bits = value + 1;
    }
    if (bitsLen != nullptr) {
        *bitsLen = valueLen - 1;
    }
    if (unusedOut != nullptr) {
        *unusedOut = unused;
    }
    return true;
}

inline bool parseDecimal(const u8* text, usize length, int* out) noexcept {
    if (text == nullptr || out == nullptr || length == 0) {
        return false;
    }
    int value = 0;
    for (usize i = 0; i < length; ++i) {
        const u8 c = text[i];
        if (c < static_cast<u8>('0') || c > static_cast<u8>('9')) {
            return false;
        }
        value = value * 10 + static_cast<int>(c - static_cast<u8>('0'));
    }
    *out = value;
    return true;
}

inline bool parseTwoDigits(const u8* text, int* out) noexcept {
    return parseDecimal(text, 2, out);
}

inline bool isLeapYear(int64_t year) noexcept {
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

inline int monthDays(int64_t year, int month) noexcept {
    static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30,
                                      31, 31, 30, 31, 30, 31};
    if (month == 2 && isLeapYear(year)) {
        return 29;
    }
    return kDays[month - 1];
}

inline int64_t daysFromCivil(int64_t year, int month, int day) noexcept {
    int64_t y = year;
    if (month <= 2) {
        y -= 1;
    }
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned mp =
        month > 2 ? static_cast<unsigned>(month - 3)
                  : static_cast<unsigned>(month + 9);
    const unsigned doy =
        (153u * mp + 2u) / 5u + static_cast<unsigned>(day) - 1u;
    const unsigned doe =
        yoe * 365u + yoe / 4u - yoe / 100u + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

inline bool buildUnixTime(int64_t year, int month, int day, int hour,
                          int minute, int second, int64_t* out) noexcept {
    if (year < 0 || year > 9999) {
        return false;
    }
    if (month < 1 || month > 12) {
        return false;
    }
    if (day < 1 || day > monthDays(year, month)) {
        return false;
    }
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59 ||
        second < 0 || second > 59) {
        return false;
    }
    const int64_t days = daysFromCivil(year, month, day);
    *out = days * 86400 + static_cast<int64_t>(hour) * 3600 +
           static_cast<int64_t>(minute) * 60 + static_cast<int64_t>(second);
    return true;
}

inline bool parseTime(derReader& reader, int64_t* out) noexcept {
    u8 tag = 0;
    const u8* value = nullptr;
    usize valueLen = 0;
    if (!reader.readAny(&tag, &value, &valueLen)) {
        return false;
    }
    if (tag == 0x17) {
        if (valueLen != 13 || value[12] != static_cast<u8>('Z')) {
            return false;
        }
        int year2 = 0;
        int month = 0;
        int day = 0;
        int hour = 0;
        int minute = 0;
        int second = 0;
        if (!parseTwoDigits(value, &year2) ||
            !parseTwoDigits(value + 2, &month) ||
            !parseTwoDigits(value + 4, &day) ||
            !parseTwoDigits(value + 6, &hour) ||
            !parseTwoDigits(value + 8, &minute) ||
            !parseTwoDigits(value + 10, &second)) {
            return false;
        }
        const int64_t year = year2 >= 50 ? static_cast<int64_t>(1900 + year2)
                                         : static_cast<int64_t>(2000 + year2);
        return buildUnixTime(year, month, day, hour, minute, second, out);
    }
    if (tag == 0x18) {
        if (valueLen != 15 || value[14] != static_cast<u8>('Z')) {
            return false;
        }
        int year = 0;
        int month = 0;
        int day = 0;
        int hour = 0;
        int minute = 0;
        int second = 0;
        if (!parseDecimal(value, 4, &year) ||
            !parseTwoDigits(value + 4, &month) ||
            !parseTwoDigits(value + 6, &day) ||
            !parseTwoDigits(value + 8, &hour) ||
            !parseTwoDigits(value + 10, &minute) ||
            !parseTwoDigits(value + 12, &second)) {
            return false;
        }
        return buildUnixTime(static_cast<int64_t>(year), month, day, hour,
                             minute, second, out);
    }
    return false;
}

inline bool parseValidity(derReader& reader, int64_t* notBefore,
                          int64_t* notAfter) noexcept {
    if (notBefore == nullptr || notAfter == nullptr) {
        return false;
    }
    derReader sequence;
    if (!reader.readConstructed(0x30, &sequence)) {
        return false;
    }
    int64_t start = 0;
    int64_t end = 0;
    if (!parseTime(sequence, &start) || !parseTime(sequence, &end)) {
        return false;
    }
    if (!sequence.empty()) {
        return false;
    }
    *notBefore = start;
    *notAfter = end;
    return true;
}

inline bool parseName(derReader& reader, bool captureCn, char* cn,
                      usize cnCap, usize* cnLen, bool* hasCn) noexcept {
    derReader name;
    if (!reader.readConstructed(0x30, &name)) {
        return false;
    }
    while (!name.empty()) {
        derReader set;
        if (!name.readConstructed(0x31, &set)) {
            return false;
        }
        if (set.empty()) {
            return false;
        }
        while (!set.empty()) {
            derReader atv;
            if (!set.readConstructed(0x30, &atv)) {
                return false;
            }
            const u8* oid = nullptr;
            usize oidLen = 0;
            if (!parseOid(atv, &oid, &oidLen)) {
                return false;
            }
            u8 valueTag = 0;
            const u8* value = nullptr;
            usize valueLen = 0;
            if (!atv.readAny(&valueTag, &value, &valueLen)) {
                return false;
            }
            if (!atv.empty()) {
                return false;
            }
            if (captureCn && !(*hasCn) &&
                oidEquals(oid, oidLen, kCommonNameOid,
                          sizeof(kCommonNameOid)) &&
                (valueTag == 0x0C || valueTag == 0x13 ||
                 valueTag == 0x16) &&
                valueLen > 0 && valueLen <= cnCap) {
                for (usize i = 0; i < valueLen; ++i) {
                    cn[i] = static_cast<char>(value[i]);
                }
                cn[valueLen] = '\0';
                *cnLen = valueLen;
                *hasCn = true;
            }
        }
    }
    return true;
}

inline bool parseSubjectPublicKeyInfo(derReader& reader, bool* isEd25519,
                                      u8 publicKey[32]) noexcept {
    derReader spki;
    if (!reader.readConstructed(0x30, &spki)) {
        return false;
    }
    bool algorithmEd25519 = false;
    if (!parseAlgorithmIdentifier(spki, kEd25519Oid, sizeof(kEd25519Oid),
                                  &algorithmEd25519)) {
        return false;
    }
    const u8* bits = nullptr;
    usize bitsLen = 0;
    u8 unused = 0;
    if (!parseBitString(spki, &bits, &bitsLen, &unused)) {
        return false;
    }
    if (!spki.empty()) {
        return false;
    }
    if (algorithmEd25519) {
        if (unused != 0 || bitsLen != 32) {
            return false;
        }
        for (usize i = 0; i < 32; ++i) {
            publicKey[i] = bits[i];
        }
    } else {
        for (usize i = 0; i < 32; ++i) {
            publicKey[i] = 0;
        }
    }
    if (isEd25519 != nullptr) {
        *isEd25519 = algorithmEd25519;
    }
    return true;
}

inline bool validSanSequence(const u8* content, usize length,
                             usize parentDepth) noexcept {
    derReader reader;
    reader.data = content;
    reader.length = length;
    reader.offset = 0;
    reader.depth = parentDepth;
    derReader names;
    if (!reader.readConstructed(0x30, &names)) {
        return false;
    }
    if (!reader.empty()) {
        return false;
    }
    while (!names.empty()) {
        u8 tag = 0;
        const u8* value = nullptr;
        usize valueLen = 0;
        if (!names.readAny(&tag, &value, &valueLen)) {
            return false;
        }
    }
    return true;
}

inline bool parseBasicConstraintsExtension(const u8* data, usize length,
                                           usize parentDepth,
                                           x509Certificate& cert) noexcept {
    if (cert.hasBasicConstraints || data == nullptr || length == 0) {
        return false;
    }
    derReader outer;
    outer.data = data;
    outer.length = length;
    outer.offset = 0;
    outer.depth = parentDepth;
    derReader inner;
    if (!outer.readConstructed(0x30, &inner) || !outer.empty()) {
        return false;
    }
    bool isCa = false;
    bool hasPathLen = false;
    u32 pathLen = 0;
    if (!inner.empty() && inner.peekTag() == 0x01) {
        const u8* booleanValue = nullptr;
        usize booleanLen = 0;
        if (!inner.readElement(0x01, &booleanValue, &booleanLen) ||
            booleanLen != 1 ||
            (booleanValue[0] != 0x00u && booleanValue[0] != 0xFFu)) {
            return false;
        }
        isCa = booleanValue[0] == 0xFFu;
    }
    if (!inner.empty() && inner.peekTag() == 0x02) {
        const u8* integerValue = nullptr;
        usize integerLen = 0;
        if (!inner.readElement(0x02, &integerValue, &integerLen) ||
            integerLen == 0 || integerLen > 4u) {
            return false;
        }
        if ((integerValue[0] & 0x80u) != 0) {
            return false;
        }
        if (integerLen > 1u && integerValue[0] == 0x00u &&
            (integerValue[1] & 0x80u) == 0) {
            return false;
        }
        u32 parsed = 0;
        for (usize i = 0; i < integerLen; ++i) {
            parsed = (parsed << 8) | static_cast<u32>(integerValue[i]);
        }
        hasPathLen = true;
        pathLen = parsed;
    }
    if (!inner.empty() || (hasPathLen && !isCa)) {
        return false;
    }
    cert.hasBasicConstraints = true;
    cert.isCa = isCa;
    cert.hasPathLenConstraint = hasPathLen;
    cert.pathLenConstraint = pathLen;
    return true;
}

inline bool parseKeyUsageExtension(const u8* data, usize length,
                                   usize parentDepth,
                                   x509Certificate& cert) noexcept {
    if (cert.hasKeyUsage || data == nullptr || length == 0) {
        return false;
    }
    derReader reader;
    reader.data = data;
    reader.length = length;
    reader.offset = 0;
    reader.depth = parentDepth;
    const u8* bits = nullptr;
    usize bitsLength = 0;
    if (!parseBitString(reader, &bits, &bitsLength) || !reader.empty()) {
        return false;
    }
    auto bitSet = [bits, bitsLength](usize bit) noexcept -> bool {
        const usize byteIndex = bit >> 3u;
        if (byteIndex >= bitsLength || bits == nullptr) {
            return false;
        }
        const u8 mask = static_cast<u8>(0x80u >> (bit & 7u));
        return (bits[byteIndex] & mask) != 0;
    };
    cert.hasKeyUsage = true;
    cert.keyUsageDigitalSignature = bitSet(0u);
    cert.keyUsageKeyCertSign = bitSet(5u);
    cert.keyUsageCrlSign = bitSet(6u);
    return true;
}

inline bool parseExtendedKeyUsageExtension(const u8* data, usize length,
                                            usize parentDepth,
                                            x509Certificate& cert) noexcept {
    if (cert.hasEku || data == nullptr || length == 0) {
        return false;
    }
    derReader outer;
    outer.data = data;
    outer.length = length;
    outer.offset = 0;
    outer.depth = parentDepth;
    derReader purposes;
    if (!outer.readConstructed(0x30, &purposes) || !outer.empty()) {
        return false;
    }
    bool anyPurpose = false;
    while (!purposes.empty()) {
        const u8* oid = nullptr;
        usize oidLen = 0;
        if (!parseOid(purposes, &oid, &oidLen)) {
            return false;
        }
        anyPurpose = true;
        if (oidEquals(oid, oidLen, kEkuServerAuthOid,
                      sizeof(kEkuServerAuthOid))) {
            cert.ekuServerAuth = true;
        } else if (oidEquals(oid, oidLen, kEkuClientAuthOid,
                             sizeof(kEkuClientAuthOid))) {
            cert.ekuClientAuth = true;
        } else if (oidEquals(oid, oidLen, kEkuAnyOid,
                             sizeof(kEkuAnyOid))) {
            cert.ekuAny = true;
        }
    }
    if (!anyPurpose) {
        return false;
    }
    cert.hasEku = true;
    return true;
}

inline bool parseExtensions(derReader& sequence,
                            x509Certificate& cert) noexcept {
    while (!sequence.empty()) {
        derReader ext;
        if (!sequence.readConstructed(0x30, &ext)) {
            return false;
        }
        const u8* oid = nullptr;
        usize oidLen = 0;
        if (!parseOid(ext, &oid, &oidLen)) {
            return false;
        }
        if (!ext.empty() && ext.peekTag() == 0x01) {
            u8 booleanTag = 0;
            const u8* booleanValue = nullptr;
            usize booleanLen = 0;
            if (!ext.readAny(&booleanTag, &booleanValue, &booleanLen)) {
                return false;
            }
            if (booleanLen != 1 ||
                (booleanValue[0] != 0x00u && booleanValue[0] != 0xFFu)) {
                return false;
            }
        }
        const u8* octets = nullptr;
        usize octetsLen = 0;
        if (!ext.readElement(0x04, &octets, &octetsLen)) {
            return false;
        }
        if (!ext.empty()) {
            return false;
        }
        if (oidEquals(oid, oidLen, kSanOid, sizeof(kSanOid))) {
            if (cert.hasSan) {
                return false;
            }
            cert.hasSan = true;
            if (!validSanSequence(octets, octetsLen, ext.depth)) {
                return false;
            }
            if (octetsLen <= kMaxSanBytes) {
                for (usize i = 0; i < octetsLen; ++i) {
                    cert.sanDer[i] = octets[i];
                }
                cert.sanDerLen = octetsLen;
            } else {
                cert.sanDerLen = 0;
            }
        } else if (oidEquals(oid, oidLen, kBasicConstraintsOid,
                             sizeof(kBasicConstraintsOid))) {
            if (!parseBasicConstraintsExtension(octets, octetsLen,
                                                ext.depth, cert)) {
                return false;
            }
        } else if (oidEquals(oid, oidLen, kKeyUsageOid,
                             sizeof(kKeyUsageOid))) {
            if (!parseKeyUsageExtension(octets, octetsLen, ext.depth,
                                        cert)) {
                return false;
            }
        } else if (oidEquals(oid, oidLen, kEkuOid, sizeof(kEkuOid))) {
            if (!parseExtendedKeyUsageExtension(octets, octetsLen,
                                                ext.depth, cert)) {
                return false;
            }
        }
    }
    return true;
}

inline bool parseTbsCertificate(derReader& tbs,
                                x509Certificate& cert) noexcept {
    if (!tbs.empty() && tbs.peekTag() == 0xA0) {
        derReader versionWrap;
        if (!tbs.readConstructed(0xA0, &versionWrap)) {
            return false;
        }
        const u8* version = nullptr;
        usize versionLen = 0;
        if (!versionWrap.readElement(0x02, &version, &versionLen)) {
            return false;
        }
        if (versionLen != 1 || version[0] > 2u) {
            return false;
        }
        if (!versionWrap.empty()) {
            return false;
        }
    }
    const u8* serial = nullptr;
    usize serialLen = 0;
    if (!tbs.readElement(0x02, &serial, &serialLen)) {
        return false;
    }
    if (serialLen == 0) {
        return false;
    }
    bool innerSignatureEd25519 = false;
    if (!parseAlgorithmIdentifier(tbs, kEd25519Oid, sizeof(kEd25519Oid),
                                  &innerSignatureEd25519)) {
        return false;
    }
    cert.signatureEd25519 = innerSignatureEd25519;
    if (!parseName(tbs, false, nullptr, 0, nullptr, nullptr)) {
        return false;
    }
    if (!parseValidity(tbs, &cert.notBefore, &cert.notAfter)) {
        return false;
    }
    if (!parseName(tbs, true, cert.commonName, kMaxCommonNameBytes,
                   &cert.commonNameLen, &cert.hasCommonName)) {
        return false;
    }
    bool spkiEd25519 = false;
    if (!parseSubjectPublicKeyInfo(tbs, &spkiEd25519, cert.publicKey)) {
        return false;
    }
    cert.ed25519 = spkiEd25519;
    bool sawExtensions = false;
    while (!tbs.empty()) {
        const u8 tag = tbs.peekTag();
        if (tag == 0x81 || tag == 0x82) {
            u8 skippedTag = 0;
            const u8* skipped = nullptr;
            usize skippedLen = 0;
            if (!tbs.readAny(&skippedTag, &skipped, &skippedLen)) {
                return false;
            }
        } else if (tag == 0xA3) {
            if (sawExtensions) {
                return false;
            }
            sawExtensions = true;
            derReader wrap;
            if (!tbs.readConstructed(0xA3, &wrap)) {
                return false;
            }
            derReader extensionSequence;
            if (!wrap.readConstructed(0x30, &extensionSequence)) {
                return false;
            }
            if (!wrap.empty()) {
                return false;
            }
            if (!parseExtensions(extensionSequence, cert)) {
                return false;
            }
        } else {
            return false;
        }
    }
    return true;
}

inline bool asciiEqualNoCase(const char* left, usize leftLen,
                             const char* right, usize rightLen) noexcept {
    if (leftLen != rightLen) {
        return false;
    }
    for (usize i = 0; i < leftLen; ++i) {
        char a = left[i];
        char b = right[i];
        if (a >= 'A' && a <= 'Z') {
            a = static_cast<char>(a - 'A' + 'a');
        }
        if (b >= 'A' && b <= 'Z') {
            b = static_cast<char>(b - 'A' + 'a');
        }
        if (a != b) {
            return false;
        }
    }
    return true;
}

inline bool matchDnsPattern(const char* pattern, usize patternLen,
                            const char* host, usize hostLen) noexcept {
    if (patternLen == 0 || hostLen == 0) {
        return false;
    }
    for (usize i = 0; i < hostLen; ++i) {
        if (host[i] == '*') {
            return false;
        }
    }
    if (patternLen == hostLen &&
        asciiEqualNoCase(pattern, patternLen, host, hostLen)) {
        return true;
    }
    if (patternLen < 3 || pattern[0] != '*' || pattern[1] != '.') {
        return false;
    }
    const char* suffix = pattern + 2;
    const usize suffixLen = patternLen - 2;
    bool suffixHasDot = false;
    for (usize i = 0; i < suffixLen; ++i) {
        if (suffix[i] == '*') {
            return false;
        }
        if (suffix[i] == '.') {
            suffixHasDot = true;
        }
    }
    if (!suffixHasDot || suffix[0] == '.' || suffix[suffixLen - 1] == '.') {
        return false;
    }
    if (hostLen <= suffixLen + 1) {
        return false;
    }
    const usize dotPos = hostLen - suffixLen - 1;
    if (host[dotPos] != '.' || dotPos == 0) {
        return false;
    }
    for (usize i = 0; i < dotPos; ++i) {
        if (host[i] == '.' || host[i] == '*') {
            return false;
        }
    }
    return asciiEqualNoCase(suffix, suffixLen, host + dotPos + 1, suffixLen);
}

inline bool parseIpv4(const char* text, usize length, u8 out[4]) noexcept {
    if (text == nullptr || out == nullptr || length == 0) {
        return false;
    }
    usize pos = 0;
    for (usize part = 0; part < 4; ++part) {
        if (pos >= length) {
            return false;
        }
        unsigned value = 0;
        usize digits = 0;
        while (pos < length && text[pos] != '.') {
            const char c = text[pos];
            if (c < '0' || c > '9') {
                return false;
            }
            if (digits >= 3) {
                return false;
            }
            value = value * 10u + static_cast<unsigned>(c - '0');
            ++digits;
            ++pos;
        }
        if (digits == 0 || value > 255u) {
            return false;
        }
        out[part] = static_cast<u8>(value);
        if (part < 3) {
            if (pos >= length || text[pos] != '.') {
                return false;
            }
            ++pos;
        }
    }
    return pos == length;
}

inline int hexValue(char c) noexcept {
    if (c >= '0' && c <= '9') {
        return static_cast<int>(c - '0');
    }
    if (c >= 'a' && c <= 'f') {
        return static_cast<int>(c - 'a') + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return static_cast<int>(c - 'A') + 10;
    }
    return -1;
}

inline bool parseIpv6(const char* text, usize length, u8 out[16]) noexcept {
    if (text == nullptr || out == nullptr || length == 0 || length > 45) {
        return false;
    }
    u16 head[8] = {};
    u16 tail[8] = {};
    usize headCount = 0;
    usize tailCount = 0;
    bool compressed = false;
    usize pos = 0;
    if (length >= 2 && text[0] == ':' && text[1] == ':') {
        compressed = true;
        pos = 2;
        if (pos == length) {
            for (usize i = 0; i < 16; ++i) {
                out[i] = 0;
            }
            return true;
        }
    } else if (text[0] == ':') {
        return false;
    }
    while (pos < length) {
        const usize start = pos;
        while (pos < length && text[pos] != ':') {
            ++pos;
        }
        const usize tokenLen = pos - start;
        if (tokenLen == 0) {
            return false;
        }
        bool hasDot = false;
        for (usize i = 0; i < tokenLen; ++i) {
            if (text[start + i] == '.') {
                hasDot = true;
            }
        }
        if (hasDot) {
            if (pos != length) {
                return false;
            }
            u8 v4[4] = {};
            if (!parseIpv4(text + start, tokenLen, v4)) {
                return false;
            }
            if (!compressed) {
                if (headCount + 2 > 8) {
                    return false;
                }
                head[headCount++] =
                    static_cast<u16>((static_cast<u16>(v4[0]) << 8) |
                                     static_cast<u16>(v4[1]));
                head[headCount++] =
                    static_cast<u16>((static_cast<u16>(v4[2]) << 8) |
                                     static_cast<u16>(v4[3]));
            } else {
                if (tailCount + 2 > 8) {
                    return false;
                }
                tail[tailCount++] =
                    static_cast<u16>((static_cast<u16>(v4[0]) << 8) |
                                     static_cast<u16>(v4[1]));
                tail[tailCount++] =
                    static_cast<u16>((static_cast<u16>(v4[2]) << 8) |
                                     static_cast<u16>(v4[3]));
            }
            break;
        }
        if (tokenLen > 4) {
            return false;
        }
        u16 value = 0;
        for (usize i = 0; i < tokenLen; ++i) {
            const int digit = hexValue(text[start + i]);
            if (digit < 0) {
                return false;
            }
            value = static_cast<u16>((static_cast<unsigned>(value) << 4) |
                                     static_cast<unsigned>(digit));
        }
        if (!compressed) {
            if (headCount >= 8) {
                return false;
            }
            head[headCount++] = value;
        } else {
            if (tailCount >= 8) {
                return false;
            }
            tail[tailCount++] = value;
        }
        if (pos < length) {
            if (pos + 1 < length && text[pos + 1] == ':') {
                if (compressed) {
                    return false;
                }
                compressed = true;
                pos += 2;
                if (pos == length) {
                    break;
                }
            } else {
                ++pos;
                if (pos == length) {
                    return false;
                }
            }
        }
    }
    const usize total = headCount + tailCount;
    u16 groups[8] = {};
    if (compressed) {
        if (total > 7) {
            return false;
        }
        for (usize i = 0; i < headCount; ++i) {
            groups[i] = head[i];
        }
        for (usize i = 0; i < tailCount; ++i) {
            groups[7 - tailCount + 1 + i] = tail[i];
        }
    } else {
        if (total != 8) {
            return false;
        }
        for (usize i = 0; i < 8; ++i) {
            groups[i] = head[i];
        }
    }
    for (usize i = 0; i < 8; ++i) {
        out[i * 2] = static_cast<u8>(groups[i] >> 8);
        out[i * 2 + 1] = static_cast<u8>(groups[i] & 0xFFu);
    }
    return true;
}

inline bool parsePkcs8Ed25519(const u8* derData, usize derLength,
                              u8 seed[32]) noexcept {
    if (derData == nullptr || seed == nullptr || derLength == 0) {
        return false;
    }
    derReader outer;
    outer.data = derData;
    outer.length = derLength;
    outer.offset = 0;
    outer.depth = 0;
    derReader sequence;
    if (!outer.readConstructed(0x30, &sequence) || !outer.empty()) {
        return false;
    }
    const u8* version = nullptr;
    usize versionLen = 0;
    if (!sequence.readElement(0x02, &version, &versionLen)) {
        return false;
    }
    if (versionLen != 1 || (version[0] != 0u && version[0] != 1u)) {
        return false;
    }
    bool isEd25519 = false;
    if (!parseAlgorithmIdentifier(sequence, kEd25519Oid, sizeof(kEd25519Oid),
                                  &isEd25519) ||
        !isEd25519) {
        return false;
    }
    const u8* keyOctets = nullptr;
    usize keyOctetsLen = 0;
    if (!sequence.readElement(0x04, &keyOctets, &keyOctetsLen)) {
        return false;
    }
    while (!sequence.empty()) {
        const u8 tag = sequence.peekTag();
        if (tag == 0x80 || tag == 0xA0 || tag == 0x81) {
            u8 skippedTag = 0;
            const u8* skipped = nullptr;
            usize skippedLen = 0;
            if (!sequence.readAny(&skippedTag, &skipped, &skippedLen)) {
                return false;
            }
        } else {
            return false;
        }
    }
    if (keyOctetsLen == 32) {
        for (usize i = 0; i < 32; ++i) {
            seed[i] = keyOctets[i];
        }
        return true;
    }
    derReader inner;
    inner.data = keyOctets;
    inner.length = keyOctetsLen;
    inner.offset = 0;
    inner.depth = sequence.depth;
    const u8* innerSeed = nullptr;
    usize innerSeedLen = 0;
    if (!inner.readElement(0x04, &innerSeed, &innerSeedLen) ||
        !inner.empty()) {
        return false;
    }
    if (innerSeedLen != 32) {
        return false;
    }
    for (usize i = 0; i < 32; ++i) {
        seed[i] = innerSeed[i];
    }
    return true;
}

} // namespace detail

inline bool pemDecode(const char* text, usize textLen, const char* label,
                      u8* out, usize outCap, usize* outLen) noexcept {
    if (outLen != nullptr) {
        *outLen = 0;
    }
    if (text == nullptr || label == nullptr || out == nullptr) {
        return false;
    }
    const usize labelLen = detail::cstrLength(label);
    if (labelLen == 0 || labelLen > textLen) {
        return false;
    }
    usize payloadStart = 0;
    bool foundBegin = false;
    for (usize pos = 0; pos < textLen; ++pos) {
        if (textLen - pos < 11) {
            break;
        }
        if (!detail::matchLiteral(text, textLen, pos, "-----BEGIN ", 11)) {
            continue;
        }
        const usize labelPos = pos + 11;
        if (textLen - labelPos < labelLen) {
            continue;
        }
        if (!detail::matchLiteral(text, textLen, labelPos, label, labelLen)) {
            continue;
        }
        const usize afterLabel = labelPos + labelLen;
        if (textLen - afterLabel < 5) {
            continue;
        }
        if (!detail::matchLiteral(text, textLen, afterLabel, "-----", 5)) {
            continue;
        }
        payloadStart = afterLabel + 5;
        foundBegin = true;
        break;
    }
    if (!foundBegin) {
        return false;
    }
    usize endPos = 0;
    bool foundEnd = false;
    for (usize pos = payloadStart; pos < textLen; ++pos) {
        if (textLen - pos < 9) {
            break;
        }
        if (!detail::matchLiteral(text, textLen, pos, "-----END ", 9)) {
            continue;
        }
        const usize labelPos = pos + 9;
        if (textLen - labelPos < labelLen) {
            continue;
        }
        if (!detail::matchLiteral(text, textLen, labelPos, label, labelLen)) {
            continue;
        }
        const usize afterLabel = labelPos + labelLen;
        if (textLen - afterLabel < 5) {
            continue;
        }
        if (!detail::matchLiteral(text, textLen, afterLabel, "-----", 5)) {
            continue;
        }
        endPos = pos;
        foundEnd = true;
        break;
    }
    if (!foundEnd) {
        return false;
    }
    int values[4] = {0, 0, 0, 0};
    usize count = 0;
    usize outPos = 0;
    bool terminated = false;
    bool sawAny = false;
    bool padSeen = false;
    for (usize pos = payloadStart; pos < endPos; ++pos) {
        const char c = text[pos];
        if (detail::isPemSpace(c)) {
            continue;
        }
        sawAny = true;
        if (terminated) {
            return false;
        }
        int value = 0;
        if (c == '=') {
            if (count < 2) {
                return false;
            }
            value = 64;
            padSeen = true;
        } else {
            value = detail::base64Value(c);
            if (value < 0 || padSeen) {
                return false;
            }
        }
        values[count] = value;
        ++count;
        if (count == 4) {
            if (values[0] == 64 || values[1] == 64) {
                return false;
            }
            if (values[2] == 64) {
                if (values[3] != 64 || (values[1] & 0x0F) != 0) {
                    return false;
                }
                if (outCap - outPos < 1) {
                    return false;
                }
                const u32 triple =
                    (static_cast<u32>(values[0]) << 18) |
                    (static_cast<u32>(values[1]) << 12);
                out[outPos++] = static_cast<u8>(triple >> 16);
                terminated = true;
            } else if (values[3] == 64) {
                if ((values[2] & 0x03) != 0) {
                    return false;
                }
                if (outCap - outPos < 2) {
                    return false;
                }
                const u32 triple =
                    (static_cast<u32>(values[0]) << 18) |
                    (static_cast<u32>(values[1]) << 12) |
                    (static_cast<u32>(values[2]) << 6);
                out[outPos++] = static_cast<u8>(triple >> 16);
                out[outPos++] = static_cast<u8>(triple >> 8);
                terminated = true;
            } else {
                if (outCap - outPos < 3) {
                    return false;
                }
                const u32 triple =
                    (static_cast<u32>(values[0]) << 18) |
                    (static_cast<u32>(values[1]) << 12) |
                    (static_cast<u32>(values[2]) << 6) |
                    static_cast<u32>(values[3]);
                out[outPos++] = static_cast<u8>(triple >> 16);
                out[outPos++] = static_cast<u8>(triple >> 8);
                out[outPos++] = static_cast<u8>(triple);
            }
            count = 0;
            padSeen = false;
        }
    }
    if (!sawAny || count != 0) {
        return false;
    }
    if (outLen != nullptr) {
        *outLen = outPos;
    }
    return true;
}

inline void x509Certificate::reset() noexcept {
    der = nullptr;
    derLen = 0;
    tbs = nullptr;
    tbsLen = 0;
    signature = nullptr;
    signatureLen = 0;
    for (usize i = 0; i < 32; ++i) {
        publicKey[i] = 0;
    }
    ed25519 = false;
    notBefore = 0;
    notAfter = 0;
    hasSan = false;
    for (usize i = 0; i < kMaxSanBytes; ++i) {
        sanDer[i] = 0;
    }
    sanDerLen = 0;
    hasCommonName = false;
    for (usize i = 0; i <= kMaxCommonNameBytes; ++i) {
        commonName[i] = 0;
    }
    commonNameLen = 0;
    signatureEd25519 = false;
    hasBasicConstraints = false;
    isCa = false;
    hasPathLenConstraint = false;
    pathLenConstraint = 0;
    hasKeyUsage = false;
    keyUsageDigitalSignature = false;
    keyUsageKeyCertSign = false;
    keyUsageCrlSign = false;
    hasEku = false;
    ekuServerAuth = false;
    ekuClientAuth = false;
    ekuAny = false;
}

inline bool x509Certificate::parseDer(const u8* data,
                                      usize length) noexcept {
    reset();
    if (data == nullptr || length == 0) {
        return false;
    }
    detail::derReader outer;
    outer.data = data;
    outer.length = length;
    outer.offset = 0;
    outer.depth = 0;
    detail::derReader certificateSequence;
    if (!outer.readConstructed(0x30, &certificateSequence)) {
        return false;
    }
    if (!outer.empty()) {
        return false;
    }
    x509Certificate parsed;
    const u8* tbsFull = nullptr;
    usize tbsFullLen = 0;
    detail::derReader tbsReader;
    if (!certificateSequence.readConstructed(0x30, &tbsReader, &tbsFull,
                                             &tbsFullLen)) {
        return false;
    }
    if (!detail::parseTbsCertificate(tbsReader, parsed)) {
        return false;
    }
    if (!tbsReader.empty()) {
        return false;
    }
    parsed.tbs = tbsFull;
    parsed.tbsLen = tbsFullLen;
    bool outerSignatureEd25519 = false;
    if (!detail::parseAlgorithmIdentifier(certificateSequence, detail::kEd25519Oid,
                                          sizeof(detail::kEd25519Oid),
                                          &outerSignatureEd25519)) {
        return false;
    }
    if (outerSignatureEd25519 != parsed.signatureEd25519) {
        return false;
    }
    const u8* signatureBits = nullptr;
    usize signatureBitsLen = 0;
    u8 unused = 0;
    if (!detail::parseBitString(certificateSequence, &signatureBits,
                                &signatureBitsLen, &unused)) {
        return false;
    }
    if (outerSignatureEd25519 && unused != 0) {
        return false;
    }
    if (!certificateSequence.empty()) {
        return false;
    }
    parsed.signature = signatureBits;
    parsed.signatureLen = signatureBitsLen;
    parsed.der = data;
    parsed.derLen = length;
    parsed.signatureEd25519 = outerSignatureEd25519;
    *this = parsed;
    return true;
}

inline bool x509Certificate::parseDer(byteSpan span) noexcept {
    return parseDer(span.Data, span.Length);
}

inline bool x509Certificate::parsePem(const char* text, usize len,
                                      u8* scratch,
                                      usize scratchCap) noexcept {
    reset();
    if (scratch == nullptr || scratchCap == 0) {
        return false;
    }
    usize written = 0;
    if (!pemDecode(text, len, "CERTIFICATE", scratch, scratchCap, &written)) {
        return false;
    }
    return parseDer(scratch, written);
}

inline bool x509Certificate::isValidAt(int64_t unixSeconds) const noexcept {
    return notBefore <= unixSeconds && unixSeconds <= notAfter;
}

inline bool x509Certificate::verifySignature(
    const u8 issuerPublicKey[32]) const noexcept {
    if (!signatureEd25519 || issuerPublicKey == nullptr || tbs == nullptr) {
        return false;
    }
    if (signature == nullptr || signatureLen != 64) {
        return false;
    }
    return ed25519::verify(issuerPublicKey, tbs, tbsLen, signature);
}

inline bool x509Certificate::verifySelfSigned() const noexcept {
    if (!ed25519) {
        return false;
    }
    return verifySignature(publicKey);
}

inline bool x509Certificate::matchesHost(const char* host,
                                         usize hostLen) const noexcept {
    if (host == nullptr || hostLen == 0) {
        return false;
    }
    if (!hasSan) {
        if (!hasCommonName || commonNameLen == 0) {
            return false;
        }
        return detail::matchDnsPattern(commonName, commonNameLen, host,
                                       hostLen);
    }
    if (sanDerLen == 0) {
        return false;
    }
    u8 hostV4[4] = {};
    u8 hostV6[16] = {};
    const bool hostIsV4 = detail::parseIpv4(host, hostLen, hostV4);
    const bool hostIsV6 =
        !hostIsV4 && detail::parseIpv6(host, hostLen, hostV6);
    detail::derReader reader;
    reader.data = sanDer;
    reader.length = sanDerLen;
    reader.offset = 0;
    reader.depth = 0;
    detail::derReader names;
    if (!reader.readConstructed(0x30, &names) || !reader.empty()) {
        return false;
    }
    while (!names.empty()) {
        u8 tag = 0;
        const u8* value = nullptr;
        usize valueLen = 0;
        if (!names.readAny(&tag, &value, &valueLen)) {
            return false;
        }
        if (tag == 0x82) {
            if (detail::matchDnsPattern(
                    reinterpret_cast<const char*>(value), valueLen, host,
                    hostLen)) {
                return true;
            }
        } else if (tag == 0x87) {
            if (valueLen == 4 && hostIsV4) {
                u8 diff = 0;
                for (usize i = 0; i < 4; ++i) {
                    diff = static_cast<u8>(diff | (value[i] ^ hostV4[i]));
                }
                if (diff == 0) {
                    return true;
                }
            } else if (valueLen == 16 && hostIsV6) {
                u8 diff = 0;
                for (usize i = 0; i < 16; ++i) {
                    diff = static_cast<u8>(diff | (value[i] ^ hostV6[i]));
                }
                if (diff == 0) {
                    return true;
                }
            }
        }
    }
    return false;
}

inline bool loadCertificatePem(const char* text, usize len, u8* derOut,
                               usize derCap, usize* derLenOut) noexcept {
    return pemDecode(text, len, "CERTIFICATE", derOut, derCap, derLenOut);
}

inline bool loadPrivateKeyEd25519Pem(const char* text, usize len,
                                     u8 seed[32]) noexcept {
    if (text == nullptr || seed == nullptr) {
        return false;
    }
    u8 derData[kMaxPrivateKeyDerBytes];
    usize derLen = 0;
    bool ok = false;
    if (pemDecode(text, len, "PRIVATE KEY", derData, sizeof(derData),
                  &derLen)) {
        ok = detail::parsePkcs8Ed25519(derData, derLen, seed);
    }
    if (!ok && pemDecode(text, len, "ED25519 PRIVATE KEY", derData,
                         sizeof(derData), &derLen)) {
        if (derLen == 32) {
            for (usize i = 0; i < 32; ++i) {
                seed[i] = derData[i];
            }
            ok = true;
        } else {
            ok = detail::parsePkcs8Ed25519(derData, derLen, seed);
        }
    }
    ftl::sf::detail::CryptoSecureZero(derData, sizeof(derData));
    return ok;
}

} // namespace ftl::protocol::x509
