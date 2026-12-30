#pragma once

// Hashing support for SF containers.
// Поддержка хеширования для контейнеров SF.

#include "checks.hpp"
#include "config.hpp"
#include "diagnostics.hpp"
#include "types.hpp"

#include "traits.hpp"

namespace ftl::sf {
inline constexpr u64 kHashFnvOffset = static_cast<u64>(14695981039346656037ULL);
inline constexpr u64 kHashFnvPrime = static_cast<u64>(1099511628211ULL);
inline constexpr u64 kHashGolden = static_cast<u64>(0x9E3779B97F4A7C15ULL);

inline u64 HashBytes64(const void* data, usize size) noexcept {
    const unsigned char* bytes =
        static_cast<const unsigned char*>(data);
    u64 hash = kHashFnvOffset;
    for (usize i = 0; i < size; ++i) {
        hash ^= static_cast<u64>(bytes[i]);
        hash *= kHashFnvPrime;
    }
    return hash;
}

inline usize MixHash64(u64 value) noexcept {
    u64 block = value >> 2;
    block *= kHashGolden;
    block ^= block >> 32;
    return static_cast<usize>(block ^ (value & 0x3U));
}

inline usize MixHashPointer(u64 value) noexcept {
    value ^= value >> 32;
    value *= kHashGolden;
    value ^= value >> 32;
    return static_cast<usize>(value);
}

// Customize hashing by specializing ftl::sf::Hash<YourType>.
// Настрой хеширование через специализацию ftl::sf::Hash<ВашТип>.
template <typename T, typename Enable = void>
struct Hash {
    usize operator()(const T& value) const noexcept {
        SF_STATIC_REQUIRE(ftl::IsTriviallyCopyable<T>::value,
            "CONT-11",
            "No ftl::sf::Hash specialization; provide ftl::sf::Hash<T> or use a trivially copyable key.",
            "Нет специализации ftl::sf::Hash; задай ftl::sf::Hash<T> или тривиально копируемый ключ.");
        return static_cast<usize>(
            HashBytes64(static_cast<const void*>(&value), sizeof(T)));
    }
};

template <typename T>
struct Hash<T, typename ftl::EnableIf<ftl::IsIntegral<T>::value ||
                                        ftl::IsEnum<T>::value>::type> {
    usize operator()(const T& value) const noexcept {
        u64 raw = 0;
        if constexpr (ftl::IsEnum<T>::value) {
            raw = static_cast<u64>(
                static_cast<typename ftl::UnderlyingType<T>::type>(value));
        } else {
            raw = static_cast<u64>(value);
        }
        return MixHash64(raw);
    }
};

template <typename T>
struct Hash<T, typename ftl::EnableIf<ftl::IsPointer<T>::value>::type> {
    usize operator()(const T& value) const noexcept {
        const uptr address = reinterpret_cast<uptr>(value);
        return MixHashPointer(static_cast<u64>(address));
    }
};
} // namespace ftl::sf
