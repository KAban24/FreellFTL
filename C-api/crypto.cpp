#include "crypto.h"

#include "../core/crypto.hpp"

namespace {

ftlStatus fromBool(bool ok) noexcept {
    return ok ? ftlStatusOk : ftlStatusCryptoError;
}

} // namespace

extern "C" {

ftlStatus ftlCryptoSha256(const void* data, size_t size, uint8_t outDigest[32]) {
    if (outDigest == nullptr || (data == nullptr && size != 0u)) {
        return ftlStatusInvalidArgument;
    }
    return fromBool(ftl::crypto::Sha256Digest(
        data, static_cast<ftl::usize>(size), outDigest));
}

ftlStatus ftlCryptoSha512(const void* data, size_t size, uint8_t outDigest[64]) {
    if (outDigest == nullptr || (data == nullptr && size != 0u)) {
        return ftlStatusInvalidArgument;
    }
    return fromBool(ftl::crypto::Sha512Digest(
        data, static_cast<ftl::usize>(size), outDigest));
}

ftlStatus ftlCryptoBlake3(const void* data, size_t size, uint8_t outDigest[32]) {
    if (outDigest == nullptr || (data == nullptr && size != 0u)) {
        return ftlStatusInvalidArgument;
    }
    return fromBool(ftl::crypto::Blake3Hash(
        data, static_cast<ftl::usize>(size), outDigest, 32u));
}

ftlStatus ftlCryptoRandom(void* out, size_t size) {
    if (out == nullptr && size != 0u) {
        return ftlStatusInvalidArgument;
    }
    if (size == 0u) {
        return ftlStatusOk;
    }
    return fromBool(ftl::crypto::SecureRandomFill(
        out, static_cast<ftl::usize>(size)));
}

int ftlCryptoConstantTimeEqual(const void* left, const void* right, size_t size) {
    if ((left == nullptr || right == nullptr) && size != 0u) {
        return 0;
    }
    return ftl::crypto::ConstantTimeEqual(
               left, right, static_cast<ftl::usize>(size))
               ? 1
               : 0;
}

ftlStatus ftlCryptoHexEncode(const uint8_t* data, size_t size, char* outText,
                             size_t outCapacity, size_t* outLength) {
    if (outLength == nullptr || (data == nullptr && size != 0u) ||
        (outText == nullptr && outCapacity != 0u)) {
        return ftlStatusInvalidArgument;
    }
    ftl::usize written = 0u;
    if (!ftl::crypto::HexEncode(data, static_cast<ftl::usize>(size), outText,
                                static_cast<ftl::usize>(outCapacity), &written,
                                false)) {
        return outCapacity < size * 2u ? ftlStatusBufferTooSmall
                                       : ftlStatusInvalidArgument;
    }
    *outLength = static_cast<size_t>(written);
    if (outText != nullptr && written < outCapacity) {
        outText[written] = '\0';
    }
    return ftlStatusOk;
}

ftlStatus ftlCryptoBase64Encode(const uint8_t* data, size_t size, char* outText,
                                size_t outCapacity, size_t* outLength) {
    if (outLength == nullptr || (data == nullptr && size != 0u) ||
        (outText == nullptr && outCapacity != 0u)) {
        return ftlStatusInvalidArgument;
    }
    ftl::usize written = 0u;
    if (!ftl::crypto::Base64Encode(data, static_cast<ftl::usize>(size), outText,
                                   static_cast<ftl::usize>(outCapacity), &written,
                                   false, true)) {
        return outCapacity < ((size + 2u) / 3u) * 4u ? ftlStatusBufferTooSmall
                                                     : ftlStatusInvalidArgument;
    }
    *outLength = static_cast<size_t>(written);
    if (outText != nullptr && written < outCapacity) {
        outText[written] = '\0';
    }
    return ftlStatusOk;
}

ftlStatus ftlCryptoAes256GcmSeal(const uint8_t key[32], const uint8_t nonce[12],
                                 const void* aad, size_t aadSize,
                                 const void* plaintext, size_t plaintextSize,
                                 uint8_t* outCiphertext, uint8_t outTag[16]) {
    if (key == nullptr || nonce == nullptr || outTag == nullptr ||
        (plaintext == nullptr && plaintextSize != 0u) ||
        (outCiphertext == nullptr && plaintextSize != 0u) ||
        (aad == nullptr && aadSize != 0u)) {
        return ftlStatusInvalidArgument;
    }
    ftl::crypto::Aes256Gcm aead;
    if (!aead.Init(key, 32u)) {
        return ftlStatusCryptoError;
    }
    const bool ok = aead.Seal(
        nonce, 12u, static_cast<const ftl::u8*>(aad),
        static_cast<ftl::usize>(aadSize),
        static_cast<const ftl::u8*>(plaintext),
        static_cast<ftl::usize>(plaintextSize), outCiphertext, outTag);
    aead.Zeroize();
    return fromBool(ok);
}

ftlStatus ftlCryptoAes256GcmOpen(const uint8_t key[32], const uint8_t nonce[12],
                                 const void* aad, size_t aadSize,
                                 const uint8_t* ciphertext, size_t ciphertextSize,
                                 const uint8_t tag[16], uint8_t* outPlaintext) {
    if (key == nullptr || nonce == nullptr || tag == nullptr ||
        (ciphertext == nullptr && ciphertextSize != 0u) ||
        (outPlaintext == nullptr && ciphertextSize != 0u) ||
        (aad == nullptr && aadSize != 0u)) {
        return ftlStatusInvalidArgument;
    }
    ftl::crypto::Aes256Gcm aead;
    if (!aead.Init(key, 32u)) {
        return ftlStatusCryptoError;
    }
    const bool ok = aead.Open(
        nonce, 12u, static_cast<const ftl::u8*>(aad),
        static_cast<ftl::usize>(aadSize), ciphertext,
        static_cast<ftl::usize>(ciphertextSize), tag, outPlaintext);
    aead.Zeroize();
    return fromBool(ok);
}

ftlStatus ftlCryptoChaCha20Poly1305Seal(const uint8_t key[32],
                                        const uint8_t nonce[12],
                                        const void* aad, size_t aadSize,
                                        const void* plaintext, size_t plaintextSize,
                                        uint8_t* outCiphertext, uint8_t outTag[16]) {
    if (key == nullptr || nonce == nullptr || outTag == nullptr ||
        (plaintext == nullptr && plaintextSize != 0u) ||
        (outCiphertext == nullptr && plaintextSize != 0u) ||
        (aad == nullptr && aadSize != 0u)) {
        return ftlStatusInvalidArgument;
    }
    return fromBool(ftl::crypto::ChaCha20Poly1305Seal(
        key, 32u, nonce, static_cast<const ftl::u8*>(aad),
        static_cast<ftl::usize>(aadSize),
        static_cast<const ftl::u8*>(plaintext),
        static_cast<ftl::usize>(plaintextSize), outCiphertext, outTag));
}

ftlStatus ftlCryptoChaCha20Poly1305Open(const uint8_t key[32],
                                        const uint8_t nonce[12],
                                        const void* aad, size_t aadSize,
                                        const uint8_t* ciphertext, size_t ciphertextSize,
                                        const uint8_t tag[16], uint8_t* outPlaintext) {
    if (key == nullptr || nonce == nullptr || tag == nullptr ||
        (ciphertext == nullptr && ciphertextSize != 0u) ||
        (outPlaintext == nullptr && ciphertextSize != 0u) ||
        (aad == nullptr && aadSize != 0u)) {
        return ftlStatusInvalidArgument;
    }
    return fromBool(ftl::crypto::ChaCha20Poly1305Open(
        key, 32u, nonce, static_cast<const ftl::u8*>(aad),
        static_cast<ftl::usize>(aadSize), ciphertext,
        static_cast<ftl::usize>(ciphertextSize), tag, outPlaintext));
}

} // extern "C"
