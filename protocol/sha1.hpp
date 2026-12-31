#pragma once

// Streaming SHA-1 (RFC 3174) with hex and Base64 helpers.
// Freestanding-safe: only FTL base types and span are used.

#include "../types.hpp"
#include "../core/span.hpp"

namespace ftl::protocol {

namespace detail {

inline constexpr char sha1Base64Alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

} // namespace detail

class sha1 {
public:
    static constexpr usize digestSize = 20;
    static constexpr usize blockSize = 64;

    sha1() noexcept { init(); }

    void init() noexcept { reset(); }

    void reset() noexcept {
        state_[0] = 0x67452301u;
        state_[1] = 0xEFCDAB89u;
        state_[2] = 0x98BADCFEu;
        state_[3] = 0x10325476u;
        state_[4] = 0xC3D2E1F0u;
        totalBytes_ = 0;
        bufferLength_ = 0;
        for (usize i = 0; i < blockSize; ++i) {
            buffer_[i] = 0;
        }
    }

    void update(const void* data, usize length) noexcept {
        if (length == 0) {
            return;
        }
        const u8* bytes = static_cast<const u8*>(data);
        if (bytes == nullptr) {
            return;
        }
        totalBytes_ += static_cast<u64>(length);
        usize offset = 0;
        if (bufferLength_ >= blockSize) {
            bufferLength_ = 0;
        }
        if (bufferLength_ != 0) {
            const usize room = blockSize - bufferLength_;
            const usize take = length < room ? length : room;
            for (usize i = 0; i < take; ++i) {
                buffer_[bufferLength_ + i] = bytes[offset + i];
            }
            bufferLength_ += take;
            offset += take;
            if (bufferLength_ == blockSize) {
                processBlock(buffer_);
                bufferLength_ = 0;
            } else {
                return;
            }
        }
        while (offset + blockSize <= length) {
            processBlock(bytes + offset);
            offset += blockSize;
        }
        const usize remaining = length - offset;
        for (usize i = 0; i < remaining; ++i) {
            buffer_[i] = bytes[offset + i];
        }
        bufferLength_ = remaining;
    }

    void update(ftl::span<const u8> data) noexcept {
        update(static_cast<const void*>(data.data()), data.size());
    }

    template <typename viewType>
        requires requires(const viewType& view) {
            view.Data;
            view.Length;
        }
    void update(const viewType& view) noexcept {
        update(static_cast<const void*>(view.Data),
               static_cast<usize>(view.Length));
    }

    void final(u8 out[digestSize]) noexcept {
        const u64 bitLength = static_cast<u64>(totalBytes_ << 3);
        if (bufferLength_ >= blockSize) {
            bufferLength_ = 0;
        }
        if (bufferLength_ < 56u) {
            const usize padLength = 56u - bufferLength_;
            for (usize i = 0; i < padLength; ++i) {
                buffer_[bufferLength_ + i] = static_cast<u8>(i == 0 ? 0x80u : 0u);
            }
            bufferLength_ = 56u;
        } else {
            const usize firstLength = blockSize - bufferLength_;
            for (usize i = 0; i < firstLength; ++i) {
                buffer_[bufferLength_ + i] = static_cast<u8>(i == 0 ? 0x80u : 0u);
            }
            processBlock(buffer_);
            for (usize i = 0; i < 56u; ++i) {
                buffer_[i] = 0;
            }
            bufferLength_ = 56u;
        }
        buffer_[56] = static_cast<u8>(bitLength >> 56);
        buffer_[57] = static_cast<u8>(bitLength >> 48);
        buffer_[58] = static_cast<u8>(bitLength >> 40);
        buffer_[59] = static_cast<u8>(bitLength >> 32);
        buffer_[60] = static_cast<u8>(bitLength >> 24);
        buffer_[61] = static_cast<u8>(bitLength >> 16);
        buffer_[62] = static_cast<u8>(bitLength >> 8);
        buffer_[63] = static_cast<u8>(bitLength);
        processBlock(buffer_);
        bufferLength_ = 0;
        if (out != nullptr) {
            for (usize i = 0; i < 5; ++i) {
                out[i * 4] = static_cast<u8>(state_[i] >> 24);
                out[i * 4 + 1] = static_cast<u8>(state_[i] >> 16);
                out[i * 4 + 2] = static_cast<u8>(state_[i] >> 8);
                out[i * 4 + 3] = static_cast<u8>(state_[i]);
            }
        }
        totalBytes_ = 0;
        for (usize i = 0; i < 5; ++i) {
            state_[i] = 0;
        }
        for (usize i = 0; i < blockSize; ++i) {
            buffer_[i] = 0;
        }
    }

    static void hash(const void* data, usize length, u8 out[digestSize]) noexcept {
        sha1 hasher;
        hasher.update(data, length);
        hasher.final(out);
    }

    static void hash(ftl::span<const u8> data, u8 out[digestSize]) noexcept {
        hash(static_cast<const void*>(data.data()), data.size(), out);
    }

    template <typename viewType>
        requires requires(const viewType& view) {
            view.Data;
            view.Length;
        }
    static void hash(const viewType& view, u8 out[digestSize]) noexcept {
        hash(static_cast<const void*>(view.Data),
             static_cast<usize>(view.Length), out);
    }

    static void hex(const u8 digest[digestSize], char out[digestSize * 2 + 1]) noexcept {
        if (digest == nullptr || out == nullptr) {
            return;
        }
        for (usize i = 0; i < digestSize; ++i) {
            const u8 byte = digest[i];
            const u8 high = static_cast<u8>(byte >> 4);
            const u8 low = static_cast<u8>(byte & 0x0Fu);
            out[i * 2] = static_cast<char>(
                high < 10u ? static_cast<u8>('0' + high)
                           : static_cast<u8>('a' + (high - 10u)));
            out[i * 2 + 1] = static_cast<char>(
                low < 10u ? static_cast<u8>('0' + low)
                          : static_cast<u8>('a' + (low - 10u)));
        }
        out[digestSize * 2] = '\0';
    }

    static bool base64(const u8* data, usize length, char* out,
                       usize outCapacity,
                       usize* outLength = nullptr) noexcept {
        if (outLength != nullptr) {
            *outLength = 0;
        }
        if (data == nullptr && length != 0) {
            return false;
        }
        const usize groups = length / 3u;
        const usize remainder = length % 3u;
        if (groups > (static_cast<usize>(-1) - 4u) / 4u) {
            return false;
        }
        const usize encodedLength = groups * 4u + (remainder != 0 ? 4u : 0u);
        if (outCapacity < encodedLength) {
            return false;
        }
        if (encodedLength != 0 && out == nullptr) {
            return false;
        }
        const char* alphabet = detail::sha1Base64Alphabet;
        usize inPos = 0;
        usize outPos = 0;
        while (inPos + 3u <= length) {
            const u32 value =
                (static_cast<u32>(data[inPos]) << 16) |
                (static_cast<u32>(data[inPos + 1]) << 8) |
                static_cast<u32>(data[inPos + 2]);
            out[outPos] = alphabet[static_cast<usize>((value >> 18) & 0x3Fu)];
            out[outPos + 1] = alphabet[static_cast<usize>((value >> 12) & 0x3Fu)];
            out[outPos + 2] = alphabet[static_cast<usize>((value >> 6) & 0x3Fu)];
            out[outPos + 3] = alphabet[static_cast<usize>(value & 0x3Fu)];
            inPos += 3u;
            outPos += 4u;
        }
        if (remainder == 1u) {
            const u32 value = static_cast<u32>(data[inPos]) << 16;
            out[outPos] = alphabet[static_cast<usize>((value >> 18) & 0x3Fu)];
            out[outPos + 1] = alphabet[static_cast<usize>((value >> 12) & 0x3Fu)];
            out[outPos + 2] = '=';
            out[outPos + 3] = '=';
            outPos += 4u;
        } else if (remainder == 2u) {
            const u32 value =
                (static_cast<u32>(data[inPos]) << 16) |
                (static_cast<u32>(data[inPos + 1]) << 8);
            out[outPos] = alphabet[static_cast<usize>((value >> 18) & 0x3Fu)];
            out[outPos + 1] = alphabet[static_cast<usize>((value >> 12) & 0x3Fu)];
            out[outPos + 2] = alphabet[static_cast<usize>((value >> 6) & 0x3Fu)];
            out[outPos + 3] = '=';
            outPos += 4u;
        }
        if (outLength != nullptr) {
            *outLength = outPos;
        }
        return true;
    }

    static bool base64(const u8* data, usize length, char* out,
                       usize outCapacity) noexcept {
        return base64(data, length, out, outCapacity, nullptr);
    }

private:
    static u32 rotateLeft(u32 value, unsigned bits) noexcept {
        return static_cast<u32>((value << bits) | (value >> (32u - bits)));
    }

    void processBlock(const u8* block) noexcept {
        u32 w[80];
        for (usize i = 0; i < 16; ++i) {
            w[i] = (static_cast<u32>(block[i * 4]) << 24) |
                   (static_cast<u32>(block[i * 4 + 1]) << 16) |
                   (static_cast<u32>(block[i * 4 + 2]) << 8) |
                   static_cast<u32>(block[i * 4 + 3]);
        }
        for (usize i = 16; i < 80; ++i) {
            w[i] = rotateLeft(static_cast<u32>(
                                  w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16]),
                              1);
        }
        u32 a = state_[0];
        u32 b = state_[1];
        u32 c = state_[2];
        u32 d = state_[3];
        u32 e = state_[4];
        for (usize i = 0; i < 80; ++i) {
            u32 f = 0;
            u32 k = 0;
            if (i < 20) {
                f = static_cast<u32>((b & c) | ((~b) & d));
                k = 0x5A827999u;
            } else if (i < 40) {
                f = static_cast<u32>(b ^ c ^ d);
                k = 0x6ED9EBA1u;
            } else if (i < 60) {
                f = static_cast<u32>((b & c) | (b & d) | (c & d));
                k = 0x8F1BBCDCu;
            } else {
                f = static_cast<u32>(b ^ c ^ d);
                k = 0xCA62C1D6u;
            }
            const u32 temp = static_cast<u32>(
                rotateLeft(a, 5) + f + e + k + w[i]);
            e = d;
            d = c;
            c = rotateLeft(b, 30);
            b = a;
            a = temp;
        }
        state_[0] = static_cast<u32>(state_[0] + a);
        state_[1] = static_cast<u32>(state_[1] + b);
        state_[2] = static_cast<u32>(state_[2] + c);
        state_[3] = static_cast<u32>(state_[3] + d);
        state_[4] = static_cast<u32>(state_[4] + e);
    }

    u32 state_[5];
    u64 totalBytes_;
    u8 buffer_[blockSize];
    usize bufferLength_;
};

} // namespace ftl::protocol
