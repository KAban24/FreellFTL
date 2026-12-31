#pragma once

// HTTP/1.1 client over FTL TCP sockets with DNS resolver.
// HTTP/1.1 клиент поверх TCP-сокетов FTL с DNS-резолвером.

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
#include "dns.hpp"
#include "tls.hpp"

namespace ftl::protocol {

inline constexpr u16 kHttpDefaultPort = 80;
inline constexpr u16 kHttpsDefaultPort = 443;
inline constexpr usize kHttpMaxLineLength = 16384;
inline constexpr usize kHttpMaxHeaderCount = 128;
inline constexpr usize kHttpMaxInterimResponses = 8;
inline constexpr usize kHttpDefaultMaxBody = 8u * 1024u * 1024u;

enum class httpClientStatus : u8 {
    ok = 0,
    invalidArgument,
    invalidUrl,
    notSupported,
    dnsFailure,
    connectFailed,
    timeout,
    sendFailed,
    recvFailed,
    closed,
    malformedResponse,
    unsupportedTransferEncoding,
    tooLarge,
    tooManyRedirects,
    noMemory,
    insecureRedirect
};

inline const char* httpClientStatusName(httpClientStatus value) noexcept {
    switch (value) {
        case httpClientStatus::ok: return "ok";
        case httpClientStatus::invalidArgument: return "invalidArgument";
        case httpClientStatus::invalidUrl: return "invalidUrl";
        case httpClientStatus::notSupported: return "notSupported";
        case httpClientStatus::dnsFailure: return "dnsFailure";
        case httpClientStatus::connectFailed: return "connectFailed";
        case httpClientStatus::timeout: return "timeout";
        case httpClientStatus::sendFailed: return "sendFailed";
        case httpClientStatus::recvFailed: return "recvFailed";
        case httpClientStatus::closed: return "closed";
        case httpClientStatus::malformedResponse: return "malformedResponse";
        case httpClientStatus::unsupportedTransferEncoding:
            return "unsupportedTransferEncoding";
        case httpClientStatus::tooLarge: return "tooLarge";
        case httpClientStatus::tooManyRedirects: return "tooManyRedirects";
        case httpClientStatus::noMemory: return "noMemory";
        case httpClientStatus::insecureRedirect: return "insecureRedirect";
    }
    return "unknown";
}

struct httpHeader {
    ftl::string name;
    ftl::string value;
};

struct httpUrl {
    ftl::string scheme;
    ftl::string host;
    u16 port = kHttpDefaultPort;
    ftl::string path;
    bool secure = false;
    bool valid = false;

    void clear() noexcept {
        scheme.clear();
        host.clear();
        port = kHttpDefaultPort;
        path.clear();
        secure = false;
        valid = false;
    }

    bool isDefaultPort() const noexcept {
        if (secure) {
            return port == kHttpsDefaultPort;
        }
        return port == kHttpDefaultPort;
    }
};

namespace httpDetail {

inline bool httpAppend(ftl::string* out, const char* text) noexcept {
    if (out == nullptr || text == nullptr) {
        return false;
    }
    return out->append(text);
}

inline bool httpAppendRange(ftl::string* out, const char* data,
                            usize length) noexcept {
    if (out == nullptr || (data == nullptr && length != 0u)) {
        return false;
    }
    if (length == 0u) {
        return true;
    }
    return out->append(data, length);
}

inline bool httpAppendByte(ftl::string* out, char value) noexcept {
    return out != nullptr && out->push_back(value);
}

inline bool httpAppendSize(ftl::string* out, usize value) noexcept {
    char buffer[32] = {};
    usize length = 0;
    usize current = value;
    do {
        buffer[length++] = static_cast<char>('0' + (current % 10u));
        current /= 10u;
    } while (current != 0u);
    for (usize i = 0; i < length; ++i) {
        if (!out->push_back(buffer[length - 1u - i])) {
            return false;
        }
    }
    return true;
}

inline bool httpAppendU16(ftl::string* out, u16 value) noexcept {
    return httpAppendSize(out, static_cast<usize>(value));
}

inline char httpLowerChar(char value) noexcept {
    if (value >= 'A' && value <= 'Z') {
        return static_cast<char>(value - 'A' + 'a');
    }
    return value;
}

inline bool httpEqualsIgnoreCase(const char* left, const char* right) noexcept {
    if (left == nullptr || right == nullptr) {
        return false;
    }
    usize index = 0;
    while (left[index] != '\0' && right[index] != '\0') {
        if (httpLowerChar(left[index]) != httpLowerChar(right[index])) {
            return false;
        }
        ++index;
    }
    return left[index] == '\0' && right[index] == '\0';
}

inline bool httpStartsWithIgnoreCase(const char* text,
                                     const char* prefix) noexcept {
    if (text == nullptr || prefix == nullptr) {
        return false;
    }
    usize index = 0;
    while (prefix[index] != '\0') {
        if (text[index] == '\0' ||
            httpLowerChar(text[index]) != httpLowerChar(prefix[index])) {
            return false;
        }
        ++index;
    }
    return true;
}

inline bool httpIsTokenChar(char value) noexcept {
    const unsigned char byte = static_cast<unsigned char>(value);
    if ((byte >= '0' && byte <= '9') ||
        (byte >= 'A' && byte <= 'Z') ||
        (byte >= 'a' && byte <= 'z')) {
        return true;
    }
    switch (value) {
        case '!': case '#': case '$': case '%': case '&': case '\'':
        case '*': case '+': case '-': case '.': case '^': case '_':
        case '`': case '|': case '~':
            return true;
        default:
            return false;
    }
}

inline bool httpIsTokenText(const char* text, usize length) noexcept {
    if (text == nullptr || length == 0u) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        if (!httpIsTokenChar(text[i])) {
            return false;
        }
    }
    return true;
}

inline bool httpHeaderNameEquals(const ftl::string& name,
                                 const char* expected) noexcept {
    const char* left = name.c_str();
    if (expected == nullptr) {
        return false;
    }
    usize index = 0;
    while (left[index] != '\0' && expected[index] != '\0') {
        if (httpLowerChar(left[index]) != httpLowerChar(expected[index])) {
            return false;
        }
        ++index;
    }
    return left[index] == '\0' && expected[index] == '\0';
}

inline const ftl::string* httpFindHeader(
    const ftl::vector<httpHeader>& headers, const char* name) noexcept {
    if (name == nullptr) {
        return nullptr;
    }
    for (usize i = 0; i < headers.size(); ++i) {
        if (httpHeaderNameEquals(headers[i].name, name)) {
            return &headers[i].value;
        }
    }
    return nullptr;
}

inline bool httpSetHeader(ftl::vector<httpHeader>& headers,
                          const char* name, const char* value,
                          usize valueLength) noexcept {
    if (name == nullptr || value == nullptr) {
        return false;
    }
    const usize nameLength = ftl::cstr::Len(name);
    if (!httpIsTokenText(name, nameLength)) {
        return false;
    }
    ftl::string newValue;
    if (!newValue.append(value, valueLength)) {
        return false;
    }
    for (usize i = 0; i < headers.size(); ++i) {
        if (httpHeaderNameEquals(headers[i].name, name)) {
            headers[i].value = ftl::Move(newValue);
            return true;
        }
    }
    httpHeader header;
    if (!header.name.append(name, nameLength)) {
        return false;
    }
    header.value = ftl::Move(newValue);
    return headers.push_back(ftl::Move(header));
}

inline void httpRemoveHeader(ftl::vector<httpHeader>& headers,
                             const char* name) noexcept {
    for (usize i = 0; i < headers.size();) {
        if (httpHeaderNameEquals(headers[i].name, name)) {
            (void)headers.erase(i);
        } else {
            ++i;
        }
    }
}

inline void httpStripSensitiveHeaders(
    ftl::vector<httpHeader>& headers) noexcept {
    httpRemoveHeader(headers, "Authorization");
    httpRemoveHeader(headers, "Proxy-Authorization");
    httpRemoveHeader(headers, "Cookie");
    httpRemoveHeader(headers, "Cookie2");
    httpRemoveHeader(headers, "Set-Cookie");
}

inline bool httpSameOrigin(const httpUrl& left,
                           const httpUrl& right) noexcept {
    if (left.secure != right.secure || left.port != right.port) {
        return false;
    }
    if (!httpEqualsIgnoreCase(left.scheme.c_str(), right.scheme.c_str())) {
        return false;
    }
    return httpEqualsIgnoreCase(left.host.c_str(), right.host.c_str());
}

inline bool httpHeaderValueValid(const char* value, usize length) noexcept {
    if (value == nullptr) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        const unsigned char byte = static_cast<unsigned char>(value[i]);
        if (byte == '\r' || byte == '\n' || byte == 0u || byte == 0x7fu) {
            return false;
        }
        if (byte < 0x20u && byte != '\t') {
            return false;
        }
    }
    return true;
}

inline bool httpUserAgentValueValid(const char* value,
                                    usize length) noexcept {
    if (value == nullptr) {
        return length == 0u;
    }
    if (!httpHeaderValueValid(value, length)) {
        return false;
    }
    if (length != 0u &&
        (value[0] == ' ' || value[length - 1u] == ' ')) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        if (value[i] == '\t') {
            return false;
        }
    }
    return true;
}

inline bool httpHeaderHasToken(const char* value, const char* token) noexcept {
    if (value == nullptr || token == nullptr) {
        return false;
    }
    const usize tokenLength = ftl::cstr::Len(token);
    usize position = 0;
    while (value[position] != '\0') {
        while (value[position] == ' ' || value[position] == '\t' ||
               value[position] == ',') {
            ++position;
        }
        const usize start = position;
        while (value[position] != '\0' && value[position] != ',') {
            ++position;
        }
        usize end = position;
        while (end > start &&
               (value[end - 1u] == ' ' || value[end - 1u] == '\t')) {
            --end;
        }
        if (end - start == tokenLength) {
            bool equal = true;
            for (usize i = 0; i < tokenLength; ++i) {
                if (httpLowerChar(value[start + i]) !=
                    httpLowerChar(token[i])) {
                    equal = false;
                    break;
                }
            }
            if (equal) {
                return true;
            }
        }
        if (value[position] == ',') {
            ++position;
        }
    }
    return false;
}

inline bool httpIsAbsoluteUrl(const char* text) noexcept {
    if (text == nullptr) {
        return false;
    }
    return httpStartsWithIgnoreCase(text, "http://") ||
           httpStartsWithIgnoreCase(text, "https://");
}

inline bool httpHasScheme(const char* text) noexcept {
    if (text == nullptr) {
        return false;
    }
    usize index = 0;
    while (text[index] != '\0' && text[index] != '/' &&
           text[index] != '?' && text[index] != '#') {
        if (text[index] == ':') {
            return text[index + 1u] == '/' && text[index + 2u] == '/';
        }
        ++index;
    }
    return false;
}

inline bool httpHostContainsColon(const ftl::string& host) noexcept {
    for (usize i = 0; i < host.size(); ++i) {
        if (host.data()[i] == ':') {
            return true;
        }
    }
    return false;
}

inline bool httpAppendAuthority(const httpUrl& url, ftl::string* out) noexcept {
    bool bracketed = url.host.size() >= 2u && url.host.data()[0] == '[' &&
                     url.host.data()[url.host.size() - 1u] == ']';
    if (!bracketed && httpHostContainsColon(url.host)) {
        if (!httpAppendByte(out, '[')) {
            return false;
        }
        if (!httpAppendRange(out, url.host.data(), url.host.size())) {
            return false;
        }
        if (!httpAppendByte(out, ']')) {
            return false;
        }
    } else if (!httpAppendRange(out, url.host.data(), url.host.size())) {
        return false;
    }
    if (!httpAppendByte(out, ':')) {
        return false;
    }
    return httpAppendU16(out, url.port);
}

inline bool httpNormalizePath(const char* path, ftl::string* out) noexcept {
    if (path == nullptr || out == nullptr) {
        return false;
    }
    usize pathLength = ftl::cstr::Len(path);
    usize queryPosition = pathLength;
    for (usize i = 0; i < pathLength; ++i) {
        if (path[i] == '?') {
            queryPosition = i;
            break;
        }
    }
    ftl::vector<ftl::string> segments;
    usize index = 0;
    bool trailingSlash = false;
    while (index < queryPosition) {
        while (index < queryPosition && path[index] == '/') {
            ++index;
        }
        if (index >= queryPosition) {
            trailingSlash = true;
            break;
        }
        const usize start = index;
        while (index < queryPosition && path[index] != '/') {
            ++index;
        }
        const usize length = index - start;
        if (length == 1u && path[start] == '.') {
            if (index >= queryPosition) {
                trailingSlash = true;
            }
        } else if (length == 2u && path[start] == '.' &&
                   path[start + 1u] == '.') {
            if (!segments.empty()) {
                (void)segments.erase(segments.size() - 1u);
            }
            if (index >= queryPosition) {
                trailingSlash = true;
            }
        } else {
            ftl::string segment;
            if (!segment.append(path + start, length)) {
                return false;
            }
            if (!segments.push_back(ftl::Move(segment))) {
                return false;
            }
        }
    }
    if (queryPosition > 0u && path[queryPosition - 1u] == '/') {
        trailingSlash = true;
    }
    ftl::string result;
    if (segments.empty()) {
        if (!httpAppendByte(&result, '/')) {
            return false;
        }
    } else {
        for (usize i = 0; i < segments.size(); ++i) {
            if (!httpAppendByte(&result, '/')) {
                return false;
            }
            if (!httpAppendRange(&result, segments[i].data(),
                                 segments[i].size())) {
                return false;
            }
        }
        if (trailingSlash) {
            if (!httpAppendByte(&result, '/')) {
                return false;
            }
        }
    }
    if (queryPosition < pathLength) {
        if (!httpAppendRange(&result, path + queryPosition,
                             pathLength - queryPosition)) {
            return false;
        }
    }
    *out = ftl::Move(result);
    return true;
}

inline bool httpParsePort(const char* text, usize length, u16* out) noexcept {
    if (text == nullptr || out == nullptr || length == 0u || length > 5u) {
        return false;
    }
    u32 value = 0;
    for (usize i = 0; i < length; ++i) {
        if (text[i] < '0' || text[i] > '9') {
            return false;
        }
        value = value * 10u + static_cast<u32>(text[i] - '0');
        if (value > 65535u) {
            return false;
        }
    }
    if (value == 0u) {
        return false;
    }
    *out = static_cast<u16>(value);
    return true;
}

inline bool httpParseHeaderLine(const ftl::string& line, httpHeader* out,
                                httpClientStatus* error) noexcept {
    if (out == nullptr || error == nullptr) {
        return false;
    }
    usize colon = line.size();
    for (usize i = 0; i < line.size(); ++i) {
        if (line.data()[i] == ':') {
            colon = i;
            break;
        }
    }
    if (colon == line.size() || colon == 0u) {
        *error = httpClientStatus::malformedResponse;
        return false;
    }
    if (!httpIsTokenText(line.data(), colon)) {
        *error = httpClientStatus::malformedResponse;
        return false;
    }
    usize valueStart = colon + 1u;
    while (valueStart < line.size() &&
           (line.data()[valueStart] == ' ' || line.data()[valueStart] == '\t')) {
        ++valueStart;
    }
    usize valueEnd = line.size();
    while (valueEnd > valueStart &&
           (line.data()[valueEnd - 1u] == ' ' || line.data()[valueEnd - 1u] == '\t')) {
        --valueEnd;
    }
    const usize valueLength = valueEnd - valueStart;
    if (!httpHeaderValueValid(line.data() + valueStart, valueLength)) {
        *error = httpClientStatus::malformedResponse;
        return false;
    }
    ftl::string name;
    ftl::string value;
    if (!name.append(line.data(), colon) ||
        !value.append(line.data() + valueStart, valueLength)) {
        *error = httpClientStatus::noMemory;
        return false;
    }
    out->name = ftl::Move(name);
    out->value = ftl::Move(value);
    return true;
}

inline int httpHexDigit(char value) noexcept {
    if (value >= '0' && value <= '9') {
        return static_cast<int>(value - '0');
    }
    if (value >= 'a' && value <= 'f') {
        return static_cast<int>(value - 'a') + 10;
    }
    if (value >= 'A' && value <= 'F') {
        return static_cast<int>(value - 'A') + 10;
    }
    return -1;
}

inline bool httpParseChunkSize(const ftl::string& line, usize* out,
                               httpClientStatus* error) noexcept {
    if (out == nullptr || error == nullptr) {
        return false;
    }
    usize index = 0;
    while (index < line.size() &&
           (line.data()[index] == ' ' || line.data()[index] == '\t')) {
        ++index;
    }
    usize value = 0;
    usize digits = 0;
    while (index < line.size()) {
        const char current = line.data()[index];
        if (current == ';' || current == ' ' || current == '\t') {
            break;
        }
        const int digit = httpHexDigit(current);
        if (digit < 0) {
            *error = httpClientStatus::malformedResponse;
            return false;
        }
        if (digits >= 16u) {
            *error = httpClientStatus::tooLarge;
            return false;
        }
        const usize maxValue = static_cast<usize>(~static_cast<usize>(0));
        if (value > (maxValue - static_cast<usize>(digit)) / 16u) {
            *error = httpClientStatus::tooLarge;
            return false;
        }
        value = value * 16u + static_cast<usize>(digit);
        ++digits;
        ++index;
    }
    if (digits == 0u) {
        *error = httpClientStatus::malformedResponse;
        return false;
    }
    *out = value;
    return true;
}

inline bool httpParseContentLength(const char* value, usize length,
                                   u64* out) noexcept {
    if (value == nullptr || out == nullptr || length == 0u) {
        return false;
    }
    u64 result = 0;
    for (usize i = 0; i < length; ++i) {
        if (value[i] < '0' || value[i] > '9') {
            return false;
        }
        const u64 digit = static_cast<u64>(value[i] - '0');
        if (result > (0xFFFFFFFFFFFFFFFFull - digit) / 10u) {
            return false;
        }
        result = result * 10u + digit;
    }
    *out = result;
    return true;
}

} // namespace httpDetail

inline bool httpParseUrl(const char* text, httpUrl* out) noexcept {
    if (text == nullptr || out == nullptr) {
        return false;
    }
    out->clear();
    const char* cursor = text;
    bool secure = false;
    if (httpDetail::httpStartsWithIgnoreCase(cursor, "http://")) {
        cursor += 7;
    } else if (httpDetail::httpStartsWithIgnoreCase(cursor, "https://")) {
        cursor += 8;
        secure = true;
    } else {
        return false;
    }
    const char* authorityStart = cursor;
    while (*cursor != '\0' && *cursor != '/' && *cursor != '?' &&
           *cursor != '#') {
        const unsigned char byte = static_cast<unsigned char>(*cursor);
        if (byte <= 0x20u || byte == 0x7fu) {
            return false;
        }
        ++cursor;
    }
    const usize authorityLength =
        static_cast<usize>(cursor - authorityStart);
    if (authorityLength == 0u) {
        return false;
    }
    for (usize i = 0; i < authorityLength; ++i) {
        if (authorityStart[i] == '@') {
            return false;
        }
    }
    ftl::string host;
    u16 port = secure ? kHttpsDefaultPort : kHttpDefaultPort;
    if (authorityStart[0] == '[') {
        usize close = 0;
        while (close < authorityLength && authorityStart[close] != ']') {
            ++close;
        }
        if (close >= authorityLength || close == 1u) {
            return false;
        }
        if (!host.append(authorityStart + 1u, close - 1u)) {
            return false;
        }
        if (close + 1u < authorityLength) {
            if (authorityStart[close + 1u] != ':') {
                return false;
            }
            const usize portLength = authorityLength - close - 2u;
            if (!httpDetail::httpParsePort(authorityStart + close + 2u,
                                           portLength, &port)) {
                return false;
            }
        }
    } else {
        usize colon = authorityLength;
        for (usize i = 0; i < authorityLength; ++i) {
            if (authorityStart[i] == ':') {
                if (colon != authorityLength) {
                    return false;
                }
                colon = i;
            }
        }
        if (colon == 0u) {
            return false;
        }
        if (!host.append(authorityStart, colon)) {
            return false;
        }
        if (colon < authorityLength) {
            if (!httpDetail::httpParsePort(authorityStart + colon + 1u,
                                           authorityLength - colon - 1u,
                                           &port)) {
                return false;
            }
        }
    }
    ftl::string path;
    if (*cursor == '?' || *cursor == '\0' || *cursor == '#') {
        if (!path.push_back('/')) {
            return false;
        }
    }
    if (*cursor == '?' || *cursor == '/') {
        const char* pathStart = cursor;
        while (*cursor != '\0' && *cursor != '#') {
            const unsigned char byte = static_cast<unsigned char>(*cursor);
            if (byte <= 0x20u || byte == 0x7fu) {
                return false;
            }
            ++cursor;
        }
        const usize pathLength = static_cast<usize>(cursor - pathStart);
        if (!path.append(pathStart, pathLength)) {
            return false;
        }
    }
    if (path.size() == 0u) {
        if (!path.push_back('/')) {
            return false;
        }
    }
    out->scheme = secure ? "https" : "http";
    out->host = ftl::Move(host);
    out->port = port;
    out->path = ftl::Move(path);
    out->secure = secure;
    out->valid = true;
    return true;
}

inline bool httpResolveUrl(const httpUrl& base, const char* location,
                           httpUrl* out) noexcept {
    if (!base.valid || location == nullptr || location[0] == '\0' ||
        out == nullptr) {
        return false;
    }
    if (httpDetail::httpIsAbsoluteUrl(location)) {
        if (!httpParseUrl(location, out)) {
            return false;
        }
    } else if (location[0] == '/' && location[1] == '/') {
        ftl::string absolute;
        if (!httpDetail::httpAppendRange(&absolute, base.scheme.c_str(),
                                         base.scheme.size()) ||
            !httpDetail::httpAppendByte(&absolute, ':') ||
            !httpDetail::httpAppend(&absolute, location)) {
            return false;
        }
        if (!httpParseUrl(absolute.c_str(), out)) {
            return false;
        }
    } else {
        ftl::string absolute;
        if (!httpDetail::httpAppendRange(&absolute, base.scheme.c_str(),
                                         base.scheme.size()) ||
            !httpDetail::httpAppend(&absolute, "://") ||
            !httpDetail::httpAppendAuthority(base, &absolute)) {
            return false;
        }
        if (location[0] == '/') {
            if (!httpDetail::httpAppend(&absolute, location)) {
                return false;
            }
        } else if (location[0] == '?') {
            usize basePathLength = base.path.size();
            for (usize i = 0; i < base.path.size(); ++i) {
                if (base.path.data()[i] == '?') {
                    basePathLength = i;
                    break;
                }
            }
            if (basePathLength == 0u) {
                if (!httpDetail::httpAppendByte(&absolute, '/')) {
                    return false;
                }
            } else if (!httpDetail::httpAppendRange(
                           &absolute, base.path.data(), basePathLength)) {
                return false;
            }
            if (!httpDetail::httpAppend(&absolute, location)) {
                return false;
            }
        } else if (location[0] == '#') {
            if (!httpDetail::httpAppendRange(&absolute, base.path.data(),
                                            base.path.size())) {
                return false;
            }
        } else {
            usize queryPosition = base.path.size();
            for (usize i = 0; i < base.path.size(); ++i) {
                if (base.path.data()[i] == '?') {
                    queryPosition = i;
                    break;
                }
            }
            usize slashPosition = queryPosition;
            for (usize i = 0; i < queryPosition; ++i) {
                if (base.path.data()[i] == '/') {
                    slashPosition = i;
                }
            }
            if (slashPosition >= queryPosition) {
                if (!httpDetail::httpAppendByte(&absolute, '/')) {
                    return false;
                }
            } else if (!httpDetail::httpAppendRange(
                           &absolute, base.path.data(), slashPosition + 1u)) {
                return false;
            }
            if (!httpDetail::httpAppend(&absolute, location)) {
                return false;
            }
        }
        if (!httpParseUrl(absolute.c_str(), out)) {
            return false;
        }
    }
    ftl::string normalized;
    if (!httpDetail::httpNormalizePath(out->path.c_str(), &normalized)) {
        return false;
    }
    out->path = ftl::Move(normalized);
    return true;
}

class httpClientResponse {
public:
    httpClientResponse() noexcept = default;

    void clear() noexcept {
        error = httpClientStatus::ok;
        status = 0;
        reason.clear();
        headers_.clear();
        body_.clear();
    }

    bool ok() const noexcept {
        return error == httpClientStatus::ok && status >= 200 && status < 300;
    }

    bool isRedirect() const noexcept {
        return status == 301 || status == 302 || status == 303 ||
               status == 307 || status == 308;
    }

    const ftl::string* header(const char* name) const noexcept {
        return httpDetail::httpFindHeader(headers_, name);
    }

    bool header(const char* name, ftl::string* out) const noexcept {
        if (out == nullptr) {
            return false;
        }
        const ftl::string* found = header(name);
        if (found == nullptr) {
            return false;
        }
        *out = *found;
        return true;
    }

    bool hasHeader(const char* name) const noexcept {
        return header(name) != nullptr;
    }

    const ftl::vector<httpHeader>& headers() const noexcept {
        return headers_;
    }

    const ftl::string& body() const noexcept { return body_; }
    const ftl::string& text() const noexcept { return body_; }
    usize bodySize() const noexcept { return body_.size(); }

    httpClientStatus error = httpClientStatus::ok;
    u16 status = 0;
    ftl::string reason;

private:
    friend class httpClient;
    ftl::vector<httpHeader> headers_;
    ftl::string body_;
};

class httpClientRequest {
public:
    httpClientRequest() noexcept = default;

    explicit httpClientRequest(const char* methodValue) noexcept {
        method.clear();
        if (methodValue != nullptr) {
            (void)method.append(methodValue);
        }
    }

    httpClientRequest& header(const char* name, const char* value) noexcept {
        if (name != nullptr && value != nullptr) {
            (void)httpDetail::httpSetHeader(
                headers_, name, value, ftl::cstr::Len(value));
        }
        return *this;
    }

    httpClientRequest& header(const char* name,
                              const ftl::string& value) noexcept {
        if (name != nullptr) {
            (void)httpDetail::httpSetHeader(
                headers_, name, value.data(), value.size());
        }
        return *this;
    }

    httpClientRequest& setMethod(const char* value) noexcept {
        method.clear();
        if (value != nullptr) {
            (void)method.append(value);
        }
        return *this;
    }

    httpClientRequest& setUrl(const char* value) noexcept {
        url.clear();
        if (value != nullptr) {
            (void)url.append(value);
        }
        return *this;
    }

    httpClientRequest& setBody(const char* data) noexcept {
        body.clear();
        if (data != nullptr) {
            (void)body.append(data);
        }
        return *this;
    }

    httpClientRequest& setBody(const char* data, usize size) noexcept {
        body.clear();
        if (data != nullptr && size != 0u) {
            (void)body.append(data, size);
        }
        return *this;
    }

    httpClientRequest& setBody(const ftl::string& data) noexcept {
        body = data;
        return *this;
    }

    httpClientRequest& setKeepAlive(bool value) noexcept {
        keepAlive = value;
        return *this;
    }

    const ftl::string* header(const char* name) const noexcept {
        return httpDetail::httpFindHeader(headers_, name);
    }

    const ftl::vector<httpHeader>& headers() const noexcept {
        return headers_;
    }

    ftl::string method = "GET";
    ftl::string url;
    ftl::string body;
    bool keepAlive = true;

private:
    friend class httpClient;
    ftl::vector<httpHeader> headers_;
};

class httpClient {
public:
    struct settings {
        httpClient& owner;
        settings& set;

        explicit settings(httpClient& value) noexcept
            : owner(value), set(*this) {}
        settings(const settings& other) noexcept
            : owner(other.owner), set(*this) {}

        settings& host(const char* value) noexcept {
            owner.defaultHost_.clear();
            if (value != nullptr) {
                (void)owner.defaultHost_.append(value);
            }
            return *this;
        }

        settings& port(u16 value) noexcept {
            if (value != 0u) {
                owner.defaultPort_ = value;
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

        settings& keepAlive(bool enabled) noexcept {
            owner.keepAlive_ = enabled;
            return *this;
        }

        settings& maxRedirects(u32 count) noexcept {
            owner.maxRedirects_ = count > 16u ? 16u : count;
            return *this;
        }

        settings& userAgent(const char* value) noexcept {
            owner.userAgent_.clear();
            owner.userAgentInvalid_ = false;
            if (value == nullptr) {
                return *this;
            }
            const usize length = ftl::cstr::Len(value);
            if (!httpDetail::httpUserAgentValueValid(value, length)) {
                owner.userAgentInvalid_ = true;
                return *this;
            }
            if (!owner.userAgent_.append(value, length)) {
                owner.userAgentInvalid_ = true;
            }
            return *this;
        }

        settings& userAgent(const char* value, usize length) noexcept {
            owner.userAgent_.clear();
            owner.userAgentInvalid_ = false;
            if (value == nullptr) {
                if (length != 0u) {
                    owner.userAgentInvalid_ = true;
                }
                return *this;
            }
            if (!httpDetail::httpUserAgentValueValid(value, length)) {
                owner.userAgentInvalid_ = true;
                return *this;
            }
            if (!owner.userAgent_.append(value, length)) {
                owner.userAgentInvalid_ = true;
            }
            return *this;
        }

        settings& userAgent(const ftl::string& value) noexcept {
            return userAgent(value.data(), value.size());
        }

        settings& header(const char* name, const char* value) noexcept {
            if (name != nullptr && value != nullptr) {
                (void)httpDetail::httpSetHeader(
                    owner.defaultHeaders_, name, value,
                    ftl::cstr::Len(value));
            }
            return *this;
        }

        settings& header(const char* name,
                         const ftl::string& value) noexcept {
            if (name != nullptr) {
                (void)httpDetail::httpSetHeader(
                    owner.defaultHeaders_, name, value.data(), value.size());
            }
            return *this;
        }

        settings& followRedirects(bool enabled) noexcept {
            owner.followRedirects_ = enabled;
            return *this;
        }

        settings& maxBodySize(usize bytes) noexcept {
            if (bytes != 0u) {
                owner.maxBodySize_ = bytes;
            }
            return *this;
        }

        settings& maxBody(usize bytes) noexcept { return maxBodySize(bytes); }

        settings& context(dnsResolver* resolver) noexcept {
            owner.resolverContext_ = resolver;
            return *this;
        }

        settings& context(dnsResolver& resolver) noexcept {
            owner.resolverContext_ = &resolver;
            return *this;
        }

        settings& tlsContext(tlsClientContext& context) noexcept {
            owner.tlsContextPtr_ = &context;
            return *this;
        }

        settings& tlsContext(tlsClientContext* context) noexcept {
            owner.tlsContextPtr_ = context;
            return *this;
        }

        settings& caPem(const char* pem, usize length = 0) noexcept {
            (void)owner.tlsContext_.setCaPem(pem, length);
            return *this;
        }

        settings& caDer(const u8* der, usize length) noexcept {
            (void)owner.tlsContext_.setCaDer(der, length);
            return *this;
        }

        settings& verifyPeer(bool enabled) noexcept {
            (void)owner.tlsContext_.setVerifyPeer(enabled);
            return *this;
        }

        settings& verifyHost(bool enabled) noexcept {
            (void)owner.tlsContext_.setVerifyHost(enabled);
            return *this;
        }

        settings& insecure() noexcept {
            (void)owner.tlsContext_.setVerifyPeer(false);
            return *this;
        }

        settings& tlsAlpn(const char* protocol) noexcept {
            (void)owner.tlsContext_.setAlpn(protocol);
            return *this;
        }

        settings& tlsClientCertificatePem(const char* certPem,
                                          const char* keyPem) noexcept {
            (void)owner.tlsContext_.setClientCertificatePem(certPem, keyPem);
            return *this;
        }
    };

    httpClient() noexcept : set(*this) {}
    ~httpClient() noexcept { closeConnection(); }
    httpClient(const httpClient&) = delete;
    httpClient& operator=(const httpClient&) = delete;

    settings set;

    void close() noexcept { closeConnection(); }
    bool connected() const noexcept { return connectionOpen_; }

    httpClientResponse get(const char* urlOrPath) noexcept {
        return sendSimple("GET", urlOrPath, nullptr, 0u);
    }

    httpClientResponse head(const char* urlOrPath) noexcept {
        return sendSimple("HEAD", urlOrPath, nullptr, 0u);
    }

    httpClientResponse del(const char* urlOrPath) noexcept {
        return sendSimple("DELETE", urlOrPath, nullptr, 0u);
    }

    httpClientResponse post(const char* urlOrPath) noexcept {
        return sendSimple("POST", urlOrPath, nullptr, 0u);
    }

    httpClientResponse post(const char* urlOrPath, const char* data) noexcept {
        return sendSimple("POST", urlOrPath, data,
                          data != nullptr ? ftl::cstr::Len(data) : 0u);
    }

    httpClientResponse post(const char* urlOrPath,
                            const ftl::string& data) noexcept {
        return sendSimple("POST", urlOrPath, data.data(), data.size());
    }

    httpClientResponse put(const char* urlOrPath) noexcept {
        return sendSimple("PUT", urlOrPath, nullptr, 0u);
    }

    httpClientResponse put(const char* urlOrPath, const char* data) noexcept {
        return sendSimple("PUT", urlOrPath, data,
                          data != nullptr ? ftl::cstr::Len(data) : 0u);
    }

    httpClientResponse put(const char* urlOrPath,
                           const ftl::string& data) noexcept {
        return sendSimple("PUT", urlOrPath, data.data(), data.size());
    }

    httpClientResponse patch(const char* urlOrPath) noexcept {
        return sendSimple("PATCH", urlOrPath, nullptr, 0u);
    }

    httpClientResponse patch(const char* urlOrPath, const char* data) noexcept {
        return sendSimple("PATCH", urlOrPath, data,
                          data != nullptr ? ftl::cstr::Len(data) : 0u);
    }

    httpClientResponse patch(const char* urlOrPath,
                             const ftl::string& data) noexcept {
        return sendSimple("PATCH", urlOrPath, data.data(), data.size());
    }

    httpClientResponse send(const httpClientRequest& request) noexcept {
        httpClientResponse response;
        if (request.method.size() == 0u || request.url.size() == 0u) {
            response.error = httpClientStatus::invalidArgument;
            return response;
        }
        if (!httpDetail::httpIsTokenText(request.method.data(),
                                         request.method.size())) {
            response.error = httpClientStatus::invalidArgument;
            return response;
        }
        httpUrl url;
        if (!resolveRequestUrl(request.url.c_str(), &url)) {
            response.error = httpClientStatus::invalidUrl;
            return response;
        }
        ftl::string method = request.method;
        ftl::string body = request.body;
        bool keepAliveRequest = keepAlive_ && request.keepAlive;
        ftl::vector<httpHeader> requestHeaders = request.headers_;
        ftl::vector<httpHeader> localDefaultHeaders = defaultHeaders_;
        u32 redirects = 0;
        for (;;) {
            response.clear();
            bool requestClose = !keepAliveRequest;
            const ftl::string* connectionHeader =
                httpDetail::httpFindHeader(requestHeaders, "Connection");
            if (connectionHeader == nullptr) {
                connectionHeader =
                    httpDetail::httpFindHeader(localDefaultHeaders,
                                               "Connection");
            }
            if (connectionHeader != nullptr) {
                if (httpDetail::httpHeaderHasToken(connectionHeader->c_str(),
                                                   "close")) {
                    requestClose = true;
                } else if (httpDetail::httpHeaderHasToken(
                               connectionHeader->c_str(), "keep-alive")) {
                    requestClose = !keepAlive_;
                }
            }
            ftl::string wire;
            const httpClientStatus buildStatus = buildRequest(
                method, url, body, requestHeaders, localDefaultHeaders,
                requestClose, &wire);
            if (buildStatus != httpClientStatus::ok) {
                response.error = buildStatus;
                return response;
            }
            bool reused = connectionOpen_ && sameConnection(url);
            if (!reused && connectionOpen_) {
                closeConnection();
            }
            if (!reused) {
                const httpClientStatus connectStatus =
                    connectTo(url, &response);
                if (connectStatus != httpClientStatus::ok) {
                    response.error = connectStatus;
                    return response;
                }
            }
            usize sentBytes = 0;
            bool sentBytesKnown = false;
            httpClientStatus sent = transportSend(
                wire.data(), wire.size(), writeTimeout_, &sentBytes,
                &sentBytesKnown);
            if (sent != httpClientStatus::ok && reused) {
                if (!isIdempotent(method) || !sentBytesKnown ||
                    sentBytes != 0u) {
                    response.error = sent;
                    closeConnection();
                    return response;
                }
                closeConnection();
                const httpClientStatus connectStatus =
                    connectTo(url, &response);
                if (connectStatus != httpClientStatus::ok) {
                    response.error = connectStatus;
                    return response;
                }
                reused = false;
                sentBytes = 0;
                sentBytesKnown = false;
                sent = transportSend(wire.data(), wire.size(),
                                     writeTimeout_, &sentBytes,
                                     &sentBytesKnown);
            }
            if (sent != httpClientStatus::ok) {
                response.error = sent;
                closeConnection();
                return response;
            }
            response.clear();
            readResponse(method, requestClose, &response);
            if (response.error != httpClientStatus::ok && reused &&
                response.status == 0u && isIdempotent(method)) {
                closeConnection();
                const httpClientStatus connectStatus =
                    connectTo(url, &response);
                if (connectStatus != httpClientStatus::ok) {
                    response.error = connectStatus;
                    return response;
                }
                sent = transportSend(wire.data(), wire.size(),
                                     writeTimeout_);
                if (sent != httpClientStatus::ok) {
                    response.error = sent;
                    closeConnection();
                    return response;
                }
                response.clear();
                readResponse(method, requestClose, &response);
            }
            if (response.error != httpClientStatus::ok) {
                return response;
            }
            if (!followRedirects_ || !response.isRedirect()) {
                return response;
            }
            const ftl::string* location = response.header("Location");
            if (location == nullptr) {
                return response;
            }
            if (redirects >= maxRedirects_) {
                response.error = httpClientStatus::tooManyRedirects;
                return response;
            }
            httpUrl nextUrl;
            if (!httpResolveUrl(url, location->c_str(), &nextUrl)) {
                response.error = httpClientStatus::invalidUrl;
                return response;
            }
            if (url.secure && !nextUrl.secure) {
                response.error = httpClientStatus::insecureRedirect;
                return response;
            }
            if (!httpDetail::httpSameOrigin(url, nextUrl)) {
                httpDetail::httpStripSensitiveHeaders(requestHeaders);
                httpDetail::httpStripSensitiveHeaders(localDefaultHeaders);
            }
            const u16 redirectStatus = response.status;
            if (redirectStatus == 303) {
                if (!httpDetail::httpEqualsIgnoreCase(method.c_str(), "HEAD")) {
                    method = "GET";
                    body.clear();
                }
            } else if ((redirectStatus == 301 || redirectStatus == 302) &&
                       httpDetail::httpEqualsIgnoreCase(method.c_str(), "POST")) {
                method = "GET";
                body.clear();
            }
            httpDetail::httpRemoveHeader(requestHeaders, "Host");
            httpDetail::httpRemoveHeader(requestHeaders, "Content-Length");
            httpDetail::httpRemoveHeader(requestHeaders, "Transfer-Encoding");
            httpDetail::httpRemoveHeader(localDefaultHeaders, "Host");
            httpDetail::httpRemoveHeader(localDefaultHeaders,
                                         "Content-Length");
            httpDetail::httpRemoveHeader(localDefaultHeaders,
                                         "Transfer-Encoding");
            url = ftl::Move(nextUrl);
            ++redirects;
        }
    }

private:
    httpClientResponse sendSimple(const char* methodValue,
                                  const char* urlOrPath,
                                  const char* data, usize size) noexcept {
        httpClientResponse response;
        if (methodValue == nullptr || urlOrPath == nullptr) {
            response.error = httpClientStatus::invalidArgument;
            return response;
        }
        httpClientRequest request;
        request.method.clear();
        if (!request.method.append(methodValue)) {
            response.error = httpClientStatus::noMemory;
            return response;
        }
        if (!request.url.append(urlOrPath)) {
            response.error = httpClientStatus::noMemory;
            return response;
        }
        if (data != nullptr && size != 0u) {
            if (!request.body.append(data, size)) {
                response.error = httpClientStatus::noMemory;
                return response;
            }
        }
        return send(request);
    }

    bool resolveRequestUrl(const char* text, httpUrl* out) noexcept {
        if (text == nullptr || out == nullptr) {
            return false;
        }
        if (httpDetail::httpIsAbsoluteUrl(text)) {
            return httpParseUrl(text, out);
        }
        if (httpDetail::httpHasScheme(text)) {
            return false;
        }
        if (defaultHost_.size() == 0u) {
            return false;
        }
        httpUrl base;
        base.scheme = "http";
        base.host = defaultHost_;
        base.port = defaultPort_;
        base.path = "/";
        base.secure = false;
        base.valid = true;
        return httpResolveUrl(base, text, out);
    }

    bool sameConnection(const httpUrl& url) const noexcept {
        if (!connectionOpen_) {
            return false;
        }
        if (connectionPort_ != url.port || connectionSecure_ != url.secure) {
            return false;
        }
        return httpDetail::httpEqualsIgnoreCase(connectionHost_.c_str(),
                                                url.host.c_str());
    }

    void closeConnection() noexcept {
        if (connectionOpen_) {
            if (connectionTls_) {
                (void)tlsStream_.close();
            } else {
                (void)stream_.Close();
            }
        }
        connectionTls_ = false;
        connectionOpen_ = false;
        connectionHost_.clear();
        connectionPort_ = 0u;
        connectionSecure_ = false;
        rxBuffer_.clear();
        rxOffset_ = 0u;
    }

    httpClientStatus transportSend(const void* data, usize size,
                                   i32 timeoutMs,
                                   usize* outBytesSent = nullptr,
                                   bool* outBytesKnown = nullptr) noexcept {
        if (outBytesSent != nullptr) {
            *outBytesSent = 0;
        }
        if (outBytesKnown != nullptr) {
            *outBytesKnown = false;
        }
        if (connectionTls_) {
            const i32 sent = tlsStream_.write(data, size, timeoutMs);
            if (sent >= 0 && static_cast<usize>(sent) == size) {
                if (outBytesSent != nullptr) {
                    *outBytesSent = size;
                }
                if (outBytesKnown != nullptr) {
                    *outBytesKnown = true;
                }
                return httpClientStatus::ok;
            }
            if (tlsStream_.timedOut() ||
                tlsStream_.error() == tlsError::timeout) {
                return httpClientStatus::timeout;
            }
            if (tlsStream_.error() == tlsError::closed) {
                return httpClientStatus::closed;
            }
            return httpClientStatus::sendFailed;
        }
        const ftl::net::SocketResult sent =
            stream_.SendAll(data, size, timeoutMs);
        if (!sent.Ok()) {
            if (outBytesSent != nullptr) {
                *outBytesSent = sent.Bytes;
            }
            if (outBytesKnown != nullptr) {
                *outBytesKnown = true;
            }
            return mapSocketError(sent.Error, true);
        }
        if (outBytesSent != nullptr) {
            *outBytesSent = size;
        }
        if (outBytesKnown != nullptr) {
            *outBytesKnown = true;
        }
        return httpClientStatus::ok;
    }

    httpClientStatus resolveHost(const ftl::string& host, u16 port,
                                 ftl::net::Address* out) noexcept {
        if (out == nullptr || host.size() == 0u) {
            return httpClientStatus::invalidArgument;
        }
        if (httpDetail::httpEqualsIgnoreCase(host.c_str(), "localhost")) {
            if (ftl::net::ParseIpv4("127.0.0.1", out, port)) {
                return httpClientStatus::ok;
            }
            return httpClientStatus::dnsFailure;
        }
        if (ftl::net::ParseIpv4(host.c_str(), out, port)) {
            return httpClientStatus::ok;
        }
        if (ftl::net::ParseIpv6(host.c_str(), out, port)) {
            return httpClientStatus::ok;
        }
        dnsResolver* resolver =
            resolverContext_ != nullptr ? resolverContext_ : &resolver_;
        ftl::net::Address resolved;
        const dnsError error = resolver->resolve(
            host.c_str(), &resolved, connectTimeout_);
        if (error != dnsError::ok) {
            return error == dnsError::timeout ? httpClientStatus::timeout
                                              : httpClientStatus::dnsFailure;
        }
        if (!resolved.SetPort(port)) {
            return httpClientStatus::dnsFailure;
        }
        *out = resolved;
        return httpClientStatus::ok;
    }

    httpClientStatus connectTo(const httpUrl& url,
                               httpClientResponse* response) noexcept {
        if (url.secure) {
            tlsClientContext* context =
                tlsContextPtr_ != nullptr ? tlsContextPtr_ : &tlsContext_;
            if (!context->isValid()) {
                if (response != nullptr) {
                    response->error = httpClientStatus::notSupported;
                }
                return httpClientStatus::notSupported;
            }
            if (context->alpn().size() == 0) {
                (void)context->addAlpn("http/1.1");
            }
            if (!tlsStream_.connect(url.host.c_str(), url.port, *context,
                                    connectTimeout_)) {
                httpClientStatus status = httpClientStatus::connectFailed;
                if (tlsStream_.timedOut() ||
                    tlsStream_.error() == tlsError::timeout) {
                    status = httpClientStatus::timeout;
                } else if (tlsStream_.error() == tlsError::closed) {
                    status = httpClientStatus::closed;
                }
                if (response != nullptr) {
                    response->error = status;
                }
                return status;
            }
            connectionTls_ = true;
            connectionHost_ = url.host;
            connectionPort_ = url.port;
            connectionSecure_ = true;
            connectionOpen_ = true;
            rxBuffer_.clear();
            rxOffset_ = 0u;
            return httpClientStatus::ok;
        }
        ftl::net::Address address;
        const httpClientStatus resolveStatus =
            resolveHost(url.host, url.port, &address);
        if (resolveStatus != httpClientStatus::ok) {
            if (response != nullptr) {
                response->error = resolveStatus;
            }
            return resolveStatus;
        }
        ftl::net::TcpStream fresh;
        ftl::net::SocketResult result =
            ftl::net::TcpStream::Connect(address, &fresh, connectTimeout_);
        if (!result.Ok()) {
            return mapSocketError(result.Error, false);
        }
        (void)fresh.SetNoDelay(true);
        stream_ = ftl::Move(fresh);
        connectionTls_ = false;
        connectionHost_ = url.host;
        connectionPort_ = url.port;
        connectionSecure_ = false;
        connectionOpen_ = true;
        rxBuffer_.clear();
        rxOffset_ = 0u;
        return httpClientStatus::ok;
    }

    httpClientStatus mapSocketError(ftl::net::SocketError error,
                                    bool sending) const noexcept {
        if (error == ftl::net::SocketError::Timeout ||
            error == ftl::net::SocketError::WouldBlock) {
            return httpClientStatus::timeout;
        }
        if (error == ftl::net::SocketError::Closed ||
            error == ftl::net::SocketError::ConnectionReset ||
            error == ftl::net::SocketError::BrokenPipe) {
            return httpClientStatus::closed;
        }
        return sending ? httpClientStatus::sendFailed
                       : httpClientStatus::connectFailed;
    }

    static bool isIdempotent(const ftl::string& method) noexcept {
        return httpDetail::httpEqualsIgnoreCase(method.c_str(), "GET") ||
               httpDetail::httpEqualsIgnoreCase(method.c_str(), "HEAD") ||
               httpDetail::httpEqualsIgnoreCase(method.c_str(), "PUT") ||
               httpDetail::httpEqualsIgnoreCase(method.c_str(), "DELETE") ||
               httpDetail::httpEqualsIgnoreCase(method.c_str(), "OPTIONS") ||
               httpDetail::httpEqualsIgnoreCase(method.c_str(), "TRACE");
    }

    httpClientStatus buildRequest(
        const ftl::string& method, const httpUrl& url,
        const ftl::string& body, const ftl::vector<httpHeader>& headers,
        const ftl::vector<httpHeader>& baseHeaders, bool requestClose,
        ftl::string* out) noexcept {
        if (out == nullptr) {
            return httpClientStatus::invalidArgument;
        }
        if (userAgentInvalid_ ||
            !httpDetail::httpUserAgentValueValid(userAgent_.data(),
                                                 userAgent_.size())) {
            return httpClientStatus::invalidArgument;
        }
        out->clear();
        ftl::vector<httpHeader> merged = baseHeaders;
        for (usize i = 0; i < headers.size(); ++i) {
            const httpHeader& item = headers[i];
            if (!httpDetail::httpIsTokenText(item.name.data(),
                                             item.name.size()) ||
                !httpDetail::httpHeaderValueValid(item.value.data(),
                                                  item.value.size())) {
                return httpClientStatus::invalidArgument;
            }
            bool replaced = false;
            for (usize j = 0; j < merged.size(); ++j) {
                if (httpDetail::httpHeaderNameEquals(merged[j].name,
                                                     item.name.c_str())) {
                    merged[j].value = item.value;
                    replaced = true;
                    break;
                }
            }
            if (!replaced) {
                if (!merged.push_back(item)) {
                    return httpClientStatus::noMemory;
                }
            }
        }
        for (usize i = 0; i < merged.size(); ++i) {
            if (!httpDetail::httpIsTokenText(merged[i].name.data(),
                                             merged[i].name.size()) ||
                !httpDetail::httpHeaderValueValid(merged[i].value.data(),
                                                  merged[i].value.size())) {
                return httpClientStatus::invalidArgument;
            }
        }
        if (!httpDetail::httpAppendRange(out, method.data(), method.size()) ||
            !httpDetail::httpAppendByte(out, ' ') ||
            !httpDetail::httpAppendRange(out, url.path.data(),
                                         url.path.size()) ||
            !httpDetail::httpAppend(out, " HTTP/1.1\r\n")) {
            return httpClientStatus::noMemory;
        }
        const ftl::string* hostHeader =
            httpDetail::httpFindHeader(merged, "Host");
        if (hostHeader != nullptr && hostHeader->size() != 0u) {
            if (!httpDetail::httpAppend(out, "Host: ") ||
                !httpDetail::httpAppendRange(out, hostHeader->data(),
                                             hostHeader->size()) ||
                !httpDetail::httpAppend(out, "\r\n")) {
                return httpClientStatus::noMemory;
            }
        } else {
            if (!httpDetail::httpAppend(out, "Host: ")) {
                return httpClientStatus::noMemory;
            }
            bool bracketed = url.host.size() >= 2u && url.host.data()[0] == '[' &&
                             url.host.data()[url.host.size() - 1u] == ']';
            if (!bracketed && httpDetail::httpHostContainsColon(url.host)) {
                if (!httpDetail::httpAppendByte(out, '[') ||
                    !httpDetail::httpAppendRange(out, url.host.data(),
                                                 url.host.size()) ||
                    !httpDetail::httpAppendByte(out, ']')) {
                    return httpClientStatus::noMemory;
                }
            } else if (!httpDetail::httpAppendRange(out, url.host.data(),
                                                    url.host.size())) {
                return httpClientStatus::noMemory;
            }
            if (!url.isDefaultPort()) {
                if (!httpDetail::httpAppendByte(out, ':') ||
                    !httpDetail::httpAppendU16(out, url.port)) {
                    return httpClientStatus::noMemory;
                }
            }
            if (!httpDetail::httpAppend(out, "\r\n")) {
                return httpClientStatus::noMemory;
            }
        }
        const ftl::string* connectionHeader =
            httpDetail::httpFindHeader(merged, "Connection");
        if (connectionHeader != nullptr && connectionHeader->size() != 0u) {
            if (!httpDetail::httpAppend(out, "Connection: ") ||
                !httpDetail::httpAppendRange(out, connectionHeader->data(),
                                             connectionHeader->size()) ||
                !httpDetail::httpAppend(out, "\r\n")) {
                return httpClientStatus::noMemory;
            }
        } else {
            if (!httpDetail::httpAppend(
                    out, requestClose ? "Connection: close\r\n"
                                      : "Connection: keep-alive\r\n")) {
                return httpClientStatus::noMemory;
            }
        }
        const ftl::string* userAgentHeader =
            httpDetail::httpFindHeader(merged, "User-Agent");
        if (userAgentHeader != nullptr && userAgentHeader->size() != 0u) {
            if (!httpDetail::httpAppend(out, "User-Agent: ") ||
                !httpDetail::httpAppendRange(out, userAgentHeader->data(),
                                             userAgentHeader->size()) ||
                !httpDetail::httpAppend(out, "\r\n")) {
                return httpClientStatus::noMemory;
            }
        } else if (userAgent_.size() != 0u) {
            if (!httpDetail::httpAppend(out, "User-Agent: ") ||
                !httpDetail::httpAppendRange(out, userAgent_.data(),
                                             userAgent_.size()) ||
                !httpDetail::httpAppend(out, "\r\n")) {
                return httpClientStatus::noMemory;
            }
        }
        for (usize i = 0; i < merged.size(); ++i) {
            const httpHeader& item = merged[i];
            if (httpDetail::httpHeaderNameEquals(item.name, "Host") ||
                httpDetail::httpHeaderNameEquals(item.name, "Connection") ||
                httpDetail::httpHeaderNameEquals(item.name, "User-Agent") ||
                httpDetail::httpHeaderNameEquals(item.name, "Content-Length") ||
                httpDetail::httpHeaderNameEquals(item.name,
                                                 "Transfer-Encoding")) {
                continue;
            }
            if (!httpDetail::httpAppendRange(out, item.name.data(),
                                             item.name.size()) ||
                !httpDetail::httpAppend(out, ": ") ||
                !httpDetail::httpAppendRange(out, item.value.data(),
                                             item.value.size()) ||
                !httpDetail::httpAppend(out, "\r\n")) {
                return httpClientStatus::noMemory;
            }
        }
        const bool methodAllowsBody =
            !httpDetail::httpEqualsIgnoreCase(method.c_str(), "GET") &&
            !httpDetail::httpEqualsIgnoreCase(method.c_str(), "HEAD") &&
            !httpDetail::httpEqualsIgnoreCase(method.c_str(), "DELETE");
        if (body.size() != 0u || methodAllowsBody) {
            if (!httpDetail::httpAppend(out, "Content-Length: ") ||
                !httpDetail::httpAppendSize(out, body.size()) ||
                !httpDetail::httpAppend(out, "\r\n")) {
                return httpClientStatus::noMemory;
            }
        }
        if (!httpDetail::httpAppend(out, "\r\n")) {
            return httpClientStatus::noMemory;
        }
        if (body.size() != 0u &&
            !httpDetail::httpAppendRange(out, body.data(), body.size())) {
            return httpClientStatus::noMemory;
        }
        return httpClientStatus::ok;
    }

    httpClientStatus fillRx() noexcept {
        if (rxOffset_ > 0u) {
            if (rxOffset_ >= rxBuffer_.size()) {
                rxBuffer_.clear();
                rxOffset_ = 0u;
            } else {
                const usize remaining = rxBuffer_.size() - rxOffset_;
                for (usize i = 0; i < remaining; ++i) {
                    rxBuffer_[i] = rxBuffer_[rxOffset_ + i];
                }
                if (!rxBuffer_.resize(remaining)) {
                    return httpClientStatus::noMemory;
                }
                rxOffset_ = 0u;
            }
        }
        u8 chunk[4096] = {};
        usize receivedBytes = 0;
        if (connectionTls_) {
            const i32 got = tlsStream_.read(chunk, sizeof(chunk), readTimeout_);
            if (got < 0) {
                if (tlsStream_.timedOut() ||
                    tlsStream_.error() == tlsError::timeout) {
                    return httpClientStatus::timeout;
                }
                if (tlsStream_.error() == tlsError::closed) {
                    return httpClientStatus::closed;
                }
                return httpClientStatus::recvFailed;
            }
            if (got == 0) {
                return httpClientStatus::closed;
            }
            receivedBytes = static_cast<usize>(got);
        } else {
            ftl::net::SocketIoResult received =
                stream_.RecvSome(chunk, sizeof(chunk), readTimeout_);
            if (!received.Ok()) {
                if (received.Error == ftl::net::SocketError::Timeout ||
                    received.Error == ftl::net::SocketError::WouldBlock) {
                    return httpClientStatus::timeout;
                }
                if (received.Error == ftl::net::SocketError::Closed) {
                    return httpClientStatus::closed;
                }
                return httpClientStatus::recvFailed;
            }
            if (received.Bytes == 0u) {
                return httpClientStatus::closed;
            }
            receivedBytes = received.Bytes;
        }
        const usize oldSize = rxBuffer_.size();
        if (!rxBuffer_.reserve(oldSize + receivedBytes)) {
            return httpClientStatus::noMemory;
        }
        for (usize i = 0; i < receivedBytes; ++i) {
            if (!rxBuffer_.push_back(chunk[i])) {
                return httpClientStatus::noMemory;
            }
        }
        return httpClientStatus::ok;
    }

    httpClientStatus readLine(ftl::string* line, usize maxLength) noexcept {
        if (line == nullptr) {
            return httpClientStatus::invalidArgument;
        }
        line->clear();
        for (;;) {
            for (usize i = rxOffset_; i + 1u < rxBuffer_.size(); ++i) {
                if (rxBuffer_[i] == '\r' && rxBuffer_[i + 1u] == '\n') {
                    const usize length = i - rxOffset_;
                    if (length > maxLength) {
                        return httpClientStatus::tooLarge;
                    }
                    if (length != 0u &&
                        !line->append(
                            reinterpret_cast<const char*>(
                                rxBuffer_.data() + rxOffset_),
                            length)) {
                        return httpClientStatus::noMemory;
                    }
                    rxOffset_ = i + 2u;
                    if (rxOffset_ >= rxBuffer_.size()) {
                        rxBuffer_.clear();
                        rxOffset_ = 0u;
                    }
                    return httpClientStatus::ok;
                }
            }
            const usize available = rxBuffer_.size() - rxOffset_;
            if (available > maxLength + 2u) {
                return httpClientStatus::tooLarge;
            }
            const httpClientStatus filled = fillRx();
            if (filled == httpClientStatus::closed) {
                return httpClientStatus::closed;
            }
            if (filled != httpClientStatus::ok) {
                return filled;
            }
        }
    }

    httpClientStatus readBytes(ftl::string* body, usize count) noexcept {
        if (body == nullptr) {
            return httpClientStatus::invalidArgument;
        }
        usize remaining = count;
        while (remaining > 0u) {
            const usize available = rxBuffer_.size() - rxOffset_;
            if (available == 0u) {
                const httpClientStatus filled = fillRx();
                if (filled != httpClientStatus::ok) {
                    return filled == httpClientStatus::closed
                               ? httpClientStatus::closed
                               : filled;
                }
                continue;
            }
            const usize take = available < remaining ? available : remaining;
            if (!body->append(
                    reinterpret_cast<const char*>(rxBuffer_.data() +
                                                 rxOffset_),
                    take)) {
                return httpClientStatus::noMemory;
            }
            rxOffset_ += take;
            remaining -= take;
            if (rxOffset_ >= rxBuffer_.size()) {
                rxBuffer_.clear();
                rxOffset_ = 0u;
            }
        }
        return httpClientStatus::ok;
    }

    httpClientStatus readToEof(ftl::string* body) noexcept {
        for (;;) {
            const usize available = rxBuffer_.size() - rxOffset_;
            if (available != 0u) {
                if (body->size() + available > maxBodySize_) {
                    return httpClientStatus::tooLarge;
                }
                if (!body->append(
                        reinterpret_cast<const char*>(rxBuffer_.data() +
                                                     rxOffset_),
                        available)) {
                    return httpClientStatus::noMemory;
                }
                rxOffset_ += available;
                if (rxOffset_ >= rxBuffer_.size()) {
                    rxBuffer_.clear();
                    rxOffset_ = 0u;
                }
            }
            const httpClientStatus filled = fillRx();
            if (filled == httpClientStatus::closed) {
                return httpClientStatus::ok;
            }
            if (filled != httpClientStatus::ok) {
                return filled;
            }
        }
    }

    httpClientStatus readChunked(ftl::string* body) noexcept {
        ftl::string line;
        for (;;) {
            httpClientStatus status = readLine(&line, kHttpMaxLineLength);
            if (status != httpClientStatus::ok) {
                return status;
            }
            usize chunkSize = 0;
            if (!httpDetail::httpParseChunkSize(line, &chunkSize, &status)) {
                return status;
            }
            if (chunkSize == 0u) {
                for (usize trailers = 0; trailers < 64u; ++trailers) {
                    status = readLine(&line, kHttpMaxLineLength);
                    if (status != httpClientStatus::ok) {
                        return status;
                    }
                    if (line.size() == 0u) {
                        return httpClientStatus::ok;
                    }
                }
                return httpClientStatus::malformedResponse;
            }
            if (chunkSize > maxBodySize_ ||
                body->size() > maxBodySize_ - chunkSize) {
                return httpClientStatus::tooLarge;
            }
            status = readBytes(body, chunkSize);
            if (status != httpClientStatus::ok) {
                return status;
            }
            status = readLine(&line, kHttpMaxLineLength);
            if (status != httpClientStatus::ok) {
                return status;
            }
            if (line.size() != 0u) {
                return httpClientStatus::malformedResponse;
            }
        }
    }

    void readResponse(const ftl::string& method, bool requestClose,
                      httpClientResponse* out) noexcept {
        if (out == nullptr) {
            return;
        }
        ftl::string line;
        u16 finalStatus = 0;
        ftl::string finalReason;
        bool isHttp11 = true;
        for (usize interim = 0;; ++interim) {
            httpClientStatus status = readLine(&line, kHttpMaxLineLength);
            if (status != httpClientStatus::ok) {
                out->error = status;
                closeConnection();
                return;
            }
            if (line.size() == 0u) {
                if (interim == 0u) {
                    out->error = httpClientStatus::malformedResponse;
                    closeConnection();
                    return;
                }
                continue;
            }
            if (line.size() < 12u ||
                line.data()[0] != 'H' || line.data()[1] != 'T' || line.data()[2] != 'T' ||
                line.data()[3] != 'P' || line.data()[4] != '/' || line.data()[5] != '1' ||
                line.data()[6] != '.' || (line.data()[7] != '0' && line.data()[7] != '1') ||
                line.data()[8] != ' ') {
                out->error = httpClientStatus::malformedResponse;
                closeConnection();
                return;
            }
            const char digit0 = line.data()[9];
            const char digit1 = line.data()[10];
            const char digit2 = line.data()[11];
            if (digit0 < '0' || digit0 > '9' || digit1 < '0' || digit1 > '9' ||
                digit2 < '0' || digit2 > '9') {
                out->error = httpClientStatus::malformedResponse;
                closeConnection();
                return;
            }
            const u16 code = static_cast<u16>(
                (static_cast<u16>(digit0 - '0') * 100u) +
                (static_cast<u16>(digit1 - '0') * 10u) +
                static_cast<u16>(digit2 - '0'));
            if (code < 100u || code > 599u) {
                out->error = httpClientStatus::malformedResponse;
                closeConnection();
                return;
            }
            if (line.size() > 12u && line.data()[12] != ' ') {
                out->error = httpClientStatus::malformedResponse;
                closeConnection();
                return;
            }
            if (code >= 100u && code < 200u) {
                if (code == 101u) {
                    out->error = httpClientStatus::notSupported;
                    closeConnection();
                    return;
                }
                if (interim >= kHttpMaxInterimResponses) {
                    out->error = httpClientStatus::malformedResponse;
                    closeConnection();
                    return;
                }
                for (;;) {
                    status = readLine(&line, kHttpMaxLineLength);
                    if (status != httpClientStatus::ok) {
                        out->error = status;
                        closeConnection();
                        return;
                    }
                    if (line.size() == 0u) {
                        break;
                    }
                }
                continue;
            }
            finalStatus = code;
            isHttp11 = line.data()[7] == '1';
            finalReason.clear();
            if (line.size() > 13u) {
                if (!finalReason.append(line.data() + 13u,
                                        line.size() - 13u)) {
                    out->error = httpClientStatus::noMemory;
                    closeConnection();
                    return;
                }
            }
            break;
        }
        ftl::vector<httpHeader> headers;
        for (;;) {
            const httpClientStatus status =
                readLine(&line, kHttpMaxLineLength);
            if (status != httpClientStatus::ok) {
                out->error = status;
                closeConnection();
                return;
            }
            if (line.size() == 0u) {
                break;
            }
            if (headers.size() >= kHttpMaxHeaderCount) {
                out->error = httpClientStatus::tooLarge;
                closeConnection();
                return;
            }
            httpHeader header;
            httpClientStatus parseStatus = httpClientStatus::ok;
            if (!httpDetail::httpParseHeaderLine(line, &header,
                                                 &parseStatus)) {
                out->error = parseStatus;
                closeConnection();
                return;
            }
            if (!headers.push_back(ftl::Move(header))) {
                out->error = httpClientStatus::noMemory;
                closeConnection();
                return;
            }
        }
        out->status = finalStatus;
        out->reason = ftl::Move(finalReason);
        out->headers_ = ftl::Move(headers);

        bool closeAfter = requestClose;
        const ftl::string* connectionHeader =
            httpDetail::httpFindHeader(out->headers_, "Connection");
        if (connectionHeader != nullptr) {
            if (httpDetail::httpHeaderHasToken(connectionHeader->c_str(),
                                               "close")) {
                closeAfter = true;
            } else if (httpDetail::httpHeaderHasToken(
                           connectionHeader->c_str(), "keep-alive")) {
                closeAfter = !isHttp11 ? false : closeAfter;
            }
        }
        if (!isHttp11 && (connectionHeader == nullptr ||
                          !httpDetail::httpHeaderHasToken(
                              connectionHeader->c_str(), "keep-alive"))) {
            closeAfter = true;
        }
        const bool noBody =
            httpDetail::httpEqualsIgnoreCase(method.c_str(), "HEAD") ||
            finalStatus == 204u || finalStatus == 304u ||
            (finalStatus >= 100u && finalStatus < 200u);
        const ftl::string* transferEncoding =
            httpDetail::httpFindHeader(out->headers_, "Transfer-Encoding");
        bool chunked = false;
        if (transferEncoding != nullptr && transferEncoding->size() != 0u) {
            if (!httpDetail::httpEqualsIgnoreCase(transferEncoding->c_str(),
                                                  "chunked")) {
                out->error = httpClientStatus::unsupportedTransferEncoding;
                closeConnection();
                return;
            }
            chunked = true;
        }
        bool hasContentLength = false;
        u64 contentLength = 0;
        bool contentLengthConflict = false;
        for (usize i = 0; i < out->headers_.size(); ++i) {
            if (!httpDetail::httpHeaderNameEquals(out->headers_[i].name,
                                                  "Content-Length")) {
                continue;
            }
            u64 parsedLength = 0;
            if (!httpDetail::httpParseContentLength(
                    out->headers_[i].value.data(),
                    out->headers_[i].value.size(), &parsedLength)) {
                if (noBody) {
                    continue;
                }
                out->error = httpClientStatus::malformedResponse;
                closeConnection();
                return;
            }
            if (hasContentLength && contentLength != parsedLength) {
                contentLengthConflict = true;
            }
            hasContentLength = true;
            contentLength = parsedLength;
        }
        if (contentLengthConflict && !noBody) {
            out->error = httpClientStatus::malformedResponse;
            closeConnection();
            return;
        }
        httpClientStatus bodyStatus = httpClientStatus::ok;
        if (noBody) {
            bodyStatus = httpClientStatus::ok;
        } else if (chunked) {
            bodyStatus = readChunked(&out->body_);
        } else if (hasContentLength) {
            if (contentLength > static_cast<u64>(maxBodySize_)) {
                bodyStatus = httpClientStatus::tooLarge;
            } else {
                bodyStatus = readBytes(
                    &out->body_, static_cast<usize>(contentLength));
            }
        } else {
            closeAfter = true;
            bodyStatus = readToEof(&out->body_);
        }
        if (bodyStatus != httpClientStatus::ok) {
            out->error = bodyStatus;
            closeConnection();
            return;
        }
        if (closeAfter) {
            closeConnection();
        }
    }

    ftl::string defaultHost_;
    u16 defaultPort_ = kHttpDefaultPort;
    i32 connectTimeout_ = 5000;
    i32 readTimeout_ = 5000;
    i32 writeTimeout_ = 5000;
    bool keepAlive_ = true;
    bool followRedirects_ = true;
    u32 maxRedirects_ = 5u;
    usize maxBodySize_ = kHttpDefaultMaxBody;
    ftl::string userAgent_ = "ftl-http-client/1.0";
    bool userAgentInvalid_ = false;
    ftl::vector<httpHeader> defaultHeaders_;
    dnsResolver resolver_;
    dnsResolver* resolverContext_ = nullptr;
    ftl::net::TcpStream stream_;
    tlsClientContext tlsContext_;
    tlsClientContext* tlsContextPtr_ = nullptr;
    tlsClientStream tlsStream_;
    bool connectionTls_ = false;
    bool connectionOpen_ = false;
    ftl::string connectionHost_;
    u16 connectionPort_ = 0u;
    bool connectionSecure_ = false;
    ftl::vector<u8> rxBuffer_;
    usize rxOffset_ = 0u;
};

} // namespace ftl::protocol
