#pragma once

// Core HTTP/1.1 value types and configuration for the FTL HTTP server.

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wconversion"
#endif
#include "../types.hpp"
#include "../memory.hpp"
#include "../cstr.hpp"
#include "../fmt.hpp"
#include "../atomic.hpp"
#include "../mt.hpp"
#include "../core/containers.hpp"
#include "../core/network.hpp"
#include "../time.hpp"
#include "../filesystem.hpp"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace ftl::http {

inline constexpr usize kMaxRequestTargetBytes = 1024;
inline constexpr usize kMaxPathBytes = 1024;
inline constexpr usize kMaxParams = 12;
inline constexpr usize kMaxQueryPairs = 24;
inline constexpr usize kMaxHeaderEntries = 48;
inline constexpr usize kMaxResponseHeaders = 24;
inline constexpr usize kMaxResponseHeaderName = 47;
inline constexpr usize kMaxResponseHeaderValue = 191;

class httpRequest;
class httpResponse;
struct httpNext;

using routeHandler = void (*)(httpRequest& request, httpResponse& response,
                              void* context) noexcept;
using middlewareFn = void (*)(httpRequest& request, httpResponse& response,
                              void* context, httpNext& next) noexcept;
using httpStepFn = void (*)(void* state);

struct httpNext {
    httpStepFn step = nullptr;
    void* state = nullptr;
    bool called = false;

    httpNext() noexcept = default;
    httpNext(httpStepFn stepFunction, void* stepState) noexcept
        : step(stepFunction), state(stepState), called(false) {}

    void next() noexcept {
        if (called || step == nullptr) {
            return;
        }
        called = true;
        step(state);
    }
    [[nodiscard]] bool wasCalled() const noexcept { return called; }
};

struct middleware {
    middlewareFn function = nullptr;
    void* context = nullptr;

    middleware() noexcept = default;
    middleware(middlewareFn fn, void* userContext = nullptr) noexcept
        : function(fn), context(userContext) {}
    middleware& setContext(void* userContext) noexcept {
        context = userContext;
        return *this;
    }
    [[nodiscard]] bool valid() const noexcept { return function != nullptr; }
};

enum class httpMethod : u8 {
    get = 0,
    post = 1,
    put = 2,
    patch = 3,
    del = 4,
    head = 5,
    options = 6,
    unknown = 7
};

enum class httpVersion : u8 {
    http10 = 0,
    http11 = 1
};

enum class httpStatus : u16 {
    ok = 200,
    created = 201,
    accepted = 202,
    noContent = 204,
    partialContent = 206,
    movedPermanently = 301,
    found = 302,
    seeOther = 303,
    notModified = 304,
    temporaryRedirect = 307,
    permanentRedirect = 308,
    badRequest = 400,
    unauthorized = 401,
    forbidden = 403,
    notFound = 404,
    methodNotAllowed = 405,
    requestTimeout = 408,
    conflict = 409,
    payloadTooLarge = 413,
    uriTooLong = 414,
    headersTooLarge = 431,
    internalServerError = 500,
    notImplemented = 501,
    badGateway = 502,
    serviceUnavailable = 503,
    gatewayTimeout = 504
};

inline constexpr u16 httpStatusCode(httpStatus status) noexcept {
    return static_cast<u16>(status);
}

inline constexpr const char* httpMethodName(httpMethod method) noexcept {
    switch (method) {
        case httpMethod::get: return "GET";
        case httpMethod::post: return "POST";
        case httpMethod::put: return "PUT";
        case httpMethod::patch: return "PATCH";
        case httpMethod::del: return "DELETE";
        case httpMethod::head: return "HEAD";
        case httpMethod::options: return "OPTIONS";
        default: return "UNKNOWN";
    }
}

inline constexpr const char* reasonPhrase(u16 code) noexcept {
    switch (code) {
        case 200: return "OK";
        case 201: return "Created";
        case 202: return "Accepted";
        case 204: return "No Content";
        case 206: return "Partial Content";
        case 300: return "Multiple Choices";
        case 301: return "Moved Permanently";
        case 302: return "Found";
        case 303: return "See Other";
        case 304: return "Not Modified";
        case 307: return "Temporary Redirect";
        case 308: return "Permanent Redirect";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 408: return "Request Timeout";
        case 409: return "Conflict";
        case 411: return "Length Required";
        case 413: return "Payload Too Large";
        case 414: return "URI Too Long";
        case 415: return "Unsupported Media Type";
        case 429: return "Too Many Requests";
        case 431: return "Request Header Fields Too Large";
        case 500: return "Internal Server Error";
        case 501: return "Not Implemented";
        case 502: return "Bad Gateway";
        case 503: return "Service Unavailable";
        case 504: return "Gateway Timeout";
        case 507: return "Insufficient Storage";
        default: return "Unknown";
    }
}

struct stringRef {
    const char* data = nullptr;
    usize length = 0;

    constexpr stringRef() noexcept = default;
    constexpr stringRef(const char* text, usize size) noexcept
        : data(text), length(size) {}
    constexpr stringRef(const char* text) noexcept
        : data(text), length(0) {
        if (text != nullptr) {
            while (text[length] != '\0') {
                ++length;
            }
        }
    }

    [[nodiscard]] constexpr usize size() const noexcept { return length; }
    [[nodiscard]] constexpr bool empty() const noexcept {
        return length == 0 || data == nullptr;
    }
    [[nodiscard]] constexpr const char* c_str() const noexcept {
        return data != nullptr ? data : "";
    }
    [[nodiscard]] constexpr char operator[](usize index) const noexcept {
        return data != nullptr ? data[index] : '\0';
    }
    [[nodiscard]] constexpr explicit operator bool() const noexcept {
        return !empty();
    }
    [[nodiscard]] constexpr bool operator==(stringRef other) const noexcept {
        if (length != other.length) {
            return false;
        }
        for (usize i = 0; i < length; ++i) {
            if (data[i] != other.data[i]) {
                return false;
            }
        }
        return true;
    }
    [[nodiscard]] constexpr bool operator!=(stringRef other) const noexcept {
        return !(*this == other);
    }
    [[nodiscard]] constexpr bool equals(const char* text) const noexcept {
        if (text == nullptr) {
            return empty();
        }
        usize i = 0;
        while (i < length && text[i] != '\0') {
            if (data[i] != text[i]) {
                return false;
            }
            ++i;
        }
        return i == length && text[i] == '\0';
    }
    [[nodiscard]] constexpr bool equalsIgnoreCase(const char* text) const noexcept {
        return equalsIgnoreCase(stringRef(text));
    }
    [[nodiscard]] constexpr bool equalsIgnoreCase(stringRef other) const noexcept {
        if (length != other.length) {
            return false;
        }
        for (usize i = 0; i < length; ++i) {
            if (lowerAscii(data[i]) != lowerAscii(other.data[i])) {
                return false;
            }
        }
        return true;
    }
    [[nodiscard]] constexpr bool startsWith(stringRef prefix) const noexcept {
        if (prefix.length > length) {
            return false;
        }
        for (usize i = 0; i < prefix.length; ++i) {
            if (data[i] != prefix.data[i]) {
                return false;
            }
        }
        return true;
    }

private:
    static constexpr char lowerAscii(char value) noexcept {
        return (value >= 'A' && value <= 'Z')
                   ? static_cast<char>(value - 'A' + 'a')
                   : value;
    }
};

struct headerField {
    char name[48] = {};
    u16 nameLength = 0;
    char value[192] = {};
    u16 valueLength = 0;

    [[nodiscard]] stringRef nameView() const noexcept {
        return stringRef(name, nameLength);
    }
    [[nodiscard]] stringRef valueView() const noexcept {
        return stringRef(value, valueLength);
    }
};

struct httpServerOptions {
    ftl::string host{"127.0.0.1"};
    u16 port = 8080;
    u32 workers = 1;
    int backlog = 1024;
    usize maxConnections = 256;
    usize bufferBlockSize = 0;
    usize bufferBlocks = 0;
    usize maxOutputBytes = 0;
    usize maxHeaderBytes = 8192;
    usize maxBodyBytes = 256u * 1024u;
    usize maxStaticFileBytes = 4u * 1024u * 1024u;
    bool keepAlive = true;
    u32 keepAliveMaxRequests = 0;
    u64 headerTimeoutMs = 5000;
    u64 bodyTimeoutMs = 15000;
    u64 idleTimeoutMs = 30000;
    u64 processingTimeoutMs = 30000;
    u64 writeTimeoutMs = 10000;
    u64 slowlorisTimeoutMs = 0;
    bool tcpNoDelay = true;
    bool reusePort = true;
    void* context = nullptr;
    ftl::string fileRoot{"."};
    u64 maxFileBytes = 64u * 1024u * 1024u;
    bool etag = true;
};

class httpServerSettings {
public:
    httpServerSettings() = delete;
    explicit httpServerSettings(httpServerOptions& options,
                                ftl::mt::mutex* mutex = nullptr,
                                const ftl::atomic<u32>* running = nullptr) noexcept
        : options_(&options), mutex_(mutex), running_(running) {}
    httpServerSettings(const httpServerSettings&) = delete;
    httpServerSettings& operator=(const httpServerSettings&) = delete;

    httpServerSettings& host(const char* value) noexcept {
        if (value != nullptr) {
            (void)write([&]() noexcept { options_->host = value; });
        }
        return *this;
    }
    httpServerSettings& host(const ftl::string& value) noexcept {
        (void)write([&]() noexcept { options_->host = value; });
        return *this;
    }
    httpServerSettings& bind(const char* value) noexcept {
        return host(value);
    }
    httpServerSettings& port(u16 value) noexcept {
        (void)write([&]() noexcept { options_->port = value; });
        return *this;
    }
    httpServerSettings& workers(u32 value) noexcept {
        (void)write([&]() noexcept { options_->workers = value; });
        return *this;
    }
    httpServerSettings& backlog(int value) noexcept {
        (void)write([&]() noexcept { options_->backlog = value; });
        return *this;
    }
    httpServerSettings& maxConnections(usize value) noexcept {
        (void)write([&]() noexcept { options_->maxConnections = value; });
        return *this;
    }
    httpServerSettings& bufferBlockSize(usize value) noexcept {
        (void)write([&]() noexcept { options_->bufferBlockSize = value; });
        return *this;
    }
    httpServerSettings& bufferBlocks(usize value) noexcept {
        (void)write([&]() noexcept { options_->bufferBlocks = value; });
        return *this;
    }
    httpServerSettings& maxOutputBytes(usize value) noexcept {
        (void)write([&]() noexcept { options_->maxOutputBytes = value; });
        return *this;
    }
    httpServerSettings& maxHeaderBytes(usize value) noexcept {
        (void)write([&]() noexcept { options_->maxHeaderBytes = value; });
        return *this;
    }
    httpServerSettings& maxBodyBytes(usize value) noexcept {
        (void)write([&]() noexcept { options_->maxBodyBytes = value; });
        return *this;
    }
    httpServerSettings& maxStaticFileBytes(usize value) noexcept {
        (void)write([&]() noexcept { options_->maxStaticFileBytes = value; });
        return *this;
    }
    httpServerSettings& maxInlineFileBytes(usize value) noexcept {
        return maxStaticFileBytes(value);
    }
    httpServerSettings& keepAlive(bool value) noexcept {
        (void)write([&]() noexcept { options_->keepAlive = value; });
        return *this;
    }
    httpServerSettings& keepAliveMaxRequests(u32 value) noexcept {
        (void)write([&]() noexcept { options_->keepAliveMaxRequests = value; });
        return *this;
    }
    httpServerSettings& headerTimeoutMs(u64 value) noexcept {
        (void)write([&]() noexcept { options_->headerTimeoutMs = value; });
        return *this;
    }
    httpServerSettings& bodyTimeoutMs(u64 value) noexcept {
        (void)write([&]() noexcept { options_->bodyTimeoutMs = value; });
        return *this;
    }
    httpServerSettings& idleTimeoutMs(u64 value) noexcept {
        (void)write([&]() noexcept { options_->idleTimeoutMs = value; });
        return *this;
    }
    httpServerSettings& processingTimeoutMs(u64 value) noexcept {
        (void)write([&]() noexcept { options_->processingTimeoutMs = value; });
        return *this;
    }
    httpServerSettings& writeTimeoutMs(u64 value) noexcept {
        (void)write([&]() noexcept { options_->writeTimeoutMs = value; });
        return *this;
    }
    httpServerSettings& slowlorisTimeoutMs(u64 value) noexcept {
        (void)write([&]() noexcept { options_->slowlorisTimeoutMs = value; });
        return *this;
    }
    httpServerSettings& tcpNoDelay(bool value) noexcept {
        (void)write([&]() noexcept { options_->tcpNoDelay = value; });
        return *this;
    }
    httpServerSettings& reusePort(bool value) noexcept {
        (void)write([&]() noexcept { options_->reusePort = value; });
        return *this;
    }
    httpServerSettings& context(void* value) noexcept {
        (void)write([&]() noexcept { options_->context = value; });
        return *this;
    }
    httpServerSettings& fileRoot(const char* value) noexcept {
        if (value != nullptr) {
            (void)write([&]() noexcept { options_->fileRoot = value; });
        }
        return *this;
    }
    httpServerSettings& maxFileBytes(u64 value) noexcept {
        (void)write([&]() noexcept { options_->maxFileBytes = value; });
        return *this;
    }
    httpServerSettings& etag(bool value) noexcept {
        (void)write([&]() noexcept { options_->etag = value; });
        return *this;
    }
    [[nodiscard]] const httpServerOptions& value() const noexcept {
        return *options_;
    }

private:
    template <typename Fn>
    bool write(Fn&& fn) noexcept {
        if (mutex_ == nullptr) {
            fn();
            return true;
        }
        ftl::mt::lockGuard<ftl::mt::mutex> guard(*mutex_);
        if (running_ != nullptr &&
            running_->load(ftl::memoryOrder::acquire) != 0) {
            return false;
        }
        fn();
        return true;
    }

    httpServerOptions* options_;
    ftl::mt::mutex* mutex_;
    const ftl::atomic<u32>* running_;
};

struct httpStaticOptions {
    ftl::string index{"index.html"};
    ftl::string cacheControl;
    u64 maxFileBytes = 0;
    bool etag = true;
};

struct httpStats {
    u64 requests = 0;
    u64 responses = 0;
    u64 bytesSent = 0;
    u64 badRequests = 0;
    u64 notFound = 0;
    u64 methodNotAllowed = 0;
    u64 payloadTooLarge = 0;
    u64 headersTooLarge = 0;
    u64 errors = 0;
    u64 activeConnections = 0;
};

struct httpRequestState {
    struct headerEntry {
        u32 nameOffset = 0;
        u32 nameLength = 0;
        u32 valueOffset = 0;
        u32 valueLength = 0;
    };
    struct queryEntry {
        u16 nameOffset = 0;
        u16 nameLength = 0;
        u16 valueOffset = 0;
        u16 valueLength = 0;
    };
    struct paramEntry {
        char name[24] = {};
        u8 nameLength = 0;
        const char* value = nullptr;
        u16 valueLength = 0;
    };

    httpMethod method = httpMethod::unknown;
    httpVersion version = httpVersion::http11;
    bool keepAlive = true;
    bool expectContinue = false;
    u64 contentLength = 0;
    const u8* headerBlock = nullptr;
    usize headerBlockLength = 0;
    headerEntry headers[kMaxHeaderEntries] = {};
    usize headerCount = 0;
    char target[kMaxRequestTargetBytes + 1] = {};
    usize targetLength = 0;
    char path[kMaxPathBytes + 1] = {};
    usize pathLength = 0;
    char query[kMaxPathBytes + 1] = {};
    usize queryLength = 0;
    queryEntry queryEntries[kMaxQueryPairs] = {};
    usize queryCount = 0;
    paramEntry params[kMaxParams] = {};
    usize paramCount = 0;
    const u8* body = nullptr;
    usize bodyLength = 0;
    char remoteText[64] = {};
    usize remoteTextLength = 0;
    ftl::net::Address address{};
};

namespace detail {

inline constexpr bool isTokenChar(char value) noexcept {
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

inline constexpr char lowerAscii(char value) noexcept {
    return (value >= 'A' && value <= 'Z')
               ? static_cast<char>(value - 'A' + 'a')
               : value;
}

inline constexpr u32 methodBit(httpMethod method) noexcept {
    const u32 raw = static_cast<u32>(method);
    return raw < 7u ? (1u << raw) : 0u;
}

inline bool equalsNoCase(const char* left, usize leftLength,
                         const char* right, usize rightLength) noexcept {
    if (leftLength != rightLength) {
        return false;
    }
    for (usize i = 0; i < leftLength; ++i) {
        if (lowerAscii(left[i]) != lowerAscii(right[i])) {
            return false;
        }
    }
    return true;
}

inline bool equalsNoCase(const char* left, usize leftLength,
                         const char* right) noexcept {
    if (right == nullptr) {
        return leftLength == 0;
    }
    usize rightLength = 0;
    while (right[rightLength] != '\0') {
        ++rightLength;
    }
    return equalsNoCase(left, leftLength, right, rightLength);
}

inline bool equals(const char* left, usize leftLength,
                   const char* right, usize rightLength) noexcept {
    if (leftLength != rightLength) {
        return false;
    }
    for (usize i = 0; i < leftLength; ++i) {
        if (left[i] != right[i]) {
            return false;
        }
    }
    return true;
}

inline int hexValue(char value) noexcept {
    if (value >= '0' && value <= '9') {
        return value - '0';
    }
    if (value >= 'a' && value <= 'f') {
        return value - 'a' + 10;
    }
    if (value >= 'A' && value <= 'F') {
        return value - 'A' + 10;
    }
    return -1;
}

inline bool parseUnsigned(const char* text, usize length, u64* out) noexcept {
    if (out == nullptr || length == 0) {
        return false;
    }
    u64 value = 0;
    for (usize i = 0; i < length; ++i) {
        const char c = text[i];
        if (c < '0' || c > '9') {
            return false;
        }
        const u64 digit = static_cast<u64>(c - '0');
        if (value > (0xFFFFFFFFFFFFFFFFull - digit) / 10u) {
            return false;
        }
        value = value * 10u + digit;
    }
    *out = value;
    return true;
}

inline bool validHeaderName(const char* name, usize length) noexcept {
    if (name == nullptr || length == 0 || length > kMaxResponseHeaderName) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        if (!isTokenChar(name[i])) {
            return false;
        }
    }
    return true;
}

inline bool validHeaderValue(const char* value, usize length) noexcept {
    if (value == nullptr) {
        return length == 0;
    }
    for (usize i = 0; i < length; ++i) {
        const unsigned char c = static_cast<unsigned char>(value[i]);
        if (c == '\r' || c == '\n' || c == 0 || c == 0x7f ||
            (c < 0x20 && c != '\t')) {
            return false;
        }
    }
    return true;
}

inline const char* mimeTypeForPath(const char* path) noexcept {
    if (path == nullptr) {
        return "application/octet-stream";
    }
    usize length = 0;
    while (path[length] != '\0') {
        ++length;
    }
    usize nameStart = 0;
    for (usize i = 0; i < length; ++i) {
        if (path[i] == '/') {
            nameStart = i + 1;
        }
    }
    usize dot = length;
    for (usize i = nameStart; i < length; ++i) {
        if (path[i] == '.') {
            dot = i;
        }
    }
    if (dot >= length - 1) {
        return "application/octet-stream";
    }
    const char* ext = path + dot + 1;
    const usize extLength = length - dot - 1;
    struct mapping {
        const char* extension;
        const char* type;
    };
    static constexpr mapping table[] = {
        {"html", "text/html; charset=utf-8"},
        {"htm", "text/html; charset=utf-8"},
        {"css", "text/css; charset=utf-8"},
        {"js", "text/javascript; charset=utf-8"},
        {"mjs", "text/javascript; charset=utf-8"},
        {"json", "application/json; charset=utf-8"},
        {"txt", "text/plain; charset=utf-8"},
        {"xml", "application/xml; charset=utf-8"},
        {"svg", "image/svg+xml"},
        {"png", "image/png"},
        {"jpg", "image/jpeg"},
        {"jpeg", "image/jpeg"},
        {"gif", "image/gif"},
        {"webp", "image/webp"},
        {"ico", "image/x-icon"},
        {"wasm", "application/wasm"},
        {"pdf", "application/pdf"},
        {"woff", "font/woff"},
        {"woff2", "font/woff2"},
        {"mp4", "video/mp4"},
        {"mp3", "audio/mpeg"},
        {"zip", "application/zip"},
        {"csv", "text/csv; charset=utf-8"},
        {"map", "application/json"},
    };
    for (const mapping& entry : table) {
        const usize candidateLength = ftl::cstr::Len(entry.extension);
        if (equalsNoCase(ext, extLength, entry.extension, candidateLength)) {
            return entry.type;
        }
    }
    return "application/octet-stream";
}

} // namespace detail

inline ftl::string jsonEscape(stringRef input) noexcept {
    ftl::string result;
    if (input.data == nullptr) {
        return result;
    }
    for (usize i = 0; i < input.length; ++i) {
        const unsigned char c = static_cast<unsigned char>(input.data[i]);
        switch (c) {
            case '"': (void)result.append("\\\"", 2); break;
            case '\\': (void)result.append("\\\\", 2); break;
            case '\b': (void)result.append("\\b", 2); break;
            case '\f': (void)result.append("\\f", 2); break;
            case '\n': (void)result.append("\\n", 2); break;
            case '\r': (void)result.append("\\r", 2); break;
            case '\t': (void)result.append("\\t", 2); break;
            default:
                if (c < 0x20) {
                    const char hex[] = "0123456789abcdef";
                    char escaped[6] = {'\\', 'u', '0', '0',
                                       hex[(c >> 4) & 0x0Fu], hex[c & 0x0Fu]};
                    (void)result.append(escaped, sizeof(escaped));
                } else {
                    (void)result.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return result;
}

} // namespace ftl::http
