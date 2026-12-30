#pragma once

// Fixed C-string and memory helpers without standard string headers.
// Строковые и побайтовые функции без стандартных строковых заголовков.

#include "memory.hpp"
#include "types.hpp"

namespace ftl::cstr {

#if defined(__has_feature)
#  if __has_feature(address_sanitizer) || __has_feature(memory_sanitizer) || \
      __has_feature(thread_sanitizer)
#    define FTL_CSTR_SANITIZED 1
#  endif
#endif
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__) || \
    defined(__SANITIZE_MEMORY__)
#  ifndef FTL_CSTR_SANITIZED
#    define FTL_CSTR_SANITIZED 1
#  endif
#endif

#if (defined(__GNUC__) || defined(__clang__)) && \
    defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
    (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__) && \
    !defined(FTL_CSTR_SANITIZED)
inline Size LenScalar(const char* text) noexcept {
    Size length = 0;
    for (;;) {
        const char* cursor = text + length;
        const UintPtr address = reinterpret_cast<UintPtr>(cursor);
        if ((address & 4095u) > 4088u) {
            while (*cursor != '\0') {
                ++cursor;
            }
            return static_cast<Size>(cursor - (text + length)) + length;
        }
        const Uint64 word = mem::LoadU64(cursor);
        const Uint64 match =
            (word - static_cast<Uint64>(0x0101010101010101ULL)) & ~word &
            static_cast<Uint64>(0x8080808080808080ULL);
        if (match != 0) {
            return length +
                (static_cast<Size>(__builtin_ctzll(match)) >> 3);
        }
        length += 8u;
    }
}
#  if defined(__x86_64__) && defined(__SSE2__) && !defined(FTL_SIMD_DISABLE_SSE2)
__attribute__((noinline))
inline Size LenSse2(const char* text) noexcept {
    typedef char FtlCStrVec16 __attribute__((vector_size(16)));
    const FtlCStrVec16 zeros = {};
    const UintPtr raw = reinterpret_cast<UintPtr>(text);
    UintPtr aligned = raw & ~static_cast<UintPtr>(15u);
    const unsigned lead = static_cast<unsigned>(raw - aligned);
    FtlCStrVec16 block;
    __builtin_memcpy(&block, reinterpret_cast<const void*>(aligned),
                     sizeof(block));
    Uint32 mask = static_cast<Uint32>(
        __builtin_ia32_pmovmskb128(block == zeros));
    if (lead != 0u) {
        mask &= ~((1u << lead) - 1u);
    }
    if (mask != 0u) {
        return static_cast<Size>(aligned +
                                 static_cast<UintPtr>(__builtin_ctz(mask)) -
                                 raw);
    }
    Size length = 16u - lead;
    aligned += 16u;
    for (;;) {
        // Do not issue a 64-byte batch across a 4 KiB boundary: the next
        // page may be unmapped even when NUL is inside the first block.
        if ((aligned & 4095u) > (4096u - 64u)) {
            FtlCStrVec16 b0;
            __builtin_memcpy(&b0, reinterpret_cast<const void*>(aligned), 16);
            const Uint32 m0 = static_cast<Uint32>(
                __builtin_ia32_pmovmskb128(b0 == zeros));
            if (m0 != 0u) {
                return length + static_cast<Size>(__builtin_ctz(m0));
            }
            length += 16u;
            aligned += 16u;
            continue;
        }
        FtlCStrVec16 b0, b1, b2, b3;
        __builtin_memcpy(&b0, reinterpret_cast<const void*>(aligned), 16);
        __builtin_memcpy(&b1, reinterpret_cast<const void*>(aligned + 16u), 16);
        __builtin_memcpy(&b2, reinterpret_cast<const void*>(aligned + 32u), 16);
        __builtin_memcpy(&b3, reinterpret_cast<const void*>(aligned + 48u), 16);
        const Uint32 m0 = static_cast<Uint32>(
            __builtin_ia32_pmovmskb128(b0 == zeros));
        const Uint32 m1 = static_cast<Uint32>(
            __builtin_ia32_pmovmskb128(b1 == zeros));
        const Uint32 m2 = static_cast<Uint32>(
            __builtin_ia32_pmovmskb128(b2 == zeros));
        const Uint32 m3 = static_cast<Uint32>(
            __builtin_ia32_pmovmskb128(b3 == zeros));
        if ((m0 | m1 | m2 | m3) != 0u) {
            if (m0 != 0u) return length + static_cast<Size>(__builtin_ctz(m0));
            if (m1 != 0u) return length + 16u + static_cast<Size>(__builtin_ctz(m1));
            if (m2 != 0u) return length + 32u + static_cast<Size>(__builtin_ctz(m2));
            return length + 48u + static_cast<Size>(__builtin_ctz(m3));
        }
        length += 64u;
        aligned += 64u;
    }
}
#  endif
#endif

inline Size Len(const char* text) noexcept {
    if (text == nullptr) {
        return 0;
    }
#if (defined(__GNUC__) || defined(__clang__)) && \
    defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && \
    (__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__) && \
    !defined(FTL_CSTR_SANITIZED)
#  if defined(FTL_MEM_HAS_AVX2)
    if (mem::detail::Avx2Supported()) {
        return mem::detail::CStringLengthAvx2(text);
    }
#  endif
#  if defined(__x86_64__) && defined(__SSE2__) && !defined(FTL_SIMD_DISABLE_SSE2)
    return LenSse2(text);
#  else
    return LenScalar(text);
#  endif
#else
    Size length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    return length;
#endif
}

inline int Cmp(const char* lhs, const char* rhs) noexcept {
    if (lhs == rhs) {
        return 0;
    }
    if (lhs == nullptr) {
        return -1;
    }
    if (rhs == nullptr) {
        return 1;
    }
    while (*lhs != '\0' && *lhs == *rhs) {
        ++lhs;
        ++rhs;
    }
    const unsigned char left = static_cast<unsigned char>(*lhs);
    const unsigned char right = static_cast<unsigned char>(*rhs);
    if (left == right) {
        return 0;
    }
    return left < right ? -1 : 1;
}

inline int CompareN(const char* lhs, const char* rhs, Size count) noexcept {
    for (Size i = 0; i < count; ++i) {
        const unsigned char left = static_cast<unsigned char>(lhs[i]);
        const unsigned char right = static_cast<unsigned char>(rhs[i]);
        if (left != right) {
            return left < right ? -1 : 1;
        }
        if (left == 0) {
            return 0;
        }
    }
    return 0;
}

inline const char* FindStr(const char* haystack, const char* needle) noexcept {
    if (haystack == nullptr || needle == nullptr) {
        return nullptr;
    }
    if (*needle == '\0') {
        return haystack;
    }
    for (const char* cursor = haystack; *cursor != '\0'; ++cursor) {
        const char* left = cursor;
        const char* right = needle;
        while (*left != '\0' && *right != '\0' && *left == *right) {
            ++left;
            ++right;
        }
        if (*right == '\0') {
            return cursor;
        }
    }
    return nullptr;
}

inline const char* FindChar(const char* text, char value) noexcept {
    if (text == nullptr) {
        return nullptr;
    }
    for (const char* cursor = text; *cursor != '\0'; ++cursor) {
        if (*cursor == value) {
            return cursor;
        }
    }
    if (value == '\0') {
        return text + Len(text);
    }
    return nullptr;
}

inline void Copy(char* destination, const char* source) noexcept {
    if (destination == nullptr || source == nullptr) {
        return;
    }
    const Size length = Len(source);
    ftl::mem::Copy(destination, source, length + 1);
}

inline Size WLen(const wchar_t* text) noexcept {
    if (text == nullptr) {
        return 0;
    }
    Size length = 0;
    while (text[length] != 0) {
        ++length;
    }
    return length;
}

} // namespace ftl::cstr
