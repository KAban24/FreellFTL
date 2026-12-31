#pragma once

// X25519 (RFC 7748) Diffie-Hellman over Curve25519.
// Constant-time Montgomery ladder, no heap, no std/CRT.

#include "../types.hpp"
#include "../crypto/random.hpp"

namespace ftl::protocol::x25519 {

inline constexpr usize kKeySize = 32;
inline constexpr usize kSharedSize = 32;

namespace detail {

__extension__ typedef unsigned __int128 u128;

inline constexpr u64 kMask51 = (static_cast<u64>(1) << 51) - 1u;
inline constexpr u128 kMask51Wide = static_cast<u128>(kMask51);

struct fe {
    u64 limb[5];
};

inline fe feZero() noexcept {
    fe value{{0, 0, 0, 0, 0}};
    return value;
}

inline fe feOne() noexcept {
    fe value{{1, 0, 0, 0, 0}};
    return value;
}

inline u64 loadLE64(const u8* p) noexcept {
    return static_cast<u64>(p[0]) |
           (static_cast<u64>(p[1]) << 8) |
           (static_cast<u64>(p[2]) << 16) |
           (static_cast<u64>(p[3]) << 24) |
           (static_cast<u64>(p[4]) << 32) |
           (static_cast<u64>(p[5]) << 40) |
           (static_cast<u64>(p[6]) << 48) |
           (static_cast<u64>(p[7]) << 56);
}

inline void storeLE64(u8* p, u64 value) noexcept {
    p[0] = static_cast<u8>(value);
    p[1] = static_cast<u8>(value >> 8);
    p[2] = static_cast<u8>(value >> 16);
    p[3] = static_cast<u8>(value >> 24);
    p[4] = static_cast<u8>(value >> 32);
    p[5] = static_cast<u8>(value >> 40);
    p[6] = static_cast<u8>(value >> 48);
    p[7] = static_cast<u8>(value >> 56);
}

inline void feNormalize(fe& h) noexcept {
    u128 carry = 0;
    for (usize i = 0; i < 5; ++i) {
        const u128 current = static_cast<u128>(h.limb[i]) + carry;
        h.limb[i] = static_cast<u64>(current & kMask51Wide);
        carry = current >> 51;
    }
    carry *= 19;
    for (int pass = 0; pass < 4; ++pass) {
        for (usize i = 0; i < 5; ++i) {
            const u128 current = static_cast<u128>(h.limb[i]) + carry;
            h.limb[i] = static_cast<u64>(current & kMask51Wide);
            carry = current >> 51;
        }
        carry *= 19;
    }
}

inline void feAdd(fe& out, const fe& a, const fe& b) noexcept {
    for (usize i = 0; i < 5; ++i) {
        out.limb[i] = a.limb[i] + b.limb[i];
    }
    feNormalize(out);
}

inline void feSub(fe& out, const fe& a, const fe& b) noexcept {
    const u64 twoP0 = (static_cast<u64>(1) << 52) - 38u;
    const u64 twoPn = (static_cast<u64>(1) << 52) - 2u;
    out.limb[0] = a.limb[0] + twoP0 - b.limb[0];
    for (usize i = 1; i < 5; ++i) {
        out.limb[i] = a.limb[i] + twoPn - b.limb[i];
    }
    feNormalize(out);
}

inline void feMul(fe& out, const fe& a, const fe& b) noexcept {
    const u64 a0 = a.limb[0];
    const u64 a1 = a.limb[1];
    const u64 a2 = a.limb[2];
    const u64 a3 = a.limb[3];
    const u64 a4 = a.limb[4];
    const u64 b0 = b.limb[0];
    const u64 b1 = b.limb[1];
    const u64 b2 = b.limb[2];
    const u64 b3 = b.limb[3];
    const u64 b4 = b.limb[4];
    const u64 b1_19 = b1 * 19u;
    const u64 b2_19 = b2 * 19u;
    const u64 b3_19 = b3 * 19u;
    const u64 b4_19 = b4 * 19u;

    u128 t0 = static_cast<u128>(a0) * static_cast<u128>(b0) +
              static_cast<u128>(a1) * static_cast<u128>(b4_19) +
              static_cast<u128>(a2) * static_cast<u128>(b3_19) +
              static_cast<u128>(a3) * static_cast<u128>(b2_19) +
              static_cast<u128>(a4) * static_cast<u128>(b1_19);
    u128 t1 = static_cast<u128>(a0) * static_cast<u128>(b1) +
              static_cast<u128>(a1) * static_cast<u128>(b0) +
              static_cast<u128>(a2) * static_cast<u128>(b4_19) +
              static_cast<u128>(a3) * static_cast<u128>(b3_19) +
              static_cast<u128>(a4) * static_cast<u128>(b2_19);
    u128 t2 = static_cast<u128>(a0) * static_cast<u128>(b2) +
              static_cast<u128>(a1) * static_cast<u128>(b1) +
              static_cast<u128>(a2) * static_cast<u128>(b0) +
              static_cast<u128>(a3) * static_cast<u128>(b4_19) +
              static_cast<u128>(a4) * static_cast<u128>(b3_19);
    u128 t3 = static_cast<u128>(a0) * static_cast<u128>(b3) +
              static_cast<u128>(a1) * static_cast<u128>(b2) +
              static_cast<u128>(a2) * static_cast<u128>(b1) +
              static_cast<u128>(a3) * static_cast<u128>(b0) +
              static_cast<u128>(a4) * static_cast<u128>(b4_19);
    u128 t4 = static_cast<u128>(a0) * static_cast<u128>(b4) +
              static_cast<u128>(a1) * static_cast<u128>(b3) +
              static_cast<u128>(a2) * static_cast<u128>(b2) +
              static_cast<u128>(a3) * static_cast<u128>(b1) +
              static_cast<u128>(a4) * static_cast<u128>(b0);

    u128 carry = t0 >> 51;
    t0 &= kMask51Wide;
    t1 += carry;
    carry = t1 >> 51;
    t1 &= kMask51Wide;
    t2 += carry;
    carry = t2 >> 51;
    t2 &= kMask51Wide;
    t3 += carry;
    carry = t3 >> 51;
    t3 &= kMask51Wide;
    t4 += carry;
    carry = t4 >> 51;
    t4 &= kMask51Wide;
    t0 += carry * 19;
    carry = t0 >> 51;
    t0 &= kMask51Wide;
    t1 += carry;

    out.limb[0] = static_cast<u64>(t0);
    out.limb[1] = static_cast<u64>(t1);
    out.limb[2] = static_cast<u64>(t2);
    out.limb[3] = static_cast<u64>(t3);
    out.limb[4] = static_cast<u64>(t4);
    feNormalize(out);
}

inline void feSq(fe& out, const fe& a) noexcept {
    feMul(out, a, a);
}

inline void feInvert(fe& out, const fe& a) noexcept {
    fe result = feOne();
    for (int bit = 254; bit >= 0; --bit) {
        feSq(result, result);
        if (bit >= 5 || bit == 3 || bit == 1 || bit == 0) {
            feMul(result, result, a);
        }
    }
    out = result;
}

inline void fePow2523(fe& out, const fe& a) noexcept {
    fe result = feOne();
    for (int bit = 251; bit >= 0; --bit) {
        feSq(result, result);
        if (bit >= 2 || bit == 0) {
            feMul(result, result, a);
        }
    }
    out = result;
}

inline void feFromBytes(fe& out, const u8 bytes[32]) noexcept {
    const u64 w0 = loadLE64(bytes);
    const u64 w1 = loadLE64(bytes + 8);
    const u64 w2 = loadLE64(bytes + 16);
    const u64 w3 = loadLE64(bytes + 24);
    out.limb[0] = w0 & kMask51;
    out.limb[1] = ((w0 >> 51) | (w1 << 13)) & kMask51;
    out.limb[2] = ((w1 >> 38) | (w2 << 26)) & kMask51;
    out.limb[3] = ((w2 >> 25) | (w3 << 39)) & kMask51;
    out.limb[4] = (w3 >> 12) & kMask51;
}

inline void feToBytes(u8 out[32], const fe& a) noexcept {
    fe h = a;
    feNormalize(h);
    u64 h0 = h.limb[0];
    u64 h1 = h.limb[1];
    u64 h2 = h.limb[2];
    u64 h3 = h.limb[3];
    u64 h4 = h.limb[4];
    u64 q = (h0 + 19u) >> 51;
    q = (h1 + q) >> 51;
    q = (h2 + q) >> 51;
    q = (h3 + q) >> 51;
    q = (h4 + q) >> 51;
    h0 += 19u * q;
    u64 carry = h0 >> 51;
    h0 &= kMask51;
    h1 += carry;
    carry = h1 >> 51;
    h1 &= kMask51;
    h2 += carry;
    carry = h2 >> 51;
    h2 &= kMask51;
    h3 += carry;
    carry = h3 >> 51;
    h3 &= kMask51;
    h4 += carry;
    h4 &= kMask51;
    storeLE64(out, h0 | (h1 << 51));
    storeLE64(out + 8, (h1 >> 13) | (h2 << 38));
    storeLE64(out + 16, (h2 >> 26) | (h3 << 25));
    storeLE64(out + 24, (h3 >> 39) | (h4 << 12));
}

inline void feCswap(fe& a, fe& b, u64 swap) noexcept {
    const u64 mask = static_cast<u64>(0) - swap;
    for (usize i = 0; i < 5; ++i) {
        const u64 diff = mask & (a.limb[i] ^ b.limb[i]);
        a.limb[i] ^= diff;
        b.limb[i] ^= diff;
    }
}

inline void scalarmultRaw(u8 out[32], const u8 scalar[32],
                          const u8 point[32]) noexcept {
    u8 clamped[32];
    for (usize i = 0; i < 32; ++i) {
        clamped[i] = scalar[i];
    }
    clamped[0] = static_cast<u8>(clamped[0] & 248u);
    clamped[31] = static_cast<u8>(clamped[31] & 127u);
    clamped[31] = static_cast<u8>(clamped[31] | 64u);

    fe x1;
    feFromBytes(x1, point);
    fe x2 = feOne();
    fe z2 = feZero();
    fe x3 = x1;
    fe z3 = feOne();
    u64 swap = 0;

    for (int bit = 254; bit >= 0; --bit) {
        const usize byteIndex = static_cast<usize>(bit) >> 3;
        const unsigned bitIndex = static_cast<unsigned>(bit) & 7u;
        const u64 kt =
            (static_cast<u64>(clamped[byteIndex]) >> bitIndex) & 1u;
        swap ^= kt;
        feCswap(x2, x3, swap);
        feCswap(z2, z3, swap);
        swap = kt;

        fe a;
        fe aa;
        fe b;
        fe bb;
        fe e;
        fe c;
        fe d;
        fe da;
        fe cb;
        fe t0;
        fe t1;

        feAdd(a, x2, z2);
        feSq(aa, a);
        feSub(b, x2, z2);
        feSq(bb, b);
        feSub(e, aa, bb);
        feAdd(c, x3, z3);
        feSub(d, x3, z3);
        feMul(da, d, a);
        feMul(cb, c, b);
        feAdd(t0, da, cb);
        feSq(t1, t0);
        x3 = t1;
        feSub(t0, da, cb);
        feSq(t1, t0);
        feMul(z3, x1, t1);
        feMul(x2, aa, bb);
        fe a24{{121665, 0, 0, 0, 0}};
        feMul(t0, a24, e);
        feAdd(t1, aa, t0);
        feMul(z2, e, t1);
    }
    feCswap(x2, x3, swap);
    feCswap(z2, z3, swap);

    fe inverse;
    feInvert(inverse, z2);
    fe result;
    feMul(result, x2, inverse);
    feToBytes(out, result);

    ftl::sf::detail::CryptoSecureZero(clamped, sizeof(clamped));
}

inline bool allZero(const u8 bytes[32]) noexcept {
    u8 acc = 0;
    for (usize i = 0; i < 32; ++i) {
        acc = static_cast<u8>(acc | bytes[i]);
    }
    return acc == 0;
}

inline bool matchesLowOrder(const u8 masked[32],
                            const u8 entry[32]) noexcept {
    u8 diff = 0;
    for (usize i = 0; i < 32; ++i) {
        diff = static_cast<u8>(diff | (masked[i] ^ entry[i]));
    }
    return diff == 0;
}

} // namespace detail

inline bool publicFromSecret(const u8 secret[32], u8 publicKey[32]) noexcept {
    if (secret == nullptr || publicKey == nullptr) {
        return false;
    }
    u8 base[32] = {};
    base[0] = 9;
    detail::scalarmultRaw(publicKey, secret, base);
    return true;
}

inline bool generate(u8 secret[32], u8 publicKey[32]) noexcept {
    if (secret == nullptr || publicKey == nullptr) {
        return false;
    }
    if (!ftl::sf::SecureRandom::Fill(secret, 32)) {
        return false;
    }
    secret[0] = static_cast<u8>(secret[0] & 248u);
    secret[31] = static_cast<u8>(secret[31] & 127u);
    secret[31] = static_cast<u8>(secret[31] | 64u);
    if (!publicFromSecret(secret, publicKey)) {
        ftl::sf::detail::CryptoSecureZero(secret, 32);
        ftl::sf::detail::CryptoSecureZero(publicKey, 32);
        return false;
    }
    return true;
}

inline bool sharedSecret(const u8 secret[32], const u8 peerPublic[32],
                         u8 out[32]) noexcept {
    if (secret == nullptr || peerPublic == nullptr || out == nullptr) {
        return false;
    }
    u8 result[32];
    detail::scalarmultRaw(result, secret, peerPublic);
    const bool zero = detail::allZero(result);
    if (zero) {
        ftl::sf::detail::CryptoSecureZero(result, sizeof(result));
        ftl::sf::detail::CryptoSecureZero(out, 32);
        return false;
    }
    for (usize i = 0; i < 32; ++i) {
        out[i] = result[i];
    }
    ftl::sf::detail::CryptoSecureZero(result, sizeof(result));
    return true;
}

inline bool isValidPublic(const u8 publicKey[32]) noexcept {
    if (publicKey == nullptr) {
        return false;
    }
    u8 masked[32];
    for (usize i = 0; i < 32; ++i) {
        masked[i] = publicKey[i];
    }
    masked[31] = static_cast<u8>(masked[31] & 127u);

    static constexpr u8 kLowOrder[7][32] = {
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
         0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
         0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {0xe0, 0xeb, 0x7a, 0x7c, 0x3b, 0x41, 0xb8, 0xae,
         0x16, 0x56, 0xe3, 0xfa, 0xf1, 0x9f, 0xc4, 0x6a,
         0xda, 0x09, 0x8d, 0xeb, 0x9c, 0x32, 0xb1, 0xfd,
         0x86, 0x62, 0x05, 0x16, 0x5f, 0x49, 0xb8, 0x00},
        {0x5f, 0x9c, 0x95, 0xbc, 0xa3, 0x50, 0x8c, 0x24,
         0xb1, 0xd0, 0xb1, 0x55, 0x9c, 0x83, 0xef, 0x5b,
         0x04, 0x44, 0x5c, 0xc4, 0x58, 0x1c, 0x8e, 0x86,
         0xd8, 0x22, 0x4e, 0xdd, 0xd0, 0x9f, 0x11, 0x57},
        {0xec, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f},
        {0xed, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f},
        {0xee, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
         0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x7f}
    };
    for (usize i = 0; i < 7; ++i) {
        if (detail::matchesLowOrder(masked, kLowOrder[i])) {
            return false;
        }
    }
    return true;
}

} // namespace ftl::protocol::x25519
