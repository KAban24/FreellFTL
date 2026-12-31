#pragma once

// WebSocket (RFC 6455) handshake, frame codec and highload server facade.
// Handshake, frame codec and server integration for ftl::net::HighloadServer.

#include "../types.hpp"
#include "../core/span.hpp"
#include "../core/string.hpp"
#include "../core/vector.hpp"
#include "../placement.hpp"
#include "../memory.hpp"
#include "../mt.hpp"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wconversion"
#endif
#include "../core/network.hpp"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
#include "../placement.hpp"
#include "sha1.hpp"
#include "tls.hpp"

namespace ftl::protocol {

inline constexpr char wsGuid[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
inline constexpr usize wsGuidLength = sizeof(wsGuid) - 1u;
inline constexpr usize wsMaxControlPayload = 125u;

enum class wsOpcode : u8 {
    continuation = 0x0,
    text = 0x1,
    binary = 0x2,
    close = 0x8,
    ping = 0x9,
    pong = 0xA
};

enum class wsCloseCode : u16 {
    normal = 1000,
    goingAway = 1001,
    protocolError = 1002,
    unsupportedData = 1003,
    noStatus = 1005,
    abnormal = 1006,
    invalidPayload = 1007,
    policyViolation = 1008,
    messageTooBig = 1009,
    mandatoryExtension = 1010,
    internalError = 1011,
    serviceRestart = 1012,
    tryAgainLater = 1013,
    badGateway = 1014,
    tlsHandshake = 1015
};

enum class wsError : u8 {
    none = 0,
    needMoreData,
    badFrame,
    badRsv,
    badOpcode,
    invalidMask,
    controlTooLarge,
    fragmentedControl,
    lengthOverflow,
    frameTooLarge,
    messageTooLarge,
    invalidUtf8,
    badCloseCode,
    badClosePayload,
    badFragment,
    bufferTooSmall,
    outOfMemory
};

enum class wsMaskRule : u8 {
    any = 0,
    requireMasked,
    requireUnmasked
};

enum class wsHandshakeError : u8 {
    ok = 0,
    incomplete,
    badRequest,
    upgradeRequired,
    notFound
};

inline bool wsIsControlOpcode(wsOpcode opcode) noexcept {
    return opcode == wsOpcode::close || opcode == wsOpcode::ping ||
           opcode == wsOpcode::pong;
}

inline u8 wsOpcodeValue(wsOpcode opcode) noexcept {
    return static_cast<u8>(opcode);
}

inline bool wsIsKnownOpcode(u8 value) noexcept {
    return value == 0x0u || value == 0x1u || value == 0x2u ||
           value == 0x8u || value == 0x9u || value == 0xAu;
}

struct wsMessage {
    wsOpcode opcode = wsOpcode::text;
    ftl::net::ByteSpan payload{};

    [[nodiscard]] bool isText() const noexcept {
        return opcode == wsOpcode::text;
    }
    [[nodiscard]] bool isBinary() const noexcept {
        return opcode == wsOpcode::binary;
    }
    [[nodiscard]] usize size() const noexcept { return payload.Length; }
    [[nodiscard]] const u8* data() const noexcept { return payload.Data; }
};

struct wsFrame {
    wsOpcode opcode = wsOpcode::text;
    bool fin = true;
    bool masked = false;
    u8 rsv = 0;
    u8 maskKey[4] = {0, 0, 0, 0};
    ftl::net::ByteSpan payload{};
};

struct wsFrameHeader {
    wsOpcode opcode = wsOpcode::text;
    bool fin = true;
    bool masked = false;
    u8 rsv = 0;
    u8 maskKey[4] = {0, 0, 0, 0};
    u64 payloadLength = 0;
    usize headerLength = 0;
};

struct wsHandshakeRequest {
    const char* method = nullptr;
    usize methodLength = 0;
    const char* target = nullptr;
    usize targetLength = 0;
    const char* path = nullptr;
    usize pathLength = 0;
    const char* query = nullptr;
    usize queryLength = 0;
    const char* key = nullptr;
    usize keyLength = 0;
    const char* version = nullptr;
    usize versionLength = 0;
    const char* subprotocol = nullptr;
    usize subprotocolLength = 0;
    const char* cookie = nullptr;
    usize cookieLength = 0;
    const char* raw = nullptr;
    usize rawLength = 0;
    bool hasHost = false;
};

namespace detail {

inline usize wsStrLen(const char* text) noexcept {
    if (text == nullptr) {
        return 0;
    }
    usize length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    return length;
}

inline char wsLowerAscii(char value) noexcept {
    if (value >= 'A' && value <= 'Z') {
        return static_cast<char>(value + ('a' - 'A'));
    }
    return value;
}

inline bool wsEqualsIgnoreCase(const char* a, usize aLength,
                               const char* b, usize bLength) noexcept {
    if (aLength != bLength) {
        return false;
    }
    for (usize i = 0; i < aLength; ++i) {
        if (wsLowerAscii(a[i]) != wsLowerAscii(b[i])) {
            return false;
        }
    }
    return true;
}

inline bool wsEquals(const char* a, usize aLength,
                     const char* b, usize bLength) noexcept {
    if (aLength != bLength) {
        return false;
    }
    for (usize i = 0; i < aLength; ++i) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

inline bool wsTokenListContains(const char* value, usize valueLength,
                                const char* token, usize tokenLength,
                                bool ignoreCase) noexcept {
    if (value == nullptr || token == nullptr || tokenLength == 0) {
        return false;
    }
    usize position = 0;
    while (position <= valueLength) {
        usize start = position;
        while (start < valueLength &&
               (value[start] == ' ' || value[start] == '\t')) {
            ++start;
        }
        usize end = start;
        while (end < valueLength && value[end] != ',') {
            ++end;
        }
        usize trimmedEnd = end;
        while (trimmedEnd > start &&
               (value[trimmedEnd - 1] == ' ' || value[trimmedEnd - 1] == '\t')) {
            --trimmedEnd;
        }
        const usize length = trimmedEnd - start;
        if (length == tokenLength) {
            bool match = true;
            for (usize i = 0; i < length; ++i) {
                const char left = ignoreCase ? wsLowerAscii(value[start + i])
                                             : value[start + i];
                const char right = ignoreCase ? wsLowerAscii(token[i])
                                              : token[i];
                if (left != right) {
                    match = false;
                    break;
                }
            }
            if (match) {
                return true;
            }
        }
        if (end >= valueLength) {
            break;
        }
        position = end + 1u;
    }
    return false;
}

inline bool wsIsHttpTokenChar(char value) noexcept {
    const unsigned char c = static_cast<unsigned char>(value);
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9')) {
        return true;
    }
    switch (c) {
    case '!': case '#': case '$': case '%': case '&': case '\'':
    case '*': case '+': case '-': case '.': case '^': case '_':
    case '`': case '|': case '~':
        return true;
    default:
        return false;
    }
}

inline bool wsIsTokenListValue(const char* value, usize length) noexcept {
    if (value == nullptr || length == 0) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        if (!wsIsHttpTokenChar(value[i])) {
            return false;
        }
    }
    return true;
}

inline int wsBase64Symbol(char value) noexcept {
    if (value >= 'A' && value <= 'Z') {
        return value - 'A';
    }
    if (value >= 'a' && value <= 'z') {
        return value - 'a' + 26;
    }
    if (value >= '0' && value <= '9') {
        return value - '0' + 52;
    }
    if (value == '+') {
        return 62;
    }
    if (value == '/') {
        return 63;
    }
    return -1;
}

inline bool wsIsValidKey(const char* key, usize length) noexcept {
    if (key == nullptr || length != 24u) {
        return false;
    }
    if (key[22] != '=' || key[23] != '=') {
        return false;
    }
    for (usize i = 0; i < 22u; ++i) {
        if (wsBase64Symbol(key[i]) < 0) {
            return false;
        }
    }
    const int last = wsBase64Symbol(key[21]);
    if (last < 0 || (last & 0x0F) != 0) {
        return false;
    }
    return true;
}

inline bool wsIsAsciiDigit(char value) noexcept {
    return value >= '0' && value <= '9';
}

inline bool wsIsAsciiHex(char value) noexcept {
    return (value >= '0' && value <= '9') ||
           (value >= 'a' && value <= 'f') ||
           (value >= 'A' && value <= 'F');
}

inline bool wsIsValidPortText(const char* text, usize length) noexcept {
    if (text == nullptr || length == 0 || length > 5u) {
        return false;
    }
    u32 value = 0;
    for (usize i = 0; i < length; ++i) {
        if (!wsIsAsciiDigit(text[i])) {
            return false;
        }
        value = value * 10u + static_cast<u32>(text[i] - '0');
    }
    return value >= 1u && value <= 65535u;
}

inline bool wsIsValidIpv4Text(const char* text, usize length) noexcept {
    if (text == nullptr || length == 0) {
        return false;
    }
    usize parts = 0;
    usize partLength = 0;
    u32 partValue = 0;
    for (usize i = 0; i <= length; ++i) {
        const char c = i < length ? text[i] : '.';
        if (c == '.') {
            if (partLength == 0) {
                return false;
            }
            ++parts;
            partLength = 0;
            partValue = 0;
            if (i == length) {
                break;
            }
        } else if (wsIsAsciiDigit(c)) {
            if (partLength >= 3u) {
                return false;
            }
            partValue = partValue * 10u + static_cast<u32>(c - '0');
            if (partValue > 255u) {
                return false;
            }
            ++partLength;
        } else {
            return false;
        }
    }
    return parts == 4u;
}

inline bool wsIsValidIpv6Literal(const char* text, usize length) noexcept {
    if (text == nullptr || length < 2u || length > 45u) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        const char c = text[i];
        if (!(wsIsAsciiHex(c) || c == ':' || c == '.')) {
            return false;
        }
    }
    bool seenCompression = false;
    usize groups = 0;
    usize pos = 0;
    if (length >= 2u && text[0] == ':' && text[1] == ':') {
        seenCompression = true;
        pos = 2u;
        if (pos == length) {
            return true;
        }
    }
    while (pos < length) {
        if (text[pos] == ':') {
            return false;
        }
        const usize start = pos;
        while (pos < length && text[pos] != ':') {
            ++pos;
        }
        const usize groupLength = pos - start;
        if (groupLength == 0) {
            return false;
        }
        bool hasDot = false;
        for (usize i = start; i < pos; ++i) {
            if (text[i] == '.') {
                hasDot = true;
                break;
            }
        }
        if (hasDot) {
            if (pos != length) {
                return false;
            }
            if (!wsIsValidIpv4Text(text + start, groupLength)) {
                return false;
            }
            groups += 2u;
        } else {
            if (groupLength > 4u) {
                return false;
            }
            for (usize i = start; i < pos; ++i) {
                if (!wsIsAsciiHex(text[i])) {
                    return false;
                }
            }
            ++groups;
        }
        if (pos >= length) {
            break;
        }
        if (pos + 1u < length && text[pos + 1u] == ':') {
            if (seenCompression) {
                return false;
            }
            seenCompression = true;
            pos += 2u;
            if (pos == length) {
                break;
            }
        } else {
            ++pos;
            if (pos >= length) {
                return false;
            }
        }
    }
    if (groups > 8u) {
        return false;
    }
    if (seenCompression) {
        return groups < 8u;
    }
    return groups == 8u;
}

inline bool wsIsValidHostName(const char* text, usize length) noexcept {
    if (text == nullptr || length == 0 || length > 253u) {
        return false;
    }
    if (text[0] == '.' || text[length - 1u] == '.') {
        return false;
    }
    bool allNumericOrDot = true;
    bool hasDot = false;
    usize labelStart = 0;
    usize labelLength = 0;
    for (usize i = 0; i < length; ++i) {
        const char c = text[i];
        if (c == '.') {
            if (labelLength == 0 || labelLength > 63u) {
                return false;
            }
            if (text[labelStart] == '-' || text[i - 1u] == '-') {
                return false;
            }
            hasDot = true;
            labelStart = i + 1u;
            labelLength = 0;
            continue;
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
            allNumericOrDot = false;
        } else if (c >= '0' && c <= '9') {
            // Numeric label characters are valid for hostnames and IPv4.
        } else if (c == '-') {
            allNumericOrDot = false;
        } else {
            return false;
        }
        ++labelLength;
        if (labelLength > 63u) {
            return false;
        }
    }
    if (labelLength == 0 || labelLength > 63u) {
        return false;
    }
    if (text[labelStart] == '-' || text[length - 1u] == '-') {
        return false;
    }
    if (allNumericOrDot) {
        return hasDot && wsIsValidIpv4Text(text, length);
    }
    return true;
}

inline bool wsIsValidHostHeader(const char* host, usize length) noexcept {
    if (host == nullptr || length == 0 || length > 512u) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        const u8 c = static_cast<u8>(host[i]);
        if (c <= 0x20u || c >= 0x7Fu || host[i] == '@' || host[i] == '/' ||
            host[i] == '?' || host[i] == '#' || host[i] == '\\' ||
            host[i] == ',') {
            return false;
        }
    }
    if (host[0] == '[') {
        usize close = 1;
        while (close < length && host[close] != ']') {
            ++close;
        }
        if (close >= length) {
            return false;
        }
        if (!wsIsValidIpv6Literal(host + 1u, close - 1u)) {
            return false;
        }
        if (close + 1u == length) {
            return true;
        }
        if (host[close + 1u] != ':') {
            return false;
        }
        return wsIsValidPortText(host + close + 2u,
                                 length - (close + 2u));
    }
    usize colon = length;
    for (usize i = 0; i < length; ++i) {
        if (host[i] == '[' || host[i] == ']') {
            return false;
        }
        if (host[i] == ':') {
            if (colon != length) {
                return false;
            }
            colon = i;
        }
    }
    if (colon == length) {
        return wsIsValidHostName(host, length);
    }
    if (colon == 0) {
        return false;
    }
    if (!wsIsValidHostName(host, colon)) {
        return false;
    }
    return wsIsValidPortText(host + colon + 1u, length - colon - 1u);
}

inline bool wsAppendText(ftl::net::MutableByteSpan output, usize* offset,
                         const char* text, usize textLength) noexcept {
    if (offset == nullptr || text == nullptr) {
        return false;
    }
    if (*offset > output.Length || textLength > output.Length - *offset) {
        return false;
    }
    if (textLength != 0 && output.Data == nullptr) {
        return false;
    }
    for (usize i = 0; i < textLength; ++i) {
        output.Data[*offset + i] = static_cast<u8>(text[i]);
    }
    *offset += textLength;
    return true;
}

template <usize count>
inline bool wsAppendLiteral(ftl::net::MutableByteSpan output, usize* offset,
                            const char (&text)[count]) noexcept {
    return wsAppendText(output, offset, text, count - 1u);
}

inline bool wsFindLine(const u8* data, usize start, usize limit,
                       usize* contentEnd, usize* next) noexcept {
    for (usize i = start; i < limit; ++i) {
        if (data[i] == '\n') {
            return false;
        }
        if (data[i] == '\r') {
            if (i + 1u >= limit || data[i + 1u] != '\n') {
                return false;
            }
            if (contentEnd != nullptr) {
                *contentEnd = i;
            }
            if (next != nullptr) {
                *next = i + 2u;
            }
            return true;
        }
    }
    return false;
}

inline bool wsCheckedAdd(usize& total, usize value) noexcept {
    if (value > static_cast<usize>(-1) - total) {
        return false;
    }
    total += value;
    return true;
}

inline bool wsAppendBytes(ftl::vector<u8>& target, const u8* data,
                          usize length) noexcept {
    if (length == 0) {
        return true;
    }
    if (data == nullptr) {
        return false;
    }
    const usize oldSize = target.size();
    if (length > static_cast<usize>(-1) - oldSize) {
        return false;
    }
    if (!target.resize(oldSize + length)) {
        return false;
    }
    if (target.data() == nullptr) {
        return false;
    }
    ftl::mem::Copy(target.data() + oldSize, data, length);
    return true;
}

inline ftl::net::ServerConfig wsDefaultConfig() noexcept {
    ftl::net::ServerConfig config;
    config.Workers = 1u;
    config.Backlog = 4096;
    config.MaxConnectionsPerWorker = 1024;
    return config;
}

} // namespace detail

inline bool wsIsValidKey(const char* key, usize length) noexcept {
    return detail::wsIsValidKey(key, length);
}

inline bool wsIsValidUtf8(const u8* data, usize length) noexcept {
    if (length == 0) {
        return true;
    }
    if (data == nullptr) {
        return false;
    }
    usize i = 0;
    while (i < length) {
        const u8 lead = data[i++];
        if (lead < 0x80u) {
            continue;
        }
        if (lead >= 0xC2u && lead <= 0xDFu) {
            if (i >= length || (data[i] & 0xC0u) != 0x80u) {
                return false;
            }
            ++i;
            continue;
        }
        if (lead >= 0xE0u && lead <= 0xEFu) {
            if (i + 1u >= length) {
                return false;
            }
            const u8 second = data[i];
            const u8 third = data[i + 1u];
            if ((second & 0xC0u) != 0x80u || (third & 0xC0u) != 0x80u) {
                return false;
            }
            if (lead == 0xE0u && second < 0xA0u) {
                return false;
            }
            if (lead == 0xEDu && second >= 0xA0u) {
                return false;
            }
            i += 2u;
            continue;
        }
        if (lead >= 0xF0u && lead <= 0xF4u) {
            if (i + 2u >= length) {
                return false;
            }
            const u8 second = data[i];
            const u8 third = data[i + 1u];
            const u8 fourth = data[i + 2u];
            if ((second & 0xC0u) != 0x80u || (third & 0xC0u) != 0x80u ||
                (fourth & 0xC0u) != 0x80u) {
                return false;
            }
            if (lead == 0xF0u && second < 0x90u) {
                return false;
            }
            if (lead == 0xF4u && second >= 0x90u) {
                return false;
            }
            i += 3u;
            continue;
        }
        return false;
    }
    return true;
}

inline bool wsIsValidCloseCode(u16 code) noexcept {
    if (code >= 3000u && code <= 4999u) {
        return true;
    }
    switch (code) {
    case 1000u:
    case 1001u:
    case 1002u:
    case 1003u:
    case 1007u:
    case 1008u:
    case 1009u:
    case 1010u:
    case 1011u:
    case 1012u:
    case 1013u:
    case 1014u:
        return true;
    default:
        return false;
    }
}

inline u16 wsCloseCodeForError(wsError error) noexcept {
    switch (error) {
    case wsError::invalidUtf8:
        return static_cast<u16>(wsCloseCode::invalidPayload);
    case wsError::frameTooLarge:
    case wsError::messageTooLarge:
        return static_cast<u16>(wsCloseCode::messageTooBig);
    case wsError::outOfMemory:
        return static_cast<u16>(wsCloseCode::internalError);
    default:
        return static_cast<u16>(wsCloseCode::protocolError);
    }
}

inline bool wsComputeAccept(const char* key, usize keyLength, char* out,
                            usize outCapacity) noexcept {
    if (out == nullptr || outCapacity < 29u || !detail::wsIsValidKey(key, keyLength)) {
        return false;
    }
    sha1 hasher;
    hasher.update(key, keyLength);
    hasher.update(wsGuid, wsGuidLength);
    u8 digest[sha1::digestSize];
    hasher.final(digest);
    usize encoded = 0;
    if (!sha1::base64(digest, sizeof(digest), out, outCapacity - 1u, &encoded)) {
        return false;
    }
    if (encoded != 28u) {
        return false;
    }
    out[encoded] = '\0';
    return true;
}

inline bool wsComputeAccept(const char* key, usize keyLength,
                            char out[29]) noexcept {
    return wsComputeAccept(key, keyLength, out, 29u);
}

inline bool wsBuildUpgradeResponse(const char* key, usize keyLength,
                                   const char* subprotocol,
                                   ftl::net::MutableByteSpan output,
                                   usize* written) noexcept {
    if (written == nullptr) {
        return false;
    }
    *written = 0;
    char accept[29];
    if (!wsComputeAccept(key, keyLength, accept, sizeof(accept))) {
        return false;
    }
    usize position = 0;
    if (!detail::wsAppendLiteral(output, &position,
            "HTTP/1.1 101 Switching Protocols\r\n"
            "Upgrade: websocket\r\n"
            "Connection: Upgrade\r\n"
            "Sec-WebSocket-Accept: ") ||
        !detail::wsAppendText(output, &position, accept, 28u) ||
        !detail::wsAppendLiteral(output, &position, "\r\n")) {
        return false;
    }
    if (subprotocol != nullptr && subprotocol[0] != '\0') {
        const usize subprotocolLength = detail::wsStrLen(subprotocol);
        if (!detail::wsIsTokenListValue(subprotocol, subprotocolLength)) {
            return false;
        }
        if (!detail::wsAppendLiteral(output, &position,
                                     "Sec-WebSocket-Protocol: ") ||
            !detail::wsAppendText(output, &position, subprotocol,
                                  subprotocolLength) ||
            !detail::wsAppendLiteral(output, &position, "\r\n")) {
            return false;
        }
    }
    if (!detail::wsAppendLiteral(output, &position, "\r\n")) {
        return false;
    }
    *written = position;
    return true;
}

inline usize wsBuildErrorResponse(u16 status,
                                  ftl::net::MutableByteSpan output) noexcept {
    const char* statusLine =
        "HTTP/1.1 400 Bad Request\r\n";
    if (status == 404u) {
        statusLine = "HTTP/1.1 404 Not Found\r\n";
    } else if (status == 426u) {
        statusLine = "HTTP/1.1 426 Upgrade Required\r\n";
    }
    usize position = 0;
    if (!detail::wsAppendText(output, &position, statusLine,
                              detail::wsStrLen(statusLine)) ||
        !detail::wsAppendLiteral(output, &position,
                                 "Connection: close\r\n"
                                 "Content-Length: 0\r\n")) {
        return 0;
    }
    if (status == 426u &&
        !detail::wsAppendLiteral(output, &position,
                                 "Sec-WebSocket-Version: 13\r\n")) {
        return 0;
    }
    if (!detail::wsAppendLiteral(output, &position, "\r\n")) {
        return 0;
    }
    return position;
}

inline wsHandshakeError wsParseHttpUpgrade(ftl::net::ByteSpan input,
                                           wsHandshakeRequest* out,
                                           usize* headerBytes,
                                           usize maxHeaderBytes = 16384u) noexcept {
    if (out == nullptr || headerBytes == nullptr) {
        return wsHandshakeError::badRequest;
    }
    *out = wsHandshakeRequest{};
    *headerBytes = 0;
    if (input.Data == nullptr && input.Length != 0) {
        return wsHandshakeError::badRequest;
    }
    usize headerEnd = 0;
    for (usize i = 0; i + 3u < input.Length; ++i) {
        if (input.Data[i] == '\r' && input.Data[i + 1u] == '\n' &&
            input.Data[i + 2u] == '\r' && input.Data[i + 3u] == '\n') {
            headerEnd = i + 4u;
            break;
        }
    }
    if (headerEnd == 0) {
        if (input.Length > maxHeaderBytes) {
            return wsHandshakeError::badRequest;
        }
        return wsHandshakeError::incomplete;
    }
    if (headerEnd > maxHeaderBytes) {
        return wsHandshakeError::badRequest;
    }
    const char* raw = reinterpret_cast<const char*>(input.Data);
    const u8* data = input.Data;
    usize lineEnd = 0;
    usize next = 0;
    if (!detail::wsFindLine(data, 0, headerEnd, &lineEnd, &next)) {
        return wsHandshakeError::badRequest;
    }
    usize firstSpace = 0;
    while (firstSpace < lineEnd && data[firstSpace] != ' ') {
        ++firstSpace;
    }
    if (firstSpace == 0 || firstSpace >= lineEnd) {
        return wsHandshakeError::badRequest;
    }
    const char* method = raw;
    const usize methodLength = firstSpace;
    const usize targetStart = firstSpace + 1u;
    usize secondSpace = targetStart;
    while (secondSpace < lineEnd && data[secondSpace] != ' ') {
        ++secondSpace;
    }
    if (secondSpace == targetStart || secondSpace >= lineEnd) {
        return wsHandshakeError::badRequest;
    }
    const char* target = raw + targetStart;
    const usize targetLength = secondSpace - targetStart;
    const char* version = raw + secondSpace + 1u;
    const usize versionLength = lineEnd - (secondSpace + 1u);
    if (!detail::wsEquals(method, methodLength, "GET", 3u) ||
        !detail::wsEquals(version, versionLength, "HTTP/1.1", 8u) ||
        target[0] != '/') {
        return wsHandshakeError::badRequest;
    }
    for (usize i = 0; i < targetLength; ++i) {
        const u8 c = static_cast<u8>(target[i]);
        if (c < 0x21u || c == 0x7Fu) {
            return wsHandshakeError::badRequest;
        }
    }
    usize queryOffset = targetLength;
    for (usize i = 1; i < targetLength; ++i) {
        if (target[i] == '?') {
            queryOffset = i;
            break;
        }
    }
    const char* path = target;
    const usize pathLength = queryOffset;
    const char* query = nullptr;
    usize queryLength = 0;
    if (queryOffset < targetLength) {
        query = target + queryOffset + 1u;
        queryLength = targetLength - (queryOffset + 1u);
    }
    bool upgradeWebsocket = false;
    bool connectionUpgrade = false;
    bool hasHost = false;
    bool haveVersion = false;
    bool haveKey = false;
    bool sawEnd = false;
    const char* key = nullptr;
    usize keyLength = 0;
    const char* versionValue = nullptr;
    usize versionValueLength = 0;
    const char* subprotocol = nullptr;
    usize subprotocolLength = 0;
    const char* cookie = nullptr;
    usize cookieLength = 0;
    usize position = next;
    usize headerCount = 0;
    while (position < headerEnd) {
        if (!detail::wsFindLine(data, position, headerEnd, &lineEnd, &next)) {
            return wsHandshakeError::badRequest;
        }
        if (lineEnd == position) {
            position = next;
            sawEnd = true;
            break;
        }
        ++headerCount;
        if (headerCount > 128u) {
            return wsHandshakeError::badRequest;
        }
        if (data[position] == ' ' || data[position] == '\t') {
            return wsHandshakeError::badRequest;
        }
        usize colon = position;
        while (colon < lineEnd && data[colon] != ':') {
            ++colon;
        }
        if (colon == position || colon >= lineEnd) {
            return wsHandshakeError::badRequest;
        }
        for (usize i = position; i < colon; ++i) {
            if (!detail::wsIsHttpTokenChar(static_cast<char>(data[i]))) {
                return wsHandshakeError::badRequest;
            }
        }
        usize valueStart = colon + 1u;
        while (valueStart < lineEnd &&
               (data[valueStart] == ' ' || data[valueStart] == '\t')) {
            ++valueStart;
        }
        usize valueEnd = lineEnd;
        while (valueEnd > valueStart &&
               (data[valueEnd - 1u] == ' ' || data[valueEnd - 1u] == '\t')) {
            --valueEnd;
        }
        for (usize i = valueStart; i < valueEnd; ++i) {
            const u8 c = data[i];
            if ((c < 0x20u && c != '\t') || c == 0x7Fu) {
                return wsHandshakeError::badRequest;
            }
        }
        const char* name = raw + position;
        const usize nameLength = colon - position;
        const char* value = raw + valueStart;
        const usize valueLength = valueEnd - valueStart;
        if (detail::wsEqualsIgnoreCase(name, nameLength, "host", 4u)) {
            if (valueLength == 0) {
                return wsHandshakeError::badRequest;
            }
            hasHost = true;
        } else if (detail::wsEqualsIgnoreCase(name, nameLength, "upgrade", 7u)) {
            if (detail::wsTokenListContains(value, valueLength, "websocket",
                                            9u, true)) {
                upgradeWebsocket = true;
            }
        } else if (detail::wsEqualsIgnoreCase(name, nameLength, "connection", 10u)) {
            if (detail::wsTokenListContains(value, valueLength, "upgrade",
                                            7u, true)) {
                connectionUpgrade = true;
            }
        } else if (detail::wsEqualsIgnoreCase(name, nameLength,
                                              "sec-websocket-version", 21u)) {
            if (haveVersion) {
                return wsHandshakeError::badRequest;
            }
            haveVersion = true;
            versionValue = value;
            versionValueLength = valueLength;
        } else if (detail::wsEqualsIgnoreCase(name, nameLength,
                                              "sec-websocket-key", 17u)) {
            if (haveKey) {
                return wsHandshakeError::badRequest;
            }
            haveKey = true;
            key = value;
            keyLength = valueLength;
        } else if (detail::wsEqualsIgnoreCase(name, nameLength,
                                              "sec-websocket-protocol", 22u)) {
            if (subprotocol == nullptr) {
                subprotocol = value;
                subprotocolLength = valueLength;
            }
        } else if (detail::wsEqualsIgnoreCase(name, nameLength, "cookie", 6u)) {
            if (cookie == nullptr) {
                cookie = value;
                cookieLength = valueLength;
            }
        }
        position = next;
    }
    if (!sawEnd || !upgradeWebsocket || !connectionUpgrade ||
        !haveVersion || !haveKey) {
        return wsHandshakeError::badRequest;
    }
    if (!detail::wsEquals(versionValue, versionValueLength, "13", 2u)) {
        return wsHandshakeError::upgradeRequired;
    }
    if (!detail::wsIsValidKey(key, keyLength)) {
        return wsHandshakeError::badRequest;
    }
    out->method = method;
    out->methodLength = methodLength;
    out->target = target;
    out->targetLength = targetLength;
    out->path = path;
    out->pathLength = pathLength;
    out->query = query;
    out->queryLength = queryLength;
    out->key = key;
    out->keyLength = keyLength;
    out->version = versionValue;
    out->versionLength = versionValueLength;
    out->subprotocol = subprotocol;
    out->subprotocolLength = subprotocolLength;
    out->cookie = cookie;
    out->cookieLength = cookieLength;
    out->raw = raw;
    out->rawLength = headerEnd;
    out->hasHost = hasHost;
    *headerBytes = headerEnd;
    return wsHandshakeError::ok;
}

inline bool wsPathMatches(const wsHandshakeRequest& request,
                          const char* routePath) noexcept {
    if (routePath == nullptr || routePath[0] == '\0') {
        return true;
    }
    const usize routeLength = detail::wsStrLen(routePath);
    return detail::wsEquals(request.path, request.pathLength,
                            routePath, routeLength);
}

inline usize wsFrameHeaderLength(usize payloadLength, bool masked) noexcept {
    usize length = 2u;
    if (payloadLength > 65535u) {
        length += 8u;
    } else if (payloadLength > 125u) {
        length += 2u;
    }
    if (masked) {
        length += 4u;
    }
    return length;
}

inline void wsApplyMask(u8* data, usize length, const u8 maskKey[4]) noexcept {
    if (data == nullptr || maskKey == nullptr) {
        return;
    }
    for (usize i = 0; i < length; ++i) {
        data[i] = static_cast<u8>(data[i] ^ maskKey[i & 3u]);
    }
}

inline bool wsEncodeFrame(const wsFrame& frame,
                          ftl::net::MutableByteSpan output,
                          usize* written) noexcept {
    if (written == nullptr) {
        return false;
    }
    *written = 0;
    if (frame.rsv != 0) {
        return false;
    }
    const u8 opcodeValue = wsOpcodeValue(frame.opcode);
    if (!wsIsKnownOpcode(opcodeValue)) {
        return false;
    }
    const usize payloadLength = frame.payload.Length;
    if (payloadLength != 0 && frame.payload.Data == nullptr) {
        return false;
    }
    if (wsIsControlOpcode(frame.opcode)) {
        if (!frame.fin || payloadLength > wsMaxControlPayload) {
            return false;
        }
    }
    if (payloadLength > static_cast<usize>(0x7FFFFFFFFFFFFFFFull)) {
        return false;
    }
    const usize headerLength = wsFrameHeaderLength(payloadLength, frame.masked);
    if (payloadLength > static_cast<usize>(-1) - headerLength) {
        return false;
    }
    const usize totalLength = headerLength + payloadLength;
    if (output.Data == nullptr || output.Length < totalLength) {
        return false;
    }
    u8* out = output.Data;
    out[0] = static_cast<u8>((frame.fin ? 0x80u : 0x00u) |
                             static_cast<u8>(frame.rsv << 4) |
                             opcodeValue);
    usize position = 2u;
    if (payloadLength <= 125u) {
        out[1] = static_cast<u8>(payloadLength);
    } else if (payloadLength <= 65535u) {
        out[1] = 126u;
        out[2] = static_cast<u8>(payloadLength >> 8);
        out[3] = static_cast<u8>(payloadLength);
        position = 4u;
    } else {
        out[1] = 127u;
        const u64 length64 = static_cast<u64>(payloadLength);
        out[2] = static_cast<u8>(length64 >> 56);
        out[3] = static_cast<u8>(length64 >> 48);
        out[4] = static_cast<u8>(length64 >> 40);
        out[5] = static_cast<u8>(length64 >> 32);
        out[6] = static_cast<u8>(length64 >> 24);
        out[7] = static_cast<u8>(length64 >> 16);
        out[8] = static_cast<u8>(length64 >> 8);
        out[9] = static_cast<u8>(length64);
        position = 10u;
    }
    if (frame.masked) {
        out[1] = static_cast<u8>(out[1] | 0x80u);
        out[position] = frame.maskKey[0];
        out[position + 1u] = frame.maskKey[1];
        out[position + 2u] = frame.maskKey[2];
        out[position + 3u] = frame.maskKey[3];
        position += 4u;
    }
    if (payloadLength != 0) {
        if (frame.masked) {
            for (usize i = 0; i < payloadLength; ++i) {
                out[position + i] = static_cast<u8>(
                    frame.payload.Data[i] ^ frame.maskKey[i & 3u]);
            }
        } else {
            ftl::mem::Copy(out + position, frame.payload.Data, payloadLength);
        }
    }
    *written = totalLength;
    return true;
}

inline wsError wsDecodeFrameHeader(ftl::net::ByteSpan input,
                                   wsFrameHeader* out,
                                   usize maxFrameBytes = 0,
                                   wsMaskRule maskRule = wsMaskRule::any) noexcept {
    if (out == nullptr) {
        return wsError::badFrame;
    }
    *out = wsFrameHeader{};
    if (input.Length < 2u) {
        return wsError::needMoreData;
    }
    if (input.Data == nullptr) {
        return wsError::badFrame;
    }
    const u8 first = input.Data[0];
    const u8 second = input.Data[1];
    const u8 rsv = static_cast<u8>((first >> 4) & 0x07u);
    if (rsv != 0) {
        return wsError::badRsv;
    }
    const bool fin = (first & 0x80u) != 0;
    const u8 rawOpcode = static_cast<u8>(first & 0x0Fu);
    if (!wsIsKnownOpcode(rawOpcode)) {
        return wsError::badOpcode;
    }
    wsOpcode opcode = wsOpcode::text;
    switch (rawOpcode) {
    case 0x0u: opcode = wsOpcode::continuation; break;
    case 0x1u: opcode = wsOpcode::text; break;
    case 0x2u: opcode = wsOpcode::binary; break;
    case 0x8u: opcode = wsOpcode::close; break;
    case 0x9u: opcode = wsOpcode::ping; break;
    case 0xAu: opcode = wsOpcode::pong; break;
    default: return wsError::badOpcode;
    }
    const bool masked = (second & 0x80u) != 0;
    if (maskRule == wsMaskRule::requireMasked && !masked) {
        return wsError::invalidMask;
    }
    if (maskRule == wsMaskRule::requireUnmasked && masked) {
        return wsError::invalidMask;
    }
    if (maskRule != wsMaskRule::any && maskRule != wsMaskRule::requireMasked &&
        maskRule != wsMaskRule::requireUnmasked) {
        return wsError::badFrame;
    }
    const u8 lengthCode = static_cast<u8>(second & 0x7Fu);
    u64 payloadLength = 0;
    usize headerLength = 2u;
    if (wsIsControlOpcode(opcode)) {
        if (!fin) {
            return wsError::fragmentedControl;
        }
        if (lengthCode > wsMaxControlPayload) {
            return wsError::controlTooLarge;
        }
        payloadLength = static_cast<u64>(lengthCode);
    } else if (lengthCode < 126u) {
        payloadLength = static_cast<u64>(lengthCode);
    } else if (lengthCode == 126u) {
        if (input.Length < 4u) {
            return wsError::needMoreData;
        }
        payloadLength = (static_cast<u64>(input.Data[2]) << 8) |
                        static_cast<u64>(input.Data[3]);
        if (payloadLength < 126u) {
            return wsError::badFrame;
        }
        headerLength = 4u;
    } else {
        if (input.Length < 10u) {
            return wsError::needMoreData;
        }
        if ((input.Data[2] & 0x80u) != 0) {
            return wsError::lengthOverflow;
        }
        payloadLength = (static_cast<u64>(input.Data[2]) << 56) |
                        (static_cast<u64>(input.Data[3]) << 48) |
                        (static_cast<u64>(input.Data[4]) << 40) |
                        (static_cast<u64>(input.Data[5]) << 32) |
                        (static_cast<u64>(input.Data[6]) << 24) |
                        (static_cast<u64>(input.Data[7]) << 16) |
                        (static_cast<u64>(input.Data[8]) << 8) |
                        static_cast<u64>(input.Data[9]);
        if (payloadLength <= 65535u) {
            return wsError::badFrame;
        }
        headerLength = 10u;
    }
    if (maxFrameBytes != 0 && payloadLength > static_cast<u64>(maxFrameBytes)) {
        return wsError::frameTooLarge;
    }
    if (payloadLength > static_cast<u64>(static_cast<usize>(-1))) {
        return wsError::lengthOverflow;
    }
    u8 maskKey[4] = {0, 0, 0, 0};
    if (masked) {
        if (input.Length < headerLength + 4u) {
            return wsError::needMoreData;
        }
        maskKey[0] = input.Data[headerLength];
        maskKey[1] = input.Data[headerLength + 1u];
        maskKey[2] = input.Data[headerLength + 2u];
        maskKey[3] = input.Data[headerLength + 3u];
        headerLength += 4u;
    }
    out->opcode = opcode;
    out->fin = fin;
    out->masked = masked;
    out->rsv = rsv;
    out->maskKey[0] = maskKey[0];
    out->maskKey[1] = maskKey[1];
    out->maskKey[2] = maskKey[2];
    out->maskKey[3] = maskKey[3];
    out->payloadLength = payloadLength;
    out->headerLength = headerLength;
    return wsError::none;
}

inline wsError wsDecodeFrame(ftl::net::ByteSpan input, wsFrame* frame,
                             ftl::net::MutableByteSpan payloadOut,
                             usize* consumed, usize maxFrameBytes = 0,
                             wsMaskRule maskRule = wsMaskRule::any) noexcept {
    if (consumed == nullptr) {
        return wsError::badFrame;
    }
    *consumed = 0;
    if (frame == nullptr) {
        return wsError::badFrame;
    }
    wsFrameHeader header;
    const wsError headerError =
        wsDecodeFrameHeader(input, &header, maxFrameBytes, maskRule);
    if (headerError != wsError::none) {
        return headerError;
    }
    const usize available = input.Length - header.headerLength;
    if (header.payloadLength > static_cast<u64>(available)) {
        return wsError::needMoreData;
    }
    const usize payloadLength = static_cast<usize>(header.payloadLength);
    if (payloadLength > payloadOut.Length) {
        return wsError::bufferTooSmall;
    }
    if (payloadLength != 0 && payloadOut.Data == nullptr) {
        return wsError::bufferTooSmall;
    }
    if (payloadLength != 0) {
        ftl::mem::Copy(payloadOut.Data, input.Data + header.headerLength,
                       payloadLength);
        if (header.masked) {
            wsApplyMask(payloadOut.Data, payloadLength, header.maskKey);
        }
    }
    frame->opcode = header.opcode;
    frame->fin = header.fin;
    frame->masked = header.masked;
    frame->rsv = header.rsv;
    frame->maskKey[0] = header.maskKey[0];
    frame->maskKey[1] = header.maskKey[1];
    frame->maskKey[2] = header.maskKey[2];
    frame->maskKey[3] = header.maskKey[3];
    frame->payload = ftl::net::ByteSpan(payloadOut.Data, payloadLength);
    *consumed = header.headerLength + payloadLength;
    return wsError::none;
}

inline bool wsParseClosePayload(ftl::net::ByteSpan payload, u16* code,
                                ftl::net::ByteSpan* reason,
                                wsError* errorOut = nullptr) noexcept {
    if (errorOut != nullptr) {
        *errorOut = wsError::none;
    }
    if (payload.Length == 1u) {
        if (errorOut != nullptr) {
            *errorOut = wsError::badClosePayload;
        }
        return false;
    }
    if (payload.Length > wsMaxControlPayload) {
        if (errorOut != nullptr) {
            *errorOut = wsError::controlTooLarge;
        }
        return false;
    }
    if (payload.Length != 0 && payload.Data == nullptr) {
        if (errorOut != nullptr) {
            *errorOut = wsError::badClosePayload;
        }
        return false;
    }
    if (payload.Length == 0) {
        if (code != nullptr) {
            *code = static_cast<u16>(wsCloseCode::noStatus);
        }
        if (reason != nullptr) {
            *reason = ftl::net::ByteSpan();
        }
        return true;
    }
    const u16 closeCode = static_cast<u16>(
        (static_cast<u16>(payload.Data[0]) << 8) |
        static_cast<u16>(payload.Data[1]));
    if (!wsIsValidCloseCode(closeCode)) {
        if (errorOut != nullptr) {
            *errorOut = wsError::badCloseCode;
        }
        return false;
    }
    const u8* reasonData = payload.Length > 2u ? payload.Data + 2u : nullptr;
    const usize reasonLength = payload.Length - 2u;
    if (!wsIsValidUtf8(reasonData, reasonLength)) {
        if (errorOut != nullptr) {
            *errorOut = wsError::invalidUtf8;
        }
        return false;
    }
    if (code != nullptr) {
        *code = closeCode;
    }
    if (reason != nullptr) {
        *reason = ftl::net::ByteSpan(reasonData, reasonLength);
    }
    return true;
}

inline bool wsBuildClosePayload(u16 code, const char* reason,
                                usize reasonLength,
                                ftl::net::MutableByteSpan output,
                                usize* written) noexcept {
    if (written == nullptr) {
        return false;
    }
    *written = 0;
    if (!wsIsValidCloseCode(code) || reasonLength > 123u) {
        return false;
    }
    if (reasonLength != 0 && reason == nullptr) {
        return false;
    }
    if (!wsIsValidUtf8(reinterpret_cast<const u8*>(reason), reasonLength)) {
        return false;
    }
    const usize totalLength = 2u + reasonLength;
    if (output.Data == nullptr || output.Length < totalLength) {
        return false;
    }
    output.Data[0] = static_cast<u8>(code >> 8);
    output.Data[1] = static_cast<u8>(code);
    for (usize i = 0; i < reasonLength; ++i) {
        output.Data[2u + i] = static_cast<u8>(reason[i]);
    }
    *written = totalLength;
    return true;
}

inline bool wsBuildClosePayload(u16 code, const char* reason,
                                ftl::net::MutableByteSpan output,
                                usize* written) noexcept {
    const usize reasonLength = reason != nullptr ? detail::wsStrLen(reason) : 0u;
    return wsBuildClosePayload(code, reason, reasonLength, output, written);
}

inline bool wsClientRequest(const char* host, const char* path,
                            const char* key, usize keyLength,
                            const char* subprotocol,
                            ftl::net::MutableByteSpan output,
                            usize* written) noexcept {
    if (written == nullptr) {
        return false;
    }
    *written = 0;
    if (host == nullptr) {
        return false;
    }
    const usize hostLength = detail::wsStrLen(host);
    if (!detail::wsIsValidHostHeader(host, hostLength) ||
        !detail::wsIsValidKey(key, keyLength)) {
        return false;
    }
    const char* requestPath = path != nullptr ? path : "/";
    const usize pathLength = detail::wsStrLen(requestPath);
    if (pathLength == 0 || requestPath[0] != '/') {
        return false;
    }
    for (usize i = 0; i < pathLength; ++i) {
        const u8 c = static_cast<u8>(requestPath[i]);
        if (c < 0x21u || c == 0x7Fu) {
            return false;
        }
    }
    usize subprotocolLength = 0;
    if (subprotocol != nullptr && subprotocol[0] != '\0') {
        subprotocolLength = detail::wsStrLen(subprotocol);
        if (!detail::wsIsTokenListValue(subprotocol, subprotocolLength)) {
            return false;
        }
    }
    const char* const lead = "GET ";
    const char* const hostPrefix = " HTTP/1.1\r\nHost: ";
    const char* const keyPrefix =
        "\r\nUpgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Key: ";
    const char* const versionSuffix = "\r\nSec-WebSocket-Version: 13\r\n";
    const char* const protocolPrefix = "Sec-WebSocket-Protocol: ";
    usize totalLength = 0;
    if (!detail::wsCheckedAdd(totalLength, detail::wsStrLen(lead)) ||
        !detail::wsCheckedAdd(totalLength, pathLength) ||
        !detail::wsCheckedAdd(totalLength, detail::wsStrLen(hostPrefix)) ||
        !detail::wsCheckedAdd(totalLength, hostLength) ||
        !detail::wsCheckedAdd(totalLength, detail::wsStrLen(keyPrefix)) ||
        !detail::wsCheckedAdd(totalLength, keyLength) ||
        !detail::wsCheckedAdd(totalLength, detail::wsStrLen(versionSuffix))) {
        return false;
    }
    if (subprotocolLength != 0) {
        if (!detail::wsCheckedAdd(totalLength,
                                  detail::wsStrLen(protocolPrefix)) ||
            !detail::wsCheckedAdd(totalLength, subprotocolLength) ||
            !detail::wsCheckedAdd(totalLength, 2u)) {
            return false;
        }
    }
    if (!detail::wsCheckedAdd(totalLength, 2u)) {
        return false;
    }
    if (output.Data == nullptr || output.Length < totalLength) {
        return false;
    }
    usize position = 0;
    if (!detail::wsAppendText(output, &position, lead,
                              detail::wsStrLen(lead)) ||
        !detail::wsAppendText(output, &position, requestPath, pathLength) ||
        !detail::wsAppendText(output, &position, hostPrefix,
                              detail::wsStrLen(hostPrefix)) ||
        !detail::wsAppendText(output, &position, host, hostLength) ||
        !detail::wsAppendText(output, &position, keyPrefix,
                              detail::wsStrLen(keyPrefix)) ||
        !detail::wsAppendText(output, &position, key, keyLength) ||
        !detail::wsAppendText(output, &position, versionSuffix,
                              detail::wsStrLen(versionSuffix))) {
        return false;
    }
    if (subprotocolLength != 0) {
        if (!detail::wsAppendText(output, &position, protocolPrefix,
                                  detail::wsStrLen(protocolPrefix)) ||
            !detail::wsAppendText(output, &position, subprotocol,
                                  subprotocolLength) ||
            !detail::wsAppendText(output, &position, "\r\n", 2u)) {
            return false;
        }
    }
    if (!detail::wsAppendText(output, &position, "\r\n", 2u)) {
        return false;
    }
    *written = position;
    return true;
}

class wsServer;
class wsServerSettings;
class wsConnection;

namespace detail {
struct wsHandler;
}

using wsOpenHandler = void (*)(wsConnection&, void*);
using wsMessageHandler = void (*)(wsConnection&, const wsMessage&, void*);
using wsCloseHandler = void (*)(wsConnection&, u16, void*);
using wsPingHandler = void (*)(wsConnection&, ftl::net::ByteSpan, void*);
using wsPongHandler = void (*)(wsConnection&, ftl::net::ByteSpan, void*);

class wsConnection {
public:
    wsConnection() noexcept = default;
    ~wsConnection() noexcept { destroyTls(); }
    wsConnection(const wsConnection&) = delete;
    wsConnection& operator=(const wsConnection&) = delete;

    [[nodiscard]] u64 id() const noexcept { return id_; }
    [[nodiscard]] u32 index() const noexcept { return index_; }
    [[nodiscard]] const ftl::net::Address& peerAddress() const noexcept {
        return peer_;
    }
    [[nodiscard]] const char* path() const noexcept { return path_.c_str(); }
    [[nodiscard]] const char* query() const noexcept { return query_.c_str(); }
    [[nodiscard]] const char* cookie() const noexcept {
        return cookie_.c_str();
    }
    [[nodiscard]] const char* subprotocol() const noexcept {
        return subprotocol_.c_str();
    }
    [[nodiscard]] const char* requestedSubprotocol() const noexcept {
        return requestedSubprotocol_.c_str();
    }
    [[nodiscard]] const ftl::string& rawRequest() const noexcept {
        return rawRequest_;
    }
    bool header(const char* name, char* out, usize capacity) const noexcept;
    [[nodiscard]] bool isOpen() const noexcept {
        return active_ && !closing_ && conn_ != nullptr && handshakeDone_;
    }
    [[nodiscard]] bool open() const noexcept { return isOpen(); }
    [[nodiscard]] bool isClosing() const noexcept { return closing_; }
    [[nodiscard]] void* userData() const noexcept { return userData_; }
    void setUserData(void* value) noexcept { userData_ = value; }

    bool sendText(ftl::net::ByteSpan data) noexcept;
    bool sendText(ftl::span<const u8> data) noexcept;
    bool sendText(const char* text) noexcept;
    bool sendText(const char* text, usize length) noexcept;
    bool sendText(const ftl::string& text) noexcept;
    bool sendBinary(ftl::net::ByteSpan data) noexcept;
    bool sendBinary(ftl::span<const u8> data) noexcept;
    bool sendBinary(const void* data, usize length) noexcept;
    bool sendPing(ftl::net::ByteSpan data) noexcept;
    bool sendPing(ftl::span<const u8> data) noexcept;
    bool sendPing(const void* data, usize length) noexcept;
    bool sendPing(const char* text) noexcept;
    bool sendPong(ftl::net::ByteSpan data) noexcept;
    bool sendPong(ftl::span<const u8> data) noexcept;
    bool sendPong(const void* data, usize length) noexcept;
    bool sendPong(const char* text) noexcept;
    bool close(u16 code = 1000, const char* reason = nullptr) noexcept;
    bool close(wsCloseCode code, const char* reason = nullptr) noexcept;
    bool sendClose(u16 code, const char* reason = nullptr) noexcept {
        return close(code, reason);
    }

private:
    friend class wsServer;
    friend struct detail::wsHandler;

    bool sendFrame(wsOpcode opcode, ftl::net::ByteSpan payload) noexcept;
    bool sendControl(wsOpcode opcode, ftl::net::ByteSpan payload) noexcept;
    bool sendCloseFrame(u16 code, const char* reason,
                        usize reasonLength) noexcept;
    void begin(wsServer* server, ftl::net::Connection& conn) noexcept;
    void feed(ftl::net::ByteSpan data) noexcept;
    void finish(ftl::net::CloseReason reason) noexcept;
    void processHandshake() noexcept;
    void processFrames() noexcept;
    static bool tlsSinkWrite(void* context, const u8* data,
                             usize length) noexcept;
    bool sendTransport(const u8* data, usize length) noexcept;
    bool startTls(const tls::tlsServerContext& context,
                  ftl::net::Connection& conn) noexcept;
    void feedTls(ftl::net::ByteSpan data) noexcept;
    void destroyTls() noexcept;
    void closeTransport(ftl::net::CloseReason reason) noexcept;
    wsError handleFrame(const wsFrameHeader& header,
                        ftl::net::ByteSpan payload) noexcept;
    wsError handleCloseFrame(ftl::net::ByteSpan payload) noexcept;
    void failProtocol(wsError error) noexcept;
    void sendHandshakeError(u16 status) noexcept;
    void compactRx() noexcept;
    void release() noexcept;
    void deliverMessage(wsOpcode opcode, ftl::net::ByteSpan payload) noexcept;

    wsServer* server_ = nullptr;
    ftl::net::Connection* conn_ = nullptr;
    ftl::net::Address peer_{};
    u64 id_ = 0;
    u32 index_ = 0;
    u16 closeCode_ = 0;
    bool active_ = false;
    bool handshakeDone_ = false;
    bool userOpened_ = false;
    bool closing_ = false;
    bool closeSent_ = false;
    bool fragmenting_ = false;
    wsOpcode fragmentOpcode_ = wsOpcode::text;
    void* userData_ = nullptr;
    ftl::vector<u8> rx_;
    usize rxOffset_ = 0;
    ftl::vector<u8> message_;
    ftl::vector<u8> tx_;
    ftl::string path_;
    ftl::string query_;
    ftl::string cookie_;
    ftl::string subprotocol_;
    ftl::string requestedSubprotocol_;
    ftl::string rawRequest_;
    tls::tlsServerSession* tlsSession_ = nullptr;
    ftl::vector<u8> tlsPlain_;
    usize tlsPlainOffset_ = 0;
};

namespace detail {

struct wsHandler {
    wsConnection* slots_ = nullptr;
    usize slotCount_ = 0;
    wsServer* server_ = nullptr;

    void OnWorkerStart(ftl::net::WorkerContext& worker) noexcept;
    void OnWorkerStop(ftl::net::WorkerContext& worker) noexcept;
    void OnOpen(ftl::net::WorkerContext& worker, ftl::net::Connection& conn) noexcept;
    usize OnData(ftl::net::WorkerContext& worker, ftl::net::Connection& conn,
                 ftl::net::ByteSpan data) noexcept;
    void OnClose(ftl::net::WorkerContext& worker, ftl::net::Connection& conn,
                 ftl::net::CloseReason reason) noexcept;
};

} // namespace detail

class wsServerSettings {
public:
    wsServerSettings() noexcept = default;
    wsServerSettings(const wsServerSettings&) = delete;
    wsServerSettings& operator=(const wsServerSettings&) = delete;

    wsServerSettings& bind(const char* ip) noexcept;
    wsServerSettings& bind(const char* ip, u16 listenPort) noexcept;
    wsServerSettings& address(const ftl::net::Address& value) noexcept;
    wsServerSettings& port(u16 value) noexcept;
    wsServerSettings& workers(u32 value) noexcept;
    wsServerSettings& backlog(int value) noexcept;
    wsServerSettings& maxConnections(usize value) noexcept;
    wsServerSettings& headerTimeoutMs(u64 value) noexcept;
    wsServerSettings& readTimeoutMs(u64 value) noexcept;
    wsServerSettings& writeTimeoutMs(u64 value) noexcept;
    wsServerSettings& idleTimeoutMs(u64 value) noexcept;
    wsServerSettings& timeouts(u64 headerMs, u64 readMs, u64 writeMs,
                               u64 idleMs) noexcept;
    wsServerSettings& keepAlive(u32 value) noexcept;
    wsServerSettings& context(void* value) noexcept;
    wsServerSettings& path(const char* value) noexcept;
    wsServerSettings& subprotocol(const char* value) noexcept;
    wsServerSettings& maxHeaderBytes(usize value) noexcept;
    wsServerSettings& maxFrameBytes(usize value) noexcept;
    wsServerSettings& maxMessageBytes(usize value) noexcept;
    wsServerSettings& reusePort(bool value) noexcept;
    wsServerSettings& tcpNoDelay(bool value) noexcept;
    wsServerSettings& certPem(const char* pem, usize length = 0) noexcept;
    wsServerSettings& keyPem(const char* pem, usize length = 0) noexcept;
    wsServerSettings& alpn(const char* protocol) noexcept;
    wsServerSettings& verifyClient(bool enabled) noexcept;
    wsServerSettings& clientCaPem(const char* pem, usize length = 0) noexcept;
    wsServerSettings& tlsContext(tls::tlsServerContext& context) noexcept;

private:
    friend class wsServer;
    wsServer* owner_ = nullptr;
};

class wsServer {
public:
    wsServer() noexcept;
    ~wsServer() noexcept;
    wsServer(const wsServer&) = delete;
    wsServer& operator=(const wsServer&) = delete;

    ftl::net::ReactorError start() noexcept;
    ftl::net::ReactorError stop() noexcept;
    [[nodiscard]] bool running() const noexcept;
    [[nodiscard]] u16 port() const noexcept;
    [[nodiscard]] u32 workerCount() const noexcept;
    [[nodiscard]] ftl::net::ServerStats stats() const noexcept;
    [[nodiscard]] u32 activeConnections() const noexcept;
    [[nodiscard]] void* context() const noexcept;

    wsServer& onOpen(wsOpenHandler handler) noexcept;
    wsServer& onOpen(wsOpenHandler handler, void* context) noexcept;
    wsServer& onMessage(wsMessageHandler handler) noexcept;
    wsServer& onMessage(wsMessageHandler handler, void* context) noexcept;
    wsServer& onClose(wsCloseHandler handler) noexcept;
    wsServer& onClose(wsCloseHandler handler, void* context) noexcept;
    wsServer& onPing(wsPingHandler handler) noexcept;
    wsServer& onPong(wsPongHandler handler) noexcept;
    wsServer& tls(tls::tlsServerContext& context) noexcept;
    wsServer& tls(tls::tlsServerContext* context) noexcept;
    [[nodiscard]] bool tlsEnabled() const noexcept;

    wsServerSettings set;

private:
    friend class wsConnection;
    friend class wsServerSettings;
    friend struct detail::wsHandler;

    struct runtimeConfig {
        usize maxHeaderBytes = 16384u;
        usize maxFrameBytes = 1u << 20;
        usize maxMessageBytes = 4u << 20;
        ftl::string routePath;
        ftl::string subprotocol;
        wsOpenHandler onOpen = nullptr;
        wsMessageHandler onMessage = nullptr;
        wsCloseHandler onClose = nullptr;
        wsPingHandler onPing = nullptr;
        wsPongHandler onPong = nullptr;
        void* context = nullptr;
        tls::tlsServerContext* tlsContext = nullptr;
    };

    static constexpr u32 lifecycleIdle = 0u;
    static constexpr u32 lifecycleStarting = 1u;
    static constexpr u32 lifecycleRunning = 2u;
    static constexpr u32 lifecycleStopping = 3u;

    void invokeOpen(wsConnection& connection) noexcept;
    void invokeMessage(wsConnection& connection,
                       const wsMessage& message) noexcept;
    void invokeClose(wsConnection& connection, u16 code) noexcept;
    void invokePing(wsConnection& connection,
                    ftl::net::ByteSpan payload) noexcept;
    void invokePong(wsConnection& connection,
                    ftl::net::ByteSpan payload) noexcept;
    [[nodiscard]] bool configMutableLocked() const noexcept {
        return lifecycleState_ == lifecycleIdle;
    }

    usize maxHeaderBytes_ = 16384u;
    usize maxFrameBytes_ = 1u << 20;
    usize maxMessageBytes_ = 4u << 20;
    ftl::string routePath_;
    ftl::string subprotocol_;
    wsOpenHandler onOpenHandler_ = nullptr;
    wsMessageHandler onMessageHandler_ = nullptr;
    wsCloseHandler onCloseHandler_ = nullptr;
    wsPingHandler onPingHandler_ = nullptr;
    wsPongHandler onPongHandler_ = nullptr;
    void* context_ = nullptr;
    tls::tlsServerContext ownedTlsContext_;
    tls::tlsServerContext* tlsContext_ = nullptr;
    ftl::atomic<u32> activeConnections_{0};
    mutable ftl::mt::mutex lifecycleMutex_{};
    u32 lifecycleState_ = lifecycleIdle;
    ftl::atomic<u32> running_{0u};
    runtimeConfig runtime_;
    ftl::net::HighloadServer<detail::wsHandler> server_;
};

// ---------------------------------------------------------------------------
// wsConnection method bodies
// ---------------------------------------------------------------------------

inline bool wsConnection::header(const char* name, char* out,
                                 usize capacity) const noexcept {
    if (name == nullptr || out == nullptr || capacity == 0 ||
        rawRequest_.empty()) {
        return false;
    }
    const usize nameLength = detail::wsStrLen(name);
    if (nameLength == 0) {
        return false;
    }
    const u8* data = reinterpret_cast<const u8*>(rawRequest_.data());
    const usize length = rawRequest_.size();
    usize lineEnd = 0;
    usize next = 0;
    if (!detail::wsFindLine(data, 0, length, &lineEnd, &next)) {
        return false;
    }
    usize position = next;
    while (position < length) {
        if (!detail::wsFindLine(data, position, length, &lineEnd, &next)) {
            return false;
        }
        if (lineEnd == position) {
            return false;
        }
        usize colon = position;
        while (colon < lineEnd && data[colon] != ':') {
            ++colon;
        }
        if (colon == position || colon >= lineEnd) {
            position = next;
            continue;
        }
        const char* headerName = rawRequest_.data() + position;
        const usize headerNameLength = colon - position;
        usize valueStart = colon + 1u;
        while (valueStart < lineEnd &&
               (data[valueStart] == ' ' || data[valueStart] == '\t')) {
            ++valueStart;
        }
        usize valueEnd = lineEnd;
        while (valueEnd > valueStart &&
               (data[valueEnd - 1u] == ' ' || data[valueEnd - 1u] == '\t')) {
            --valueEnd;
        }
        if (detail::wsEqualsIgnoreCase(headerName, headerNameLength,
                                       name, nameLength)) {
            const usize valueLength = valueEnd - valueStart;
            if (valueLength + 1u > capacity) {
                return false;
            }
            for (usize i = 0; i < valueLength; ++i) {
                out[i] = static_cast<char>(data[valueStart + i]);
            }
            out[valueLength] = '\0';
            return true;
        }
        position = next;
    }
    return false;
}

inline bool wsConnection::tlsSinkWrite(void* context, const u8* data,
                                        usize length) noexcept {
    ftl::net::Connection* conn =
        static_cast<ftl::net::Connection*>(context);
    return conn != nullptr && conn->send(ftl::net::ByteSpan(data, length));
}

inline bool wsConnection::sendTransport(const u8* data, usize length) noexcept {
    if (conn_ == nullptr) {
        return false;
    }
    if (tlsSession_ != nullptr) {
        tls::tlsOutput sink = tls::tlsOutput::toCallback(
            &wsConnection::tlsSinkWrite, conn_);
        return tlsSession_->write(ftl::net::ByteSpan(data, length), sink);
    }
    return conn_->send(ftl::net::ByteSpan(data, length));
}

inline bool wsConnection::startTls(const tls::tlsServerContext& context,
                                   ftl::net::Connection& conn) noexcept {
    destroyTls();
    void* raw = ftl::mt::alloc(sizeof(tls::tlsServerSession),
                               alignof(tls::tlsServerSession));
    if (raw == nullptr) {
        return false;
    }
    tls::tlsServerSession* session =
        ftl::ConstructAt<tls::tlsServerSession>(raw);
    if (!session->init(context)) {
        session->~tlsServerSession();
        ftl::mt::dealloc(raw);
        return false;
    }
    session->setOutput(
        tls::tlsOutput::toCallback(&wsConnection::tlsSinkWrite, &conn));
    tlsSession_ = session;
    return true;
}

inline void wsConnection::destroyTls() noexcept {
    if (tlsSession_ != nullptr) {
        tlsSession_->~tlsServerSession();
        ftl::mt::dealloc(tlsSession_);
        tlsSession_ = nullptr;
    }
    tlsPlain_.clear();
    tlsPlainOffset_ = 0;
}

inline void wsConnection::closeTransport(ftl::net::CloseReason reason) noexcept {
    if (conn_ == nullptr) {
        return;
    }
    if (tlsSession_ != nullptr && tlsSession_->isHandshaked()) {
        (void)tlsSession_->close();
    }
    conn_->closeAfterWrite(reason);
}

inline void wsConnection::feedTls(ftl::net::ByteSpan data) noexcept {
    if (!active_ || tlsSession_ == nullptr) {
        return;
    }
    (void)tlsSession_->feed(data);
    if (tlsSession_->state() == tls::tlsState::failed) {
        closing_ = true;
        if (conn_ != nullptr) {
            conn_->closeAfterWrite(ftl::net::CloseReason::Error);
        }
        return;
    }
    (void)tlsSession_->read(tlsPlain_);
    if (tlsPlainOffset_ < tlsPlain_.size()) {
        const usize available = tlsPlain_.size() - tlsPlainOffset_;
        ftl::vector<u8> plain;
        if (!plain.reserve(available)) {
            if (conn_ != nullptr) {
                conn_->CloseNow(ftl::net::CloseReason::Error);
            }
            return;
        }
        for (usize i = 0; i < available; ++i) {
            if (!plain.push_back(tlsPlain_[tlsPlainOffset_ + i])) {
                if (conn_ != nullptr) {
                    conn_->CloseNow(ftl::net::CloseReason::Error);
                }
                return;
            }
        }
        tlsPlain_.clear();
        tlsPlainOffset_ = 0;
        feed(ftl::net::ByteSpan(plain.data(), plain.size()));
    }
    if (tlsSession_ != nullptr && tlsSession_->isClosed() && !closing_) {
        closing_ = true;
        if (conn_ != nullptr) {
            closeTransport(ftl::net::CloseReason::LocalClose);
        }
    }
}

inline bool wsConnection::sendFrame(wsOpcode opcode,
                                    ftl::net::ByteSpan payload) noexcept {
    if (!active_ || closing_ || conn_ == nullptr || !handshakeDone_) {
        return false;
    }
    const usize headerLength = wsFrameHeaderLength(payload.Length, false);
    if (payload.Length > static_cast<usize>(-1) - headerLength) {
        return false;
    }
    const usize totalLength = headerLength + payload.Length;
    if (!tx_.resize(totalLength)) {
        return false;
    }
    wsFrame frame;
    frame.opcode = opcode;
    frame.fin = true;
    frame.masked = false;
    frame.rsv = 0;
    frame.payload = payload;
    usize written = 0;
    if (!wsEncodeFrame(frame,
                       ftl::net::MutableByteSpan(tx_.data(), tx_.size()),
                       &written) ||
        written != totalLength) {
        return false;
    }
    const bool ok = sendTransport(tx_.data(), written);
    if (!ok) {
        closing_ = true;
    }
    return ok;
}

inline bool wsConnection::sendControl(wsOpcode opcode,
                                      ftl::net::ByteSpan payload) noexcept {
    if (payload.Length > wsMaxControlPayload) {
        return false;
    }
    return sendFrame(opcode, payload);
}

inline bool wsConnection::sendCloseFrame(u16 code, const char* reason,
                                         usize reasonLength) noexcept {
    u8 payload[wsMaxControlPayload];
    usize written = 0;
    if (!wsBuildClosePayload(
            code, reason, reasonLength,
            ftl::net::MutableByteSpan(payload, sizeof(payload)), &written)) {
        return false;
    }
    return sendFrame(wsOpcode::close, ftl::net::ByteSpan(payload, written));
}

inline bool wsConnection::sendText(ftl::net::ByteSpan data) noexcept {
    if (!wsIsValidUtf8(data.Data, data.Length)) {
        return false;
    }
    return sendFrame(wsOpcode::text, data);
}

inline bool wsConnection::sendText(ftl::span<const u8> data) noexcept {
    return sendText(ftl::net::ByteSpan(data.data(), data.size()));
}

inline bool wsConnection::sendText(const char* text) noexcept {
    if (text == nullptr) {
        return false;
    }
    const usize length = detail::wsStrLen(text);
    return sendText(ftl::net::ByteSpan(text, length));
}

inline bool wsConnection::sendText(const char* text, usize length) noexcept {
    if (text == nullptr && length != 0) {
        return false;
    }
    return sendText(ftl::net::ByteSpan(text, length));
}

inline bool wsConnection::sendText(const ftl::string& text) noexcept {
    return sendText(ftl::net::ByteSpan(text.data(), text.size()));
}

inline bool wsConnection::sendBinary(ftl::net::ByteSpan data) noexcept {
    return sendFrame(wsOpcode::binary, data);
}

inline bool wsConnection::sendBinary(ftl::span<const u8> data) noexcept {
    return sendBinary(ftl::net::ByteSpan(data.data(), data.size()));
}

inline bool wsConnection::sendBinary(const void* data, usize length) noexcept {
    if (data == nullptr && length != 0) {
        return false;
    }
    return sendBinary(ftl::net::ByteSpan(data, length));
}

inline bool wsConnection::sendPing(ftl::net::ByteSpan data) noexcept {
    return sendControl(wsOpcode::ping, data);
}

inline bool wsConnection::sendPing(ftl::span<const u8> data) noexcept {
    return sendPing(ftl::net::ByteSpan(data.data(), data.size()));
}

inline bool wsConnection::sendPing(const void* data, usize length) noexcept {
    if (data == nullptr && length != 0) {
        return false;
    }
    return sendPing(ftl::net::ByteSpan(data, length));
}

inline bool wsConnection::sendPing(const char* text) noexcept {
    if (text == nullptr) {
        return false;
    }
    return sendPing(ftl::net::ByteSpan(text, detail::wsStrLen(text)));
}

inline bool wsConnection::sendPong(ftl::net::ByteSpan data) noexcept {
    return sendControl(wsOpcode::pong, data);
}

inline bool wsConnection::sendPong(ftl::span<const u8> data) noexcept {
    return sendPong(ftl::net::ByteSpan(data.data(), data.size()));
}

inline bool wsConnection::sendPong(const void* data, usize length) noexcept {
    if (data == nullptr && length != 0) {
        return false;
    }
    return sendPong(ftl::net::ByteSpan(data, length));
}

inline bool wsConnection::sendPong(const char* text) noexcept {
    if (text == nullptr) {
        return false;
    }
    return sendPong(ftl::net::ByteSpan(text, detail::wsStrLen(text)));
}

inline bool wsConnection::close(u16 code, const char* reason) noexcept {
    if (!active_ || closing_ || conn_ == nullptr || !handshakeDone_ ||
        closeSent_) {
        return false;
    }
    const usize reasonLength = reason != nullptr ? detail::wsStrLen(reason) : 0u;
    if (!sendCloseFrame(code, reason, reasonLength)) {
        return false;
    }
    closeCode_ = code;
    closeSent_ = true;
    closing_ = true;
    closeTransport(ftl::net::CloseReason::LocalClose);
    return true;
}

inline bool wsConnection::close(wsCloseCode code, const char* reason) noexcept {
    return close(static_cast<u16>(code), reason);
}

inline void wsConnection::begin(wsServer* server,
                                ftl::net::Connection& conn) noexcept {
    release();
    server_ = server;
    conn_ = &conn;
    peer_ = conn.PeerAddress();
    id_ = conn.Id();
    index_ = conn.Index();
    active_ = true;
}

inline void wsConnection::feed(ftl::net::ByteSpan data) noexcept {
    if (!active_ || closing_) {
        return;
    }
    if (data.Length != 0) {
        if (!detail::wsAppendBytes(rx_, data.Data, data.Length)) {
            if (handshakeDone_) {
                failProtocol(wsError::outOfMemory);
            } else {
                sendHandshakeError(400u);
            }
            return;
        }
    }
    if (!handshakeDone_) {
        processHandshake();
        if (!handshakeDone_ || closing_) {
            compactRx();
            return;
        }
    }
    processFrames();
    compactRx();
}

inline void wsConnection::processHandshake() noexcept {
    if (handshakeDone_ || server_ == nullptr || conn_ == nullptr) {
        return;
    }
    const u8* data = rx_.data();
    const usize length = rx_.size();
    usize headerEnd = 0;
    for (usize i = 0; i + 3u < length; ++i) {
        if (data[i] == '\r' && data[i + 1u] == '\n' &&
            data[i + 2u] == '\r' && data[i + 3u] == '\n') {
            headerEnd = i + 4u;
            break;
        }
    }
    const usize headerLimit =
        server_->runtime_.maxHeaderBytes != 0 ? server_->runtime_.maxHeaderBytes
                                      : static_cast<usize>(-1);
    if (headerEnd == 0) {
        if (length > headerLimit) {
            sendHandshakeError(400u);
        }
        return;
    }
    if (headerEnd > headerLimit) {
        sendHandshakeError(400u);
        return;
    }
    wsHandshakeRequest request;
    usize headerLength = 0;
    const wsHandshakeError error = wsParseHttpUpgrade(
        ftl::net::ByteSpan(data, headerEnd), &request, &headerLength,
        headerLimit);
    if (error == wsHandshakeError::upgradeRequired) {
        sendHandshakeError(426u);
        return;
    }
    if (error != wsHandshakeError::ok) {
        sendHandshakeError(400u);
        return;
    }
    if (!server_->runtime_.routePath.empty() &&
        !wsPathMatches(request, server_->runtime_.routePath.c_str())) {
        sendHandshakeError(404u);
        return;
    }
    ftl::string selectedProtocol;
    if (!server_->runtime_.subprotocol.empty() && request.subprotocol != nullptr &&
        detail::wsTokenListContains(
            request.subprotocol, request.subprotocolLength,
            server_->runtime_.subprotocol.data(), server_->runtime_.subprotocol.size(),
            false)) {
        selectedProtocol = server_->runtime_.subprotocol;
    }
    char response[512];
    usize written = 0;
    if (!wsBuildUpgradeResponse(
            request.key, request.keyLength,
            selectedProtocol.empty() ? nullptr : selectedProtocol.c_str(),
            ftl::net::MutableByteSpan(response, sizeof(response)), &written)) {
        sendHandshakeError(400u);
        return;
    }
    if (!sendTransport(reinterpret_cast<const u8*>(response), written)) {
        closing_ = true;
        return;
    }
    if (request.path != nullptr && request.pathLength != 0) {
        path_ = ftl::string(request.path, request.pathLength);
    }
    if (request.query != nullptr && request.queryLength != 0) {
        query_ = ftl::string(request.query, request.queryLength);
    }
    if (request.cookie != nullptr && request.cookieLength != 0) {
        cookie_ = ftl::string(request.cookie, request.cookieLength);
    }
    if (request.subprotocol != nullptr && request.subprotocolLength != 0) {
        requestedSubprotocol_ =
            ftl::string(request.subprotocol, request.subprotocolLength);
    }
    subprotocol_ = selectedProtocol;
    rawRequest_ = ftl::string(request.raw, request.rawLength);
    handshakeDone_ = true;
    userOpened_ = true;
    rxOffset_ = headerLength;
    if (server_ != nullptr) {
        server_->activeConnections_.fetch_add(1u, ftl::memoryOrder::relaxed);
        server_->invokeOpen(*this);
    }
}

inline void wsConnection::processFrames() noexcept {
    const usize maxFrame = server_ != nullptr ? server_->runtime_.maxFrameBytes : 0u;
    while (!closing_ && handshakeDone_ && rxOffset_ < rx_.size()) {
        const ftl::net::ByteSpan input(
            rx_.data() + rxOffset_, rx_.size() - rxOffset_);
        wsFrameHeader header;
        const wsError headerError = wsDecodeFrameHeader(
            input, &header, maxFrame, wsMaskRule::requireMasked);
        if (headerError == wsError::needMoreData) {
            return;
        }
        if (headerError != wsError::none) {
            failProtocol(headerError);
            return;
        }
        const usize available = input.Length - header.headerLength;
        if (header.payloadLength > static_cast<u64>(available)) {
            return;
        }
        const usize payloadLength = static_cast<usize>(header.payloadLength);
        u8* payloadPtr = rx_.data() + rxOffset_ + header.headerLength;
        if (header.masked) {
            wsApplyMask(payloadPtr, payloadLength, header.maskKey);
        }
        rxOffset_ += header.headerLength + payloadLength;
        const wsError frameError =
            handleFrame(header, ftl::net::ByteSpan(payloadPtr, payloadLength));
        if (frameError != wsError::none) {
            failProtocol(frameError);
            return;
        }
    }
}

inline void wsConnection::deliverMessage(wsOpcode opcode,
                                         ftl::net::ByteSpan payload) noexcept {
    if (server_ == nullptr || server_->runtime_.onMessage == nullptr) {
        return;
    }
    wsMessage message;
    message.opcode = opcode;
    message.payload = payload;
    server_->invokeMessage(*this, message);
}

inline wsError wsConnection::handleFrame(const wsFrameHeader& header,
                                         ftl::net::ByteSpan payload) noexcept {
    switch (header.opcode) {
    case wsOpcode::ping:
        (void)sendControl(wsOpcode::pong, payload);
        if (server_ != nullptr) {
            server_->invokePing(*this, payload);
        }
        return wsError::none;
    case wsOpcode::pong:
        if (server_ != nullptr) {
            server_->invokePong(*this, payload);
        }
        return wsError::none;
    case wsOpcode::close:
        return handleCloseFrame(payload);
    case wsOpcode::text:
    case wsOpcode::binary: {
        if (fragmenting_) {
            return wsError::badFragment;
        }
        const usize maxMessage =
            server_ != nullptr ? server_->runtime_.maxMessageBytes : 0u;
        if (maxMessage != 0 && payload.Length > maxMessage) {
            return wsError::messageTooLarge;
        }
        if (!header.fin) {
            fragmenting_ = true;
            fragmentOpcode_ = header.opcode;
            message_.clear();
            if (!detail::wsAppendBytes(message_, payload.Data, payload.Length)) {
                return wsError::outOfMemory;
            }
            return wsError::none;
        }
        if (header.opcode == wsOpcode::text &&
            !wsIsValidUtf8(payload.Data, payload.Length)) {
            return wsError::invalidUtf8;
        }
        deliverMessage(header.opcode, payload);
        return wsError::none;
    }
    case wsOpcode::continuation: {
        if (!fragmenting_) {
            return wsError::badFragment;
        }
        const usize limit = server_ != nullptr && server_->runtime_.maxMessageBytes != 0
                                ? server_->runtime_.maxMessageBytes
                                : static_cast<usize>(-1);
        if (message_.size() > limit ||
            payload.Length > limit - message_.size()) {
            return wsError::messageTooLarge;
        }
        if (!detail::wsAppendBytes(message_, payload.Data, payload.Length)) {
            return wsError::outOfMemory;
        }
        if (!header.fin) {
            return wsError::none;
        }
        fragmenting_ = false;
        const wsOpcode messageOpcode = fragmentOpcode_;
        const ftl::net::ByteSpan complete(message_.data(), message_.size());
        if (messageOpcode == wsOpcode::text &&
            !wsIsValidUtf8(complete.Data, complete.Length)) {
            message_.clear();
            return wsError::invalidUtf8;
        }
        deliverMessage(messageOpcode, complete);
        message_.clear();
        return wsError::none;
    }
    default:
        return wsError::badOpcode;
    }
}

inline wsError wsConnection::handleCloseFrame(
    ftl::net::ByteSpan payload) noexcept {
    u16 code = static_cast<u16>(wsCloseCode::noStatus);
    ftl::net::ByteSpan reason;
    wsError parseError = wsError::none;
    if (!wsParseClosePayload(payload, &code, &reason, &parseError)) {
        return parseError != wsError::none ? parseError : wsError::badClosePayload;
    }
    if (!closeSent_) {
        (void)sendControl(wsOpcode::close, payload);
        closeSent_ = true;
    }
    closeCode_ = code;
    closing_ = true;
    if (conn_ != nullptr) {
        closeTransport(ftl::net::CloseReason::LocalClose);
    }
    return wsError::none;
}

inline void wsConnection::failProtocol(wsError error) noexcept {
    if (closing_) {
        return;
    }
    const u16 code = wsCloseCodeForError(error);
    closeCode_ = code;
    if (handshakeDone_ && !closeSent_) {
        (void)sendCloseFrame(code, nullptr, 0u);
        closeSent_ = true;
    }
    closing_ = true;
    if (conn_ != nullptr) {
        closeTransport(ftl::net::CloseReason::LocalClose);
    }
}

inline void wsConnection::sendHandshakeError(u16 status) noexcept {
    if (closing_) {
        return;
    }
    char response[256];
    usize written = 0;
    written = wsBuildErrorResponse(
        status, ftl::net::MutableByteSpan(response, sizeof(response)));
    if (written != 0 && conn_ != nullptr) {
        (void)sendTransport(reinterpret_cast<const u8*>(response), written);
    }
    closing_ = true;
    closeSent_ = true;
    if (conn_ != nullptr) {
        closeTransport(ftl::net::CloseReason::LocalClose);
    }
}

inline void wsConnection::compactRx() noexcept {
    if (closing_) {
        rx_.clear();
        rxOffset_ = 0;
        return;
    }
    if (rxOffset_ == 0) {
        return;
    }
    const usize remaining = rx_.size() - rxOffset_;
    if (remaining == 0) {
        rx_.clear();
        rxOffset_ = 0;
        return;
    }
    for (usize i = 0; i < remaining; ++i) {
        rx_[i] = rx_[rxOffset_ + i];
    }
    (void)rx_.resize(remaining);
    rxOffset_ = 0;
}

inline void wsConnection::finish(ftl::net::CloseReason reason) noexcept {
    if (!active_) {
        return;
    }
    conn_ = nullptr;
    closing_ = true;
    if (userOpened_) {
        if (server_ != nullptr) {
            u16 code = closeCode_;
            if (code == 0) {
                code = reason == ftl::net::CloseReason::ServerStop
                           ? static_cast<u16>(wsCloseCode::goingAway)
                           : static_cast<u16>(wsCloseCode::abnormal);
            }
            server_->invokeClose(*this, code);
            if (!active_ || server_ == nullptr) {
                return;
            }
            server_->activeConnections_.fetch_sub(1u,
                                                  ftl::memoryOrder::relaxed);
        }
        userOpened_ = false;
    }
    release();
}

inline void wsConnection::release() noexcept {
    destroyTls();
    conn_ = nullptr;
    server_ = nullptr;
    peer_ = ftl::net::Address{};
    id_ = 0;
    index_ = 0;
    closeCode_ = 0;
    active_ = false;
    handshakeDone_ = false;
    userOpened_ = false;
    closing_ = false;
    closeSent_ = false;
    fragmenting_ = false;
    fragmentOpcode_ = wsOpcode::text;
    userData_ = nullptr;
    rx_ = ftl::vector<u8>();
    rxOffset_ = 0;
    message_ = ftl::vector<u8>();
    tx_ = ftl::vector<u8>();
    path_ = ftl::string();
    query_ = ftl::string();
    cookie_ = ftl::string();
    subprotocol_ = ftl::string();
    requestedSubprotocol_ = ftl::string();
    rawRequest_ = ftl::string();
}

// ---------------------------------------------------------------------------
// wsServerSettings method bodies
// ---------------------------------------------------------------------------

inline wsServerSettings& wsServerSettings::bind(const char* ip) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        const u16 currentPort = owner_->server_.set.value().Port;
        owner_->server_.set.listenIpv4(ip, currentPort);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::bind(const char* ip,
                                                u16 listenPort) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.listenIpv4(ip, listenPort);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::address(
    const ftl::net::Address& value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.address(value);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::port(u16 value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.port(value);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::workers(u32 value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.workers(value);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::backlog(int value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.backlog(value);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::maxConnections(usize value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.maxConnections(value);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::headerTimeoutMs(u64 value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.headerTimeoutMs(value);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::readTimeoutMs(u64 value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.readTimeoutMs(value);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::writeTimeoutMs(u64 value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.writeTimeoutMs(value);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::idleTimeoutMs(u64 value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.idleTimeoutMs(value);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::timeouts(u64 headerMs, u64 readMs,
                                                    u64 writeMs,
                                                    u64 idleMs) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.headerTimeoutMs(headerMs);
        owner_->server_.set.readTimeoutMs(readMs);
        owner_->server_.set.writeTimeoutMs(writeMs);
        owner_->server_.set.idleTimeoutMs(idleMs);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::keepAlive(u32 value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.keepAlive(value);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::context(void* value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->context_ = value;
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::path(const char* value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->routePath_ = ftl::string(value != nullptr ? value : "");
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::subprotocol(const char* value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->subprotocol_ = ftl::string(value != nullptr ? value : "");
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::maxHeaderBytes(usize value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->maxHeaderBytes_ = value;
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::maxFrameBytes(usize value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->maxFrameBytes_ = value;
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::maxMessageBytes(usize value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->maxMessageBytes_ = value;
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::reusePort(bool value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.reusePort(value);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::tcpNoDelay(bool value) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->server_.set.tcpNoDelay(value);
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::certPem(const char* pem,
                                                   usize length) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        (void)owner_->ownedTlsContext_.setCertificatePem(pem, length);
        owner_->tlsContext_ = &owner_->ownedTlsContext_;
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::keyPem(const char* pem,
                                                  usize length) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        (void)owner_->ownedTlsContext_.setPrivateKeyPem(pem, length);
        owner_->tlsContext_ = &owner_->ownedTlsContext_;
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::alpn(const char* protocol) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        (void)owner_->ownedTlsContext_.setAlpn(protocol);
        owner_->tlsContext_ = &owner_->ownedTlsContext_;
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::verifyClient(bool enabled) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        (void)owner_->ownedTlsContext_.setVerifyClient(enabled);
        owner_->tlsContext_ = &owner_->ownedTlsContext_;
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::clientCaPem(const char* pem,
                                                       usize length) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        (void)owner_->ownedTlsContext_.setClientCaPem(pem, length);
        owner_->tlsContext_ = &owner_->ownedTlsContext_;
    }
    return *this;
}

inline wsServerSettings& wsServerSettings::tlsContext(
    tls::tlsServerContext& context) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(
            owner_->lifecycleMutex_);
        if (!owner_->configMutableLocked()) {
            return *this;
        }
        owner_->tlsContext_ = &context;
    }
    return *this;
}

// ---------------------------------------------------------------------------
// wsHandler method bodies
// ---------------------------------------------------------------------------

inline void detail::wsHandler::OnWorkerStart(
    ftl::net::WorkerContext& worker) noexcept {
    server_ = static_cast<wsServer*>(worker.Config().Context);
    slots_ = nullptr;
    slotCount_ = 0;
    const usize capacity = worker.MaxConnections();
    if (capacity == 0 ||
        capacity > static_cast<usize>(-1) / sizeof(wsConnection)) {
        return;
    }
    void* raw = ftl::mt::alloc(sizeof(wsConnection) * capacity,
                               alignof(wsConnection));
    if (raw == nullptr) {
        return;
    }
    wsConnection* storage = static_cast<wsConnection*>(raw);
    for (usize i = 0; i < capacity; ++i) {
        ::new (ftl::Place, storage + i) wsConnection();
    }
    slots_ = storage;
    slotCount_ = capacity;
}

inline void detail::wsHandler::OnWorkerStop(
    ftl::net::WorkerContext& worker) noexcept {
    (void)worker;
    if (slots_ != nullptr) {
        for (usize i = 0; i < slotCount_; ++i) {
            slots_[i].~wsConnection();
        }
        ftl::mt::dealloc(slots_);
    }
    slots_ = nullptr;
    slotCount_ = 0;
    server_ = nullptr;
}

inline void detail::wsHandler::OnOpen(
    ftl::net::WorkerContext& worker, ftl::net::Connection& conn) noexcept {
    (void)worker;
    if (slots_ == nullptr || server_ == nullptr) {
        conn.CloseNow(ftl::net::CloseReason::PoolExhausted);
        return;
    }
    const u32 index = conn.Index();
    if (static_cast<usize>(index) >= slotCount_) {
        conn.CloseNow(ftl::net::CloseReason::PoolExhausted);
        return;
    }
    slots_[index].begin(server_, conn);
    if (server_->runtime_.tlsContext != nullptr &&
        !slots_[index].startTls(*server_->runtime_.tlsContext, conn)) {
        slots_[index].release();
        conn.CloseNow(ftl::net::CloseReason::Error);
    }
}

inline usize detail::wsHandler::OnData(
    ftl::net::WorkerContext& worker, ftl::net::Connection& conn,
    ftl::net::ByteSpan data) noexcept {
    (void)worker;
    if (slots_ != nullptr) {
        const u32 index = conn.Index();
        if (static_cast<usize>(index) < slotCount_) {
            wsConnection& slot = slots_[index];
            if (slot.active_ && slot.id_ == conn.Id()) {
                if (server_ != nullptr && server_->runtime_.tlsContext != nullptr) {
                    slot.feedTls(data);
                } else {
                    slot.feed(data);
                }
            }
        }
    }
    return data.Length;
}

inline void detail::wsHandler::OnClose(
    ftl::net::WorkerContext& worker, ftl::net::Connection& conn,
    ftl::net::CloseReason reason) noexcept {
    (void)worker;
    if (slots_ == nullptr) {
        return;
    }
    const u32 index = conn.Index();
    if (static_cast<usize>(index) >= slotCount_) {
        return;
    }
    wsConnection& slot = slots_[index];
    if (slot.active_ && slot.id_ == conn.Id()) {
        slot.finish(reason);
    }
}

// ---------------------------------------------------------------------------
// wsServer method bodies
// ---------------------------------------------------------------------------

inline wsServer::wsServer() noexcept
    : set(), server_(detail::wsDefaultConfig()) {
    set.owner_ = this;
}

inline wsServer::~wsServer() noexcept {
    (void)stop();
}

inline ftl::net::ReactorError wsServer::start() noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    if (lifecycleState_ != lifecycleIdle) {
        return ftl::net::ReactorError::Busy;
    }
    lifecycleState_ = lifecycleStarting;
    if (tlsContext_ != nullptr) {
        if (!tlsContext_->isValid()) {
            lifecycleState_ = lifecycleIdle;
            return ftl::net::ReactorError::InvalidArgument;
        }
        if (tlsContext_->alpn().size() == 0) {
            (void)tlsContext_->addAlpn("http/1.1");
        }
    }
    runtime_.maxHeaderBytes = maxHeaderBytes_;
    runtime_.maxFrameBytes = maxFrameBytes_;
    runtime_.maxMessageBytes = maxMessageBytes_;
    runtime_.routePath = routePath_;
    runtime_.subprotocol = subprotocol_;
    if (runtime_.routePath.size() != routePath_.size() ||
        runtime_.subprotocol.size() != subprotocol_.size()) {
        lifecycleState_ = lifecycleIdle;
        return ftl::net::ReactorError::OutOfMemory;
    }
    runtime_.onOpen = onOpenHandler_;
    runtime_.onMessage = onMessageHandler_;
    runtime_.onClose = onCloseHandler_;
    runtime_.onPing = onPingHandler_;
    runtime_.onPong = onPongHandler_;
    runtime_.context = context_;
    runtime_.tlsContext = tlsContext_;
    running_.store(0u, ftl::memoryOrder::release);
    server_.set.context(this);
    const ftl::net::ReactorError error = server_.start();
    if (error != ftl::net::ReactorError::None) {
        lifecycleState_ = lifecycleIdle;
        running_.store(0u, ftl::memoryOrder::release);
        return error;
    }
    lifecycleState_ = lifecycleRunning;
    running_.store(1u, ftl::memoryOrder::release);
    return ftl::net::ReactorError::None;
}

inline ftl::net::ReactorError wsServer::stop() noexcept {
    {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
        if (lifecycleState_ == lifecycleIdle ||
            lifecycleState_ == lifecycleStopping) {
            return ftl::net::ReactorError::None;
        }
        if (lifecycleState_ != lifecycleRunning) {
            return ftl::net::ReactorError::Busy;
        }
        lifecycleState_ = lifecycleStopping;
        running_.store(0u, ftl::memoryOrder::release);
    }
    const ftl::net::ReactorError error = server_.stop();
    {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
        lifecycleState_ = lifecycleIdle;
    }
    return error;
}

inline bool wsServer::running() const noexcept {
    return running_.load(ftl::memoryOrder::acquire) != 0u;
}

inline u16 wsServer::port() const noexcept {
    return server_.port();
}

inline u32 wsServer::workerCount() const noexcept {
    return server_.workerCount();
}

inline ftl::net::ServerStats wsServer::stats() const noexcept {
    return server_.stats();
}

inline u32 wsServer::activeConnections() const noexcept {
    return activeConnections_.load(ftl::memoryOrder::relaxed);
}

inline void* wsServer::context() const noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    return context_;
}

inline wsServer& wsServer::onOpen(wsOpenHandler handler) noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    if (configMutableLocked()) {
        onOpenHandler_ = handler;
    }
    return *this;
}

inline wsServer& wsServer::onOpen(wsOpenHandler handler,
                                  void* context) noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    if (configMutableLocked()) {
        onOpenHandler_ = handler;
        context_ = context;
    }
    return *this;
}

inline wsServer& wsServer::onMessage(wsMessageHandler handler) noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    if (configMutableLocked()) {
        onMessageHandler_ = handler;
    }
    return *this;
}

inline wsServer& wsServer::onMessage(wsMessageHandler handler,
                                     void* context) noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    if (configMutableLocked()) {
        onMessageHandler_ = handler;
        context_ = context;
    }
    return *this;
}

inline wsServer& wsServer::onClose(wsCloseHandler handler) noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    if (configMutableLocked()) {
        onCloseHandler_ = handler;
    }
    return *this;
}

inline wsServer& wsServer::onClose(wsCloseHandler handler,
                                   void* context) noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    if (configMutableLocked()) {
        onCloseHandler_ = handler;
        context_ = context;
    }
    return *this;
}

inline wsServer& wsServer::onPing(wsPingHandler handler) noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    if (configMutableLocked()) {
        onPingHandler_ = handler;
    }
    return *this;
}

inline wsServer& wsServer::onPong(wsPongHandler handler) noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    if (configMutableLocked()) {
        onPongHandler_ = handler;
    }
    return *this;
}

inline wsServer& wsServer::tls(tls::tlsServerContext& context) noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    if (configMutableLocked()) {
        tlsContext_ = &context;
    }
    return *this;
}

inline wsServer& wsServer::tls(tls::tlsServerContext* context) noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    if (configMutableLocked()) {
        tlsContext_ = context;
    }
    return *this;
}

inline bool wsServer::tlsEnabled() const noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    return tlsContext_ != nullptr;
}

inline void wsServer::invokeOpen(wsConnection& connection) noexcept {
    if (runtime_.onOpen != nullptr) {
        runtime_.onOpen(connection, runtime_.context);
    }
}

inline void wsServer::invokeMessage(wsConnection& connection,
                                    const wsMessage& message) noexcept {
    if (runtime_.onMessage != nullptr) {
        runtime_.onMessage(connection, message, runtime_.context);
    }
}

inline void wsServer::invokeClose(wsConnection& connection, u16 code) noexcept {
    if (runtime_.onClose != nullptr) {
        runtime_.onClose(connection, code, runtime_.context);
    }
}

inline void wsServer::invokePing(wsConnection& connection,
                                 ftl::net::ByteSpan payload) noexcept {
    if (runtime_.onPing != nullptr) {
        runtime_.onPing(connection, payload, runtime_.context);
    }
}

inline void wsServer::invokePong(wsConnection& connection,
                                 ftl::net::ByteSpan payload) noexcept {
    if (runtime_.onPong != nullptr) {
        runtime_.onPong(connection, payload, runtime_.context);
    }
}

namespace websocket {

using ftl::protocol::wsGuid;
using ftl::protocol::wsGuidLength;
using ftl::protocol::wsMaxControlPayload;
using ftl::protocol::wsOpcode;
using ftl::protocol::wsCloseCode;
using ftl::protocol::wsError;
using ftl::protocol::wsMaskRule;
using ftl::protocol::wsHandshakeError;
using ftl::protocol::wsMessage;
using ftl::protocol::wsFrame;
using ftl::protocol::wsFrameHeader;
using ftl::protocol::wsHandshakeRequest;
using ftl::protocol::wsOpenHandler;
using ftl::protocol::wsMessageHandler;
using ftl::protocol::wsCloseHandler;
using ftl::protocol::wsPingHandler;
using ftl::protocol::wsPongHandler;
using ftl::protocol::wsConnection;
using ftl::protocol::wsServer;
using ftl::protocol::wsServerSettings;
using ftl::protocol::wsIsControlOpcode;
using ftl::protocol::wsOpcodeValue;
using ftl::protocol::wsIsKnownOpcode;
using ftl::protocol::wsIsValidUtf8;
using ftl::protocol::wsIsValidKey;
using ftl::protocol::wsIsValidCloseCode;
using ftl::protocol::wsCloseCodeForError;
using ftl::protocol::wsComputeAccept;
using ftl::protocol::wsBuildUpgradeResponse;
using ftl::protocol::wsBuildErrorResponse;
using ftl::protocol::wsParseHttpUpgrade;
using ftl::protocol::wsPathMatches;
using ftl::protocol::wsFrameHeaderLength;
using ftl::protocol::wsApplyMask;
using ftl::protocol::wsEncodeFrame;
using ftl::protocol::wsDecodeFrameHeader;
using ftl::protocol::wsDecodeFrame;
using ftl::protocol::wsParseClosePayload;
using ftl::protocol::wsBuildClosePayload;
using ftl::protocol::wsClientRequest;

} // namespace websocket

} // namespace ftl::protocol
