#pragma once

// HTTP/1.1 request header parser, path normalization and ETag helpers.

#include "http_types.hpp"

namespace ftl::http::detail {

inline usize findHeaderEnd(const u8* data, usize length) noexcept {
    if (data == nullptr || length < 4) {
        return 0;
    }
    for (usize i = 0; i + 3 < length; ++i) {
        if (data[i] == '\r' && data[i + 1] == '\n' &&
            data[i + 2] == '\r' && data[i + 3] == '\n') {
            return i + 4;
        }
    }
    return 0;
}

inline bool findCrlf(const u8* data, usize start, usize end,
                     usize* outEnd) noexcept {
    if (outEnd == nullptr) {
        return false;
    }
    for (usize i = start; i + 1 < end; ++i) {
        if (data[i] == '\r' && data[i + 1] == '\n') {
            *outEnd = i;
            return true;
        }
    }
    return false;
}

inline bool mapMethod(const char* text, usize length, httpMethod* out) noexcept {
    if (out == nullptr) {
        return false;
    }
    if (equals(text, length, "GET", 3)) {
        *out = httpMethod::get;
        return true;
    }
    if (equals(text, length, "POST", 4)) {
        *out = httpMethod::post;
        return true;
    }
    if (equals(text, length, "PUT", 3)) {
        *out = httpMethod::put;
        return true;
    }
    if (equals(text, length, "PATCH", 5)) {
        *out = httpMethod::patch;
        return true;
    }
    if (equals(text, length, "DELETE", 6)) {
        *out = httpMethod::del;
        return true;
    }
    if (equals(text, length, "HEAD", 4)) {
        *out = httpMethod::head;
        return true;
    }
    if (equals(text, length, "OPTIONS", 7)) {
        *out = httpMethod::options;
        return true;
    }
    return false;
}

inline void parseConnectionTokens(const char* value, usize length,
                                  bool* closeFlag, bool* keepAliveFlag) noexcept {
    usize pos = 0;
    while (pos < length) {
        while (pos < length && (value[pos] == ' ' || value[pos] == '\t')) {
            ++pos;
        }
        if (pos >= length) {
            break;
        }
        usize start = pos;
        while (pos < length && value[pos] != ',') {
            ++pos;
        }
        usize end = pos;
        while (end > start && (value[end - 1] == ' ' || value[end - 1] == '\t')) {
            --end;
        }
        const usize tokenLength = end - start;
        if (equalsNoCase(value + start, tokenLength, "close", 5)) {
            if (closeFlag != nullptr) {
                *closeFlag = true;
            }
        } else if (equalsNoCase(value + start, tokenLength, "keep-alive", 10)) {
            if (keepAliveFlag != nullptr) {
                *keepAliveFlag = true;
            }
        }
        if (pos < length && value[pos] == ',') {
            ++pos;
        }
    }
}

// Returns 0 on success or an HTTP status code on failure.
inline u16 parseRequestHeader(const u8* block, usize length,
                              usize maxBodyBytes,
                              httpRequestState& state) noexcept {
    if (block == nullptr || length < 4) {
        return 400;
    }
    state.headerBlock = block;
    state.headerBlockLength = length;
    state.headerCount = 0;

    usize lineEnd = 0;
    if (!findCrlf(block, 0, length, &lineEnd)) {
        return 400;
    }
    // Request line: METHOD SP TARGET SP VERSION
    usize sp1 = lineEnd;
    usize sp2 = lineEnd;
    for (usize i = 0; i < lineEnd; ++i) {
        if (block[i] == ' ') {
            if (sp1 == lineEnd) {
                sp1 = i;
            } else if (sp2 == lineEnd) {
                sp2 = i;
            } else {
                return 400;
            }
        }
    }
    if (sp1 == lineEnd || sp2 == lineEnd || sp1 == 0 || sp2 <= sp1 + 1u ||
        sp2 + 1u >= lineEnd) {
        return 400;
    }
    const usize methodLength = sp1;
    const usize targetLength = sp2 - sp1 - 1u;
    const usize versionLength = lineEnd - sp2 - 1u;
    if (methodLength > 16 || targetLength == 0 ||
        targetLength > kMaxRequestTargetBytes) {
        return targetLength > kMaxRequestTargetBytes ? 414 : 400;
    }
    for (usize i = 0; i < methodLength; ++i) {
        if (!isTokenChar(static_cast<char>(block[i]))) {
            return 400;
        }
    }
    for (usize i = sp1 + 1u; i < sp2; ++i) {
        const unsigned char c = block[i];
        if (c <= 0x20 || c == 0x7f) {
            return 400;
        }
    }
    if (versionLength != 8) {
        return 400;
    }
    const char* version =
        reinterpret_cast<const char*>(block + sp2 + 1u);
    if (equals(version, 8, "HTTP/1.1", 8)) {
        state.version = httpVersion::http11;
    } else if (equals(version, 8, "HTTP/1.0", 8)) {
        state.version = httpVersion::http10;
    } else {
        return 400;
    }
    const char* methodText = reinterpret_cast<const char*>(block);
    httpMethod parsedMethod = httpMethod::unknown;
    if (!mapMethod(methodText, methodLength, &parsedMethod)) {
        state.method = httpMethod::unknown;
        return 405;
    }
    state.method = parsedMethod;

    const char* target = reinterpret_cast<const char*>(block + sp1 + 1u);
    ftl::mem::Copy(state.target, target, targetLength);
    state.target[targetLength] = '\0';
    state.targetLength = targetLength;

    usize effectiveLength = targetLength;
    for (usize i = 0; i < targetLength; ++i) {
        if (target[i] == '#') {
            effectiveLength = i;
            break;
        }
    }
    usize queryStart = effectiveLength;
    for (usize i = 0; i < effectiveLength; ++i) {
        if (target[i] == '?') {
            queryStart = i;
            break;
        }
    }
    const usize pathPartLength = queryStart;
    if (pathPartLength == 0 || target[0] != '/') {
        return 400;
    }
    usize decodedLength = 0;
    for (usize i = 0; i < pathPartLength; ++i) {
        const unsigned char c = static_cast<unsigned char>(target[i]);
        if (c == '%') {
            if (i + 2u >= pathPartLength) {
                return 400;
            }
            const int high = hexValue(target[i + 1u]);
            const int low = hexValue(target[i + 2u]);
            if (high < 0 || low < 0) {
                return 400;
            }
            const int decoded = (high << 4) | low;
            if (decoded == 0 || decoded < 0x20 || decoded == 0x7f) {
                return 400;
            }
            state.path[decodedLength++] = static_cast<char>(decoded);
            i += 2u;
        } else {
            if (c <= 0x20 || c == 0x7f) {
                return 400;
            }
            state.path[decodedLength++] = static_cast<char>(c);
        }
        if (decodedLength >= kMaxPathBytes) {
            return 414;
        }
    }
    if (decodedLength == 0 || state.path[0] != '/') {
        return 400;
    }
    state.path[decodedLength] = '\0';
    state.pathLength = decodedLength;

    state.queryLength = 0;
    state.queryCount = 0;
    if (queryStart < effectiveLength) {
        const char* rawQuery = target + queryStart + 1u;
        const usize rawQueryLength = effectiveLength - queryStart - 1u;
        usize qLength = 0;
        for (usize i = 0; i < rawQueryLength; ++i) {
            const unsigned char c = static_cast<unsigned char>(rawQuery[i]);
            if (c == '%') {
                if (i + 2u >= rawQueryLength) {
                    return 400;
                }
                const int high = hexValue(rawQuery[i + 1u]);
                const int low = hexValue(rawQuery[i + 2u]);
                if (high < 0 || low < 0) {
                    return 400;
                }
                const int decoded = (high << 4) | low;
                if (decoded == 0) {
                    return 400;
                }
                state.query[qLength++] = static_cast<char>(decoded);
                i += 2u;
            } else if (c == '+') {
                state.query[qLength++] = ' ';
            } else {
                if (c == 0) {
                    return 400;
                }
                state.query[qLength++] = static_cast<char>(c);
            }
            if (qLength >= kMaxPathBytes) {
                return 414;
            }
        }
        state.query[qLength] = '\0';
        state.queryLength = qLength;
        usize pos = 0;
        while (pos < qLength && state.queryCount < kMaxQueryPairs) {
            usize pairEnd = pos;
            while (pairEnd < qLength && state.query[pairEnd] != '&') {
                ++pairEnd;
            }
            if (pairEnd > pos) {
                usize equalsPos = pairEnd;
                for (usize i = pos; i < pairEnd; ++i) {
                    if (state.query[i] == '=') {
                        equalsPos = i;
                        break;
                    }
                }
                const usize nameLength =
                    equalsPos - pos;
                if (nameLength != 0) {
                    httpRequestState::queryEntry& entry =
                        state.queryEntries[state.queryCount++];
                    entry.nameOffset = static_cast<u16>(pos);
                    entry.nameLength = static_cast<u16>(nameLength);
                    if (equalsPos < pairEnd) {
                        entry.valueOffset = static_cast<u16>(equalsPos + 1u);
                        entry.valueLength =
                            static_cast<u16>(pairEnd - equalsPos - 1u);
                    } else {
                        entry.valueOffset = static_cast<u16>(pairEnd);
                        entry.valueLength = 0;
                    }
                }
            }
            pos = pairEnd + 1u;
        }
    }

    state.contentLength = 0;
    state.expectContinue = false;
    state.keepAlive = true;
    bool contentLengthSeen = false;
    bool connectionClose = false;
    bool connectionKeep = false;
    bool headersDone = false;
    usize pos = lineEnd + 2u;
    while (pos < length) {
        usize headerLineEnd = 0;
        if (!findCrlf(block, pos, length, &headerLineEnd)) {
            return 400;
        }
        const usize lineLength = headerLineEnd - pos;
        if (lineLength == 0) {
            headersDone = true;
            pos = headerLineEnd + 2u;
            break;
        }
        if (block[pos] == ' ' || block[pos] == '\t') {
            return 400;
        }
        usize colon = pos;
        while (colon < headerLineEnd && block[colon] != ':') {
            ++colon;
        }
        if (colon == pos || colon >= headerLineEnd) {
            return 400;
        }
        const usize nameLength = colon - pos;
        if (nameLength > 64) {
            return 431;
        }
        for (usize i = pos; i < colon; ++i) {
            if (!isTokenChar(static_cast<char>(block[i]))) {
                return 400;
            }
        }
        usize valueBegin = colon + 1u;
        while (valueBegin < headerLineEnd &&
               (block[valueBegin] == ' ' || block[valueBegin] == '\t')) {
            ++valueBegin;
        }
        usize valueEnd = headerLineEnd;
        while (valueEnd > valueBegin &&
               (block[valueEnd - 1u] == ' ' || block[valueEnd - 1u] == '\t')) {
            --valueEnd;
        }
        for (usize i = valueBegin; i < valueEnd; ++i) {
            const unsigned char c = block[i];
            if ((c < 0x20 && c != '\t') || c == 0x7f) {
                return 400;
            }
        }
        if (state.headerCount >= kMaxHeaderEntries) {
            return 431;
        }
        httpRequestState::headerEntry& entry =
            state.headers[state.headerCount++];
        entry.nameOffset = static_cast<u32>(pos);
        entry.nameLength = static_cast<u32>(nameLength);
        entry.valueOffset = static_cast<u32>(valueBegin);
        entry.valueLength = static_cast<u32>(valueEnd - valueBegin);

        const char* name = reinterpret_cast<const char*>(block + pos);
        const char* value = reinterpret_cast<const char*>(block + valueBegin);
        const usize valueLength = valueEnd - valueBegin;
        if (equalsNoCase(name, nameLength, "content-length", 14)) {
            u64 parsed = 0;
            if (!parseUnsigned(value, valueLength, &parsed)) {
                return 400;
            }
            if (contentLengthSeen && parsed != state.contentLength) {
                return 400;
            }
            contentLengthSeen = true;
            state.contentLength = parsed;
            if (parsed > static_cast<u64>(maxBodyBytes)) {
                return 413;
            }
        } else if (equalsNoCase(name, nameLength, "transfer-encoding", 17)) {
            // No request transfer coding is supported yet (chunked included).
            // Reject every Transfer-Encoding instead of treating it as an
            // absent body: accepting "identity" would desynchronize framing
            // on a keep-alive connection. Caller closes the connection.
            if (valueLength == 0) {
                return 400;
            }
            return 501;
        } else if (equalsNoCase(name, nameLength, "connection", 10)) {
            parseConnectionTokens(value, valueLength, &connectionClose,
                                  &connectionKeep);
        } else if (equalsNoCase(name, nameLength, "expect", 6)) {
            if (equalsNoCase(value, valueLength, "100-continue", 12)) {
                state.expectContinue = true;
            }
        }
        pos = headerLineEnd + 2u;
    }
    if (!headersDone || pos != length) {
        return 400;
    }
    if (state.version == httpVersion::http11) {
        state.keepAlive = !connectionClose;
    } else {
        state.keepAlive = connectionKeep && !connectionClose;
    }
    if (connectionClose) {
        state.keepAlive = false;
    }
    return 0;
}

enum class httpPathResult : u8 {
    ok = 0,
    forbidden = 1,
    bad = 2
};

inline httpPathResult staticPathNormalize(const char* relative, usize length,
                                          const char* index, char* out,
                                          usize capacity) noexcept {
    if (out == nullptr || capacity < 2) {
        return httpPathResult::bad;
    }
    if (relative == nullptr) {
        length = 0;
    }
    const bool endsWithSlash = length != 0 && relative[length - 1u] == '/';
    usize outLength = 0;
    bool sawSegment = false;
    usize pos = 0;
    while (pos < length) {
        while (pos < length && relative[pos] == '/') {
            ++pos;
        }
        if (pos >= length) {
            break;
        }
        const usize start = pos;
        while (pos < length && relative[pos] != '/') {
            const unsigned char c = static_cast<unsigned char>(relative[pos]);
            if (c == '\\' || c == 0 || c < 0x20 || c == 0x7f) {
                return httpPathResult::forbidden;
            }
            ++pos;
        }
        const usize segmentLength = pos - start;
        if (segmentLength == 1 && relative[start] == '.') {
            continue;
        }
        if (segmentLength == 2 && relative[start] == '.' &&
            relative[start + 1u] == '.') {
            return httpPathResult::forbidden;
        }
        if (outLength + (sawSegment ? 1u : 0u) + segmentLength >= capacity) {
            return httpPathResult::bad;
        }
        if (sawSegment) {
            out[outLength++] = '/';
        }
        ftl::mem::Copy(out + outLength, relative + start, segmentLength);
        outLength += segmentLength;
        sawSegment = true;
    }
    if (!sawSegment || endsWithSlash) {
        if (index == nullptr || index[0] == '\0') {
            return httpPathResult::bad;
        }
        const usize indexLength = ftl::cstr::Len(index);
        usize indexPos = 0;
        while (indexPos < indexLength) {
            while (indexPos < indexLength && index[indexPos] == '/') {
                ++indexPos;
            }
            if (indexPos >= indexLength) {
                break;
            }
            const usize start = indexPos;
            while (indexPos < indexLength && index[indexPos] != '/') {
                const unsigned char c =
                    static_cast<unsigned char>(index[indexPos]);
                if (c == '\\' || c == 0 || c < 0x20 || c == 0x7f) {
                    return httpPathResult::forbidden;
                }
                ++indexPos;
            }
            const usize segmentLength = indexPos - start;
            if (segmentLength == 1 && index[start] == '.') {
                continue;
            }
            if (segmentLength == 2 && index[start] == '.' &&
                index[start + 1u] == '.') {
                return httpPathResult::forbidden;
            }
            if (outLength + (sawSegment ? 1u : 0u) + segmentLength >= capacity) {
                return httpPathResult::bad;
            }
            if (sawSegment) {
                out[outLength++] = '/';
            }
            ftl::mem::Copy(out + outLength, index + start, segmentLength);
            outLength += segmentLength;
            sawSegment = true;
        }
        if (!sawSegment) {
            return httpPathResult::bad;
        }
    }
    out[outLength] = '\0';
    return httpPathResult::ok;
}

inline bool joinPath(const char* root, const char* relative, char* out,
                     usize capacity) noexcept {
    if (out == nullptr || relative == nullptr || capacity == 0) {
        return false;
    }
    if (root == nullptr || root[0] == '\0') {
        root = ".";
    }
    const usize rootLength = ftl::cstr::Len(root);
    const usize relativeLength = ftl::cstr::Len(relative);
    const bool rootHasSlash = rootLength != 0 && root[rootLength - 1u] == '/';
    const usize needed = rootLength + (rootHasSlash ? 0u : 1u) + relativeLength + 1u;
    if (needed > capacity) {
        return false;
    }
    ftl::mem::Copy(out, root, rootLength);
    usize pos = rootLength;
    if (!rootHasSlash) {
        out[pos++] = '/';
    }
    ftl::mem::Copy(out + pos, relative, relativeLength);
    pos += relativeLength;
    out[pos] = '\0';
    return true;
}

inline void appendHex16(ftl::fmt::TextBuilder& builder, u64 value) noexcept {
    const char digits[] = "0123456789abcdef";
    char text[16];
    for (int i = 15; i >= 0; --i) {
        text[i] = digits[static_cast<usize>(value & 0x0Full)];
        value >>= 4;
    }
    builder.Append(text, sizeof(text));
}

inline bool etagMatches(const char* headerValue, usize headerLength,
                        const char* etag) noexcept {
    if (headerValue == nullptr || headerLength == 0 || etag == nullptr) {
        return false;
    }
    const usize etagLength = ftl::cstr::Len(etag);
    usize pos = 0;
    while (pos < headerLength) {
        usize end = pos;
        while (end < headerLength && headerValue[end] != ',') {
            ++end;
        }
        usize tokenStart = pos;
        usize tokenEnd = end;
        while (tokenStart < tokenEnd &&
               (headerValue[tokenStart] == ' ' || headerValue[tokenStart] == '\t')) {
            ++tokenStart;
        }
        while (tokenEnd > tokenStart &&
               (headerValue[tokenEnd - 1u] == ' ' ||
                headerValue[tokenEnd - 1u] == '\t')) {
            --tokenEnd;
        }
        if (tokenEnd - tokenStart == 1 && headerValue[tokenStart] == '*') {
            return true;
        }
        if (tokenEnd - tokenStart >= 2 && headerValue[tokenStart] == 'W' &&
            headerValue[tokenStart + 1u] == '/') {
            tokenStart += 2u;
        }
        if (equals(headerValue + tokenStart, tokenEnd - tokenStart, etag,
                   etagLength)) {
            return true;
        }
        if (end >= headerLength) {
            break;
        }
        pos = end + 1u;
    }
    return false;
}

struct allowMethodEntry {
    httpMethod method;
    const char* name;
};

inline constexpr allowMethodEntry allowMethodEntries[] = {
    {httpMethod::get, "GET"},
    {httpMethod::head, "HEAD"},
    {httpMethod::post, "POST"},
    {httpMethod::put, "PUT"},
    {httpMethod::patch, "PATCH"},
    {httpMethod::del, "DELETE"},
    {httpMethod::options, "OPTIONS"},
};

inline void appendAllowMethods(u32 mask, char* out, usize capacity) noexcept {
    if (out == nullptr || capacity == 0) {
        return;
    }
    ftl::fmt::TextBuilder builder(out, capacity);
    bool first = true;
    for (const allowMethodEntry& item : allowMethodEntries) {
        if ((mask & methodBit(item.method)) == 0) {
            continue;
        }
        if (!first) {
            builder.Append(", ");
        }
        builder.Append(item.name);
        first = false;
    }
    if (first) {
        builder.Append("GET, HEAD, OPTIONS");
    }
}

} // namespace ftl::http::detail
