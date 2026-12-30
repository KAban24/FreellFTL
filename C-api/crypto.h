#ifndef FTL_C_CRYPTO_H
#define FTL_C_CRYPTO_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

ftlStatus ftlCryptoSha256(const void* data, size_t size, uint8_t outDigest[32]);
ftlStatus ftlCryptoSha512(const void* data, size_t size, uint8_t outDigest[64]);
ftlStatus ftlCryptoBlake3(const void* data, size_t size, uint8_t outDigest[32]);
ftlStatus ftlCryptoRandom(void* out, size_t size);
int ftlCryptoConstantTimeEqual(const void* left, const void* right, size_t size);
ftlStatus ftlCryptoHexEncode(const uint8_t* data, size_t size, char* outText,
                             size_t outCapacity, size_t* outLength);
ftlStatus ftlCryptoBase64Encode(const uint8_t* data, size_t size, char* outText,
                                size_t outCapacity, size_t* outLength);
ftlStatus ftlCryptoAes256GcmSeal(const uint8_t key[32], const uint8_t nonce[12],
                                 const void* aad, size_t aadSize,
                                 const void* plaintext, size_t plaintextSize,
                                 uint8_t* outCiphertext, uint8_t outTag[16]);
ftlStatus ftlCryptoAes256GcmOpen(const uint8_t key[32], const uint8_t nonce[12],
                                 const void* aad, size_t aadSize,
                                 const uint8_t* ciphertext, size_t ciphertextSize,
                                 const uint8_t tag[16], uint8_t* outPlaintext);
ftlStatus ftlCryptoChaCha20Poly1305Seal(const uint8_t key[32],
                                        const uint8_t nonce[12],
                                        const void* aad, size_t aadSize,
                                        const void* plaintext, size_t plaintextSize,
                                        uint8_t* outCiphertext, uint8_t outTag[16]);
ftlStatus ftlCryptoChaCha20Poly1305Open(const uint8_t key[32],
                                        const uint8_t nonce[12],
                                        const void* aad, size_t aadSize,
                                        const uint8_t* ciphertext, size_t ciphertextSize,
                                        const uint8_t tag[16], uint8_t* outPlaintext);

#ifdef __cplusplus
}
#endif

#endif
