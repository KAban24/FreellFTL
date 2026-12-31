#pragma once

// QUIC v1 (RFC 9000/9001) packet protection primitives: varints, packet
// numbers, Initial/Handshake/1-RTT key derivation (TLS 1.3 HKDF-SHA256),
// AEAD (AES-128-GCM / ChaCha20-Poly1305) and header protection.
// Freestanding-safe, no std/CRT.

#include "../types.hpp"
#include "../core/vector.hpp"
#include "../core/string.hpp"
#include "../core/crypto.hpp"

namespace ftl::protocol::quic {

inline constexpr u32 quicVersion1 = 0x00000001u;
inline constexpr usize quicKeySizeAes128 = 16;
inline constexpr usize quicKeySizeChaCha20 = 32;
inline constexpr usize quicIvSize = 12;
inline constexpr usize quicTagSize = 16;
inline constexpr usize quicMaxCidSize = 20;
inline constexpr usize quicMaxVarIntSize = 8;

inline constexpr u8 quicInitialSalt[20] = {
    0x38, 0x76, 0x2c, 0xf7, 0xf5, 0x59, 0x34, 0xb3, 0x4d, 0x17,
    0x9a, 0xe6, 0xa4, 0xc8, 0x0c, 0xad, 0xcc, 0xbb, 0x7f, 0x0a};

enum class quicAead : u8 {
    aes128Gcm = 0,
    chacha20Poly1305 = 1
};

namespace detail {

inline void copyBytes(u8* out, const u8* in, usize length) noexcept {
    for (usize i = 0; i < length; ++i) {
        out[i] = in[i];
    }
}

inline void zeroBytes(u8* out, usize length) noexcept {
    for (usize i = 0; i < length; ++i) {
        out[i] = 0;
    }
}

inline bool constantTimeEqual(const u8* left, const u8* right,
                              usize length) noexcept {
    u8 diff = 0;
    for (usize i = 0; i < length; ++i) {
        diff = static_cast<u8>(diff | (left[i] ^ right[i]));
    }
    return diff == 0;
}

inline u16 loadBe16(const u8* data) noexcept {
    return static_cast<u16>((static_cast<u16>(data[0]) << 8) |
                            static_cast<u16>(data[1]));
}

inline u32 loadBe32(const u8* data) noexcept {
    return (static_cast<u32>(data[0]) << 24) |
           (static_cast<u32>(data[1]) << 16) |
           (static_cast<u32>(data[2]) << 8) |
           static_cast<u32>(data[3]);
}

inline void storeBe16(u8* out, u16 value) noexcept {
    out[0] = static_cast<u8>(value >> 8);
    out[1] = static_cast<u8>(value & 0xFFu);
}

inline void storeBe24(u8* out, u32 value) noexcept {
    out[0] = static_cast<u8>((value >> 16) & 0xFFu);
    out[1] = static_cast<u8>((value >> 8) & 0xFFu);
    out[2] = static_cast<u8>(value & 0xFFu);
}

inline void storeBe32(u8* out, u32 value) noexcept {
    out[0] = static_cast<u8>((value >> 24) & 0xFFu);
    out[1] = static_cast<u8>((value >> 16) & 0xFFu);
    out[2] = static_cast<u8>((value >> 8) & 0xFFu);
    out[3] = static_cast<u8>(value & 0xFFu);
}

} // namespace detail

inline usize varIntSize(u64 value) noexcept {
    if (value < (1ull << 6)) {
        return 1;
    }
    if (value < (1ull << 14)) {
        return 2;
    }
    if (value < (1ull << 30)) {
        return 4;
    }
    return 8;
}

inline bool writeVarInt(u8* out, usize capacity, u64 value,
                        usize* written = nullptr) noexcept {
    if (written != nullptr) {
        *written = 0;
    }
    if (out == nullptr) {
        return false;
    }
    const usize size = varIntSize(value);
    if (capacity < size) {
        return false;
    }
    if (size == 1) {
        out[0] = static_cast<u8>(value);
    } else if (size == 2) {
        out[0] = static_cast<u8>(0x40u | ((value >> 8) & 0x3Fu));
        out[1] = static_cast<u8>(value & 0xFFu);
    } else if (size == 4) {
        out[0] = static_cast<u8>(0x80u | ((value >> 24) & 0x3Fu));
        out[1] = static_cast<u8>((value >> 16) & 0xFFu);
        out[2] = static_cast<u8>((value >> 8) & 0xFFu);
        out[3] = static_cast<u8>(value & 0xFFu);
    } else {
        out[0] = static_cast<u8>(0xC0u | ((value >> 56) & 0x3Fu));
        out[1] = static_cast<u8>((value >> 48) & 0xFFu);
        out[2] = static_cast<u8>((value >> 40) & 0xFFu);
        out[3] = static_cast<u8>((value >> 32) & 0xFFu);
        out[4] = static_cast<u8>((value >> 24) & 0xFFu);
        out[5] = static_cast<u8>((value >> 16) & 0xFFu);
        out[6] = static_cast<u8>((value >> 8) & 0xFFu);
        out[7] = static_cast<u8>(value & 0xFFu);
    }
    if (written != nullptr) {
        *written = size;
    }
    return true;
}

inline bool readVarInt(const u8* in, usize length, u64* value,
                       usize* consumed = nullptr) noexcept {
    if (consumed != nullptr) {
        *consumed = 0;
    }
    if (in == nullptr || value == nullptr || length == 0) {
        return false;
    }
    const u8 first = in[0];
    const usize size = static_cast<usize>(1u << (first >> 6));
    if (length < size) {
        return false;
    }
    u64 result = static_cast<u64>(first & 0x3Fu);
    for (usize i = 1; i < size; ++i) {
        result = (result << 8) | static_cast<u64>(in[i]);
    }
    *value = result;
    if (consumed != nullptr) {
        *consumed = size;
    }
    return true;
}

inline bool decodePacketNumber(u64 largestReceived, u64 truncated,
                               u8 pnLength, u64* out) noexcept {
    if (out == nullptr || pnLength == 0 || pnLength > 4) {
        return false;
    }
    const u64 pnWin = 1ull << (static_cast<u32>(pnLength) * 8u);
    const u64 pnHwin = pnWin / 2u;
    const u64 pnMask = pnWin - 1u;
    const u64 expected = largestReceived + 1u;
    u64 candidate = (expected & ~pnMask) | truncated;
    if (candidate + pnHwin <= expected &&
        candidate < (1ull << 62) - pnWin) {
        candidate += pnWin;
    } else if (candidate > expected + pnHwin && candidate >= pnWin) {
        candidate -= pnWin;
    }
    *out = candidate;
    return true;
}

inline u8 encodePacketNumber(u8* out, usize capacity, u64 packetNumber,
                             u64 largestAcked, bool hasLargestAcked,
                             bool* ok = nullptr) noexcept {
    if (ok != nullptr) {
        *ok = false;
    }
    if (out == nullptr) {
        return 0;
    }
    u64 range = packetNumber + 1u;
    if (hasLargestAcked && largestAcked <= packetNumber) {
        range = packetNumber - largestAcked;
    }
    u8 length = 4;
    if (range < (1ull << 7)) {
        length = 1;
    } else if (range < (1ull << 15)) {
        length = 2;
    } else if (range < (1ull << 23)) {
        length = 3;
    }
    if (capacity < static_cast<usize>(length)) {
        return 0;
    }
    if (length == 1) {
        out[0] = static_cast<u8>(packetNumber & 0xFFu);
    } else {
        for (usize i = 0; i < length; ++i) {
            const u32 shift = static_cast<u32>(8 * (length - 1 - i));
            out[i] = static_cast<u8>((packetNumber >> shift) & 0xFFu);
        }
    }
    if (ok != nullptr) {
        *ok = true;
    }
    return length;
}

namespace detail {

inline bool hkdfExtract(const u8* salt, usize saltLen, const u8* ikm,
                        usize ikmLen, u8 out[32]) noexcept {
    return ftl::crypto::HkdfSha256Extract(salt, saltLen, ikm, ikmLen, out);
}

inline bool hkdfExpand(const u8* prk, usize prkLen, const u8* info,
                       usize infoLen, u8* out, usize outLen) noexcept {
    return ftl::crypto::HkdfSha256Expand(prk, prkLen, info, infoLen, out,
                                         outLen);
}

inline bool hkdfExpandLabel(const u8* secret, usize secretLen,
                            const char* label, usize labelLength,
                            const u8* context, usize contextLength, u8* out,
                            usize outLength) noexcept {
    if (secret == nullptr || secretLen < 32 || label == nullptr ||
        out == nullptr || outLength == 0 || contextLength > 255) {
        return false;
    }
    if (labelLength > 200) {
        return false;
    }
    u8 info[256];
    usize pos = 0;
    info[pos++] = static_cast<u8>((outLength >> 8) & 0xFFu);
    info[pos++] = static_cast<u8>(outLength & 0xFFu);
    info[pos++] = static_cast<u8>(6u + labelLength);
    const char prefix[6] = {'t', 'l', 's', '1', '3', ' '};
    for (usize i = 0; i < 6; ++i) {
        info[pos++] = static_cast<u8>(prefix[i]);
    }
    for (usize i = 0; i < labelLength; ++i) {
        info[pos++] = static_cast<u8>(label[i]);
    }
    info[pos++] = static_cast<u8>(contextLength);
    for (usize i = 0; i < contextLength; ++i) {
        info[pos++] = context[i];
    }
    return hkdfExpand(secret, 32, info, pos, out, outLength);
}

inline bool deriveSecret(const u8* secret, usize secretLen,
                         const char* label, const u8* transcriptHash,
                         usize hashLen, u8 out[32]) noexcept {
    if (transcriptHash == nullptr || hashLen == 0) {
        return false;
    }
    usize labelLength = 0;
    while (label[labelLength] != '\0') {
        ++labelLength;
    }
    return hkdfExpandLabel(secret, secretLen, label, labelLength,
                           transcriptHash, hashLen, out, 32);
}

inline bool sha256Hash(const u8* data, usize length, u8 out[32]) noexcept {
    ftl::crypto::sha256 hash;
    if (!hash.Update(data, length)) {
        return false;
    }
    return hash.Final(out);
}

inline bool hmacSha256(const u8* key, usize keyLen, const u8* data,
                       usize dataLen, u8 out[32]) noexcept {
    return ftl::crypto::HmacSha256::Compute(key, keyLen, data, dataLen, out);
}

inline bool derivePacketKeySet(const u8* secret, usize secretLen,
                               quicAead algorithm,
                               u8* keyOut, u8* ivOut, u8* hpOut,
                               usize* keyLengthOut) noexcept {
    if (secret == nullptr || secretLen < 32 || keyOut == nullptr ||
        ivOut == nullptr || hpOut == nullptr) {
        return false;
    }
    const usize keyLen = algorithm == quicAead::chacha20Poly1305
                             ? quicKeySizeChaCha20
                             : quicKeySizeAes128;
    if (!hkdfExpandLabel(secret, secretLen, "quic key", 8, nullptr, 0, keyOut,
                         keyLen)) {
        return false;
    }
    if (!hkdfExpandLabel(secret, secretLen, "quic iv", 7, nullptr, 0, ivOut,
                         quicIvSize)) {
        return false;
    }
    if (!hkdfExpandLabel(secret, secretLen, "quic hp", 7, nullptr, 0, hpOut,
                         keyLen)) {
        return false;
    }
    if (keyLengthOut != nullptr) {
        *keyLengthOut = keyLen;
    }
    return true;
}

} // namespace detail

struct quicKeySet {
    quicAead aead = quicAead::aes128Gcm;
    u8 key[32] = {};
    u8 iv[12] = {};
    u8 hp[32] = {};
    usize keyLength = 16;
    bool ready = false;

    void clear() noexcept {
        detail::zeroBytes(key, sizeof(key));
        detail::zeroBytes(iv, sizeof(iv));
        detail::zeroBytes(hp, sizeof(hp));
        keyLength = 0;
        ready = false;
    }

    bool derive(const u8* secret, usize secretLen,
                quicAead algorithm = quicAead::aes128Gcm) noexcept {
        clear();
        aead = algorithm;
        if (!detail::derivePacketKeySet(secret, secretLen, algorithm, key, iv,
                                        hp, &keyLength)) {
            clear();
            return false;
        }
        ready = true;
        return true;
    }
};

struct quicInitialSecrets {
    u8 initialSecret[32] = {};
    u8 clientSecret[32] = {};
    u8 serverSecret[32] = {};
    bool ready = false;
};

inline bool deriveInitialSecrets(const u8* dcid, usize dcidLength,
                                 quicInitialSecrets* secrets) noexcept {
    if (dcid == nullptr || dcidLength == 0 ||
        dcidLength > quicMaxCidSize || secrets == nullptr) {
        return false;
    }
    u8 initial[32];
    if (!detail::hkdfExtract(quicInitialSalt, sizeof(quicInitialSalt), dcid,
                             dcidLength, initial)) {
        return false;
    }
    u8 clientSecret[32];
    u8 serverSecret[32];
    bool ok =
        detail::hkdfExpandLabel(initial, 32, "client in", 9, nullptr, 0,
                                clientSecret, 32) &&
        detail::hkdfExpandLabel(initial, 32, "server in", 9, nullptr, 0,
                                serverSecret, 32);
    if (ok) {
        detail::copyBytes(secrets->initialSecret, initial, 32);
        detail::copyBytes(secrets->clientSecret, clientSecret, 32);
        detail::copyBytes(secrets->serverSecret, serverSecret, 32);
        secrets->ready = true;
    } else {
        secrets->ready = false;
    }
    detail::zeroBytes(initial, sizeof(initial));
    detail::zeroBytes(clientSecret, sizeof(clientSecret));
    detail::zeroBytes(serverSecret, sizeof(serverSecret));
    return ok;
}

inline bool deriveInitialKeySets(const u8* dcid, usize dcidLength,
                                 quicKeySet* clientKeys, quicKeySet* serverKeys,
                                 quicAead algorithm = quicAead::aes128Gcm) noexcept {
    quicInitialSecrets secrets;
    if (!deriveInitialSecrets(dcid, dcidLength, &secrets) ||
        clientKeys == nullptr || serverKeys == nullptr) {
        return false;
    }
    const bool ok = clientKeys->derive(secrets.clientSecret, 32, algorithm) &&
                    serverKeys->derive(secrets.serverSecret, 32, algorithm);
    detail::zeroBytes(secrets.initialSecret, sizeof(secrets.initialSecret));
    detail::zeroBytes(secrets.clientSecret, sizeof(secrets.clientSecret));
    detail::zeroBytes(secrets.serverSecret, sizeof(secrets.serverSecret));
    return ok;
}

struct quicTlsSecrets {
    u8 earlySecret[32] = {};
    u8 handshakeSecret[32] = {};
    u8 clientHandshakeSecret[32] = {};
    u8 serverHandshakeSecret[32] = {};
    u8 masterSecret[32] = {};
    u8 clientAppSecret[32] = {};
    u8 serverAppSecret[32] = {};
    bool handshakeReady = false;
    bool applicationReady = false;

    void clear() noexcept {
        detail::zeroBytes(earlySecret, sizeof(earlySecret));
        detail::zeroBytes(handshakeSecret, sizeof(handshakeSecret));
        detail::zeroBytes(clientHandshakeSecret, sizeof(clientHandshakeSecret));
        detail::zeroBytes(serverHandshakeSecret, sizeof(serverHandshakeSecret));
        detail::zeroBytes(masterSecret, sizeof(masterSecret));
        detail::zeroBytes(clientAppSecret, sizeof(clientAppSecret));
        detail::zeroBytes(serverAppSecret, sizeof(serverAppSecret));
        handshakeReady = false;
        applicationReady = false;
    }
};

inline bool deriveTlsHandshakeSecrets(const u8* sharedSecret,
                                      usize sharedSecretLength,
                                      const u8* transcriptHash,
                                      usize transcriptHashLength,
                                      quicTlsSecrets* secrets) noexcept {
    if (sharedSecret == nullptr || sharedSecretLength == 0 ||
        transcriptHash == nullptr || transcriptHashLength != 32 ||
        secrets == nullptr) {
        return false;
    }
    u8 zeros[32] = {};
    u8 emptyHash[32];
    if (!detail::sha256Hash(nullptr, 0, emptyHash)) {
        return false;
    }
    u8 early[32];
    if (!detail::hkdfExtract(nullptr, 0, zeros, sizeof(zeros), early)) {
        return false;
    }
    u8 derivedEarly[32];
    if (!detail::deriveSecret(early, 32, "derived", emptyHash, 32,
                              derivedEarly)) {
        detail::zeroBytes(early, sizeof(early));
        return false;
    }
    u8 handshake[32];
    if (!detail::hkdfExtract(derivedEarly, 32, sharedSecret,
                             sharedSecretLength, handshake)) {
        detail::zeroBytes(early, sizeof(early));
        detail::zeroBytes(derivedEarly, sizeof(derivedEarly));
        return false;
    }
    u8 clientHs[32];
    u8 serverHs[32];
    bool ok =
        detail::deriveSecret(handshake, 32, "c hs traffic", transcriptHash,
                             transcriptHashLength, clientHs) &&
        detail::deriveSecret(handshake, 32, "s hs traffic", transcriptHash,
                             transcriptHashLength, serverHs);
    if (!ok) {
        detail::zeroBytes(early, sizeof(early));
        detail::zeroBytes(derivedEarly, sizeof(derivedEarly));
        detail::zeroBytes(handshake, sizeof(handshake));
        return false;
    }
    u8 derivedHs[32];
    if (!detail::deriveSecret(handshake, 32, "derived", emptyHash, 32,
                              derivedHs)) {
        detail::zeroBytes(early, sizeof(early));
        detail::zeroBytes(derivedEarly, sizeof(derivedEarly));
        detail::zeroBytes(handshake, sizeof(handshake));
        detail::zeroBytes(clientHs, sizeof(clientHs));
        detail::zeroBytes(serverHs, sizeof(serverHs));
        return false;
    }
    u8 master[32];
    if (!detail::hkdfExtract(derivedHs, 32, zeros, sizeof(zeros), master)) {
        detail::zeroBytes(early, sizeof(early));
        detail::zeroBytes(derivedEarly, sizeof(derivedEarly));
        detail::zeroBytes(handshake, sizeof(handshake));
        detail::zeroBytes(clientHs, sizeof(clientHs));
        detail::zeroBytes(serverHs, sizeof(serverHs));
        detail::zeroBytes(derivedHs, sizeof(derivedHs));
        return false;
    }
    secrets->clear();
    detail::copyBytes(secrets->earlySecret, early, 32);
    detail::copyBytes(secrets->handshakeSecret, handshake, 32);
    detail::copyBytes(secrets->clientHandshakeSecret, clientHs, 32);
    detail::copyBytes(secrets->serverHandshakeSecret, serverHs, 32);
    detail::copyBytes(secrets->masterSecret, master, 32);
    secrets->handshakeReady = true;
    detail::zeroBytes(early, sizeof(early));
    detail::zeroBytes(derivedEarly, sizeof(derivedEarly));
    detail::zeroBytes(handshake, sizeof(handshake));
    detail::zeroBytes(clientHs, sizeof(clientHs));
    detail::zeroBytes(serverHs, sizeof(serverHs));
    detail::zeroBytes(derivedHs, sizeof(derivedHs));
    detail::zeroBytes(master, sizeof(master));
    return true;
}

inline bool deriveTlsApplicationSecrets(const u8* transcriptHash,
                                        usize transcriptHashLength,
                                        quicTlsSecrets* secrets) noexcept {
    if (transcriptHash == nullptr || transcriptHashLength != 32 ||
        secrets == nullptr || !secrets->handshakeReady) {
        return false;
    }
    u8 clientApp[32];
    u8 serverApp[32];
    bool ok =
        detail::deriveSecret(secrets->masterSecret, 32, "c ap traffic",
                             transcriptHash, transcriptHashLength, clientApp) &&
        detail::deriveSecret(secrets->masterSecret, 32, "s ap traffic",
                             transcriptHash, transcriptHashLength, serverApp);
    if (ok) {
        detail::copyBytes(secrets->clientAppSecret, clientApp, 32);
        detail::copyBytes(secrets->serverAppSecret, serverApp, 32);
        secrets->applicationReady = true;
    }
    detail::zeroBytes(clientApp, sizeof(clientApp));
    detail::zeroBytes(serverApp, sizeof(serverApp));
    return ok;
}

inline bool deriveFinishedVerifyData(const u8* trafficSecret,
                                     const u8* transcriptHash,
                                     usize transcriptHashLength,
                                     u8 out[32]) noexcept {
    if (trafficSecret == nullptr || transcriptHash == nullptr ||
        out == nullptr) {
        return false;
    }
    u8 finishedKey[32];
    if (!detail::hkdfExpandLabel(trafficSecret, 32, "finished", 8, nullptr, 0,
                                 finishedKey, 32)) {
        return false;
    }
    const bool ok = detail::hmacSha256(finishedKey, 32, transcriptHash,
                                       transcriptHashLength, out);
    detail::zeroBytes(finishedKey, sizeof(finishedKey));
    return ok;
}

inline void makeNonce(const u8 iv[12], u64 packetNumber,
                      u8 nonce[12]) noexcept {
    detail::copyBytes(nonce, iv, 12);
    for (usize i = 0; i < 8; ++i) {
        const u8 value = static_cast<u8>((packetNumber >> (i * 8u)) & 0xFFu);
        nonce[11 - i] = static_cast<u8>(nonce[11 - i] ^ value);
    }
}

inline bool aeadSeal(const quicKeySet& keys, const u8 nonce[12],
                     const u8* aad, usize aadLength, const u8* plaintext,
                     usize plaintextLength, u8* ciphertext,
                     u8 tag[16]) noexcept {
    if (!keys.ready || nonce == nullptr || tag == nullptr) {
        return false;
    }
    if (aadLength != 0 && aad == nullptr) {
        return false;
    }
    if (plaintextLength != 0 &&
        (plaintext == nullptr || ciphertext == nullptr)) {
        return false;
    }
    u8 dummy[1] = {};
    const u8* pt = plaintextLength == 0 ? dummy : plaintext;
    u8* ct = plaintextLength == 0 ? dummy : ciphertext;
    if (keys.aead == quicAead::chacha20Poly1305) {
        ftl::crypto::chacha20Poly1305 aead;
        if (!aead.Init(keys.key, 32)) {
            return false;
        }
        return aead.Seal(nonce, aad, aadLength, pt, plaintextLength, ct, tag);
    }
    ftl::crypto::aes128Gcm aead;
    if (!aead.Init(keys.key, 16)) {
        return false;
    }
    return aead.Seal(nonce, 12, aad, aadLength, pt, plaintextLength, ct, tag);
}

inline bool aeadOpen(const quicKeySet& keys, const u8 nonce[12],
                     const u8* aad, usize aadLength, const u8* ciphertext,
                     usize ciphertextLength, const u8 tag[16],
                     u8* plaintext) noexcept {
    if (!keys.ready || nonce == nullptr || tag == nullptr) {
        return false;
    }
    if (aadLength != 0 && aad == nullptr) {
        return false;
    }
    if (ciphertextLength != 0 &&
        (ciphertext == nullptr || plaintext == nullptr)) {
        return false;
    }
    u8 dummy[1] = {};
    const u8* ct = ciphertextLength == 0 ? dummy : ciphertext;
    u8* pt = ciphertextLength == 0 ? dummy : plaintext;
    if (keys.aead == quicAead::chacha20Poly1305) {
        ftl::crypto::chacha20Poly1305 aead;
        if (!aead.Init(keys.key, 32)) {
            return false;
        }
        return aead.Open(nonce, aad, aadLength, ct, ciphertextLength, tag, pt);
    }
    ftl::crypto::aes128Gcm aead;
    if (!aead.Init(keys.key, 16)) {
        return false;
    }
    return aead.Open(nonce, 12, aad, aadLength, ct, ciphertextLength, tag, pt);
}

inline bool headerProtectionMask(const quicKeySet& keys,
                                 const u8 sample[16], u8 mask[5]) noexcept {
    if (!keys.ready || sample == nullptr || mask == nullptr) {
        return false;
    }
    if (keys.aead == quicAead::chacha20Poly1305) {
        u32 counter = 0;
        for (usize i = 0; i < 4; ++i) {
            counter |= static_cast<u32>(sample[i]) << (i * 8u);
        }
        u8 block[64];
        if (!ftl::crypto::ChaCha20Block(keys.hp, counter, sample + 4, block)) {
            return false;
        }
        for (usize i = 0; i < 5; ++i) {
            mask[i] = block[i];
        }
        detail::zeroBytes(block, sizeof(block));
        return true;
    }
    ftl::crypto::aes128 aes;
    if (!aes.Init(keys.hp, 16)) {
        return false;
    }
    u8 block[16];
    if (!aes.EncryptBlock(sample, block)) {
        return false;
    }
    for (usize i = 0; i < 5; ++i) {
        mask[i] = block[i];
    }
    detail::zeroBytes(block, sizeof(block));
    return true;
}

inline bool applyHeaderProtection(const quicKeySet& keys, u8* packet,
                                  usize packetLength, usize pnOffset,
                                  usize pnLength, bool longHeader) noexcept {
    if (packet == nullptr || pnLength == 0 || pnLength > 4 ||
        pnOffset + 4 + 16 > packetLength) {
        return false;
    }
    u8 mask[5];
    if (!headerProtectionMask(keys, packet + pnOffset + 4, mask)) {
        return false;
    }
    packet[0] = static_cast<u8>(
        packet[0] ^ (mask[0] & static_cast<u8>(longHeader ? 0x0Fu : 0x1Fu)));
    for (usize i = 0; i < pnLength; ++i) {
        packet[pnOffset + i] = static_cast<u8>(packet[pnOffset + i] ^
                                                mask[1 + i]);
    }
    return true;
}

inline bool removeHeaderProtection(const quicKeySet& keys, u8* packet,
                                   usize packetLength, usize pnOffset,
                                   bool longHeader,
                                   usize* pnLengthOut) noexcept {
    if (packet == nullptr || pnOffset >= packetLength ||
        pnOffset + 4 + 16 > packetLength) {
        return false;
    }
    u8 mask[5];
    if (!headerProtectionMask(keys, packet + pnOffset + 4, mask)) {
        return false;
    }
    packet[0] = static_cast<u8>(
        packet[0] ^ (mask[0] & static_cast<u8>(longHeader ? 0x0Fu : 0x1Fu)));
    const usize pnLength =
        static_cast<usize>(packet[0] & 0x03u) + 1u;
    if (pnLengthOut != nullptr) {
        *pnLengthOut = pnLength;
    }
    for (usize i = 0; i < pnLength; ++i) {
        if (pnOffset + i >= packetLength) {
            return false;
        }
        packet[pnOffset + i] = static_cast<u8>(packet[pnOffset + i] ^
                                                mask[1 + i]);
    }
    return true;
}

struct quicWriter {
    u8* data = nullptr;
    usize capacity = 0;
    usize pos = 0;
    bool ok = true;

    quicWriter() noexcept = default;
    quicWriter(u8* buffer, usize cap) noexcept
        : data(buffer), capacity(cap), pos(0), ok(buffer != nullptr) {}

    void reset() noexcept {
        pos = 0;
        ok = data != nullptr;
    }

    [[nodiscard]] usize remaining() const noexcept {
        return pos <= capacity ? capacity - pos : 0;
    }

    bool writeU8(u8 value) noexcept {
        if (!ok || pos >= capacity) {
            ok = false;
            return false;
        }
        data[pos++] = value;
        return true;
    }

    bool writeBytes(const u8* bytes, usize length) noexcept {
        if (!ok || (length != 0 && bytes == nullptr) ||
            length > remaining()) {
            ok = false;
            return false;
        }
        detail::copyBytes(data + pos, bytes, length);
        pos += length;
        return true;
    }

    bool writeU16(u16 value) noexcept {
        if (!ok || remaining() < 2) {
            ok = false;
            return false;
        }
        detail::storeBe16(data + pos, value);
        pos += 2;
        return true;
    }

    bool writeU24(u32 value) noexcept {
        if (!ok || remaining() < 3) {
            ok = false;
            return false;
        }
        detail::storeBe24(data + pos, value);
        pos += 3;
        return true;
    }

    bool writeU32(u32 value) noexcept {
        if (!ok || remaining() < 4) {
            ok = false;
            return false;
        }
        detail::storeBe32(data + pos, value);
        pos += 4;
        return true;
    }

    bool writeVarInt(u64 value) noexcept {
        usize written = 0;
        if (!ok || !quic::writeVarInt(data + pos, remaining(), value,
                                      &written)) {
            ok = false;
            return false;
        }
        pos += written;
        return true;
    }

    bool writePadding(usize count) noexcept {
        if (!ok || count > remaining()) {
            ok = false;
            return false;
        }
        for (usize i = 0; i < count; ++i) {
            data[pos++] = 0;
        }
        return true;
    }
};

} // namespace ftl::protocol::quic
