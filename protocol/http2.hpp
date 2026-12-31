#pragma once

// HTTP/2 (RFC 9113) frame/session engine and h2c prior-knowledge server.
// TLS/ALPN and server push are intentionally out of scope.

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#endif
#include "../types.hpp"
#include "../core/vector.hpp"
#include "../core/string.hpp"
#include "../memory.hpp"
#include "../mt.hpp"
#include "../placement.hpp"
#include "../core/network.hpp"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
#include "hpack.hpp"

namespace ftl::protocol {

inline constexpr char http2ConnectionPreface[25] =
    "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";
inline constexpr usize http2ConnectionPrefaceLength = 24;
inline constexpr u32 http2DefaultFrameSize = 16384u;
inline constexpr u32 http2MaxAllowedFrameSize = 16777215u;
inline constexpr u32 http2DefaultWindowSize = 65535u;
inline constexpr u32 http2MaxWindowSize = 0x7FFFFFFFu;

enum class http2FrameType : u8 {
    data = 0x0,
    headers = 0x1,
    priority = 0x2,
    rstStream = 0x3,
    settings = 0x4,
    pushPromise = 0x5,
    ping = 0x6,
    goaway = 0x7,
    windowUpdate = 0x8,
    continuation = 0x9
};

enum class http2Flag : u8 {
    none = 0x0,
    endStream = 0x1,
    ack = 0x1,
    endHeaders = 0x4,
    padded = 0x8,
    priority = 0x20
};

inline constexpr u8 http2FlagEndStream = 0x1u;
inline constexpr u8 http2FlagAck = 0x1u;
inline constexpr u8 http2FlagEndHeaders = 0x4u;
inline constexpr u8 http2FlagPadded = 0x8u;
inline constexpr u8 http2FlagPriority = 0x20u;

enum class http2StreamState : u8 {
    idle = 0,
    open,
    halfClosedRemote,
    halfClosedLocal,
    closed
};

enum class http2Error : u32 {
    none = 0x0,
    protocolError = 0x1,
    internalError = 0x2,
    flowControlError = 0x3,
    settingsTimeout = 0x4,
    streamClosed = 0x5,
    frameSizeError = 0x6,
    refusedStream = 0x7,
    cancel = 0x8,
    compressionError = 0x9,
    connectError = 0xa,
    enhanceYourCalm = 0xb,
    inadequateSecurity = 0xc
};

inline constexpr const char* http2ErrorName(http2Error error) noexcept {
    switch (error) {
        case http2Error::none: return "no_error";
        case http2Error::protocolError: return "protocol_error";
        case http2Error::internalError: return "internal_error";
        case http2Error::flowControlError: return "flow_control_error";
        case http2Error::settingsTimeout: return "settings_timeout";
        case http2Error::streamClosed: return "stream_closed";
        case http2Error::frameSizeError: return "frame_size_error";
        case http2Error::refusedStream: return "refused_stream";
        case http2Error::cancel: return "cancel";
        case http2Error::compressionError: return "compression_error";
        case http2Error::connectError: return "connect_error";
        case http2Error::enhanceYourCalm: return "enhance_your_calm";
        case http2Error::inadequateSecurity: return "inadequate_security";
    }
    return "unknown";
}

inline constexpr const char* http2FrameTypeName(http2FrameType type) noexcept {
    switch (type) {
        case http2FrameType::data: return "data";
        case http2FrameType::headers: return "headers";
        case http2FrameType::priority: return "priority";
        case http2FrameType::rstStream: return "rst_stream";
        case http2FrameType::settings: return "settings";
        case http2FrameType::pushPromise: return "push_promise";
        case http2FrameType::ping: return "ping";
        case http2FrameType::goaway: return "goaway";
        case http2FrameType::windowUpdate: return "window_update";
        case http2FrameType::continuation: return "continuation";
    }
    return "unknown";
}

inline constexpr const char* http2StreamStateName(
    http2StreamState state) noexcept {
    switch (state) {
        case http2StreamState::idle: return "idle";
        case http2StreamState::open: return "open";
        case http2StreamState::halfClosedRemote: return "half_closed_remote";
        case http2StreamState::halfClosedLocal: return "half_closed_local";
        case http2StreamState::closed: return "closed";
    }
    return "unknown";
}

inline constexpr u32 http2ReadU24(const u8* data) noexcept {
    return (static_cast<u32>(data[0]) << 16) |
           (static_cast<u32>(data[1]) << 8) |
           static_cast<u32>(data[2]);
}

inline constexpr u32 http2ReadU32(const u8* data) noexcept {
    return (static_cast<u32>(data[0]) << 24) |
           (static_cast<u32>(data[1]) << 16) |
           (static_cast<u32>(data[2]) << 8) |
           static_cast<u32>(data[3]);
}

inline constexpr u16 http2ReadU16(const u8* data) noexcept {
    return static_cast<u16>((static_cast<u16>(data[0]) << 8) |
                            static_cast<u16>(data[1]));
}

inline constexpr void http2WriteU24(u8* data, u32 value) noexcept {
    data[0] = static_cast<u8>((value >> 16) & 0xFFu);
    data[1] = static_cast<u8>((value >> 8) & 0xFFu);
    data[2] = static_cast<u8>(value & 0xFFu);
}

inline constexpr void http2WriteU32(u8* data, u32 value) noexcept {
    data[0] = static_cast<u8>((value >> 24) & 0xFFu);
    data[1] = static_cast<u8>((value >> 16) & 0xFFu);
    data[2] = static_cast<u8>((value >> 8) & 0xFFu);
    data[3] = static_cast<u8>(value & 0xFFu);
}

inline constexpr void http2WriteU16(u8* data, u16 value) noexcept {
    data[0] = static_cast<u8>((value >> 8) & 0xFFu);
    data[1] = static_cast<u8>(value & 0xFFu);
}

inline usize http2EncodeFrameHeader(u8* out, usize capacity, u32 length,
                                    http2FrameType type, u8 flags,
                                    u32 streamId) noexcept {
    if (out == nullptr || capacity < 9u || length > 0xFFFFFFu) {
        return 0;
    }
    http2WriteU24(out, length);
    out[3] = static_cast<u8>(type);
    out[4] = flags;
    http2WriteU32(out + 5, streamId & 0x7FFFFFFFu);
    return 9;
}

struct http2FrameHeader {
    u32 length = 0;
    http2FrameType type = http2FrameType::data;
    u8 flags = 0;
    u32 streamId = 0;
};

inline bool http2DecodeFrameHeader(const u8* data, usize length,
                                   http2FrameHeader* out) noexcept {
    if (data == nullptr || length < 9u || out == nullptr) {
        return false;
    }
    out->length = http2ReadU24(data);
    out->type = static_cast<http2FrameType>(data[3]);
    out->flags = data[4];
    out->streamId = http2ReadU32(data + 5) & 0x7FFFFFFFu;
    return true;
}

struct http2Frame {
    http2FrameHeader header{};
    ftl::net::ByteSpan payload{};
};

inline bool http2ParseFrame(const u8* data, usize length, u32 maxFrameSize,
                            http2Frame* out, usize* frameSize,
                            http2Error* error) noexcept {
    if (error != nullptr) {
        *error = http2Error::none;
    }
    if (out == nullptr) {
        return false;
    }
    http2FrameHeader header{};
    if (!http2DecodeFrameHeader(data, length, &header)) {
        if (error != nullptr) {
            *error = http2Error::frameSizeError;
        }
        return false;
    }
    if (header.length > maxFrameSize) {
        if (error != nullptr) {
            *error = http2Error::frameSizeError;
        }
        return false;
    }
    const usize total = 9u + static_cast<usize>(header.length);
    if (length < total) {
        if (error != nullptr) {
            *error = http2Error::none;
        }
        return false;
    }
    out->header = header;
    out->payload = ftl::net::ByteSpan(data + 9, header.length);
    if (frameSize != nullptr) {
        *frameSize = total;
    }
    return true;
}

struct http2Settings {
    u32 headerTableSize = hpackDefaultTableSize;
    bool enablePush = false;
    u32 maxConcurrentStreams = 100u;
    u32 initialWindowSize = http2DefaultWindowSize;
    u32 maxFrameSize = http2DefaultFrameSize;
    u32 maxHeaderListSize = 65536u;
};

struct http2SessionConfig {
    u32 headerTableSize = hpackDefaultTableSize;
    u32 maxConcurrentStreams = 100u;
    u32 initialWindowSize = http2DefaultWindowSize;
    u32 maxFrameSize = http2DefaultFrameSize;
    u32 maxHeaderListSize = 65536u;
    u32 maxHeaderBlockSize = 256u * 1024u;
    usize maxBodyBytes = 4u * 1024u * 1024u;
    // 0 = unlimited; 1 = close after the first response (keep-alive off).
    u32 maxRequests = 0;
};

struct http2SessionStats {
    u64 bytesIn = 0;
    u64 bytesOut = 0;
    u64 framesIn = 0;
    u64 framesOut = 0;
    u64 requests = 0;
    u64 responses = 0;
    u64 streamsOpened = 0;
    u64 resets = 0;
    u64 goAways = 0;
    u64 errors = 0;
    u64 notFound = 0;
    u64 payloadTooLarge = 0;
    u64 badRequests = 0;
    u64 headersTooLarge = 0;
    u64 activeStreams = 0;
};

struct http2Header {
    ftl::string name;
    ftl::string value;
};

class http2BodyLease {
public:
    using releaseFn = void (*)(void* context, u64 arg0, u64 arg1) noexcept;

    http2BodyLease() noexcept = default;
    http2BodyLease(void* context, u64 arg0, u64 arg1,
                   releaseFn release) noexcept
        : context_(context), arg0_(arg0), arg1_(arg1), release_(release) {}
    ~http2BodyLease() noexcept { releaseNow(); }
    http2BodyLease(const http2BodyLease&) = delete;
    http2BodyLease& operator=(const http2BodyLease&) = delete;

    http2BodyLease(http2BodyLease&& other) noexcept
        : context_(other.context_), arg0_(other.arg0_), arg1_(other.arg1_),
          release_(other.release_) {
        other.context_ = nullptr;
        other.arg0_ = 0;
        other.arg1_ = 0;
        other.release_ = nullptr;
    }
    http2BodyLease& operator=(http2BodyLease&& other) noexcept {
        if (this != &other) {
            releaseNow();
            context_ = other.context_;
            arg0_ = other.arg0_;
            arg1_ = other.arg1_;
            release_ = other.release_;
            other.context_ = nullptr;
            other.arg0_ = 0;
            other.arg1_ = 0;
            other.release_ = nullptr;
        }
        return *this;
    }

    void arm(void* context, u64 arg0, u64 arg1,
             releaseFn release) noexcept {
        releaseNow();
        context_ = context;
        arg0_ = arg0;
        arg1_ = arg1;
        release_ = release;
    }

    void releaseNow() noexcept {
        if (release_ == nullptr) {
            return;
        }
        const releaseFn release = release_;
        void* const context = context_;
        const u64 arg0 = arg0_;
        const u64 arg1 = arg1_;
        context_ = nullptr;
        arg0_ = 0;
        arg1_ = 0;
        release_ = nullptr;
        release(context, arg0, arg1);
    }

    [[nodiscard]] bool active() const noexcept {
        return release_ != nullptr;
    }

private:
    void* context_ = nullptr;
    u64 arg0_ = 0;
    u64 arg1_ = 0;
    releaseFn release_ = nullptr;
};

namespace http2Detail {

inline usize textLength(const char* text) noexcept {
    usize length = 0;
    if (text != nullptr) {
        while (text[length] != '\0') {
            ++length;
        }
    }
    return length;
}

inline bool equals(const char* left, usize leftLength, const char* right,
                   usize rightLength) noexcept {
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

inline bool equalsIgnoreCase(const char* left, usize leftLength,
                             const char* right, usize rightLength) noexcept {
    if (leftLength != rightLength) {
        return false;
    }
    for (usize i = 0; i < leftLength; ++i) {
        char a = left[i];
        char b = right[i];
        if (a >= 'A' && a <= 'Z') {
            a = static_cast<char>(a - 'A' + 'a');
        }
        if (b >= 'A' && b <= 'Z') {
            b = static_cast<char>(b - 'A' + 'a');
        }
        if (a != b) {
            return false;
        }
    }
    return true;
}

inline bool equalsLiteral(const char* data, usize length,
                          const char* literal) noexcept {
    return equals(data, length, literal, textLength(literal));
}

inline constexpr usize http2MaxHeaderNameLength = 64u * 1024u;
inline constexpr usize http2MaxHeaderValueLength = 16u * 1024u * 1024u;

inline bool validHeaderName(const char* name, usize length) noexcept {
    if (name == nullptr || length == 0u ||
        length > http2MaxHeaderNameLength || name[0] == ':') {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        const u8 c = static_cast<u8>(name[i]);
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            continue;
        }
        switch (c) {
            case '!': case '#': case '$': case '%': case '&': case '\'':
            case '*': case '+': case '-': case '.': case '^': case '_':
            case '`': case '|': case '~':
                break;
            default:
                return false;
        }
    }
    return true;
}

inline bool validHeaderValue(const char* value, usize length) noexcept {
    if (length > http2MaxHeaderValueLength) {
        return false;
    }
    if (length == 0u) {
        return true;
    }
    if (value == nullptr) {
        return false;
    }
    const u8 first = static_cast<u8>(value[0]);
    const u8 last = static_cast<u8>(value[length - 1u]);
    if (first == ' ' || first == '\t' || last == ' ' || last == '\t') {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        const u8 c = static_cast<u8>(value[i]);
        if (c == '\t') {
            continue;
        }
        if (c < 0x20u || c == 0x7Fu) {
            return false;
        }
    }
    return true;
}

inline bool isConnectionSpecific(const char* name, usize length) noexcept {
    return hpackDetail::hpackEqualsLiteral(name, length, "connection") ||
           hpackDetail::hpackEqualsLiteral(name, length, "keep-alive") ||
           hpackDetail::hpackEqualsLiteral(name, length, "proxy-connection") ||
           hpackDetail::hpackEqualsLiteral(name, length, "transfer-encoding") ||
           hpackDetail::hpackEqualsLiteral(name, length, "upgrade");
}

inline bool validTrailerName(const char* name, usize length) noexcept {
    if (length == 0 || name[0] == ':') {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        if (!hpackDetail::hpackIsTokenChar(name[i]) ||
            hpackDetail::hpackIsUppercase(name[i])) {
            return false;
        }
    }
    return !isConnectionSpecific(name, length);
}

} // namespace http2Detail

class http2Request {
public:
    u32 streamId = 0;
    ftl::string method;
    ftl::string scheme;
    ftl::string authority;
    ftl::string path;
    ftl::vector<http2Header> headers;
    ftl::vector<u8> body;

    [[nodiscard]] const ftl::string* header(const char* name) const noexcept {
        if (name == nullptr) {
            return nullptr;
        }
        const usize nameLength = http2Detail::textLength(name);
        for (usize i = 0; i < headers.size(); ++i) {
            const http2Header& item = headers[i];
            if (http2Detail::equalsIgnoreCase(item.name.data(),
                                              item.name.size(), name,
                                              nameLength)) {
                return &item.value;
            }
        }
        return nullptr;
    }

    [[nodiscard]] bool hasHeader(const char* name) const noexcept {
        return header(name) != nullptr;
    }

    [[nodiscard]] bool pathEquals(const char* text) const noexcept {
        if (text == nullptr) {
            return false;
        }
        return http2Detail::equals(path.data(), path.size(), text,
                                   http2Detail::textLength(text));
    }

    [[nodiscard]] const u8* bodyData() const noexcept { return body.data(); }
    [[nodiscard]] usize bodySize() const noexcept { return body.size(); }
};

class http2Response {
public:
    http2Response() noexcept = default;

    void reset() noexcept {
        bodyLease_.releaseNow();
        status_ = 200u;
        headers_.clear();
        body_.clear();
    }

    void setBodyLease(http2BodyLease&& lease) noexcept {
        bodyLease_ = static_cast<http2BodyLease&&>(lease);
    }

    void clearBodyLease() noexcept { bodyLease_.releaseNow(); }

    http2Response& status(u16 code) noexcept {
        status_ = code;
        return *this;
    }

    // Invalid response headers are rejected: header() returns false and
    // stores nothing. sendResponse() re-validates and never emits them.
    bool header(const char* name, const char* value) noexcept {
        if (name == nullptr || value == nullptr) {
            return false;
        }
        return header(name, http2Detail::textLength(name), value,
                      http2Detail::textLength(value));
    }

    bool header(const ftl::string& name,
                const ftl::string& value) noexcept {
        return header(name.data(), name.size(), value.data(), value.size());
    }

    bool header(const char* name, usize nameLength,
                const char* value, usize valueLength) noexcept {
        if (!http2Detail::validHeaderName(name, nameLength) ||
            !http2Detail::validHeaderValue(value, valueLength)) {
            return false;
        }
        http2Header item;
        item.name = ftl::string(name, nameLength);
        if (item.name.size() != nameLength) {
            return false;
        }
        item.value = ftl::string(value != nullptr ? value : "", valueLength);
        if (item.value.size() != valueLength) {
            return false;
        }
        return headers_.push_back(static_cast<http2Header&&>(item));
    }

    http2Response& body(const void* data, usize length) noexcept {
        bodyLease_.releaseNow();
        body_.clear();
        if (length == 0 || data == nullptr) {
            return *this;
        }
        if (!body_.resize(length)) {
            return *this;
        }
        ftl::mem::Copy(body_.data(), data, length);
        return *this;
    }

    http2Response& body(const char* text) noexcept {
        if (text == nullptr) {
            body_.clear();
            return *this;
        }
        return body(text, http2Detail::textLength(text));
    }

    http2Response& body(const ftl::vector<u8>& data) noexcept {
        bodyLease_.releaseNow();
        body_.clear();
        if (data.size() == 0) {
            return *this;
        }
        if (!body_.resize(data.size())) {
            return *this;
        }
        ftl::mem::Copy(body_.data(), data.data(), data.size());
        return *this;
    }

    http2Response& body(ftl::vector<u8>&& data) noexcept {
        bodyLease_.releaseNow();
        body_ = static_cast<ftl::vector<u8>&&>(data);
        return *this;
    }

    [[nodiscard]] u16 statusCode() const noexcept { return status_; }
    [[nodiscard]] usize headerCount() const noexcept { return headers_.size(); }
    [[nodiscard]] const ftl::string& headerName(usize index) const noexcept {
        static const ftl::string empty;
        return index < headers_.size() ? headers_[index].name : empty;
    }
    [[nodiscard]] const ftl::string& headerValue(usize index) const noexcept {
        static const ftl::string empty;
        return index < headers_.size() ? headers_[index].value : empty;
    }
    [[nodiscard]] const u8* bodyData() const noexcept { return body_.data(); }
    [[nodiscard]] usize bodyLength() const noexcept { return body_.size(); }
    [[nodiscard]] const ftl::vector<u8>& bodyVector() const noexcept {
        return body_;
    }

private:
    friend class http2Session;

    u16 status_ = 200u;
    ftl::vector<http2Header> headers_;
    ftl::vector<u8> body_;
    http2BodyLease bodyLease_;
};

using http2RequestHandler = void (*)(const http2Request& request,
                                     http2Response& response,
                                     void* context) noexcept;

class http2Session {
public:
    http2Session() noexcept
        : config_(), handler_(nullptr), handlerContext_(nullptr),
          decoder_(), encoder_(), input_(), inputOffset_(0), output_(),
          streams_(), headerBlock_(), headerBlockStreamId_(0),
          headerBlockEndStream_(false), headerBlockTrailers_(false),
          headerBlockNewStream_(false), headerBlockReject_(false),
          headerBlockSelfDependency_(false), lastClientStreamId_(0),
          peerLastStreamId_(0), prefaceOffset_(0), started_(false),
          prefaceDone_(false), receivedFirstSettings_(false),
          sentSettings_(false), peerAckedSettings_(false),
          closed_(false), closeRequested_(false), connectionError_(false),
          draining_(false), goAwaySent_(false), goAwayReceived_(false),
          outputFailed_(false), lastError_(http2Error::none),
          localInitialWindowSize_(http2DefaultWindowSize),
          connectionSendWindow_(http2DefaultWindowSize),
          connectionRecvWindow_(http2DefaultWindowSize),
          peerHeaderTableSize_(hpackDefaultTableSize),
          peerEnablePush_(true), peerMaxConcurrentStreams_(0xFFFFFFFFu),
          peerInitialWindowSize_(http2DefaultWindowSize),
          peerMaxFrameSize_(http2DefaultFrameSize),
          peerMaxHeaderListSize_(0), responseCount_(0),
          dispatchedRequests_(0), stats_() {}

    http2Session(const http2Session&) = delete;
    http2Session& operator=(const http2Session&) = delete;

    void configure(const http2SessionConfig& config) noexcept {
        config_ = config;
    }

    [[nodiscard]] const http2SessionConfig& config() const noexcept {
        return config_;
    }

    void setRequestHandler(http2RequestHandler handler,
                           void* context = nullptr) noexcept {
        handler_ = handler;
        handlerContext_ = context;
    }

    http2Session& onRequest(http2RequestHandler handler,
                            void* context = nullptr) noexcept {
        setRequestHandler(handler, context);
        return *this;
    }

    void reset() noexcept {
        streams_.clear();
        input_.clear();
        inputOffset_ = 0;
        output_.clear();
        headerBlock_.clear();
        headerBlockStreamId_ = 0;
        headerBlockEndStream_ = false;
        headerBlockTrailers_ = false;
        headerBlockNewStream_ = false;
        headerBlockReject_ = false;
        headerBlockSelfDependency_ = false;
        lastClientStreamId_ = 0;
        peerLastStreamId_ = 0;
        prefaceOffset_ = 0;
        started_ = false;
        prefaceDone_ = false;
        receivedFirstSettings_ = false;
        sentSettings_ = false;
        peerAckedSettings_ = false;
        closed_ = false;
        closeRequested_ = false;
        connectionError_ = false;
        draining_ = false;
        goAwaySent_ = false;
        goAwayReceived_ = false;
        outputFailed_ = false;
        lastError_ = http2Error::none;
        localInitialWindowSize_ = http2DefaultWindowSize;
        connectionSendWindow_ = http2DefaultWindowSize;
        connectionRecvWindow_ = http2DefaultWindowSize;
        peerHeaderTableSize_ = hpackDefaultTableSize;
        peerEnablePush_ = true;
        peerMaxConcurrentStreams_ = 0xFFFFFFFFu;
        peerInitialWindowSize_ = http2DefaultWindowSize;
        peerMaxFrameSize_ = http2DefaultFrameSize;
        peerMaxHeaderListSize_ = 0;
        responseCount_ = 0;
        dispatchedRequests_ = 0;
        stats_ = http2SessionStats{};
    }

    void start() noexcept {
        reset();
        if (config_.maxFrameSize < http2DefaultFrameSize ||
            config_.maxFrameSize > http2MaxAllowedFrameSize) {
            config_.maxFrameSize = http2DefaultFrameSize;
        }
        if (config_.initialWindowSize > http2MaxWindowSize) {
            config_.initialWindowSize = http2DefaultWindowSize;
        }
        if (config_.maxHeaderBlockSize == 0) {
            config_.maxHeaderBlockSize = 256u * 1024u;
        }
        localInitialWindowSize_ = config_.initialWindowSize;
        decoder_.reset(hpackDefaultTableSize);
        decoder_.setMaxTableSizeLimit(config_.headerTableSize);
        decoder_.setMaxHeaderListSize(
            static_cast<usize>(config_.maxHeaderListSize));
        encoder_.reset(hpackDefaultTableSize);
        encoder_.setHuffman(true);
        started_ = true;
        sendServerSettings();
    }

    void onInput(const u8* data, usize length) noexcept {
        if (data == nullptr || length == 0) {
            return;
        }
        if (!started_) {
            start();
        }
        if (closed_ && connectionError_) {
            return;
        }
        stats_.bytesIn += static_cast<u64>(length);
        const usize oldSize = input_.size();
        if (length > static_cast<usize>(-1) - oldSize ||
            !input_.resize(oldSize + length)) {
            connectionError(http2Error::internalError);
            return;
        }
        ftl::mem::Copy(input_.data() + oldSize, data, length);
        processInput();
    }

    void onInput(ftl::net::ByteSpan data) noexcept {
        onInput(data.Data, data.Length);
    }

    [[nodiscard]] const u8* outputData() const noexcept {
        return output_.data();
    }
    [[nodiscard]] usize outputSize() const noexcept { return output_.size(); }
    [[nodiscard]] bool hasOutput() const noexcept {
        return output_.size() != 0;
    }

    void consumeOutput(usize bytes) noexcept {
        if (bytes == 0) {
            return;
        }
        if (bytes >= output_.size()) {
            output_.clear();
            return;
        }
        const usize remaining = output_.size() - bytes;
        ftl::mem::Move(output_.data(), output_.data() + bytes, remaining);
        (void)output_.resize(remaining);
    }

    void clearOutput() noexcept { output_.clear(); }

    [[nodiscard]] bool closeRequested() const noexcept {
        return closeRequested_;
    }
    [[nodiscard]] bool isClosed() const noexcept { return closed_; }
    [[nodiscard]] bool isStarted() const noexcept { return started_; }
    [[nodiscard]] http2Error lastError() const noexcept { return lastError_; }
    [[nodiscard]] http2SessionStats stats() const noexcept {
        http2SessionStats copy = stats_;
        copy.activeStreams = static_cast<u64>(streams_.size());
        return copy;
    }

    void shutdown(http2Error code = http2Error::none) noexcept {
        if (closed_) {
            return;
        }
        if (!goAwaySent_) {
            sendGoAwayFrame(code);
            goAwaySent_ = true;
            ++stats_.goAways;
        }
        if (code != http2Error::none) {
            releaseAllBodyLeases();
            lastError_ = code;
            closed_ = true;
            closeRequested_ = true;
            return;
        }
        draining_ = true;
        if (streams_.size() == 0) {
            closeRequested_ = true;
        }
    }

private:
    struct streamRecord {
        u32 id = 0;
        http2StreamState state = http2StreamState::open;
        bool headersReceived = false;
        bool remoteEnded = false;
        bool localEnded = false;
        bool requestDispatched = false;
        bool responseStarted = false;
        bool responseDone = false;
        bool rejected = false;
        bool resetSent = false;
        bool hasContentLength = false;
        u64 expectedContentLength = 0;
        i64 sendWindow = 65535;
        i64 recvWindow = 65535;
        http2Request request;
        ftl::vector<u8> responseBody;
        http2BodyLease bodyLease;
        usize responseOffset = 0;
    };

    void failOutput() noexcept {
        outputFailed_ = true;
        lastError_ = http2Error::internalError;
        closed_ = true;
        closeRequested_ = true;
    }

    bool writeFrame(http2FrameType type, u8 flags, u32 streamId,
                    const u8* payload, usize length) noexcept {
        if (length > 0xFFFFFFu) {
            return false;
        }
        u8 headerBytes[9];
        if (http2EncodeFrameHeader(headerBytes, sizeof(headerBytes),
                                   static_cast<u32>(length), type, flags,
                                   streamId) != 9u) {
            return false;
        }
        const usize start = output_.size();
        if (9u + length > static_cast<usize>(-1) - start ||
            !output_.resize(start + 9u + length)) {
            failOutput();
            return false;
        }
        ftl::mem::Copy(output_.data() + start, headerBytes, 9u);
        if (length != 0 && payload != nullptr) {
            ftl::mem::Copy(output_.data() + start + 9u, payload, length);
        }
        stats_.bytesOut += static_cast<u64>(9u + length);
        ++stats_.framesOut;
        return true;
    }

    void writeSettingsEntry(u8* payload, usize* offset, u16 id,
                            u32 value) noexcept {
        http2WriteU16(payload + *offset, id);
        http2WriteU32(payload + *offset + 2u, value);
        *offset += 6u;
    }

    void sendServerSettings() noexcept {
        u8 payload[30];
        usize offset = 0;
        writeSettingsEntry(payload, &offset, 0x1u, config_.headerTableSize);
        writeSettingsEntry(payload, &offset, 0x3u, config_.maxConcurrentStreams);
        writeSettingsEntry(payload, &offset, 0x4u, config_.initialWindowSize);
        writeSettingsEntry(payload, &offset, 0x5u, config_.maxFrameSize);
        if (config_.maxHeaderListSize != 0) {
            writeSettingsEntry(payload, &offset, 0x6u,
                               config_.maxHeaderListSize);
        }
        (void)writeFrame(http2FrameType::settings, 0, 0, payload, offset);
        sentSettings_ = true;
    }

    void sendSettingsAck() noexcept {
        (void)writeFrame(http2FrameType::settings, http2FlagAck, 0, nullptr,
                         0);
    }

    void sendGoAwayFrame(http2Error code) noexcept {
        u8 payload[8];
        http2WriteU32(payload, lastClientStreamId_ & 0x7FFFFFFFu);
        http2WriteU32(payload + 4, static_cast<u32>(code));
        (void)writeFrame(http2FrameType::goaway, 0, 0, payload, 8);
    }

    void sendResetFrame(u32 streamId, http2Error code) noexcept {
        u8 payload[4];
        http2WriteU32(payload, static_cast<u32>(code));
        (void)writeFrame(http2FrameType::rstStream, 0, streamId, payload, 4);
    }

    void sendWindowUpdate(u32 streamId, u32 increment) noexcept {
        if (increment == 0) {
            return;
        }
        u8 payload[4];
        http2WriteU32(payload, increment & 0x7FFFFFFFu);
        (void)writeFrame(http2FrameType::windowUpdate, 0, streamId, payload,
                         4);
    }

    void releaseAllBodyLeases() noexcept {
        for (usize i = 0; i < streams_.size(); ++i) {
            streams_[i].bodyLease.releaseNow();
            streams_[i].responseBody.clear();
        }
    }

    void connectionError(http2Error code) noexcept {
        if (connectionError_) {
            return;
        }
        releaseAllBodyLeases();
        lastError_ = code;
        ++stats_.errors;
        if (!goAwaySent_) {
            sendGoAwayFrame(code);
            goAwaySent_ = true;
            ++stats_.goAways;
        }
        connectionError_ = true;
        closed_ = true;
        closeRequested_ = true;
    }

    void compactInput() noexcept {
        if (inputOffset_ == 0) {
            return;
        }
        if (inputOffset_ >= input_.size()) {
            input_.clear();
            inputOffset_ = 0;
            return;
        }
        if (inputOffset_ >= 4096u) {
            const usize remaining = input_.size() - inputOffset_;
            ftl::mem::Move(input_.data(), input_.data() + inputOffset_,
                           remaining);
            (void)input_.resize(remaining);
            inputOffset_ = 0;
        }
    }

    void processInput() noexcept {
        if (!prefaceDone_) {
            while (inputOffset_ < input_.size() &&
                   prefaceOffset_ < http2ConnectionPrefaceLength) {
                const u8 expected = static_cast<u8>(
                    http2ConnectionPreface[prefaceOffset_]);
                if (input_[inputOffset_] != expected) {
                    connectionError(http2Error::protocolError);
                    return;
                }
                ++inputOffset_;
                ++prefaceOffset_;
            }
            if (prefaceOffset_ < http2ConnectionPrefaceLength) {
                compactInput();
                return;
            }
            prefaceDone_ = true;
        }
        while (!closed_) {
            const usize available = input_.size() - inputOffset_;
            if (available < 9u) {
                break;
            }
            const u8* base = input_.data() + inputOffset_;
            http2FrameHeader header{};
            if (!http2DecodeFrameHeader(base, available, &header)) {
                connectionError(http2Error::frameSizeError);
                break;
            }
            if (header.length > config_.maxFrameSize) {
                connectionError(http2Error::frameSizeError);
                break;
            }
            const usize total = 9u + static_cast<usize>(header.length);
            if (available < total) {
                break;
            }
            const u8* payload = base + 9u;
            inputOffset_ += total;
            ++stats_.framesIn;
            handleFrame(header, payload);
            if (!connectionError_) {
                cleanupClosedStreams();
            }
        }
        compactInput();
    }

    usize findStreamIndex(u32 streamId) const noexcept {
        for (usize i = 0; i < streams_.size(); ++i) {
            if (streams_[i].id == streamId) {
                return i;
            }
        }
        return static_cast<usize>(-1);
    }

    void updateStreamState(streamRecord& stream) noexcept {
        if (stream.resetSent) {
            stream.state = http2StreamState::closed;
            return;
        }
        if (stream.remoteEnded && stream.localEnded) {
            stream.state = http2StreamState::closed;
        } else if (stream.remoteEnded) {
            stream.state = http2StreamState::halfClosedRemote;
        } else if (stream.localEnded) {
            stream.state = http2StreamState::halfClosedLocal;
        } else {
            stream.state = http2StreamState::open;
        }
    }

    void maybeFinishDrain() noexcept {
        if (streams_.size() != 0) {
            return;
        }
        if (draining_ || goAwayReceived_) {
            closeRequested_ = true;
        }
    }

    void cleanupClosedStreams() noexcept {
        for (usize i = streams_.size(); i > 0; --i) {
            const usize index = i - 1u;
            streamRecord& stream = streams_[index];
            if (stream.state == http2StreamState::closed ||
                stream.resetSent ||
                (stream.remoteEnded && stream.localEnded)) {
                (void)streams_.erase(index);
            }
        }
        maybeFinishDrain();
    }

    void streamError(u32 streamId, http2Error code) noexcept {
        sendResetFrame(streamId, code);
        ++stats_.resets;
        ++stats_.errors;
        lastError_ = code;
        const usize index = findStreamIndex(streamId);
        if (index != static_cast<usize>(-1)) {
            streamRecord& stream = streams_[index];
            stream.resetSent = true;
            stream.remoteEnded = true;
            stream.localEnded = true;
            stream.responseDone = true;
            stream.state = http2StreamState::closed;
            stream.bodyLease.releaseNow();
            stream.responseBody.clear();
            stream.request.body.clear();
        }
    }

    bool flushStreamFrame(streamRecord& stream) noexcept {
        if (stream.responseDone || stream.resetSent ||
            stream.state == http2StreamState::closed) {
            return false;
        }
        if (outputFailed_ || connectionSendWindow_ <= 0 ||
            stream.sendWindow <= 0) {
            return false;
        }
        const usize remaining =
            stream.responseBody.size() - stream.responseOffset;
        if (remaining == 0) {
            return false;
        }
        const i64 minWindow = connectionSendWindow_ < stream.sendWindow
                                  ? connectionSendWindow_
                                  : stream.sendWindow;
        usize allowed = static_cast<usize>(minWindow);
        if (allowed > static_cast<usize>(peerMaxFrameSize_)) {
            allowed = static_cast<usize>(peerMaxFrameSize_);
        }
        if (allowed > remaining) {
            allowed = remaining;
        }
        if (allowed == 0) {
            return false;
        }
        const bool last = stream.responseOffset + allowed ==
                          stream.responseBody.size();
        if (!writeFrame(http2FrameType::data,
                        static_cast<u8>(last ? http2FlagEndStream : 0u),
                        stream.id,
                        stream.responseBody.data() + stream.responseOffset,
                        allowed)) {
            return false;
        }
        stream.responseOffset += allowed;
        connectionSendWindow_ -= static_cast<i64>(allowed);
        stream.sendWindow -= static_cast<i64>(allowed);
        if (last) {
            stream.responseDone = true;
            stream.localEnded = true;
            updateStreamState(stream);
            stream.bodyLease.releaseNow();
            stream.responseBody.clear();
        }
        return true;
    }

    void flushAllStreams() noexcept {
        if (streams_.size() == 0) {
            return;
        }
        for (;;) {
            bool progress = false;
            for (usize i = 0; i < streams_.size(); ++i) {
                if (connectionSendWindow_ <= 0 || outputFailed_) {
                    return;
                }
                if (flushStreamFrame(streams_[i])) {
                    progress = true;
                }
            }
            if (!progress) {
                return;
            }
        }
    }

    bool appendHeaderFragment(const u8* data, usize length) noexcept {
        if (length == 0) {
            return true;
        }
        if (config_.maxHeaderBlockSize != 0) {
            const usize limit = static_cast<usize>(config_.maxHeaderBlockSize);
            if (headerBlock_.size() > limit ||
                length > limit - headerBlock_.size()) {
                connectionError(http2Error::compressionError);
                return false;
            }
        }
        const usize oldSize = headerBlock_.size();
        if (length > static_cast<usize>(-1) - oldSize ||
            !headerBlock_.resize(oldSize + length)) {
            connectionError(http2Error::internalError);
            return false;
        }
        ftl::mem::Copy(headerBlock_.data() + oldSize, data, length);
        return true;
    }

    static bool parseContentLength(const ftl::vector<hpackField>& fields,
                                   u64* value, bool* present) noexcept {
        *value = 0;
        *present = false;
        for (usize i = 0; i < fields.size(); ++i) {
            const hpackField& field = fields[i];
            if (!http2Detail::equalsLiteral(field.name.data(),
                                            field.name.size(),
                                            "content-length")) {
                continue;
            }
            if (field.value.size() == 0) {
                return false;
            }
            u64 parsed = 0;
            for (usize j = 0; j < field.value.size(); ++j) {
                const char c = field.value.data()[j];
                if (c < '0' || c > '9') {
                    return false;
                }
                const u64 digit = static_cast<u64>(c - '0');
                if (parsed > (0xFFFFFFFFFFFFFFFFull - digit) / 10ull) {
                    return false;
                }
                parsed = parsed * 10ull + digit;
            }
            if (*present && parsed != *value) {
                return false;
            }
            *present = true;
            *value = parsed;
        }
        return true;
    }

    bool buildRequest(const ftl::vector<hpackField>& fields,
                      http2Request* request) noexcept {
        for (usize i = 0; i < fields.size(); ++i) {
            const hpackField& field = fields[i];
            if (field.name.size() != 0 && field.name.data()[0] == ':') {
                if (http2Detail::equalsLiteral(field.name.data(),
                                               field.name.size(), ":method")) {
                    request->method = field.value;
                } else if (http2Detail::equalsLiteral(
                               field.name.data(), field.name.size(),
                               ":scheme")) {
                    request->scheme = field.value;
                } else if (http2Detail::equalsLiteral(
                               field.name.data(), field.name.size(),
                               ":authority")) {
                    request->authority = field.value;
                } else if (http2Detail::equalsLiteral(
                               field.name.data(), field.name.size(),
                               ":path")) {
                    request->path = field.value;
                }
                continue;
            }
            http2Header item;
            item.name = field.name;
            item.value = field.value;
            if (!request->headers.push_back(static_cast<http2Header&&>(item))) {
                return false;
            }
        }
        return true;
    }

    bool validateTrailers(const ftl::vector<hpackField>& fields) const noexcept {
        for (usize i = 0; i < fields.size(); ++i) {
            const hpackField& field = fields[i];
            if (!http2Detail::validTrailerName(field.name.data(),
                                               field.name.size())) {
                return false;
            }
            if (http2Detail::equalsLiteral(field.name.data(),
                                           field.name.size(), "te")) {
                if (!http2Detail::equalsIgnoreCase(
                        field.value.data(), field.value.size(), "trailers",
                        8u)) {
                    return false;
                }
            }
            for (usize j = 0; j < field.value.size(); ++j) {
                const char c = field.value.data()[j];
                if (c == '\0' || c == '\r' || c == '\n') {
                    return false;
                }
            }
            if (field.value.size() > 0) {
                const char first = field.value.data()[0];
                const char last = field.value.data()[field.value.size() - 1u];
                if (first == ' ' || first == '\t' || last == ' ' ||
                    last == '\t') {
                    return false;
                }
            }
        }
        return true;
    }

    void trigger413(streamRecord& stream) noexcept {
        if (stream.responseStarted) {
            return;
        }
        stream.rejected = true;
        stream.request.body.clear();
        http2Response response;
        response.status(413u);
        response.header("content-type", "text/plain");
        response.body("413 Payload Too Large\n");
        sendResponse(stream, response);
    }

    void dispatchRequest(streamRecord& stream) noexcept {
        if (stream.requestDispatched || stream.rejected) {
            return;
        }
        if (config_.maxRequests != 0 &&
            dispatchedRequests_ >= config_.maxRequests) {
            streamError(stream.id, http2Error::refusedStream);
            return;
        }
        ++dispatchedRequests_;
        stream.requestDispatched = true;
        http2Response response;
        if (handler_ == nullptr) {
            response.status(404u);
            response.header("content-type", "text/plain");
            response.body("404 Not Found\n");
        } else {
            handler_(stream.request, response, handlerContext_);
        }
        sendResponse(stream, response);
    }

    void sendHeaderBlock(u32 streamId, const u8* block, usize blockLength,
                         bool endStream) noexcept {
        const usize maxPayload = static_cast<usize>(peerMaxFrameSize_);
        usize offset = 0;
        bool first = true;
        do {
            const usize remaining = blockLength - offset;
            const usize chunk = remaining > maxPayload ? maxPayload : remaining;
            const bool last = offset + chunk == blockLength;
            u8 flags = 0;
            if (last) {
                flags = static_cast<u8>(flags | http2FlagEndHeaders);
            }
            if (first && endStream) {
                flags = static_cast<u8>(flags | http2FlagEndStream);
            }
            (void)writeFrame(first ? http2FrameType::headers
                                   : http2FrameType::continuation,
                             flags, streamId, block + offset, chunk);
            offset += chunk;
            first = false;
            if (offset >= blockLength) {
                break;
            }
        } while (!outputFailed_);
    }

    void sendResponse(streamRecord& stream, http2Response& response) noexcept {
        if (stream.responseStarted || stream.resetSent) {
            return;
        }
        stream.responseStarted = true;
        ++stats_.responses;
        ++responseCount_;
        u16 statusCode = response.statusCode();
        if (statusCode < 100u || statusCode > 999u) {
            statusCode = 500u;
        }
        const bool headRequest =
            http2Detail::equalsLiteral(stream.request.method.data(),
                                       stream.request.method.size(), "HEAD");
        bool noBodyStatus =
            statusCode == 204u || statusCode == 304u ||
            (statusCode >= 100u && statusCode < 200u);

        const auto countContentLengthDigits = [](u64 value) noexcept -> usize {
            usize digits = 1u;
            while (value >= 10u) {
                value /= 10u;
                ++digits;
            }
            return digits;
        };
        const auto computeHeaderListBytes = [&]() noexcept -> usize {
            usize total = 32u + 7u + 3u;
            bool hasContentLength = false;
            for (usize i = 0; i < response.headers_.size(); ++i) {
                const http2Header& header = response.headers_[i];
                if (!http2Detail::validHeaderName(header.name.data(),
                                                  header.name.size()) ||
                    !http2Detail::validHeaderValue(header.value.data(),
                                                   header.value.size())) {
                    continue;
                }
                if (http2Detail::equalsLiteral(header.name.data(),
                                               header.name.size(),
                                               "content-length")) {
                    hasContentLength = true;
                    continue;
                }
                if (http2Detail::isConnectionSpecific(header.name.data(),
                                                      header.name.size())) {
                    continue;
                }
                if (http2Detail::equalsLiteral(header.name.data(),
                                               header.name.size(), "te")) {
                    if (!http2Detail::equalsIgnoreCase(
                            header.value.data(), header.value.size(),
                            "trailers", 8u)) {
                        continue;
                    }
                }
                total += 32u + header.name.size() + header.value.size();
            }
            if (hasContentLength && !noBodyStatus) {
                total += 32u + 14u +
                         countContentLengthDigits(
                             static_cast<u64>(response.body_.size()));
            }
            return total;
        };

        if (peerMaxHeaderListSize_ != 0 &&
            computeHeaderListBytes() >
                static_cast<usize>(peerMaxHeaderListSize_)) {
            response.reset();
            response.status(500u);
            response.header("content-type", "text/plain");
            response.body("500 Internal Server Error\n");
            statusCode = 500u;
            noBodyStatus = false;
        }

        char statusText[4];
        statusText[0] = static_cast<char>('0' + (statusCode / 100u) % 10u);
        statusText[1] = static_cast<char>('0' + (statusCode / 10u) % 10u);
        statusText[2] = static_cast<char>('0' + statusCode % 10u);
        statusText[3] = '\0';

        u64 contentLengthValue = static_cast<u64>(response.body_.size());
        char contentLengthText[24];
        usize contentLengthLength = 0;
        if (contentLengthValue == 0u) {
            contentLengthText[0] = '0';
            contentLengthLength = 1u;
        } else {
            char reversed[24];
            usize reversedLength = 0;
            while (contentLengthValue != 0u) {
                reversed[reversedLength++] =
                    static_cast<char>('0' + contentLengthValue % 10u);
                contentLengthValue /= 10u;
            }
            while (reversedLength != 0u) {
                contentLengthText[contentLengthLength++] =
                    reversed[--reversedLength];
            }
        }

        ftl::vector<hpackFieldView> views;
        if (!views.reserve(response.headers_.size() + 2u)) {
            connectionError(http2Error::internalError);
            return;
        }
        hpackFieldView statusView;
        statusView.name = ":status";
        statusView.nameLength = 7u;
        statusView.value = statusText;
        statusView.valueLength = 3u;
        statusView.sensitive = false;
        (void)views.push_back(statusView);
        bool userHasContentLength = false;
        for (usize i = 0; i < response.headers_.size(); ++i) {
            const http2Header& header = response.headers_[i];
            if (!http2Detail::validHeaderName(header.name.data(),
                                              header.name.size()) ||
                !http2Detail::validHeaderValue(header.value.data(),
                                               header.value.size())) {
                continue;
            }
            if (http2Detail::equalsLiteral(header.name.data(),
                                           header.name.size(),
                                           "content-length")) {
                userHasContentLength = true;
                continue;
            }
            if (http2Detail::isConnectionSpecific(header.name.data(),
                                                  header.name.size())) {
                continue;
            }
            if (http2Detail::equalsLiteral(header.name.data(),
                                           header.name.size(), "te")) {
                if (!http2Detail::equalsIgnoreCase(
                        header.value.data(), header.value.size(), "trailers",
                        8u)) {
                    continue;
                }
            }
            hpackFieldView view;
            view.name = header.name.data();
            view.nameLength = header.name.size();
            view.value = header.value.data();
            view.valueLength = header.value.size();
            view.sensitive = false;
            if (!views.push_back(view)) {
                connectionError(http2Error::internalError);
                return;
            }
        }
        if (userHasContentLength && !noBodyStatus) {
            hpackFieldView lengthView;
            lengthView.name = "content-length";
            lengthView.nameLength = 14u;
            lengthView.value = contentLengthText;
            lengthView.valueLength = contentLengthLength;
            lengthView.sensitive = false;
            if (!views.push_back(lengthView)) {
                connectionError(http2Error::internalError);
                return;
            }
        }
        ftl::vector<u8> block;
        if (!encoder_.encode(views.data(), views.size(), &block)) {
            connectionError(http2Error::internalError);
            return;
        }
        const bool suppressBody = headRequest || noBodyStatus;
        const usize bodyLength = suppressBody ? 0u : response.body_.size();
        const bool endOnHeaders = bodyLength == 0;
        sendHeaderBlock(stream.id, block.data(), block.size(), endOnHeaders);
        if (endOnHeaders) {
            stream.responseDone = true;
            stream.localEnded = true;
            updateStreamState(stream);
            afterResponseStatus(stream, statusCode);
            enforceRequestLimit();
            return;
        }
        stream.responseBody =
            static_cast<ftl::vector<u8>&&>(response.body_);
        if (stream.responseBody.size() != bodyLength) {
            connectionError(http2Error::internalError);
            return;
        }
        stream.bodyLease =
            static_cast<http2BodyLease&&>(response.bodyLease_);
        stream.responseOffset = 0;
        flushAllStreams();
        afterResponseStatus(stream, statusCode);
        enforceRequestLimit();
    }

    void enforceRequestLimit() noexcept {
        if (config_.maxRequests == 0 ||
            responseCount_ < config_.maxRequests || draining_ ||
            goAwaySent_ || connectionError_) {
            return;
        }
        shutdown(http2Error::none);
    }

    void afterResponseStatus(streamRecord& stream, u16 statusCode) noexcept {
        (void)stream;
        if (statusCode == 404u) {
            ++stats_.notFound;
        } else if (statusCode == 413u) {
            ++stats_.payloadTooLarge;
        } else if (statusCode == 431u) {
            ++stats_.headersTooLarge;
        } else if (statusCode >= 400u && statusCode < 500u) {
            ++stats_.badRequests;
        }
    }

    void finishHeaderBlock() noexcept {
        if (headerBlockStreamId_ == 0) {
            return;
        }
        const u32 streamId = headerBlockStreamId_;
        const bool endStream = headerBlockEndStream_;
        const bool trailers = headerBlockTrailers_;
        const bool newStream = headerBlockNewStream_;
        const bool reject = headerBlockReject_;
        const bool selfDependency = headerBlockSelfDependency_;
        headerBlockStreamId_ = 0;
        headerBlockEndStream_ = false;
        headerBlockTrailers_ = false;
        headerBlockNewStream_ = false;
        headerBlockReject_ = false;
        headerBlockSelfDependency_ = false;

        ftl::vector<hpackField> fields;
        const hpackError decodeError =
            decoder_.decode(headerBlock_.data(), headerBlock_.size(), &fields);
        headerBlock_.clear();
        if (decodeError != hpackError::none) {
            connectionError(http2Error::compressionError);
            return;
        }
        if (reject) {
            sendResetFrame(streamId, http2Error::refusedStream);
            ++stats_.resets;
            return;
        }
        if (selfDependency) {
            if (trailers) {
                streamError(streamId, http2Error::protocolError);
            } else {
                sendResetFrame(streamId, http2Error::protocolError);
                ++stats_.resets;
                ++stats_.errors;
                lastError_ = http2Error::protocolError;
            }
            return;
        }
        if (trailers) {
            const usize index = findStreamIndex(streamId);
            if (index == static_cast<usize>(-1)) {
                return;
            }
            if (!validateTrailers(fields)) {
                streamError(streamId, http2Error::protocolError);
                return;
            }
            streamRecord& stream = streams_[index];
            for (usize i = 0; i < fields.size(); ++i) {
                http2Header item;
                item.name = fields[i].name;
                item.value = fields[i].value;
                if (!stream.request.headers.push_back(
                        static_cast<http2Header&&>(item))) {
                    connectionError(http2Error::internalError);
                    return;
                }
            }
            if (!endStream) {
                streamError(streamId, http2Error::protocolError);
                return;
            }
            stream.remoteEnded = true;
            updateStreamState(stream);
            if (!stream.rejected && stream.hasContentLength &&
                static_cast<u64>(stream.request.body.size()) !=
                    stream.expectedContentLength) {
                streamError(streamId, http2Error::protocolError);
                return;
            }
            if (!stream.requestDispatched && !stream.rejected) {
                dispatchRequest(stream);
            }
            return;
        }
        if (!newStream) {
            connectionError(http2Error::protocolError);
            return;
        }
        const hpackError validation =
            hpackValidateHeaderList(fields, true);
        if (validation != hpackError::none) {
            sendResetFrame(streamId, http2Error::protocolError);
            ++stats_.resets;
            ++stats_.errors;
            lastError_ = http2Error::protocolError;
            return;
        }
        u64 contentLength = 0;
        bool hasContentLength = false;
        if (!parseContentLength(fields, &contentLength, &hasContentLength)) {
            sendResetFrame(streamId, http2Error::protocolError);
            ++stats_.resets;
            ++stats_.errors;
            lastError_ = http2Error::protocolError;
            return;
        }
        streamRecord record;
        record.id = streamId;
        record.state = http2StreamState::open;
        record.headersReceived = true;
        record.hasContentLength = hasContentLength;
        record.expectedContentLength = contentLength;
        record.sendWindow = static_cast<i64>(peerInitialWindowSize_);
        record.recvWindow = static_cast<i64>(localInitialWindowSize_);
        record.request.streamId = streamId;
        if (!buildRequest(fields, &record.request)) {
            connectionError(http2Error::internalError);
            return;
        }
        record.remoteEnded = endStream;
        updateStreamState(record);
        if (!streams_.push_back(static_cast<streamRecord&&>(record))) {
            connectionError(http2Error::internalError);
            return;
        }
        ++stats_.streamsOpened;
        ++stats_.requests;
        const usize index = streams_.size() - 1u;
        streamRecord& stream = streams_[index];
        const usize maxBody = config_.maxBodyBytes;
        if (maxBody != 0 && hasContentLength &&
            contentLength > static_cast<u64>(maxBody)) {
            stream.rejected = true;
            trigger413(stream);
            return;
        }
        if (endStream) {
            if (!stream.rejected && stream.hasContentLength &&
                static_cast<u64>(stream.request.body.size()) !=
                    stream.expectedContentLength) {
                streamError(streamId, http2Error::protocolError);
                return;
            }
            dispatchRequest(stream);
        }
    }

    void handleData(const http2FrameHeader& header, const u8* payload) noexcept {
        if (header.streamId == 0) {
            connectionError(http2Error::protocolError);
            return;
        }
        usize offset = 0;
        u32 padding = 0;
        if ((header.flags & http2FlagPadded) != 0) {
            if (header.length < 1u) {
                connectionError(http2Error::protocolError);
                return;
            }
            padding = payload[0];
            offset = 1u;
        }
        if (static_cast<usize>(padding) > static_cast<usize>(header.length) -
                                           offset) {
            connectionError(http2Error::protocolError);
            return;
        }
        const usize dataLength = static_cast<usize>(header.length) - offset -
                                 static_cast<usize>(padding);
        const u8* data = payload + offset;
        if (static_cast<i64>(header.length) > connectionRecvWindow_) {
            connectionError(http2Error::flowControlError);
            return;
        }
        const usize index = findStreamIndex(header.streamId);
        if (index == static_cast<usize>(-1)) {
            if (header.streamId > lastClientStreamId_) {
                connectionError(http2Error::protocolError);
                return;
            }
            connectionRecvWindow_ -= static_cast<i64>(header.length);
            connectionRecvWindow_ += static_cast<i64>(header.length);
            sendWindowUpdate(0, header.length);
            sendResetFrame(header.streamId, http2Error::streamClosed);
            ++stats_.resets;
            return;
        }
        streamRecord& stream = streams_[index];
        if (stream.remoteEnded) {
            streamError(stream.id, http2Error::streamClosed);
            return;
        }
        if (static_cast<i64>(header.length) > stream.recvWindow) {
            streamError(stream.id, http2Error::flowControlError);
            return;
        }
        connectionRecvWindow_ -= static_cast<i64>(header.length);
        stream.recvWindow -= static_cast<i64>(header.length);
        if (!stream.rejected) {
            if (stream.hasContentLength) {
                const u64 currentBody =
                    static_cast<u64>(stream.request.body.size());
                if (currentBody > stream.expectedContentLength ||
                    static_cast<u64>(dataLength) >
                        stream.expectedContentLength - currentBody) {
                    connectionRecvWindow_ += static_cast<i64>(header.length);
                    sendWindowUpdate(0, header.length);
                    streamError(stream.id, http2Error::protocolError);
                    return;
                }
            }
            if (dataLength != 0) {
                const usize maxBody = config_.maxBodyBytes;
                if (maxBody != 0 &&
                    (stream.request.body.size() > maxBody ||
                     dataLength > maxBody - stream.request.body.size())) {
                    stream.rejected = true;
                    trigger413(stream);
                } else {
                    const usize oldSize = stream.request.body.size();
                    if (dataLength > static_cast<usize>(-1) - oldSize ||
                        !stream.request.body.resize(oldSize + dataLength)) {
                        connectionError(http2Error::internalError);
                        return;
                    }
                    ftl::mem::Copy(stream.request.body.data() + oldSize, data,
                                   dataLength);
                }
            }
        }
        const bool endStream = (header.flags & http2FlagEndStream) != 0;
        if (endStream) {
            if (!stream.rejected && stream.hasContentLength &&
                static_cast<u64>(stream.request.body.size()) !=
                    stream.expectedContentLength) {
                connectionRecvWindow_ += static_cast<i64>(header.length);
                sendWindowUpdate(0, header.length);
                streamError(stream.id, http2Error::protocolError);
                return;
            }
            stream.remoteEnded = true;
            updateStreamState(stream);
            if (!stream.requestDispatched && !stream.rejected) {
                dispatchRequest(stream);
            }
        }
        if (header.length != 0) {
            connectionRecvWindow_ += static_cast<i64>(header.length);
            sendWindowUpdate(0, header.length);
            if (!stream.remoteEnded &&
                stream.state != http2StreamState::closed) {
                stream.recvWindow += static_cast<i64>(header.length);
                sendWindowUpdate(stream.id, header.length);
            }
        }
    }

    void handleHeaders(const http2FrameHeader& header,
                       const u8* payload) noexcept {
        if (header.streamId == 0) {
            connectionError(http2Error::protocolError);
            return;
        }
        usize offset = 0;
        u32 padding = 0;
        bool selfDependency = false;
        if ((header.flags & http2FlagPadded) != 0) {
            if (header.length < 1u) {
                connectionError(http2Error::protocolError);
                return;
            }
            padding = payload[0];
            offset = 1u;
        }
        if ((header.flags & http2FlagPriority) != 0) {
            if (static_cast<usize>(header.length) - offset < 5u) {
                connectionError(http2Error::frameSizeError);
                return;
            }
            const u32 dependency = http2ReadU32(payload + offset) & 0x7FFFFFFFu;
            offset += 5u;
            if (dependency == header.streamId) {
                selfDependency = true;
            }
        }
        if (static_cast<usize>(padding) > static_cast<usize>(header.length) -
                                           offset) {
            connectionError(http2Error::protocolError);
            return;
        }
        const usize fragmentLength = static_cast<usize>(header.length) -
                                     offset - static_cast<usize>(padding);
        const u8* fragment = payload + offset;
        const bool endStream = (header.flags & http2FlagEndStream) != 0;
        const bool endHeaders = (header.flags & http2FlagEndHeaders) != 0;
        bool newStream = false;
        bool trailers = false;
        bool reject = false;
        if (header.streamId > lastClientStreamId_) {
            if ((header.streamId & 1u) == 0u) {
                connectionError(http2Error::protocolError);
                return;
            }
            newStream = true;
            lastClientStreamId_ = header.streamId;
            if (config_.maxConcurrentStreams == 0 ||
                streams_.size() >= static_cast<usize>(
                                      config_.maxConcurrentStreams) ||
                draining_ || goAwayReceived_) {
                reject = true;
            }
        } else {
            const usize index = findStreamIndex(header.streamId);
            if (index == static_cast<usize>(-1)) {
                connectionError(http2Error::protocolError);
                return;
            }
            streamRecord& stream = streams_[index];
            if (stream.remoteEnded) {
                streamError(stream.id, http2Error::streamClosed);
                return;
            }
            if (!endStream) {
                streamError(stream.id, http2Error::protocolError);
                return;
            }
            trailers = true;
        }
        headerBlockStreamId_ = header.streamId;
        headerBlockEndStream_ = endStream;
        headerBlockTrailers_ = trailers;
        headerBlockNewStream_ = newStream;
        headerBlockReject_ = reject;
        headerBlockSelfDependency_ = selfDependency;
        headerBlock_.clear();
        if (!appendHeaderFragment(fragment, fragmentLength)) {
            return;
        }
        if (endHeaders) {
            finishHeaderBlock();
        }
    }

    void handleContinuation(const http2FrameHeader& header,
                            const u8* payload) noexcept {
        if (headerBlockStreamId_ == 0 ||
            header.streamId != headerBlockStreamId_) {
            connectionError(http2Error::protocolError);
            return;
        }
        if (!appendHeaderFragment(payload, header.length)) {
            return;
        }
        if ((header.flags & http2FlagEndHeaders) != 0) {
            finishHeaderBlock();
        }
    }

    void handleSettings(const http2FrameHeader& header,
                        const u8* payload) noexcept {
        if (header.streamId != 0) {
            connectionError(http2Error::protocolError);
            return;
        }
        const bool ack = (header.flags & http2FlagAck) != 0;
        if (ack) {
            if (header.length != 0) {
                connectionError(http2Error::frameSizeError);
                return;
            }
            if (!sentSettings_) {
                connectionError(http2Error::protocolError);
                return;
            }
            peerAckedSettings_ = true;
            return;
        }
        if (!receivedFirstSettings_) {
            receivedFirstSettings_ = true;
        }
        if ((header.length % 6u) != 0u) {
            connectionError(http2Error::frameSizeError);
            return;
        }
        bool windowChanged = false;
        u32 newInitialWindow = peerInitialWindowSize_;
        for (usize offset = 0; offset < static_cast<usize>(header.length);
             offset += 6u) {
            const u16 id = http2ReadU16(payload + offset);
            const u32 value = http2ReadU32(payload + offset + 2u);
            switch (id) {
                case 0x1:
                    peerHeaderTableSize_ = value;
                    encoder_.setMaxTableSize(value);
                    break;
                case 0x2:
                    if (value > 1u) {
                        connectionError(http2Error::protocolError);
                        return;
                    }
                    peerEnablePush_ = value != 0u;
                    break;
                case 0x3:
                    peerMaxConcurrentStreams_ = value;
                    break;
                case 0x4:
                    if (value > http2MaxWindowSize) {
                        connectionError(http2Error::flowControlError);
                        return;
                    }
                    newInitialWindow = value;
                    windowChanged = true;
                    break;
                case 0x5:
                    if (value < http2DefaultFrameSize ||
                        value > http2MaxAllowedFrameSize) {
                        connectionError(http2Error::protocolError);
                        return;
                    }
                    peerMaxFrameSize_ = value;
                    break;
                case 0x6:
                    peerMaxHeaderListSize_ = value;
                    break;
                default:
                    break;
            }
        }
        if (windowChanged) {
            const i64 delta = static_cast<i64>(newInitialWindow) -
                              static_cast<i64>(peerInitialWindowSize_);
            peerInitialWindowSize_ = newInitialWindow;
            for (usize i = 0; i < streams_.size(); ++i) {
                streams_[i].sendWindow += delta;
                if (streams_[i].sendWindow >
                    static_cast<i64>(http2MaxWindowSize)) {
                    connectionError(http2Error::flowControlError);
                    return;
                }
            }
        }
        sendSettingsAck();
        flushAllStreams();
    }

    void handlePing(const http2FrameHeader& header,
                    const u8* payload) noexcept {
        if (header.streamId != 0) {
            connectionError(http2Error::protocolError);
            return;
        }
        if (header.length != 8u) {
            connectionError(http2Error::frameSizeError);
            return;
        }
        if ((header.flags & http2FlagAck) != 0) {
            return;
        }
        (void)writeFrame(http2FrameType::ping, http2FlagAck, 0, payload, 8u);
    }

    void handleGoAway(const http2FrameHeader& header,
                      const u8* payload) noexcept {
        if (header.streamId != 0) {
            connectionError(http2Error::protocolError);
            return;
        }
        if (header.length < 8u) {
            connectionError(http2Error::frameSizeError);
            return;
        }
        const u32 lastStreamId = http2ReadU32(payload) & 0x7FFFFFFFu;
        const u32 code = http2ReadU32(payload + 4u);
        goAwayReceived_ = true;
        peerLastStreamId_ = lastStreamId;
        ++stats_.goAways;
        if (code != 0u) {
            lastError_ = static_cast<http2Error>(code);
        }
        maybeFinishDrain();
    }

    void handleRstStream(const http2FrameHeader& header,
                         const u8* payload) noexcept {
        (void)payload;
        if (header.streamId == 0) {
            connectionError(http2Error::protocolError);
            return;
        }
        if (header.length != 4u) {
            connectionError(http2Error::frameSizeError);
            return;
        }
        const usize index = findStreamIndex(header.streamId);
        if (index == static_cast<usize>(-1)) {
            if (header.streamId > lastClientStreamId_) {
                connectionError(http2Error::protocolError);
            }
            return;
        }
        (void)streams_.erase(index);
        ++stats_.resets;
    }

    void handlePriority(const http2FrameHeader& header,
                        const u8* payload) noexcept {
        if (header.streamId == 0) {
            connectionError(http2Error::protocolError);
            return;
        }
        if (header.length != 5u) {
            connectionError(http2Error::frameSizeError);
            return;
        }
        const u32 dependency = http2ReadU32(payload) & 0x7FFFFFFFu;
        if (dependency == header.streamId) {
            streamError(header.streamId, http2Error::protocolError);
        }
    }

    void handleWindowUpdate(const http2FrameHeader& header,
                            const u8* payload) noexcept {
        if (header.length != 4u) {
            connectionError(http2Error::frameSizeError);
            return;
        }
        const u32 increment = http2ReadU32(payload) & 0x7FFFFFFFu;
        if (increment == 0u) {
            if (header.streamId == 0) {
                connectionError(http2Error::protocolError);
            } else {
                streamError(header.streamId, http2Error::protocolError);
            }
            return;
        }
        if (header.streamId == 0) {
            const i64 next = connectionSendWindow_ +
                             static_cast<i64>(increment);
            if (next > static_cast<i64>(http2MaxWindowSize)) {
                connectionError(http2Error::flowControlError);
                return;
            }
            connectionSendWindow_ = next;
            flushAllStreams();
            return;
        }
        const usize index = findStreamIndex(header.streamId);
        if (index == static_cast<usize>(-1)) {
            if (header.streamId > lastClientStreamId_) {
                connectionError(http2Error::protocolError);
            }
            return;
        }
        streamRecord& stream = streams_[index];
        if (stream.localEnded || stream.resetSent) {
            return;
        }
        const i64 next = stream.sendWindow + static_cast<i64>(increment);
        if (next > static_cast<i64>(http2MaxWindowSize)) {
            streamError(stream.id, http2Error::flowControlError);
            return;
        }
        stream.sendWindow = next;
        flushAllStreams();
    }

    void handleHeadersFrame(const http2FrameHeader& header,
                            const u8* payload) noexcept {
        handleHeaders(header, payload);
    }

    void handleFrame(const http2FrameHeader& header,
                     const u8* payload) noexcept {
        if (headerBlockStreamId_ != 0 &&
            header.type != http2FrameType::continuation) {
            connectionError(http2Error::protocolError);
            return;
        }
        if (!receivedFirstSettings_) {
            if (header.type != http2FrameType::settings) {
                connectionError(http2Error::protocolError);
                return;
            }
            if ((header.flags & http2FlagAck) != 0) {
                connectionError(http2Error::protocolError);
                return;
            }
        }
        switch (header.type) {
            case http2FrameType::data:
                handleData(header, payload);
                break;
            case http2FrameType::headers:
                handleHeadersFrame(header, payload);
                break;
            case http2FrameType::priority:
                handlePriority(header, payload);
                break;
            case http2FrameType::rstStream:
                handleRstStream(header, payload);
                break;
            case http2FrameType::settings:
                handleSettings(header, payload);
                break;
            case http2FrameType::pushPromise:
                connectionError(http2Error::protocolError);
                break;
            case http2FrameType::ping:
                handlePing(header, payload);
                break;
            case http2FrameType::goaway:
                handleGoAway(header, payload);
                break;
            case http2FrameType::windowUpdate:
                handleWindowUpdate(header, payload);
                break;
            case http2FrameType::continuation:
                handleContinuation(header, payload);
                break;
            default:
                break;
        }
    }

    http2SessionConfig config_;
    http2RequestHandler handler_;
    void* handlerContext_;
    hpackDecoder decoder_;
    hpackEncoder encoder_;
    ftl::vector<u8> input_;
    usize inputOffset_;
    ftl::vector<u8> output_;
    ftl::vector<streamRecord> streams_;
    ftl::vector<u8> headerBlock_;
    u32 headerBlockStreamId_;
    bool headerBlockEndStream_;
    bool headerBlockTrailers_;
    bool headerBlockNewStream_;
    bool headerBlockReject_;
    bool headerBlockSelfDependency_;
    u32 lastClientStreamId_;
    u32 peerLastStreamId_;
    usize prefaceOffset_;
    bool started_;
    bool prefaceDone_;
    bool receivedFirstSettings_;
    bool sentSettings_;
    bool peerAckedSettings_;
    bool closed_;
    bool closeRequested_;
    bool connectionError_;
    bool draining_;
    bool goAwaySent_;
    bool goAwayReceived_;
    bool outputFailed_;
    http2Error lastError_;
    u32 localInitialWindowSize_;
    i64 connectionSendWindow_;
    i64 connectionRecvWindow_;
    u32 peerHeaderTableSize_;
    bool peerEnablePush_;
    u32 peerMaxConcurrentStreams_;
    u32 peerInitialWindowSize_;
    u32 peerMaxFrameSize_;
    u32 peerMaxHeaderListSize_;
    u32 responseCount_;
    u32 dispatchedRequests_;
    http2SessionStats stats_;
};

struct http2ServerOptions {
    ftl::string host{"127.0.0.1"};
    u16 port = 8080u;
    u32 workers = 1u;
    int backlog = 1024;
    usize maxConnections = 256u;
    usize maxBodyBytes = 1024u * 1024u;
    usize maxHeaderListSize = 65536u;
    u32 maxHeaderBlockSize = 256u * 1024u;
    u32 initialWindowSize = http2DefaultWindowSize;
    u32 maxFrameSize = http2DefaultFrameSize;
    u32 maxConcurrentStreams = 100u;
    u32 headerTableSize = hpackDefaultTableSize;
    usize maxOutputBytes = 8u * 1024u * 1024u;
    usize bufferBlockSize = 8192u;
    u64 headerTimeoutMs = 5000u;
    u64 bodyTimeoutMs = 15000u;
    u64 readTimeoutMs = 30000u;
    u64 writeTimeoutMs = 10000u;
    u64 processingTimeoutMs = 30000u;
    u64 idleTimeoutMs = 30000u;
    bool reusePort = true;
    bool tcpNoDelay = true;
    void* context = nullptr;
};

struct http2ServerStats {
    u64 requests = 0;
    u64 responses = 0;
    u64 bytesReceived = 0;
    u64 bytesSent = 0;
    u64 framesReceived = 0;
    u64 framesSent = 0;
    u64 streamsOpened = 0;
    u64 streamsReset = 0;
    u64 goAways = 0;
    u64 errors = 0;
    u64 notFound = 0;
    u64 payloadTooLarge = 0;
    u64 badRequests = 0;
    u64 headersTooLarge = 0;
    u64 activeConnections = 0;
    u64 activeStreams = 0;
    u64 connectionsAccepted = 0;
    u64 connectionsClosed = 0;
};

class http2Server;
class http2ServerSettings;

namespace detail {

struct http2ConnState {
    http2Session session;
    bool active = false;
    bool counted = false;
    u64 connectionId = 0;
    u64 lastBytesIn = 0;
    u64 lastBytesOut = 0;
    u64 lastFramesIn = 0;
    u64 lastFramesOut = 0;
    u64 lastRequests = 0;
    u64 lastResponses = 0;
    u64 lastStreamsOpened = 0;
    u64 lastResets = 0;
    u64 lastGoAways = 0;
    u64 lastErrors = 0;
    u64 lastNotFound = 0;
    u64 lastPayloadTooLarge = 0;
    u64 lastBadRequests = 0;
    u64 lastHeadersTooLarge = 0;
    u64 lastActiveStreams = 0;
};

struct http2ServerHandler {
    http2Server* server_ = nullptr;
    http2ConnState* states_ = nullptr;
    usize stateCount_ = 0;

    void OnWorkerStart(ftl::net::WorkerContext& worker) noexcept;
    void OnWorkerStop(ftl::net::WorkerContext& worker) noexcept;
    void OnOpen(ftl::net::WorkerContext& worker,
                ftl::net::Connection& conn) noexcept;
    usize OnData(ftl::net::WorkerContext& worker, ftl::net::Connection& conn,
                 ftl::net::ByteSpan data) noexcept;
    void OnClose(ftl::net::WorkerContext& worker, ftl::net::Connection& conn,
                 ftl::net::CloseReason reason) noexcept;
    void flushOutput(http2ConnState& state,
                     ftl::net::Connection& conn) noexcept;
    void updateStats(http2ConnState& state) noexcept;
};

} // namespace detail

class http2ServerSettings {
public:
    http2ServerSettings() noexcept = default;
    http2ServerSettings(const http2ServerSettings&) = delete;
    http2ServerSettings& operator=(const http2ServerSettings&) = delete;

    http2ServerSettings& bind(const char* ip) noexcept;
    http2ServerSettings& bind(const char* ip, u16 listenPort) noexcept;
    http2ServerSettings& address(const ftl::net::Address& value) noexcept;
    http2ServerSettings& port(u16 value) noexcept;
    http2ServerSettings& workers(u32 value) noexcept;
    http2ServerSettings& backlog(int value) noexcept;
    http2ServerSettings& maxConnections(usize value) noexcept;
    http2ServerSettings& maxBody(usize value) noexcept;
    http2ServerSettings& maxHeaderList(usize value) noexcept;
    http2ServerSettings& maxHeaderBlock(u32 value) noexcept;
    http2ServerSettings& maxFrameSize(u32 value) noexcept;
    http2ServerSettings& initialWindowSize(u32 value) noexcept;
    http2ServerSettings& maxConcurrentStreams(u32 value) noexcept;
    http2ServerSettings& headerTableSize(u32 value) noexcept;
    http2ServerSettings& settings(const http2Settings& value) noexcept;
    http2ServerSettings& maxOutputBytes(usize value) noexcept;
    http2ServerSettings& bufferBlockSize(usize value) noexcept;
    http2ServerSettings& headerTimeoutMs(u64 value) noexcept;
    http2ServerSettings& bodyTimeoutMs(u64 value) noexcept;
    http2ServerSettings& readTimeoutMs(u64 value) noexcept;
    http2ServerSettings& writeTimeoutMs(u64 value) noexcept;
    http2ServerSettings& processingTimeoutMs(u64 value) noexcept;
    http2ServerSettings& idleTimeoutMs(u64 value) noexcept;
    http2ServerSettings& timeouts(u64 headerMs, u64 readMs, u64 writeMs,
                                  u64 idleMs) noexcept;
    http2ServerSettings& reusePort(bool value) noexcept;
    http2ServerSettings& tcpNoDelay(bool value) noexcept;
    http2ServerSettings& context(void* value) noexcept;
    [[nodiscard]] const http2ServerOptions& value() const noexcept;

private:
    friend class http2Server;
    template <typename Mutator>
    http2ServerSettings& apply(Mutator mutator) noexcept;

    http2Server* owner_ = nullptr;
};

class http2Server {
public:
    http2Server() noexcept
        : set(), options_(), configSnapshot_(), handlerSnapshot_(nullptr),
          contextSnapshot_(nullptr), backend_(), lifecycleMutex_(), running_(0),
          requests_(0), responses_(0), bytesReceived_(0), bytesSent_(0),
          framesReceived_(0), framesSent_(0), streamsOpened_(0), resets_(0),
          goAways_(0), errors_(0), notFound_(0), payloadTooLarge_(0),
          badRequests_(0), headersTooLarge_(0), activeConnections_(0),
          activeStreams_(0), connectionsAccepted_(0), connectionsClosed_(0),
          userHandler_(nullptr), userContext_(nullptr), boundPort_(0),
          workerCount_(0), lastError_(ftl::net::ReactorError::None) {
        set.owner_ = this;
    }

    ~http2Server() noexcept { (void)stop(); }
    http2Server(const http2Server&) = delete;
    http2Server& operator=(const http2Server&) = delete;

    ftl::net::ReactorError start() noexcept;
    ftl::net::ReactorError stop() noexcept;
    [[nodiscard]] bool isRunning() const noexcept;
    [[nodiscard]] u16 port() const noexcept { return boundPort_; }
    [[nodiscard]] u32 workerCount() const noexcept { return workerCount_; }
    [[nodiscard]] http2ServerStats stats() const noexcept;
    [[nodiscard]] ftl::net::ReactorError lastError() const noexcept {
        return lastError_;
    }
    [[nodiscard]] const http2ServerOptions& options() const noexcept {
        return options_;
    }
    [[nodiscard]] void* context() const noexcept { return options_.context; }

    http2Server& onRequest(http2RequestHandler handler) noexcept {
        return onRequest(handler, nullptr);
    }
    http2Server& onRequest(http2RequestHandler handler,
                           void* context) noexcept {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
        if (running_.load(ftl::memoryOrder::acquire) == 0 &&
            !backend_.running()) {
            userHandler_ = handler;
            userContext_ = context;
        }
        return *this;
    }

    http2ServerSettings set;

    friend struct detail::http2ServerHandler;
    friend class http2ServerSettings;

private:
    static http2SessionConfig makeSessionConfig(
        const http2ServerOptions& options) noexcept;
    void registerDelta(const http2SessionStats& current,
                       detail::http2ConnState& state) noexcept;

    http2ServerOptions options_;
    http2SessionConfig configSnapshot_;
    http2RequestHandler handlerSnapshot_;
    void* contextSnapshot_;
    ftl::net::HighloadServer<detail::http2ServerHandler> backend_;
    ftl::mt::mutex lifecycleMutex_;
    ftl::atomic<u32> running_;
    ftl::atomic<u64> requests_;
    ftl::atomic<u64> responses_;
    ftl::atomic<u64> bytesReceived_;
    ftl::atomic<u64> bytesSent_;
    ftl::atomic<u64> framesReceived_;
    ftl::atomic<u64> framesSent_;
    ftl::atomic<u64> streamsOpened_;
    ftl::atomic<u64> resets_;
    ftl::atomic<u64> goAways_;
    ftl::atomic<u64> errors_;
    ftl::atomic<u64> notFound_;
    ftl::atomic<u64> payloadTooLarge_;
    ftl::atomic<u64> badRequests_;
    ftl::atomic<u64> headersTooLarge_;
    ftl::atomic<u64> activeConnections_;
    ftl::atomic<u64> activeStreams_;
    ftl::atomic<u64> connectionsAccepted_;
    ftl::atomic<u64> connectionsClosed_;
    http2RequestHandler userHandler_;
    void* userContext_;
    u16 boundPort_;
    u32 workerCount_;
    ftl::net::ReactorError lastError_;
};

template <typename Mutator>
inline http2ServerSettings& http2ServerSettings::apply(
    Mutator mutator) noexcept {
    if (owner_ != nullptr) {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(owner_->lifecycleMutex_);
        if (owner_->running_.load(ftl::memoryOrder::acquire) == 0 &&
            !owner_->backend_.running()) {
            mutator(owner_->options_);
        }
    }
    return *this;
}

inline http2ServerSettings& http2ServerSettings::bind(const char* ip) noexcept {
    return apply([ip](http2ServerOptions& options) noexcept {
        if (ip != nullptr) {
            options.host = ftl::string(ip);
        }
    });
}

inline http2ServerSettings& http2ServerSettings::bind(
    const char* ip, u16 listenPort) noexcept {
    return apply([ip, listenPort](http2ServerOptions& options) noexcept {
        if (ip != nullptr) {
            options.host = ftl::string(ip);
        }
        options.port = listenPort;
    });
}

inline http2ServerSettings& http2ServerSettings::address(
    const ftl::net::Address& value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        char text[64];
        if (value.FormatIp(text, sizeof(text))) {
            options.host = ftl::string(text);
        }
        options.port = value.Port();
    });
}

inline http2ServerSettings& http2ServerSettings::port(u16 value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.port = value;
    });
}

inline http2ServerSettings& http2ServerSettings::workers(u32 value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.workers = value;
    });
}

inline http2ServerSettings& http2ServerSettings::backlog(int value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.backlog = value;
    });
}

inline http2ServerSettings& http2ServerSettings::maxConnections(
    usize value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.maxConnections = value;
    });
}

inline http2ServerSettings& http2ServerSettings::maxBody(
    usize value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.maxBodyBytes = value;
    });
}

inline http2ServerSettings& http2ServerSettings::maxHeaderList(
    usize value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.maxHeaderListSize = value;
    });
}

inline http2ServerSettings& http2ServerSettings::maxHeaderBlock(
    u32 value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.maxHeaderBlockSize = value;
    });
}

inline http2ServerSettings& http2ServerSettings::maxFrameSize(
    u32 value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.maxFrameSize = value;
    });
}

inline http2ServerSettings& http2ServerSettings::initialWindowSize(
    u32 value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.initialWindowSize = value;
    });
}

inline http2ServerSettings& http2ServerSettings::maxConcurrentStreams(
    u32 value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.maxConcurrentStreams = value;
    });
}

inline http2ServerSettings& http2ServerSettings::headerTableSize(
    u32 value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.headerTableSize = value;
    });
}

inline http2ServerSettings& http2ServerSettings::settings(
    const http2Settings& value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.headerTableSize = value.headerTableSize;
        options.maxConcurrentStreams = value.maxConcurrentStreams;
        options.initialWindowSize = value.initialWindowSize;
        options.maxFrameSize = value.maxFrameSize;
        options.maxHeaderListSize = value.maxHeaderListSize;
    });
}

inline http2ServerSettings& http2ServerSettings::maxOutputBytes(
    usize value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.maxOutputBytes = value;
    });
}

inline http2ServerSettings& http2ServerSettings::bufferBlockSize(
    usize value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.bufferBlockSize = value;
    });
}

inline http2ServerSettings& http2ServerSettings::headerTimeoutMs(
    u64 value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.headerTimeoutMs = value;
    });
}

inline http2ServerSettings& http2ServerSettings::bodyTimeoutMs(
    u64 value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.bodyTimeoutMs = value;
    });
}

inline http2ServerSettings& http2ServerSettings::readTimeoutMs(
    u64 value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.readTimeoutMs = value;
    });
}

inline http2ServerSettings& http2ServerSettings::writeTimeoutMs(
    u64 value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.writeTimeoutMs = value;
    });
}

inline http2ServerSettings& http2ServerSettings::processingTimeoutMs(
    u64 value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.processingTimeoutMs = value;
    });
}

inline http2ServerSettings& http2ServerSettings::idleTimeoutMs(
    u64 value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.idleTimeoutMs = value;
    });
}

inline http2ServerSettings& http2ServerSettings::timeouts(
    u64 headerMs, u64 readMs, u64 writeMs, u64 idleMs) noexcept {
    return apply([headerMs, readMs, writeMs,
                  idleMs](http2ServerOptions& options) noexcept {
        options.headerTimeoutMs = headerMs;
        options.readTimeoutMs = readMs;
        options.writeTimeoutMs = writeMs;
        options.idleTimeoutMs = idleMs;
    });
}

inline http2ServerSettings& http2ServerSettings::reusePort(
    bool value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.reusePort = value;
    });
}

inline http2ServerSettings& http2ServerSettings::tcpNoDelay(
    bool value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.tcpNoDelay = value;
    });
}

inline http2ServerSettings& http2ServerSettings::context(
    void* value) noexcept {
    return apply([value](http2ServerOptions& options) noexcept {
        options.context = value;
    });
}

inline const http2ServerOptions& http2ServerSettings::value() const noexcept {
    return owner_->options_;
}

inline http2SessionConfig http2Server::makeSessionConfig(
    const http2ServerOptions& options) noexcept {
    http2SessionConfig config;
    config.headerTableSize = options.headerTableSize;
    config.maxConcurrentStreams = options.maxConcurrentStreams;
    config.initialWindowSize = options.initialWindowSize;
    config.maxFrameSize = options.maxFrameSize;
    config.maxHeaderListSize =
        options.maxHeaderListSize > 0xFFFFFFFFull
            ? 0xFFFFFFFFu
            : static_cast<u32>(options.maxHeaderListSize);
    config.maxHeaderBlockSize = options.maxHeaderBlockSize;
    config.maxBodyBytes = options.maxBodyBytes;
    return config;
}

inline ftl::net::ReactorError http2Server::start() noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    if (running_.load(ftl::memoryOrder::acquire) != 0 ||
        backend_.running()) {
        lastError_ = ftl::net::ReactorError::Busy;
        return lastError_;
    }
    lastError_ = ftl::net::ReactorError::None;
    if (options_.maxConnections == 0 ||
        options_.maxFrameSize < http2DefaultFrameSize ||
        options_.maxFrameSize > http2MaxAllowedFrameSize ||
        options_.initialWindowSize > http2MaxWindowSize ||
        options_.backlog <= 0) {
        lastError_ = ftl::net::ReactorError::InvalidArgument;
        return lastError_;
    }
    ftl::net::Address bind;
    const char* host = options_.host.c_str();
    if (host == nullptr || host[0] == '\0' ||
        (host[0] == '*' && host[1] == '\0')) {
        bind = ftl::net::Address::AnyIpv4(options_.port);
    } else if (!ftl::net::ParseIpv4(host, &bind, options_.port) &&
               !ftl::net::ParseIpv6(host, &bind, options_.port)) {
        lastError_ = ftl::net::ReactorError::InvalidArgument;
        return lastError_;
    }
    const usize blockSize =
        options_.bufferBlockSize < 64u ? 8192u : options_.bufferBlockSize;
    configSnapshot_ = makeSessionConfig(options_);
    handlerSnapshot_ = userHandler_;
    contextSnapshot_ = userContext_;
    backend_.set.reset();
    backend_.set.address(bind)
        .port(options_.port)
        .workers(options_.workers)
        .backlog(options_.backlog)
        .maxConnections(options_.maxConnections)
        .bufferBlockSize(blockSize)
        .maxInput(0)
        .maxOutput(options_.maxOutputBytes)
        .headerTimeoutMs(options_.headerTimeoutMs)
        .bodyTimeoutMs(options_.bodyTimeoutMs)
        .readTimeoutMs(options_.readTimeoutMs)
        .writeTimeoutMs(options_.writeTimeoutMs)
        .processingTimeoutMs(options_.processingTimeoutMs)
        .idleTimeoutMs(options_.idleTimeoutMs)
        .keepAlive(0)
        .reusePort(options_.reusePort)
        .tcpNoDelay(options_.tcpNoDelay)
        .frameCodec(false)
        .context(static_cast<void*>(this));
    const ftl::net::ReactorError startError = backend_.start();
    if (startError != ftl::net::ReactorError::None) {
        lastError_ = startError;
        return startError;
    }
    boundPort_ = backend_.port();
    workerCount_ = backend_.workerCount();
    requests_.store(0, ftl::memoryOrder::relaxed);
    responses_.store(0, ftl::memoryOrder::relaxed);
    bytesReceived_.store(0, ftl::memoryOrder::relaxed);
    bytesSent_.store(0, ftl::memoryOrder::relaxed);
    framesReceived_.store(0, ftl::memoryOrder::relaxed);
    framesSent_.store(0, ftl::memoryOrder::relaxed);
    streamsOpened_.store(0, ftl::memoryOrder::relaxed);
    resets_.store(0, ftl::memoryOrder::relaxed);
    goAways_.store(0, ftl::memoryOrder::relaxed);
    errors_.store(0, ftl::memoryOrder::relaxed);
    notFound_.store(0, ftl::memoryOrder::relaxed);
    payloadTooLarge_.store(0, ftl::memoryOrder::relaxed);
    badRequests_.store(0, ftl::memoryOrder::relaxed);
    headersTooLarge_.store(0, ftl::memoryOrder::relaxed);
    activeConnections_.store(0, ftl::memoryOrder::relaxed);
    activeStreams_.store(0, ftl::memoryOrder::relaxed);
    connectionsAccepted_.store(0, ftl::memoryOrder::relaxed);
    connectionsClosed_.store(0, ftl::memoryOrder::relaxed);
    running_.store(1, ftl::memoryOrder::release);
    return ftl::net::ReactorError::None;
}

inline ftl::net::ReactorError http2Server::stop() noexcept {
    ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
    const ftl::net::ReactorError result = backend_.stop();
    running_.store(0, ftl::memoryOrder::release);
    activeConnections_.store(0, ftl::memoryOrder::relaxed);
    activeStreams_.store(0, ftl::memoryOrder::relaxed);
    boundPort_ = 0;
    workerCount_ = 0;
    return result;
}

inline bool http2Server::isRunning() const noexcept {
    return running_.load(ftl::memoryOrder::acquire) != 0 &&
           backend_.running();
}

inline http2ServerStats http2Server::stats() const noexcept {
    http2ServerStats result;
    result.requests = requests_.load(ftl::memoryOrder::relaxed);
    result.responses = responses_.load(ftl::memoryOrder::relaxed);
    result.bytesReceived = bytesReceived_.load(ftl::memoryOrder::relaxed);
    result.bytesSent = bytesSent_.load(ftl::memoryOrder::relaxed);
    result.framesReceived = framesReceived_.load(ftl::memoryOrder::relaxed);
    result.framesSent = framesSent_.load(ftl::memoryOrder::relaxed);
    result.streamsOpened = streamsOpened_.load(ftl::memoryOrder::relaxed);
    result.streamsReset = resets_.load(ftl::memoryOrder::relaxed);
    result.goAways = goAways_.load(ftl::memoryOrder::relaxed);
    result.errors = errors_.load(ftl::memoryOrder::relaxed);
    result.notFound = notFound_.load(ftl::memoryOrder::relaxed);
    result.payloadTooLarge = payloadTooLarge_.load(ftl::memoryOrder::relaxed);
    result.badRequests = badRequests_.load(ftl::memoryOrder::relaxed);
    result.headersTooLarge = headersTooLarge_.load(ftl::memoryOrder::relaxed);
    result.activeConnections =
        activeConnections_.load(ftl::memoryOrder::relaxed);
    result.activeStreams = activeStreams_.load(ftl::memoryOrder::relaxed);
    result.connectionsAccepted =
        connectionsAccepted_.load(ftl::memoryOrder::relaxed);
    result.connectionsClosed =
        connectionsClosed_.load(ftl::memoryOrder::relaxed);
    return result;
}

inline void http2Server::registerDelta(const http2SessionStats& current,
                                       detail::http2ConnState& state) noexcept {
    const auto addDelta = [](ftl::atomic<u64>& target, u64 now, u64* last) noexcept {
        if (now >= *last) {
            const u64 delta = now - *last;
            if (delta != 0) {
                (void)target.fetch_add(delta, ftl::memoryOrder::relaxed);
            }
        }
        *last = now;
    };
    addDelta(requests_, current.requests, &state.lastRequests);
    addDelta(responses_, current.responses, &state.lastResponses);
    addDelta(bytesReceived_, current.bytesIn, &state.lastBytesIn);
    addDelta(bytesSent_, current.bytesOut, &state.lastBytesOut);
    addDelta(framesReceived_, current.framesIn, &state.lastFramesIn);
    addDelta(framesSent_, current.framesOut, &state.lastFramesOut);
    addDelta(streamsOpened_, current.streamsOpened,
             &state.lastStreamsOpened);
    addDelta(resets_, current.resets, &state.lastResets);
    addDelta(goAways_, current.goAways, &state.lastGoAways);
    addDelta(errors_, current.errors, &state.lastErrors);
    addDelta(notFound_, current.notFound, &state.lastNotFound);
    addDelta(payloadTooLarge_, current.payloadTooLarge,
             &state.lastPayloadTooLarge);
    addDelta(badRequests_, current.badRequests, &state.lastBadRequests);
    addDelta(headersTooLarge_, current.headersTooLarge,
             &state.lastHeadersTooLarge);
    const u64 active = current.activeStreams;
    if (active >= state.lastActiveStreams) {
        const u64 delta = active - state.lastActiveStreams;
        if (delta != 0) {
            (void)activeStreams_.fetch_add(delta,
                                           ftl::memoryOrder::relaxed);
        }
    } else {
        const u64 delta = state.lastActiveStreams - active;
        (void)activeStreams_.fetch_sub(delta, ftl::memoryOrder::relaxed);
    }
    state.lastActiveStreams = active;
}

inline void detail::http2ServerHandler::OnWorkerStart(
    ftl::net::WorkerContext& worker) noexcept {
    server_ = static_cast<http2Server*>(worker.Config().Context);
    states_ = nullptr;
    stateCount_ = 0;
    if (server_ == nullptr) {
        return;
    }
    const usize count = worker.MaxConnections();
    if (count == 0 ||
        count > static_cast<usize>(-1) / sizeof(http2ConnState)) {
        return;
    }
    void* raw = ftl::mt::alloc(sizeof(http2ConnState) * count,
                               alignof(http2ConnState));
    if (raw == nullptr) {
        return;
    }
    http2ConnState* states = static_cast<http2ConnState*>(raw);
    for (usize i = 0; i < count; ++i) {
        ::new (ftl::Place, states + i) http2ConnState();
    }
    states_ = states;
    stateCount_ = count;
}

inline void detail::http2ServerHandler::OnWorkerStop(
    ftl::net::WorkerContext& worker) noexcept {
    (void)worker;
    if (states_ != nullptr) {
        for (usize i = 0; i < stateCount_; ++i) {
            states_[i].~http2ConnState();
        }
        ftl::mt::dealloc(states_);
    }
    states_ = nullptr;
    stateCount_ = 0;
    server_ = nullptr;
}

inline void detail::http2ServerHandler::flushOutput(
    http2ConnState& state, ftl::net::Connection& conn) noexcept {
    const usize chunkLimit = 32768u;
    while (state.session.outputSize() != 0) {
        usize chunk = state.session.outputSize();
        if (chunk > chunkLimit) {
            chunk = chunkLimit;
        }
        if (!conn.send(ftl::net::ByteSpan(state.session.outputData(), chunk))) {
            state.session.clearOutput();
            conn.closeNow(ftl::net::CloseReason::OutputBackpressure);
            return;
        }
        state.session.consumeOutput(chunk);
    }
}

inline void detail::http2ServerHandler::updateStats(
    http2ConnState& state) noexcept {
    if (server_ == nullptr) {
        return;
    }
    server_->registerDelta(state.session.stats(), state);
}

inline void detail::http2ServerHandler::OnOpen(
    ftl::net::WorkerContext& worker, ftl::net::Connection& conn) noexcept {
    (void)worker;
    if (server_ == nullptr || states_ == nullptr) {
        conn.closeNow(ftl::net::CloseReason::PoolExhausted);
        return;
    }
    const usize index = static_cast<usize>(conn.Index());
    if (index >= stateCount_) {
        conn.closeNow(ftl::net::CloseReason::PoolExhausted);
        return;
    }
    http2ConnState& state = states_[index];
    state.active = true;
    state.counted = true;
    state.connectionId = conn.Id();
    state.lastBytesIn = 0;
    state.lastBytesOut = 0;
    state.lastFramesIn = 0;
    state.lastFramesOut = 0;
    state.lastRequests = 0;
    state.lastResponses = 0;
    state.lastStreamsOpened = 0;
    state.lastResets = 0;
    state.lastGoAways = 0;
    state.lastErrors = 0;
    state.lastNotFound = 0;
    state.lastPayloadTooLarge = 0;
    state.lastBadRequests = 0;
    state.lastHeadersTooLarge = 0;
    state.lastActiveStreams = 0;
    state.session.configure(server_->configSnapshot_);
    state.session.setRequestHandler(server_->handlerSnapshot_,
                                    server_->contextSnapshot_);
    state.session.start();
    (void)server_->activeConnections_.fetch_add(
        1u, ftl::memoryOrder::relaxed);
    (void)server_->connectionsAccepted_.fetch_add(
        1u, ftl::memoryOrder::relaxed);
    conn.SetPhase(ftl::net::ConnectionPhase::Read);
    flushOutput(state, conn);
    if (state.session.closeRequested()) {
        conn.closeAfterWrite(ftl::net::CloseReason::LocalClose);
    }
}

inline usize detail::http2ServerHandler::OnData(
    ftl::net::WorkerContext& worker, ftl::net::Connection& conn,
    ftl::net::ByteSpan data) noexcept {
    (void)worker;
    if (server_ == nullptr || states_ == nullptr || data.Data == nullptr ||
        data.Length == 0) {
        return data.Length;
    }
    const usize index = static_cast<usize>(conn.Index());
    if (index >= stateCount_) {
        return data.Length;
    }
    http2ConnState& state = states_[index];
    if (!state.active || state.connectionId != conn.Id()) {
        return data.Length;
    }
    state.session.onInput(data);
    updateStats(state);
    flushOutput(state, conn);
    if (state.session.closeRequested()) {
        const ftl::net::CloseReason reason =
            state.session.lastError() != http2Error::none
                ? ftl::net::CloseReason::Error
                : ftl::net::CloseReason::LocalClose;
        conn.closeAfterWrite(reason);
    }
    return data.Length;
}

inline void detail::http2ServerHandler::OnClose(
    ftl::net::WorkerContext& worker, ftl::net::Connection& conn,
    ftl::net::CloseReason reason) noexcept {
    (void)worker;
    (void)reason;
    if (states_ == nullptr || server_ == nullptr) {
        return;
    }
    const usize index = static_cast<usize>(conn.Index());
    if (index >= stateCount_) {
        return;
    }
    http2ConnState& state = states_[index];
    if (!state.active || state.connectionId != conn.Id()) {
        return;
    }
    updateStats(state);
    if (state.counted) {
        state.counted = false;
        (void)server_->activeConnections_.fetch_sub(
            1u, ftl::memoryOrder::relaxed);
        (void)server_->connectionsClosed_.fetch_add(
            1u, ftl::memoryOrder::relaxed);
    }
    state.session.reset();
    state.active = false;
}

} // namespace ftl::protocol
