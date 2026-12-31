#pragma once

// Ed25519 (RFC 8032) signatures with SHA-512.
// No heap, no std/CRT, constant-time signing path.

#include "../types.hpp"
#include "../crypto/sha512.hpp"
#include "x25519.hpp"

namespace ftl::protocol::ed25519 {

inline constexpr usize kSeedSize = 32;
inline constexpr usize kPublicKeySize = 32;
inline constexpr usize kSignatureSize = 64;

namespace detail {

using x25519::detail::fe;
using x25519::detail::u128;

inline constexpr fe kD{{
    929955233495203ull, 466365720129213ull, 1662059464998953ull,
    2033849074728123ull, 1442794654840575ull}};
inline constexpr fe kTwoD{{
    1859910466990425ull, 932731440258426ull, 1072319116312658ull,
    1815898335770999ull, 633789495995903ull}};
inline constexpr fe kSqrtM1{{
    1718705420411056ull, 234908883556509ull, 2233514472574048ull,
    2117202627021982ull, 765476049583133ull}};
inline constexpr fe kBaseX{{
    1738742601995546ull, 1146398526822698ull, 2070867633025821ull,
    562264141797630ull, 587772402128613ull}};
inline constexpr fe kBaseY{{
    1801439850948184ull, 1351079888211148ull, 450359962737049ull,
    900719925474099ull, 1801439850948198ull}};
inline constexpr fe kBaseT{{
    1841354044333475ull, 16398895984059ull, 755974180946558ull,
    900171276175154ull, 1821297809914039ull}};

using x25519::detail::feAdd;
using x25519::detail::feSub;
using x25519::detail::feMul;
using x25519::detail::feSq;
using x25519::detail::feInvert;
using x25519::detail::fePow2523;
using x25519::detail::feToBytes;
using x25519::detail::feZero;
using x25519::detail::feOne;

inline void feNeg(fe& out, const fe& a) noexcept {
    const fe zero = feZero();
    feSub(out, zero, a);
}

inline bool feIsZero(const fe& a) noexcept {
    u8 bytes[32];
    feToBytes(bytes, a);
    u8 acc = 0;
    for (usize i = 0; i < 32; ++i) {
        acc = static_cast<u8>(acc | bytes[i]);
    }
    return acc == 0;
}

inline bool feEqual(const fe& a, const fe& b) noexcept {
    u8 left[32];
    u8 right[32];
    feToBytes(left, a);
    feToBytes(right, b);
    u8 diff = 0;
    for (usize i = 0; i < 32; ++i) {
        diff = static_cast<u8>(diff | (left[i] ^ right[i]));
    }
    return diff == 0;
}

inline bool feFromCanonical(fe& out, const u8 bytes[32], u8* sign) noexcept {
    x25519::detail::feFromBytes(out, bytes);
    u8 round[32];
    feToBytes(round, out);
    u8 diff = 0;
    for (usize i = 0; i < 32; ++i) {
        const u8 source = i == 31 ? static_cast<u8>(bytes[31] & 127u) : bytes[i];
        diff = static_cast<u8>(diff | (round[i] ^ source));
    }
    if (sign != nullptr) {
        *sign = static_cast<u8>((bytes[31] >> 7) & 1u);
    }
    return diff == 0;
}

struct point {
    fe x;
    fe y;
    fe z;
    fe t;
};

inline point pointIdentity() noexcept {
    point out;
    out.x = feZero();
    out.y = feOne();
    out.z = feOne();
    out.t = feZero();
    return out;
}

inline point pointBase() noexcept {
    point out;
    out.x = kBaseX;
    out.y = kBaseY;
    out.z = feOne();
    out.t = kBaseT;
    return out;
}

inline void pointAdd(point& out, const point& a, const point& b) noexcept {
    fe ymx1;
    fe ymx2;
    fe ypx1;
    fe ypx2;
    fe aTerm;
    fe bTerm;
    fe cTerm;
    fe dTerm;
    fe eTerm;
    fe fTerm;
    fe gTerm;
    fe hTerm;
    fe x3;
    fe y3;
    fe t3;
    fe z3;

    feSub(ymx1, a.y, a.x);
    feSub(ymx2, b.y, b.x);
    feMul(aTerm, ymx1, ymx2);
    feAdd(ypx1, a.y, a.x);
    feAdd(ypx2, b.y, b.x);
    feMul(bTerm, ypx1, ypx2);
    feMul(cTerm, a.t, b.t);
    feMul(cTerm, cTerm, kTwoD);
    feMul(dTerm, a.z, b.z);
    feAdd(dTerm, dTerm, dTerm);
    feSub(eTerm, bTerm, aTerm);
    feSub(fTerm, dTerm, cTerm);
    feAdd(gTerm, dTerm, cTerm);
    feAdd(hTerm, bTerm, aTerm);
    feMul(x3, eTerm, fTerm);
    feMul(y3, gTerm, hTerm);
    feMul(t3, eTerm, hTerm);
    feMul(z3, fTerm, gTerm);
    out.x = x3;
    out.y = y3;
    out.z = z3;
    out.t = t3;
}

inline void feSelect(fe& target, const fe& alternative, u64 mask) noexcept {
    for (usize i = 0; i < 5; ++i) {
        target.limb[i] =
            (alternative.limb[i] & mask) | (target.limb[i] & ~mask);
    }
}

inline void pointSelect(point& target, const point& alternative,
                        u64 condition) noexcept {
    const u64 mask = static_cast<u64>(0) - condition;
    feSelect(target.x, alternative.x, mask);
    feSelect(target.y, alternative.y, mask);
    feSelect(target.z, alternative.z, mask);
    feSelect(target.t, alternative.t, mask);
}

inline void pointScalarMul(point& out, const u8 scalar[32],
                           const point& base) noexcept {
    point result = pointIdentity();
    point addend = base;
    for (usize bit = 0; bit < 256; ++bit) {
        const u64 bitValue =
            (static_cast<u64>(scalar[bit >> 3]) >> (bit & 7u)) & 1u;
        point sum;
        pointAdd(sum, result, addend);
        pointSelect(result, sum, bitValue);
        point doubled;
        pointAdd(doubled, addend, addend);
        addend = doubled;
    }
    out = result;
}

inline bool pointIsIdentity(const point& p) noexcept {
    return feIsZero(p.x) && feEqual(p.y, p.z);
}

inline bool pointEqual(const point& a, const point& b) noexcept {
    fe lhs;
    fe rhs;
    feMul(lhs, a.x, b.z);
    feMul(rhs, b.x, a.z);
    if (!feEqual(lhs, rhs)) {
        return false;
    }
    feMul(lhs, a.y, b.z);
    feMul(rhs, b.y, a.z);
    return feEqual(lhs, rhs);
}

inline bool pointHasSmallOrder(const point& p) noexcept {
    point doubled;
    pointAdd(doubled, p, p);
    point quadrupled;
    pointAdd(quadrupled, doubled, doubled);
    point octupled;
    pointAdd(octupled, quadrupled, quadrupled);
    return pointIsIdentity(octupled);
}

inline void pointToBytes(u8 out[32], const point& p) noexcept {
    fe zInv;
    fe x;
    fe y;
    feInvert(zInv, p.z);
    feMul(x, p.x, zInv);
    feMul(y, p.y, zInv);
    feToBytes(out, y);
    u8 xBytes[32];
    feToBytes(xBytes, x);
    out[31] = static_cast<u8>(out[31] | static_cast<u8>((xBytes[0] & 1u) << 7));
}

inline bool pointFromBytes(point& out, const u8 bytes[32]) noexcept {
    u8 sign = 0;
    fe y;
    if (!feFromCanonical(y, bytes, &sign)) {
        return false;
    }
    fe y2;
    fe u;
    fe v;
    fe v3;
    fe v7;
    fe uv7;
    fe x;
    fe check;
    fe negU;
    feSq(y2, y);
    feSub(u, y2, feOne());
    feMul(v, kD, y2);
    feAdd(v, v, feOne());
    feSq(v3, v);
    feMul(v3, v3, v);
    feSq(v7, v3);
    feMul(v7, v7, v);
    feMul(uv7, u, v7);
    fePow2523(x, uv7);
    feMul(x, x, u);
    feMul(x, x, v3);
    feMul(check, v, x);
    feMul(check, check, x);
    if (!feEqual(check, u)) {
        feNeg(negU, u);
        if (!feEqual(check, negU)) {
            return false;
        }
        feMul(x, x, kSqrtM1);
    }
    if (feIsZero(x) && sign != 0) {
        return false;
    }
    u8 xBytes[32];
    feToBytes(xBytes, x);
    if ((xBytes[0] & 1u) != sign) {
        feNeg(x, x);
    }
    out.x = x;
    out.y = y;
    out.z = feOne();
    out.t = feZero();
    feMul(out.t, out.x, out.y);
    return true;
}

struct scalar {
    u64 limb[4];
};

inline constexpr u64 kL0 = 0x5812631a5cf5d3edull;
inline constexpr u64 kL1 = 0x14def9dea2f79cd6ull;
inline constexpr u64 kL2 = 0x0000000000000000ull;
inline constexpr u64 kL3 = 0x1000000000000000ull;

inline scalar scalarZero() noexcept {
    scalar value{{0, 0, 0, 0}};
    return value;
}

inline void scalarLoad(scalar& out, const u8 bytes[32]) noexcept {
    out.limb[0] = x25519::detail::loadLE64(bytes);
    out.limb[1] = x25519::detail::loadLE64(bytes + 8);
    out.limb[2] = x25519::detail::loadLE64(bytes + 16);
    out.limb[3] = x25519::detail::loadLE64(bytes + 24);
}

inline void scalarStore(u8 bytes[32], const scalar& in) noexcept {
    x25519::detail::storeLE64(bytes, in.limb[0]);
    x25519::detail::storeLE64(bytes + 8, in.limb[1]);
    x25519::detail::storeLE64(bytes +16, in.limb[2]);
    x25519::detail::storeLE64(bytes + 24, in.limb[3]);
}

inline u64 scalarSubL(scalar& out, const scalar& in) noexcept {
    u64 borrow = 0;
    for (usize i = 0; i < 4; ++i) {
        u64 left = 0;
        if (i == 0) {
            left = kL0;
        } else if (i == 1) {
            left = kL1;
        } else if (i == 2) {
            left = kL2;
        } else {
            left = kL3;
        }
        const u64 a = in.limb[i];
        const u64 t = a - left;
        const u64 b1 = static_cast<u64>(a < left);
        const u64 d = t - borrow;
        const u64 b2 = static_cast<u64>(t < borrow);
        out.limb[i] = d;
        borrow = b1 | b2;
    }
    return borrow;
}

inline void scalarReduceOnce(scalar& value) noexcept {
    scalar diff;
    const u64 borrow = scalarSubL(diff, value);
    const u64 mask = static_cast<u64>(0) - (1u ^ borrow);
    for (usize i = 0; i < 4; ++i) {
        value.limb[i] =
            (diff.limb[i] & mask) | (value.limb[i] & ~mask);
    }
}

inline bool scalarIsCanonical(const u8 bytes[32]) noexcept {
    scalar value;
    scalarLoad(value, bytes);
    scalar diff;
    return scalarSubL(diff, value) != 0;
}

inline void scalarAddModL(scalar& out, const scalar& a,
                          const scalar& b) noexcept {
    scalar sum;
    u128 carry = 0;
    for (usize i = 0; i < 4; ++i) {
        const u128 current = static_cast<u128>(a.limb[i]) +
                             static_cast<u128>(b.limb[i]) + carry;
        sum.limb[i] = static_cast<u64>(current);
        carry = current >> 64;
    }
    scalarReduceOnce(sum);
    out = sum;
}

inline void scalarReduce512(u8 out[32], const u8 in[64]) noexcept {
    scalar rem = scalarZero();
    for (int bit = 511; bit >= 0; --bit) {
        const usize byteIndex = static_cast<usize>(bit) >> 3;
        const unsigned bitIndex = static_cast<unsigned>(bit) & 7u;
        u64 carry =
            (static_cast<u64>(in[byteIndex]) >> bitIndex) & 1u;
        for (usize i = 0; i < 4; ++i) {
            const u64 next = rem.limb[i] >> 63;
            rem.limb[i] = (rem.limb[i] << 1) | carry;
            carry = next;
        }
        scalar diff;
        const u64 borrow = scalarSubL(diff, rem);
        const u64 mask = static_cast<u64>(0) - (1u ^ borrow);
        for (usize i = 0; i < 4; ++i) {
            rem.limb[i] = (diff.limb[i] & mask) | (rem.limb[i] & ~mask);
        }
    }
    scalarStore(out, rem);
}

inline void scalarReduce32(u8 out[32], const u8 in[32]) noexcept {
    u8 padded[64] = {};
    for (usize i = 0; i < 32; ++i) {
        padded[i] = in[i];
    }
    scalarReduce512(out, padded);
}

inline void scalarMulAdd(u8 out[32], const u8 a[32], const u8 b[32],
                         const u8 c[32]) noexcept {
    scalar sa;
    scalar sb;
    scalar sc;
    scalarLoad(sa, a);
    scalarLoad(sb, b);
    scalarLoad(sc, c);
    scalar result = scalarZero();
    for (int bit = 255; bit >= 0; --bit) {
        scalar doubled;
        scalarAddModL(doubled, result, result);
        scalar added;
        scalarAddModL(added, doubled, sb);
        const usize byteIndex = static_cast<usize>(bit) >> 3;
        const unsigned bitIndex = static_cast<unsigned>(bit) & 7u;
        const u64 bitValue =
            (static_cast<u64>(a[byteIndex]) >> bitIndex) & 1u;
        const u64 mask = static_cast<u64>(0) - bitValue;
        for (usize i = 0; i < 4; ++i) {
            result.limb[i] =
                (added.limb[i] & mask) | (doubled.limb[i] & ~mask);
        }
    }
    scalarAddModL(result, result, sc);
    scalarStore(out, result);
}

inline bool hashUpdate(ftl::sf::Sha512& sha, const u8* data,
                       usize length) noexcept {
    if (length == 0) {
        return true;
    }
    if (data == nullptr) {
        return false;
    }
    return sha.Update(data, length);
}

} // namespace detail

inline bool publicFromSeed(const u8 seed[32], u8 publicKey[32]) noexcept {
    if (seed == nullptr || publicKey == nullptr) {
        return false;
    }
    u8 hash[64];
    ftl::sf::Sha512 sha;
    if (!sha.Update(seed, 32) || !sha.Final(hash)) {
        ftl::sf::detail::CryptoSecureZero(hash, sizeof(hash));
        return false;
    }
    u8 scalarBytes[32];
    for (usize i = 0; i < 32; ++i) {
        scalarBytes[i] = hash[i];
    }
    scalarBytes[0] = static_cast<u8>(scalarBytes[0] & 248u);
    scalarBytes[31] = static_cast<u8>(scalarBytes[31] & 127u);
    scalarBytes[31] = static_cast<u8>(scalarBytes[31] | 64u);
    const detail::point base = detail::pointBase();
    detail::point multiplied;
    detail::pointScalarMul(multiplied, scalarBytes, base);
    detail::pointToBytes(publicKey, multiplied);
    ftl::sf::detail::CryptoSecureZero(hash, sizeof(hash));
    ftl::sf::detail::CryptoSecureZero(scalarBytes, sizeof(scalarBytes));
    return true;
}

inline bool sign(const u8 seed[32], const u8* message, usize length,
                 u8 signature[64]) noexcept {
    if (seed == nullptr || signature == nullptr) {
        return false;
    }
    if (length != 0 && message == nullptr) {
        return false;
    }
    u8 hash[64];
    ftl::sf::Sha512 seedHash;
    if (!seedHash.Update(seed, 32) || !seedHash.Final(hash)) {
        ftl::sf::detail::CryptoSecureZero(hash, sizeof(hash));
        return false;
    }
    u8 scalarBytes[32];
    for (usize i = 0; i < 32; ++i) {
        scalarBytes[i] = hash[i];
    }
    scalarBytes[0] = static_cast<u8>(scalarBytes[0] & 248u);
    scalarBytes[31] = static_cast<u8>(scalarBytes[31] & 127u);
    scalarBytes[31] = static_cast<u8>(scalarBytes[31] | 64u);

    const detail::point base = detail::pointBase();
    detail::point pubPoint;
    detail::pointScalarMul(pubPoint, scalarBytes, base);
    u8 publicKey[32];
    detail::pointToBytes(publicKey, pubPoint);

    u8 rHash[64];
    ftl::sf::Sha512 rSha;
    bool ok = rSha.Update(hash + 32, 32) &&
              detail::hashUpdate(rSha, message, length) &&
              rSha.Final(rHash);
    u8 r[32];
    if (ok) {
        detail::scalarReduce512(r, rHash);
    }
    detail::point rPoint;
    u8 rBytes[32];
    if (ok) {
        detail::pointScalarMul(rPoint, r, base);
        detail::pointToBytes(rBytes, rPoint);
    }

    u8 kHash[64];
    ftl::sf::Sha512 kSha;
    if (ok) {
        ok = kSha.Update(rBytes, 32) && kSha.Update(publicKey, 32) &&
             detail::hashUpdate(kSha, message, length) && kSha.Final(kHash);
    }
    u8 k[32];
    u8 scalarMod[32];
    u8 s[32];
    if (ok) {
        detail::scalarReduce512(k, kHash);
        detail::scalarReduce32(scalarMod, scalarBytes);
        detail::scalarMulAdd(s, k, scalarMod, r);
        for (usize i = 0; i < 32; ++i) {
            signature[i] = rBytes[i];
            signature[32 + i] = s[i];
        }
    }
    ftl::sf::detail::CryptoSecureZero(hash, sizeof(hash));
    ftl::sf::detail::CryptoSecureZero(scalarBytes, sizeof(scalarBytes));
    ftl::sf::detail::CryptoSecureZero(rHash, sizeof(rHash));
    ftl::sf::detail::CryptoSecureZero(kHash, sizeof(kHash));
    ftl::sf::detail::CryptoSecureZero(r, sizeof(r));
    ftl::sf::detail::CryptoSecureZero(k, sizeof(k));
    ftl::sf::detail::CryptoSecureZero(scalarMod, sizeof(scalarMod));
    ftl::sf::detail::CryptoSecureZero(s, sizeof(s));
    return ok;
}

inline bool verify(const u8 publicKey[32], const u8* message, usize length,
                   const u8 signature[64]) noexcept {
    if (publicKey == nullptr || signature == nullptr) {
        return false;
    }
    if (length != 0 && message == nullptr) {
        return false;
    }
    const u8* rBytes = signature;
    const u8* sBytes = signature + 32;
    if (!detail::scalarIsCanonical(sBytes)) {
        return false;
    }
    detail::point publicPoint;
    if (!detail::pointFromBytes(publicPoint, publicKey)) {
        return false;
    }
    if (detail::pointHasSmallOrder(publicPoint)) {
        return false;
    }
    detail::point rPoint;
    if (!detail::pointFromBytes(rPoint, rBytes)) {
        return false;
    }
    if (detail::pointHasSmallOrder(rPoint)) {
        return false;
    }

    u8 kHash[64];
    ftl::sf::Sha512 sha;
    if (!sha.Update(rBytes, 32) || !sha.Update(publicKey, 32) ||
        !detail::hashUpdate(sha, message, length) || !sha.Final(kHash)) {
        ftl::sf::detail::CryptoSecureZero(kHash, sizeof(kHash));
        return false;
    }
    u8 k[32];
    detail::scalarReduce512(k, kHash);

    const detail::point base = detail::pointBase();
    detail::point lhs;
    detail::pointScalarMul(lhs, sBytes, base);
    detail::point kA;
    detail::pointScalarMul(kA, k, publicPoint);
    detail::point rhs;
    detail::pointAdd(rhs, rPoint, kA);
    const bool ok = detail::pointEqual(lhs, rhs);
    ftl::sf::detail::CryptoSecureZero(kHash, sizeof(kHash));
    ftl::sf::detail::CryptoSecureZero(k, sizeof(k));
    return ok;
}

} // namespace ftl::protocol::ed25519
