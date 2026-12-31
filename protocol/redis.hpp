#pragma once

// Redis RESP2/RESP3 codec and blocking TCP client over FTL sockets.
// Кодек RESP2/RESP3 и блокирующий TCP-клиент Redis поверх сокетов FTL.

#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wshadow"
#endif
#include "../core/network.hpp"
#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic pop
#endif
#include "../core/string.hpp"
#include "../core/vector.hpp"
#include "../cstr.hpp"
#include "../limits.hpp"
#include "../fmt.hpp"
#include "dns.hpp"

namespace ftl::protocol {

inline constexpr u16 kRedisDefaultPort = 6379;
inline constexpr usize kRedisDefaultMaxBulkSize = 64u * 1024u * 1024u;
inline constexpr usize kRedisDefaultMaxArrayLength = 1024u * 1024u;
inline constexpr usize kRedisDefaultMaxNesting = 32u;
inline constexpr usize kRedisDefaultMaxInlineLength = 64u * 1024u;

enum class redisStatus : u8 {
    ok = 0,
    incomplete,
    malformed,
    negativeLength,
    badLineEnding,
    tooLarge,
    tooDeep,
    trailingData,
    invalidArgument,
    noMemory,
    notConnected,
    dnsFailure,
    connectFailed,
    timeout,
    sendFailed,
    recvFailed,
    closed,
    authFailed,
    selectFailed
};

inline const char* redisStatusName(redisStatus value) noexcept {
    switch (value) {
        case redisStatus::ok: return "ok";
        case redisStatus::incomplete: return "incomplete";
        case redisStatus::malformed: return "malformed";
        case redisStatus::negativeLength: return "negativeLength";
        case redisStatus::badLineEnding: return "badLineEnding";
        case redisStatus::tooLarge: return "tooLarge";
        case redisStatus::tooDeep: return "tooDeep";
        case redisStatus::trailingData: return "trailingData";
        case redisStatus::invalidArgument: return "invalidArgument";
        case redisStatus::noMemory: return "noMemory";
        case redisStatus::notConnected: return "notConnected";
        case redisStatus::dnsFailure: return "dnsFailure";
        case redisStatus::connectFailed: return "connectFailed";
        case redisStatus::timeout: return "timeout";
        case redisStatus::sendFailed: return "sendFailed";
        case redisStatus::recvFailed: return "recvFailed";
        case redisStatus::closed: return "closed";
        case redisStatus::authFailed: return "authFailed";
        case redisStatus::selectFailed: return "selectFailed";
    }
    return "unknown";
}

enum class redisType : u8 {
    simpleString = 0,
    errorString,
    integer,
    bulkString,
    nullBulk,
    array,
    nullArray,
    nullValue,
    boolean,
    doubleValue,
    map,
    set,
    push,
    verbatimString,
    blobError
};

inline const char* redisTypeName(redisType value) noexcept {
    switch (value) {
        case redisType::simpleString: return "simpleString";
        case redisType::errorString: return "errorString";
        case redisType::integer: return "integer";
        case redisType::bulkString: return "bulkString";
        case redisType::nullBulk: return "nullBulk";
        case redisType::array: return "array";
        case redisType::nullArray: return "nullArray";
        case redisType::nullValue: return "nullValue";
        case redisType::boolean: return "boolean";
        case redisType::doubleValue: return "doubleValue";
        case redisType::map: return "map";
        case redisType::set: return "set";
        case redisType::push: return "push";
        case redisType::verbatimString: return "verbatimString";
        case redisType::blobError: return "blobError";
    }
    return "unknown";
}

struct redisLimits {
    usize maxBulkSize = kRedisDefaultMaxBulkSize;
    usize maxArrayLength = kRedisDefaultMaxArrayLength;
    usize maxNesting = kRedisDefaultMaxNesting;
    usize maxInlineLength = kRedisDefaultMaxInlineLength;
};

struct redisValue {
    redisType type = redisType::simpleString;
    ftl::string text;
    ftl::string format;
    i64 number = 0;
    double real = 0.0;
    ftl::vector<redisValue> elements;

    void clear() noexcept {
        type = redisType::simpleString;
        text.clear();
        format.clear();
        number = 0;
        real = 0.0;
        elements.clear();
    }

    bool isNull() const noexcept {
        return type == redisType::nullBulk || type == redisType::nullArray ||
               type == redisType::nullValue;
    }

    bool isError() const noexcept {
        return type == redisType::errorString || type == redisType::blobError;
    }

    bool isString() const noexcept {
        return type == redisType::simpleString ||
               type == redisType::bulkString ||
               type == redisType::verbatimString;
    }

    bool isInteger() const noexcept {
        return type == redisType::integer || type == redisType::boolean;
    }

    bool isAggregate() const noexcept {
        return type == redisType::array || type == redisType::map ||
               type == redisType::set || type == redisType::push;
    }

    bool isOk() const noexcept {
        return type == redisType::simpleString && text.size() == 2u &&
               text.data()[0] == 'O' && text.data()[1] == 'K';
    }

    usize count() const noexcept { return elements.size(); }

    const redisValue* at(usize index) const noexcept {
        return index < elements.size() ? &elements[index] : nullptr;
    }

    redisValue* at(usize index) noexcept {
        return index < elements.size() ? &elements[index] : nullptr;
    }
};

struct redisReply {
    redisStatus status = redisStatus::ok;
    redisValue value;

    bool ok() const noexcept {
        return status == redisStatus::ok && !value.isError();
    }

    bool isError() const noexcept {
        return status != redisStatus::ok || value.isError();
    }

    bool isNull() const noexcept {
        return status == redisStatus::ok && value.isNull();
    }

    void clear() noexcept {
        status = redisStatus::ok;
        value.clear();
    }
};

struct redisArg {
    const char* data = nullptr;
    usize size = 0;

    redisArg() noexcept = default;

    redisArg(const char* text) noexcept
        : data(text), size(text != nullptr ? ftl::cstr::Len(text) : 0u) {}

    redisArg(const char* dataValue, usize sizeValue) noexcept
        : data(dataValue), size(sizeValue) {}

    redisArg(const ftl::string& value) noexcept
        : data(value.data()), size(value.size()) {}
};

struct redisSetOptions {
    i64 exSeconds = -1;
    i64 pxMilliseconds = -1;
    bool nx = false;
    bool xx = false;
    bool keepTtl = false;
};

namespace redisDetail {

inline bool appendBytes(ftl::string* out, const char* data,
                        usize size) noexcept {
    if (out == nullptr) {
        return false;
    }
    if (size == 0u) {
        return true;
    }
    if (data == nullptr) {
        return false;
    }
    return out->append(data, size);
}

inline bool appendChar(ftl::string* out, char value) noexcept {
    return out != nullptr && out->push_back(value);
}

inline bool appendCstr(ftl::string* out, const char* text) noexcept {
    if (out == nullptr || text == nullptr) {
        return false;
    }
    return out->append(text);
}

inline usize formatInt(char* buffer, usize capacity, i64 value) noexcept {
    if (buffer == nullptr || capacity < 21u) {
        return 0u;
    }
    const bool negative = value < 0;
    u64 magnitude = 0;
    if (negative) {
        magnitude = static_cast<u64>(-(value + 1));
        ++magnitude;
    } else {
        magnitude = static_cast<u64>(value);
    }
    char reversed[24];
    usize count = 0;
    do {
        reversed[count++] = static_cast<char>('0' +
            static_cast<char>(magnitude % 10u));
        magnitude /= 10u;
    } while (magnitude != 0u);
    usize written = 0;
    if (negative) {
        buffer[written++] = '-';
    }
    while (count != 0u) {
        buffer[written++] = reversed[--count];
    }
    buffer[written] = '\0';
    return written;
}

inline bool appendInt(ftl::string* out, i64 value) noexcept {
    char buffer[24];
    const usize length = formatInt(buffer, sizeof(buffer), value);
    if (length == 0u) {
        return false;
    }
    return appendBytes(out, buffer, length);
}

inline bool appendDouble(ftl::string* out, double value) noexcept {
    if (out == nullptr) {
        return false;
    }
    if (value != value) {
        return out->append("nan");
    }
    if (value == NumericLimits<double>::Infinity()) {
        return out->append("inf");
    }
    if (value == -NumericLimits<double>::Infinity()) {
        return out->append("-inf");
    }
    char buffer[64];
    const usize length =
        ftl::fmt::FormatDouble(buffer, sizeof(buffer), value, 17);
    return appendBytes(out, buffer, length);
}

inline bool parseInt(const char* data, usize length, i64* out) noexcept {
    if (data == nullptr || out == nullptr || length == 0u) {
        return false;
    }
    usize index = 0;
    bool negative = false;
    if (data[0] == '-') {
        negative = true;
        index = 1u;
    } else if (data[0] == '+') {
        return false;
    }
    if (index >= length) {
        return false;
    }
    const u64 limit = negative ? 9223372036854775808ull
                               : 9223372036854775807ull;
    u64 accumulator = 0;
    for (; index < length; ++index) {
        const char c = data[index];
        if (c < '0' || c > '9') {
            return false;
        }
        const u64 digit = static_cast<u64>(c - '0');
        if (accumulator > (limit - digit) / 10u) {
            return false;
        }
        accumulator = accumulator * 10u + digit;
    }
    if (negative) {
        if (accumulator == 9223372036854775808ull) {
            *out = -9223372036854775807ll - 1ll;
        } else {
            *out = -static_cast<i64>(accumulator);
        }
    } else {
        *out = static_cast<i64>(accumulator);
    }
    return true;
}

inline bool asciiEqualsIgnoreCase(const char* data, usize length,
                                  const char* word) noexcept {
    if (data == nullptr || word == nullptr) {
        return false;
    }
    usize wordLength = 0;
    while (word[wordLength] != '\0') {
        ++wordLength;
    }
    if (wordLength != length) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        char left = data[i];
        if (left >= 'A' && left <= 'Z') {
            left = static_cast<char>(left - 'A' + 'a');
        }
        if (left != word[i]) {
            return false;
        }
    }
    return true;
}

inline bool parseDouble(const char* data, usize length, double* out) noexcept {
    if (data == nullptr || out == nullptr || length == 0u) {
        return false;
    }
    usize index = 0u;
    bool negative = false;
    if (data[index] == '+' || data[index] == '-') {
        negative = data[index] == '-';
        ++index;
    }
    const usize remaining = length - index;
    if (remaining == 0u) {
        return false;
    }
    if (asciiEqualsIgnoreCase(data + index, remaining, "inf")) {
        *out = negative ? -NumericLimits<double>::Infinity()
                        : NumericLimits<double>::Infinity();
        return true;
    }
    if (asciiEqualsIgnoreCase(data + index, remaining, "nan")) {
        const double nan = NumericLimits<double>::QuietNaN();
        *out = negative ? -nan : nan;
        return true;
    }

    // Collect the first 19 significant decimal digits and keep the remaining
    // digits in the decimal exponent so large/small values stay exact.
    u64 significand = 0u;
    usize significantDigits = 0u;
    usize leadingZeros = 0u;
    usize allDigits = 0u;
    usize fractionDigits = 0u;
    int roundDigit = -1;
    bool sticky = false;
    bool started = false;
    bool afterDot = false;
    bool hasExponent = false;
    for (; index < length; ++index) {
        const char c = data[index];
        if (c >= '0' && c <= '9') {
            const int digit = static_cast<int>(c - '0');
            ++allDigits;
            if (afterDot) {
                ++fractionDigits;
            }
            if (!started) {
                if (digit == 0) {
                    ++leadingZeros;
                    continue;
                }
                started = true;
            }
            if (significantDigits < 19u) {
                significand =
                    significand * 10u + static_cast<u64>(digit);
                ++significantDigits;
            } else if (roundDigit < 0) {
                roundDigit = digit;
            } else if (digit != 0) {
                sticky = true;
            }
            continue;
        }
        if (c == '.' && !afterDot) {
            afterDot = true;
            continue;
        }
        if (c == 'e' || c == 'E') {
            hasExponent = true;
            ++index;
            break;
        }
        return false;
    }
    if (allDigits == 0u) {
        return false;
    }
    i64 explicitExponent = 0;
    if (hasExponent) {
        if (index >= length) {
            return false;
        }
        bool exponentNegative = false;
        if (data[index] == '+' || data[index] == '-') {
            exponentNegative = data[index] == '-';
            ++index;
        }
        usize exponentDigits = 0u;
        bool exponentOverflow = false;
        i64 exponentMagnitude = 0;
        while (index < length) {
            const char c = data[index];
            if (c < '0' || c > '9') {
                return false;
            }
            ++exponentDigits;
            if (!exponentOverflow) {
                if (exponentMagnitude >= 100000) {
                    exponentMagnitude = 1000000;
                    exponentOverflow = true;
                } else {
                    exponentMagnitude =
                        exponentMagnitude * 10 +
                        static_cast<i64>(c - '0');
                }
            }
            ++index;
        }
        if (exponentDigits == 0u) {
            return false;
        }
        (void)exponentOverflow;
        explicitExponent =
            exponentNegative ? -exponentMagnitude : exponentMagnitude;
    }
    if (index != length) {
        return false;
    }
    if (!started) {
        *out = negative ? -0.0 : 0.0;
        return true;
    }
    if (roundDigit >= 0) {
        if (roundDigit > 5 ||
            (roundDigit == 5 &&
             (sticky || (significand & 1u) != 0u))) {
            ++significand;
        }
    }
    const i64 decimalExponent =
        static_cast<i64>(allDigits) - static_cast<i64>(leadingZeros) -
        static_cast<i64>(significantDigits) -
        static_cast<i64>(fractionDigits) + explicitExponent;
    if (decimalExponent > 400) {
        *out = negative ? -NumericLimits<double>::Infinity()
                        : NumericLimits<double>::Infinity();
        return true;
    }
    if (decimalExponent < -400) {
        *out = negative ? -0.0 : 0.0;
        return true;
    }
    static constexpr long double kPow10[20] = {
        1.0L, 1e1L, 1e2L, 1e3L, 1e4L, 1e5L, 1e6L, 1e7L, 1e8L, 1e9L,
        1e10L, 1e11L, 1e12L, 1e13L, 1e14L, 1e15L, 1e16L, 1e17L, 1e18L,
        1e19L
    };
    long double magnitude = static_cast<long double>(significand);
    i64 scale = decimalExponent;
    if (scale > 0) {
        while (scale >= 19) {
            magnitude *= kPow10[19];
            scale -= 19;
        }
        if (scale > 0) {
            magnitude *= kPow10[static_cast<usize>(scale)];
        }
    } else if (scale < 0) {
        scale = -scale;
        while (scale >= 19) {
            magnitude /= kPow10[19];
            scale -= 19;
        }
        if (scale > 0) {
            magnitude /= kPow10[static_cast<usize>(scale)];
        }
    }
    const double result = static_cast<double>(magnitude);
    *out = negative ? -result : result;
    return true;
}

inline redisStatus findLine(const u8* data, usize size, usize start,
                            usize maxLength, usize* contentLength,
                            usize* afterCrlf) noexcept {
    if (data == nullptr || contentLength == nullptr ||
        afterCrlf == nullptr || start > size) {
        return redisStatus::invalidArgument;
    }
    usize index = start;
    while (index < size) {
        const u8 byte = data[index];
        if (byte == static_cast<u8>('\r')) {
            if (index + 1u >= size) {
                return redisStatus::incomplete;
            }
            if (data[index + 1u] != static_cast<u8>('\n')) {
                return redisStatus::badLineEnding;
            }
            const usize length = index - start;
            if (length > maxLength) {
                return redisStatus::tooLarge;
            }
            *contentLength = length;
            *afterCrlf = index + 2u;
            return redisStatus::ok;
        }
        if (byte == static_cast<u8>('\n')) {
            return redisStatus::badLineEnding;
        }
        if (index - start > maxLength) {
            return redisStatus::tooLarge;
        }
        ++index;
    }
    if (size - start > maxLength) {
        return redisStatus::tooLarge;
    }
    return redisStatus::incomplete;
}

inline redisStatus decodeValueImpl(const u8* data, usize size,
                                   redisValue* out, usize* consumed,
                                   const redisLimits& limits,
                                   usize depth) noexcept {
    if (out == nullptr || data == nullptr) {
        return redisStatus::invalidArgument;
    }
    if (size == 0u) {
        return redisStatus::incomplete;
    }
    out->clear();
    const u8 typeByte = data[0];
    const char* lineText = nullptr;
    usize lineLength = 0u;
    usize next = 0u;
    if (typeByte == static_cast<u8>('+') ||
        typeByte == static_cast<u8>('-') ||
        typeByte == static_cast<u8>(':') ||
        typeByte == static_cast<u8>('$') ||
        typeByte == static_cast<u8>('*') ||
        typeByte == static_cast<u8>('%') ||
        typeByte == static_cast<u8>('~') ||
        typeByte == static_cast<u8>('>') ||
        typeByte == static_cast<u8>('_') ||
        typeByte == static_cast<u8>('#') ||
        typeByte == static_cast<u8>(',') ||
        typeByte == static_cast<u8>('=') ||
        typeByte == static_cast<u8>('!')) {
        const redisStatus lineStatus = findLine(
            data, size, 1u, limits.maxInlineLength, &lineLength, &next);
        if (lineStatus != redisStatus::ok) {
            return lineStatus;
        }
        lineText = reinterpret_cast<const char*>(data + 1u);
    } else {
        return redisStatus::malformed;
    }

    if (typeByte == static_cast<u8>('+')) {
        out->type = redisType::simpleString;
        if (!out->text.append(lineText, lineLength)) {
            return redisStatus::noMemory;
        }
        *consumed = next;
        return redisStatus::ok;
    }
    if (typeByte == static_cast<u8>('-')) {
        out->type = redisType::errorString;
        if (!out->text.append(lineText, lineLength)) {
            return redisStatus::noMemory;
        }
        *consumed = next;
        return redisStatus::ok;
    }
    if (typeByte == static_cast<u8>(':')) {
        i64 value = 0;
        if (!parseInt(lineText, lineLength, &value)) {
            return redisStatus::malformed;
        }
        out->type = redisType::integer;
        out->number = value;
        *consumed = next;
        return redisStatus::ok;
    }
    if (typeByte == static_cast<u8>('$') ||
        typeByte == static_cast<u8>('=') ||
        typeByte == static_cast<u8>('!')) {
        i64 length = 0;
        if (!parseInt(lineText, lineLength, &length)) {
            return redisStatus::malformed;
        }
        if (length < -1) {
            return redisStatus::negativeLength;
        }
        if (length == -1) {
            if (typeByte != static_cast<u8>('$')) {
                return redisStatus::negativeLength;
            }
            out->type = redisType::nullBulk;
            *consumed = next;
            return redisStatus::ok;
        }
        const u64 rawLength = static_cast<u64>(length);
        if (rawLength > static_cast<u64>(limits.maxBulkSize)) {
            return redisStatus::tooLarge;
        }
        const usize bodyLength = static_cast<usize>(rawLength);
        if (next > size || size - next < bodyLength) {
            return redisStatus::incomplete;
        }
        if (size - next - bodyLength < 2u) {
            return redisStatus::incomplete;
        }
        const usize bodyStart = next;
        if (data[bodyStart + bodyLength] != static_cast<u8>('\r') ||
            data[bodyStart + bodyLength + 1u] != static_cast<u8>('\n')) {
            return redisStatus::badLineEnding;
        }
        if (typeByte == static_cast<u8>('$')) {
            out->type = redisType::bulkString;
            if (bodyLength != 0u &&
                !out->text.append(
                    reinterpret_cast<const char*>(data + bodyStart),
                    bodyLength)) {
                return redisStatus::noMemory;
            }
        } else if (typeByte == static_cast<u8>('=')) {
            if (bodyLength < 4u ||
                data[bodyStart + 3u] != static_cast<u8>(':')) {
                return redisStatus::malformed;
            }
            out->type = redisType::verbatimString;
            if (!out->format.append(
                    reinterpret_cast<const char*>(data + bodyStart), 3u)) {
                return redisStatus::noMemory;
            }
            const usize payloadLength = bodyLength - 4u;
            if (payloadLength != 0u &&
                !out->text.append(
                    reinterpret_cast<const char*>(data + bodyStart + 4u),
                    payloadLength)) {
                return redisStatus::noMemory;
            }
        } else {
            out->type = redisType::blobError;
            if (bodyLength != 0u &&
                !out->text.append(
                    reinterpret_cast<const char*>(data + bodyStart),
                    bodyLength)) {
                return redisStatus::noMemory;
            }
        }
        *consumed = bodyStart + bodyLength + 2u;
        return redisStatus::ok;
    }
    if (typeByte == static_cast<u8>('*') ||
        typeByte == static_cast<u8>('%') ||
        typeByte == static_cast<u8>('~') ||
        typeByte == static_cast<u8>('>')) {
        if (depth >= limits.maxNesting) {
            return redisStatus::tooDeep;
        }
        i64 count = 0;
        if (!parseInt(lineText, lineLength, &count)) {
            return redisStatus::malformed;
        }
        if (count < 0) {
            if (typeByte == static_cast<u8>('*') && count == -1) {
                out->type = redisType::nullArray;
                *consumed = next;
                return redisStatus::ok;
            }
            return redisStatus::negativeLength;
        }
        const u64 rawCount = static_cast<u64>(count);
        const bool isMap = typeByte == static_cast<u8>('%');
        if (isMap) {
            if (rawCount > static_cast<u64>(limits.maxArrayLength / 2u) ||
                rawCount > static_cast<u64>(kInvalidIndex / 2u)) {
                return redisStatus::tooLarge;
            }
        } else if (rawCount > static_cast<u64>(limits.maxArrayLength)) {
            return redisStatus::tooLarge;
        }
        const usize childCount =
            isMap ? static_cast<usize>(rawCount) * 2u
                  : static_cast<usize>(rawCount);
        if (typeByte == static_cast<u8>('*')) {
            out->type = redisType::array;
        } else if (typeByte == static_cast<u8>('%')) {
            out->type = redisType::map;
        } else if (typeByte == static_cast<u8>('~')) {
            out->type = redisType::set;
        } else {
            out->type = redisType::push;
        }
        usize offset = next;
        for (usize i = 0; i < childCount; ++i) {
            if (offset >= size) {
                return redisStatus::incomplete;
            }
            redisValue child;
            usize childConsumed = 0u;
            const redisStatus childStatus = decodeValueImpl(
                data + offset, size - offset, &child, &childConsumed,
                limits, depth + 1u);
            if (childStatus != redisStatus::ok) {
                return childStatus;
            }
            if (!out->elements.push_back(ftl::Move(child))) {
                return redisStatus::noMemory;
            }
            offset += childConsumed;
        }
        *consumed = offset;
        return redisStatus::ok;
    }
    if (typeByte == static_cast<u8>('_')) {
        if (lineLength != 0u) {
            return redisStatus::malformed;
        }
        out->type = redisType::nullValue;
        *consumed = next;
        return redisStatus::ok;
    }
    if (typeByte == static_cast<u8>('#')) {
        if (lineLength != 1u ||
            (lineText[0] != 't' && lineText[0] != 'f')) {
            return redisStatus::malformed;
        }
        out->type = redisType::boolean;
        out->number = lineText[0] == 't' ? 1 : 0;
        *consumed = next;
        return redisStatus::ok;
    }
    if (typeByte == static_cast<u8>(',')) {
        double value = 0.0;
        if (!parseDouble(lineText, lineLength, &value)) {
            return redisStatus::malformed;
        }
        out->type = redisType::doubleValue;
        out->real = value;
        *consumed = next;
        return redisStatus::ok;
    }
    return redisStatus::malformed;
}

} // namespace redisDetail

inline redisStatus redisDecodeValue(const u8* data, usize size,
                                    redisValue* out, usize* consumed = nullptr,
                                    const redisLimits& limits = redisLimits{})
    noexcept {
    if (out == nullptr || (data == nullptr && size != 0u)) {
        if (consumed != nullptr) {
            *consumed = 0u;
        }
        return redisStatus::invalidArgument;
    }
    if (size == 0u) {
        out->clear();
        if (consumed != nullptr) {
            *consumed = 0u;
        }
        return redisStatus::incomplete;
    }
    usize parsed = 0u;
    redisValue local;
    const redisStatus status = redisDetail::decodeValueImpl(
        data, size, &local, &parsed, limits, 0u);
    if (status != redisStatus::ok) {
        out->clear();
        if (consumed != nullptr) {
            *consumed = 0u;
        }
        return status;
    }
    *out = ftl::Move(local);
    if (consumed != nullptr) {
        *consumed = parsed;
    }
    return redisStatus::ok;
}

inline redisStatus redisDecodeExact(const u8* data, usize size,
                                    redisValue* out,
                                    const redisLimits& limits = redisLimits{})
    noexcept {
    usize consumed = 0u;
    const redisStatus status = redisDecodeValue(data, size, out, &consumed,
                                                limits);
    if (status != redisStatus::ok) {
        return status;
    }
    if (consumed != size) {
        return redisStatus::trailingData;
    }
    return redisStatus::ok;
}

inline redisStatus redisEncodeArgs(ftl::string* out, const redisArg* args,
                                   usize count) noexcept {
    if (out == nullptr || args == nullptr || count == 0u) {
        return redisStatus::invalidArgument;
    }
    out->clear();
    if (!redisDetail::appendChar(out, '*') ||
        !redisDetail::appendInt(out, static_cast<i64>(count)) ||
        !redisDetail::appendCstr(out, "\r\n")) {
        return redisStatus::noMemory;
    }
    for (usize i = 0; i < count; ++i) {
        const redisArg& arg = args[i];
        if (arg.data == nullptr) {
            out->clear();
            return redisStatus::invalidArgument;
        }
        if (!redisDetail::appendChar(out, '$') ||
            !redisDetail::appendInt(out, static_cast<i64>(arg.size)) ||
            !redisDetail::appendCstr(out, "\r\n") ||
            !redisDetail::appendBytes(out, arg.data, arg.size) ||
            !redisDetail::appendCstr(out, "\r\n")) {
            out->clear();
            return redisStatus::noMemory;
        }
    }
    return redisStatus::ok;
}

template <typename... Args>
inline redisStatus redisEncodeCommand(ftl::string* out,
                                      const Args&... args) noexcept {
    static_assert(sizeof...(Args) > 0u,
                  "redis command needs at least one argument");
    redisArg values[sizeof...(Args)] = {redisArg(args)...};
    return redisEncodeArgs(out, values, sizeof...(Args));
}

inline redisStatus redisEncodeValue(ftl::string* out,
                                    const redisValue& value) noexcept {
    if (out == nullptr) {
        return redisStatus::invalidArgument;
    }
    out->clear();
    auto appendLine = [out](char prefix, const ftl::string& text,
                            bool allowBinary) noexcept -> redisStatus {
        if (!allowBinary) {
            for (usize i = 0; i < text.size(); ++i) {
                const char c = text.data()[i];
                if (c == '\r' || c == '\n') {
                    return redisStatus::invalidArgument;
                }
            }
        }
        if (!redisDetail::appendChar(out, prefix) ||
            !redisDetail::appendBytes(out, text.data(), text.size()) ||
            !redisDetail::appendCstr(out, "\r\n")) {
            return redisStatus::noMemory;
        }
        return redisStatus::ok;
    };
    switch (value.type) {
        case redisType::simpleString:
            return appendLine('+', value.text, false);
        case redisType::errorString:
            return appendLine('-', value.text, false);
        case redisType::integer: {
            if (!redisDetail::appendChar(out, ':') ||
                !redisDetail::appendInt(out, value.number) ||
                !redisDetail::appendCstr(out, "\r\n")) {
                return redisStatus::noMemory;
            }
            return redisStatus::ok;
        }
        case redisType::bulkString:
        case redisType::blobError: {
            const char prefix = value.type == redisType::bulkString
                                    ? '$' : '!';
            if (!redisDetail::appendChar(out, prefix) ||
                !redisDetail::appendInt(
                    out, static_cast<i64>(value.text.size())) ||
                !redisDetail::appendCstr(out, "\r\n") ||
                !redisDetail::appendBytes(out, value.text.data(),
                                          value.text.size()) ||
                !redisDetail::appendCstr(out, "\r\n")) {
                return redisStatus::noMemory;
            }
            return redisStatus::ok;
        }
        case redisType::nullBulk:
            if (!redisDetail::appendCstr(out, "$-1\r\n")) {
                return redisStatus::noMemory;
            }
            return redisStatus::ok;
        case redisType::nullArray:
            if (!redisDetail::appendCstr(out, "*-1\r\n")) {
                return redisStatus::noMemory;
            }
            return redisStatus::ok;
        case redisType::nullValue:
            if (!redisDetail::appendCstr(out, "_\r\n")) {
                return redisStatus::noMemory;
            }
            return redisStatus::ok;
        case redisType::boolean:
            if (!redisDetail::appendCstr(
                    out, value.number != 0 ? "#t\r\n" : "#f\r\n")) {
                return redisStatus::noMemory;
            }
            return redisStatus::ok;
        case redisType::doubleValue:
            if (!redisDetail::appendChar(out, ',') ||
                !redisDetail::appendDouble(out, value.real) ||
                !redisDetail::appendCstr(out, "\r\n")) {
                return redisStatus::noMemory;
            }
            return redisStatus::ok;
        case redisType::verbatimString: {
            if (value.format.size() != 3u) {
                return redisStatus::invalidArgument;
            }
            const usize total = value.text.size() + 4u;
            if (!redisDetail::appendChar(out, '=') ||
                !redisDetail::appendInt(out, static_cast<i64>(total)) ||
                !redisDetail::appendCstr(out, "\r\n") ||
                !redisDetail::appendBytes(out, value.format.data(), 3u) ||
                !redisDetail::appendChar(out, ':') ||
                !redisDetail::appendBytes(out, value.text.data(),
                                          value.text.size()) ||
                !redisDetail::appendCstr(out, "\r\n")) {
                return redisStatus::noMemory;
            }
            return redisStatus::ok;
        }
        case redisType::array:
        case redisType::set:
        case redisType::push:
        case redisType::map: {
            const char prefix = value.type == redisType::array ? '*'
                              : value.type == redisType::set ? '~'
                              : value.type == redisType::push ? '>'
                              : '%';
            usize count = value.elements.size();
            if (value.type == redisType::map) {
                if ((count % 2u) != 0u) {
                    return redisStatus::invalidArgument;
                }
                count /= 2u;
            }
            if (!redisDetail::appendChar(out, prefix) ||
                !redisDetail::appendInt(out, static_cast<i64>(count)) ||
                !redisDetail::appendCstr(out, "\r\n")) {
                return redisStatus::noMemory;
            }
            for (usize i = 0; i < value.elements.size(); ++i) {
                ftl::string child;
                const redisStatus childStatus =
                    redisEncodeValue(&child, value.elements[i]);
                if (childStatus != redisStatus::ok) {
                    return childStatus;
                }
                if (!redisDetail::appendBytes(out, child.data(),
                                              child.size())) {
                    return redisStatus::noMemory;
                }
            }
            return redisStatus::ok;
        }
    }
    return redisStatus::invalidArgument;
}

class redisClient {
public:
    struct settings {
        redisClient& owner;
        settings& set;

        explicit settings(redisClient& value) noexcept
            : owner(value), set(*this) {}
        settings(const settings& other) noexcept
            : owner(other.owner), set(*this) {}

        settings& host(const char* value) noexcept {
            owner.host_.clear();
            if (value != nullptr) {
                (void)owner.host_.append(value);
            }
            return *this;
        }

        settings& host(const ftl::string& value) noexcept {
            owner.host_ = value;
            return *this;
        }

        settings& port(u16 value) noexcept {
            if (value != 0u) {
                owner.port_ = value;
            }
            return *this;
        }

        settings& timeout(i32 milliseconds) noexcept {
            if (milliseconds < 1) {
                milliseconds = 1;
            }
            owner.connectTimeout_ = milliseconds;
            owner.readTimeout_ = milliseconds;
            owner.writeTimeout_ = milliseconds;
            return *this;
        }

        settings& connectTimeout(i32 milliseconds) noexcept {
            if (milliseconds < 1) {
                milliseconds = 1;
            }
            owner.connectTimeout_ = milliseconds;
            return *this;
        }

        settings& readTimeout(i32 milliseconds) noexcept {
            if (milliseconds < 1) {
                milliseconds = 1;
            }
            owner.readTimeout_ = milliseconds;
            return *this;
        }

        settings& writeTimeout(i32 milliseconds) noexcept {
            if (milliseconds < 1) {
                milliseconds = 1;
            }
            owner.writeTimeout_ = milliseconds;
            return *this;
        }

        settings& database(u32 value) noexcept {
            owner.database_ = value;
            return *this;
        }

        settings& username(const char* value) noexcept {
            owner.username_.clear();
            if (value != nullptr) {
                (void)owner.username_.append(value);
            }
            return *this;
        }

        settings& username(const ftl::string& value) noexcept {
            owner.username_ = value;
            return *this;
        }

        settings& password(const char* value) noexcept {
            owner.password_.clear();
            if (value != nullptr) {
                (void)owner.password_.append(value);
            }
            return *this;
        }

        settings& password(const ftl::string& value) noexcept {
            owner.password_ = value;
            return *this;
        }

        settings& maxBulkSize(usize bytes) noexcept {
            if (bytes != 0u) {
                owner.limits_.maxBulkSize = bytes;
            }
            return *this;
        }

        settings& maxArrayLength(usize count) noexcept {
            if (count != 0u) {
                owner.limits_.maxArrayLength = count;
            }
            return *this;
        }

        settings& maxNesting(usize depth) noexcept {
            if (depth != 0u) {
                owner.limits_.maxNesting = depth;
            }
            return *this;
        }

        settings& maxInlineLength(usize length) noexcept {
            if (length != 0u) {
                owner.limits_.maxInlineLength = length;
            }
            return *this;
        }

        settings& limits(const redisLimits& value) noexcept {
            owner.limits_ = value;
            return *this;
        }

        settings& context(dnsResolver* resolver) noexcept {
            owner.resolverContext_ = resolver;
            return *this;
        }

        settings& context(dnsResolver& resolver) noexcept {
            owner.resolverContext_ = &resolver;
            return *this;
        }

        redisReply operator()(const redisArg& key,
                              const redisArg& value) noexcept;
        redisReply operator()(const redisArg& key, const redisArg& value,
                              const redisSetOptions& options) noexcept;
    };

    redisClient() noexcept : set(*this) {}
    redisClient(const redisClient&) = delete;
    redisClient& operator=(const redisClient&) = delete;

    settings set;

    redisStatus connect() noexcept {
        if (connected_ && stream_.IsOpen()) {
            return redisStatus::ok;
        }
        ftl::net::Address address;
        const redisStatus resolveStatus = resolveHost(&address);
        if (resolveStatus != redisStatus::ok) {
            return resolveStatus;
        }
        ftl::net::TcpStream fresh;
        const ftl::net::SocketResult result =
            ftl::net::TcpStream::Connect(address, &fresh, connectTimeout_);
        if (!result.Ok()) {
            return mapSocketError(result.Error, false);
        }
        (void)fresh.SetNoDelay(true);
        stream_ = ftl::Move(fresh);
        connected_ = true;
        rx_.clear();
        rxOffset_ = 0u;

        if (password_.size() != 0u) {
            const redisReply reply =
                username_.size() != 0u
                    ? command("AUTH", username_, password_)
                    : command("AUTH", password_);
            if (reply.status != redisStatus::ok) {
                close();
                return reply.status;
            }
            if (reply.value.isError()) {
                close();
                return redisStatus::authFailed;
            }
        }
        if (database_ != 0u) {
            char dbBuffer[24];
            const usize dbLength = redisDetail::formatInt(
                dbBuffer, sizeof(dbBuffer),
                static_cast<i64>(database_));
            if (dbLength == 0u) {
                close();
                return redisStatus::invalidArgument;
            }
            redisArg selectArgs[2] = {
                redisArg("SELECT"),
                redisArg(dbBuffer, dbLength)
            };
            const redisReply reply = commandArgs(selectArgs, 2u);
            if (reply.status != redisStatus::ok) {
                close();
                return reply.status;
            }
            if (reply.value.isError()) {
                close();
                return redisStatus::selectFailed;
            }
        }
        return redisStatus::ok;
    }

    void close() noexcept {
        if (stream_.IsOpen()) {
            (void)stream_.Close();
        }
        connected_ = false;
        rx_.clear();
        rxOffset_ = 0u;
    }

    bool isConnected() const noexcept {
        return connected_ && stream_.IsOpen();
    }

    redisStatus sendRaw(const void* data, usize size) noexcept {
        if (!isConnected()) {
            return redisStatus::notConnected;
        }
        if (data == nullptr && size != 0u) {
            return redisStatus::invalidArgument;
        }
        if (size == 0u) {
            return redisStatus::ok;
        }
        const ftl::net::SocketResult result =
            stream_.SendAll(data, size, writeTimeout_);
        if (!result.Ok()) {
            const redisStatus mapped = mapSocketError(result.Error, true);
            if (mapped != redisStatus::timeout) {
                close();
            }
            return mapped;
        }
        return redisStatus::ok;
    }

    redisStatus sendCommandArgs(const redisArg* args, usize count) noexcept {
        if (!isConnected()) {
            return redisStatus::notConnected;
        }
        ftl::string wire;
        const redisStatus encodeStatus = redisEncodeArgs(&wire, args, count);
        if (encodeStatus != redisStatus::ok) {
            return encodeStatus;
        }
        return sendRaw(wire.data(), wire.size());
    }

    template <typename... Args>
    redisStatus sendCommand(const Args&... args) noexcept {
        static_assert(sizeof...(Args) > 0u,
                      "redis command needs at least one argument");
        redisArg values[sizeof...(Args)] = {redisArg(args)...};
        return sendCommandArgs(values, sizeof...(Args));
    }

    redisStatus readReply(redisReply* out) noexcept {
        if (out == nullptr) {
            return redisStatus::invalidArgument;
        }
        out->clear();
        if (!isConnected()) {
            out->status = redisStatus::notConnected;
            return out->status;
        }
        for (;;) {
            const usize available = rx_.size() - rxOffset_;
            if (available != 0u) {
                redisValue value;
                usize consumed = 0u;
                const redisStatus status = redisDecodeValue(
                    rx_.data() + rxOffset_, available, &value, &consumed,
                    limits_);
                if (status == redisStatus::ok) {
                    rxOffset_ += consumed;
                    if (rxOffset_ >= rx_.size()) {
                        rx_.clear();
                        rxOffset_ = 0u;
                    }
                    out->status = redisStatus::ok;
                    out->value = ftl::Move(value);
                    return redisStatus::ok;
                }
                if (status != redisStatus::incomplete) {
                    out->status = status;
                    if (status == redisStatus::malformed ||
                        status == redisStatus::badLineEnding ||
                        status == redisStatus::negativeLength ||
                        status == redisStatus::tooLarge ||
                        status == redisStatus::tooDeep) {
                        close();
                    }
                    return status;
                }
            }
            const redisStatus fillStatus = fillRx(readTimeout_);
            if (fillStatus != redisStatus::ok) {
                out->status = fillStatus;
                return fillStatus;
            }
        }
    }

    redisReply readReply() noexcept {
        redisReply reply;
        (void)readReply(&reply);
        return reply;
    }

    redisReply commandArgs(const redisArg* args, usize count) noexcept {
        redisReply reply;
        const redisStatus sendStatus = sendCommandArgs(args, count);
        if (sendStatus != redisStatus::ok) {
            reply.status = sendStatus;
            return reply;
        }
        (void)readReply(&reply);
        return reply;
    }

    template <typename... Args>
    redisReply command(const Args&... args) noexcept {
        static_assert(sizeof...(Args) > 0u,
                      "redis command needs at least one argument");
        redisArg values[sizeof...(Args)] = {redisArg(args)...};
        return commandArgs(values, sizeof...(Args));
    }

    redisReply ping() noexcept { return command("PING"); }

    redisReply ping(const redisArg& message) noexcept {
        return command("PING", message);
    }

    redisReply auth(const char* passwordValue) noexcept {
        if (passwordValue == nullptr) {
            redisReply reply;
            reply.status = redisStatus::invalidArgument;
            return reply;
        }
        return command("AUTH", passwordValue);
    }

    redisReply auth(const char* user, const char* passwordValue) noexcept {
        if (user == nullptr || passwordValue == nullptr) {
            redisReply reply;
            reply.status = redisStatus::invalidArgument;
            return reply;
        }
        return command("AUTH", user, passwordValue);
    }

    redisReply select(u32 database) noexcept {
        char buffer[24];
        const usize length = redisDetail::formatInt(
            buffer, sizeof(buffer), static_cast<i64>(database));
        if (length == 0u) {
            redisReply reply;
            reply.status = redisStatus::invalidArgument;
            return reply;
        }
        redisArg values[2] = {redisArg("SELECT"),
                              redisArg(buffer, length)};
        return commandArgs(values, 2u);
    }

    redisReply get(const redisArg& key) noexcept {
        return command("GET", key);
    }

    redisReply setCommand(const redisArg& key,
                          const redisArg& value) noexcept {
        return command("SET", key, value);
    }

    redisReply setCommand(const redisArg& key, const redisArg& value,
                          const redisSetOptions& options) noexcept {
        if (options.exSeconds >= 0 && options.pxMilliseconds >= 0) {
            redisReply reply;
            reply.status = redisStatus::invalidArgument;
            return reply;
        }
        if (options.nx && options.xx) {
            redisReply reply;
            reply.status = redisStatus::invalidArgument;
            return reply;
        }
        if (options.exSeconds < -1 || options.pxMilliseconds < -1) {
            redisReply reply;
            reply.status = redisStatus::invalidArgument;
            return reply;
        }
        if (options.exSeconds == 0 || options.pxMilliseconds == 0) {
            redisReply reply;
            reply.status = redisStatus::invalidArgument;
            return reply;
        }
        char exBuffer[24];
        char pxBuffer[24];
        usize exLength = 0u;
        usize pxLength = 0u;
        if (options.exSeconds > 0) {
            exLength = redisDetail::formatInt(
                exBuffer, sizeof(exBuffer), options.exSeconds);
        }
        if (options.pxMilliseconds > 0) {
            pxLength = redisDetail::formatInt(
                pxBuffer, sizeof(pxBuffer), options.pxMilliseconds);
        }
        redisArg values[10];
        usize count = 0u;
        values[count++] = redisArg("SET");
        values[count++] = key;
        values[count++] = value;
        if (options.exSeconds > 0) {
            values[count++] = redisArg("EX");
            values[count++] = redisArg(exBuffer, exLength);
        }
        if (options.pxMilliseconds > 0) {
            values[count++] = redisArg("PX");
            values[count++] = redisArg(pxBuffer, pxLength);
        }
        if (options.nx) {
            values[count++] = redisArg("NX");
        }
        if (options.xx) {
            values[count++] = redisArg("XX");
        }
        if (options.keepTtl) {
            values[count++] = redisArg("KEEPTTL");
        }
        return commandArgs(values, count);
    }

    redisReply setex(const redisArg& key, u64 seconds,
                     const redisArg& value) noexcept {
        char buffer[24];
        const usize length = redisDetail::formatInt(
            buffer, sizeof(buffer), static_cast<i64>(seconds));
        if (length == 0u) {
            redisReply reply;
            reply.status = redisStatus::invalidArgument;
            return reply;
        }
        redisArg values[4] = {redisArg("SETEX"), key,
                              redisArg(buffer, length), value};
        return commandArgs(values, 4u);
    }

    redisReply psetex(const redisArg& key, u64 milliseconds,
                      const redisArg& value) noexcept {
        char buffer[24];
        const usize length = redisDetail::formatInt(
            buffer, sizeof(buffer), static_cast<i64>(milliseconds));
        if (length == 0u) {
            redisReply reply;
            reply.status = redisStatus::invalidArgument;
            return reply;
        }
        redisArg values[4] = {redisArg("PSETEX"), key,
                              redisArg(buffer, length), value};
        return commandArgs(values, 4u);
    }

    template <typename... Args>
    redisReply del(const Args&... keys) noexcept {
        static_assert(sizeof...(Args) > 0u, "del needs at least one key");
        redisArg values[sizeof...(Args) + 1u] = {
            redisArg("DEL"), redisArg(keys)...
        };
        return commandArgs(values, sizeof...(Args) + 1u);
    }

    template <typename... Args>
    redisReply exists(const Args&... keys) noexcept {
        static_assert(sizeof...(Args) > 0u, "exists needs at least one key");
        redisArg values[sizeof...(Args) + 1u] = {
            redisArg("EXISTS"), redisArg(keys)...
        };
        return commandArgs(values, sizeof...(Args) + 1u);
    }

    redisReply incr(const redisArg& key) noexcept {
        return command("INCR", key);
    }

    redisReply incrBy(const redisArg& key, i64 delta) noexcept {
        return signedByCommand("INCRBY", key, delta);
    }

    redisReply decr(const redisArg& key) noexcept {
        return command("DECR", key);
    }

    redisReply decrBy(const redisArg& key, i64 delta) noexcept {
        return signedByCommand("DECRBY", key, delta);
    }

    template <typename... Args>
    redisReply mget(const Args&... keys) noexcept {
        static_assert(sizeof...(Args) > 0u, "mget needs at least one key");
        redisArg values[sizeof...(Args) + 1u] = {
            redisArg("MGET"), redisArg(keys)...
        };
        return commandArgs(values, sizeof...(Args) + 1u);
    }

    template <typename... Args>
    redisReply mset(const Args&... pairs) noexcept {
        static_assert(sizeof...(Args) >= 2u,
                      "mset needs key/value pairs");
        if constexpr ((sizeof...(Args) % 2u) != 0u) {
            redisReply reply;
            reply.status = redisStatus::invalidArgument;
            return reply;
        } else {
            redisArg values[sizeof...(Args) + 1u] = {
                redisArg("MSET"), redisArg(pairs)...
            };
            return commandArgs(values, sizeof...(Args) + 1u);
        }
    }

    redisReply hset(const redisArg& key, const redisArg& field,
                    const redisArg& value) noexcept {
        return command("HSET", key, field, value);
    }

    redisReply hget(const redisArg& key, const redisArg& field) noexcept {
        return command("HGET", key, field);
    }

    redisReply hgetall(const redisArg& key) noexcept {
        return command("HGETALL", key);
    }

    template <typename... Args>
    redisReply lpush(const redisArg& key, const Args&... valuesArgs) noexcept {
        static_assert(sizeof...(Args) > 0u,
                      "lpush needs at least one value");
        redisArg values[sizeof...(Args) + 2u] = {
            redisArg("LPUSH"), key, redisArg(valuesArgs)...
        };
        return commandArgs(values, sizeof...(Args) + 2u);
    }

    redisReply rpop(const redisArg& key) noexcept {
        return command("RPOP", key);
    }

    redisReply lrange(const redisArg& key, i64 start, i64 stop) noexcept {
        char startBuffer[24];
        char stopBuffer[24];
        const usize startLength = redisDetail::formatInt(
            startBuffer, sizeof(startBuffer), start);
        const usize stopLength = redisDetail::formatInt(
            stopBuffer, sizeof(stopBuffer), stop);
        redisArg values[4] = {
            redisArg("LRANGE"), key,
            redisArg(startBuffer, startLength),
            redisArg(stopBuffer, stopLength)
        };
        return commandArgs(values, 4u);
    }

    redisReply publish(const redisArg& channel,
                       const redisArg& message) noexcept {
        return command("PUBLISH", channel, message);
    }

    redisReply subscribe(const redisArg& channel) noexcept {
        return command("SUBSCRIBE", channel);
    }

    redisReply psubscribe(const redisArg& pattern) noexcept {
        return command("PSUBSCRIBE", pattern);
    }

    redisReply receivePush() noexcept {
        return readReply();
    }

private:
    redisReply signedByCommand(const char* name, const redisArg& key,
                               i64 delta) noexcept {
        char buffer[24];
        const usize length = redisDetail::formatInt(
            buffer, sizeof(buffer), delta);
        if (name == nullptr || length == 0u) {
            redisReply reply;
            reply.status = redisStatus::invalidArgument;
            return reply;
        }
        redisArg values[3] = {
            redisArg(name), key, redisArg(buffer, length)
        };
        return commandArgs(values, 3u);
    }

    redisStatus resolveHost(ftl::net::Address* out) noexcept {
        if (out == nullptr || host_.size() == 0u) {
            return redisStatus::invalidArgument;
        }
        if (host_.Equals(ftl::string("localhost"))) {
            if (ftl::net::ParseIpv4("127.0.0.1", out, port_)) {
                return redisStatus::ok;
            }
            return redisStatus::dnsFailure;
        }
        if (ftl::net::ParseIpv4(host_.c_str(), out, port_)) {
            return redisStatus::ok;
        }
        if (ftl::net::ParseIpv6(host_.c_str(), out, port_)) {
            return redisStatus::ok;
        }
        dnsResolver* resolver =
            resolverContext_ != nullptr ? resolverContext_ : &defaultResolver_;
        ftl::net::Address resolved;
        const dnsError error = resolver->resolve(
            host_.c_str(), &resolved, connectTimeout_);
        if (error != dnsError::ok) {
            return error == dnsError::timeout ? redisStatus::timeout
                                              : redisStatus::dnsFailure;
        }
        if (!resolved.SetPort(port_)) {
            return redisStatus::dnsFailure;
        }
        *out = resolved;
        return redisStatus::ok;
    }

    static redisStatus mapSocketError(ftl::net::SocketError error,
                                      bool sending) noexcept {
        if (error == ftl::net::SocketError::Timeout ||
            error == ftl::net::SocketError::WouldBlock) {
            return redisStatus::timeout;
        }
        if (error == ftl::net::SocketError::Closed ||
            error == ftl::net::SocketError::ConnectionReset ||
            error == ftl::net::SocketError::BrokenPipe) {
            return redisStatus::closed;
        }
        if (error == ftl::net::SocketError::NotConnected) {
            return redisStatus::notConnected;
        }
        return sending ? redisStatus::sendFailed : redisStatus::connectFailed;
    }

    void compactRx() noexcept {
        if (rxOffset_ == 0u) {
            return;
        }
        if (rxOffset_ >= rx_.size()) {
            rx_.clear();
            rxOffset_ = 0u;
            return;
        }
        const usize remaining = rx_.size() - rxOffset_;
        for (usize i = 0; i < remaining; ++i) {
            rx_[i] = rx_[rxOffset_ + i];
        }
        (void)rx_.resize(remaining);
        rxOffset_ = 0u;
    }

    redisStatus fillRx(i32 timeoutMs) noexcept {
        compactRx();
        u8 chunk[8192];
        const ftl::net::SocketIoResult received =
            stream_.RecvSome(chunk, sizeof(chunk), timeoutMs);
        if (!received.Ok()) {
            const redisStatus mapped = mapSocketError(received.Error, false);
            if (mapped != redisStatus::timeout) {
                close();
            }
            return mapped;
        }
        if (received.Bytes == 0u) {
            close();
            return redisStatus::closed;
        }
        if (!rx_.reserve(rx_.size() + received.Bytes)) {
            return redisStatus::noMemory;
        }
        for (usize i = 0; i < received.Bytes; ++i) {
            if (!rx_.push_back(chunk[i])) {
                return redisStatus::noMemory;
            }
        }
        return redisStatus::ok;
    }

    dnsResolver defaultResolver_;
    dnsResolver* resolverContext_ = nullptr;
    ftl::net::TcpStream stream_;
    bool connected_ = false;
    ftl::string host_ = "127.0.0.1";
    u16 port_ = kRedisDefaultPort;
    i32 connectTimeout_ = 2000;
    i32 readTimeout_ = 2000;
    i32 writeTimeout_ = 2000;
    u32 database_ = 0u;
    ftl::string username_;
    ftl::string password_;
    redisLimits limits_;
    ftl::vector<u8> rx_;
    usize rxOffset_ = 0u;
};

inline redisReply redisClient::settings::operator()(
    const redisArg& key, const redisArg& value) noexcept {
    return owner.setCommand(key, value);
}

inline redisReply redisClient::settings::operator()(
    const redisArg& key, const redisArg& value,
    const redisSetOptions& options) noexcept {
    return owner.setCommand(key, value, options);
}

} // namespace ftl::protocol
