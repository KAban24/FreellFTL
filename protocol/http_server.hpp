#pragma once

// HTTP/1.1 server built on the FTL core HighloadServer reactor.

#include "http_types.hpp"
#include "http_message.hpp"
#include "http_router.hpp"
#include "http_parse.hpp"
#include "http_fs.hpp"
#include "tls.hpp"
#include "http2.hpp"

namespace ftl::http {

namespace tls = ftl::protocol::tls;

class httpServer;
class httpGroup;
class httpRouteBuilder;
struct httpServerHandler;

struct httpStaticMount {
    ftl::string prefix;
    ftl::string root;
    httpStaticOptions options;
};

struct httpConnState {
    u8* headerBuf = nullptr;
    usize headerCapacity = 0;
    u8* bodyBuf = nullptr;
    usize bodyCapacity = 0;
    usize bodyLength = 0;
    u64 bodyRemaining = 0;
    bool readingBody = false;
    bool closing = false;
    bool activeCounted = false;
    u32 requestsHandled = 0;
    httpRequestState request{};
    tls::tlsServerSession* tlsSession = nullptr;
    ftl::vector<u8> tlsPlain;
    usize tlsPlainOffset = 0;
    ftl::protocol::http2Session* h2Session = nullptr;
    httpServerHandler* handler = nullptr;
    bool h2Checked = false;
};

struct httpDispatchState {
    httpServer* server = nullptr;
    httpServerHandler* handler = nullptr;
    httpRequest* request = nullptr;
    httpResponse* response = nullptr;
    httpRequestState* requestState = nullptr;
    usize middlewareIndex = 0;
    bool finalRan = false;
};

namespace detail {

inline bool httpTlsSinkWrite(void* context, const u8* data,
                             usize length) noexcept {
    ftl::net::Connection* conn =
        static_cast<ftl::net::Connection*>(context);
    return conn != nullptr &&
           conn->Send(ftl::net::ByteSpan(data, length));
}

inline bool httpTransportSend(ftl::net::Connection* conn,
                              tls::tlsServerSession* session,
                              const void* data, usize size) noexcept {
    if (conn == nullptr) {
        return false;
    }
    if (session != nullptr) {
        tls::tlsOutput sink =
            tls::tlsOutput::toCallback(&httpTlsSinkWrite, conn);
        return session->write(ftl::net::ByteSpan(data, size), sink);
    }
    return conn->Send(ftl::net::ByteSpan(data, size));
}

inline bool h2AppendBytes(ftl::vector<u8>& out, const void* data,
                         usize length) noexcept {
    if (length == 0) {
        return true;
    }
    if (data == nullptr) {
        return false;
    }
    if (!out.reserve(out.size() + length)) {
        return false;
    }
    const u8* bytes = static_cast<const u8*>(data);
    for (usize i = 0; i < length; ++i) {
        if (!out.push_back(bytes[i])) {
            return false;
        }
    }
    return true;
}

inline bool h2AppendByte(ftl::vector<u8>& out, char value) noexcept {
    return out.push_back(static_cast<u8>(value));
}

inline bool h2AppendLiteral(ftl::vector<u8>& out, const char* text,
                            usize length) noexcept {
    return h2AppendBytes(out, text, length);
}

inline void h2SetPlainError(ftl::protocol::http2Response& response,
                            u16 code) noexcept {
    response.reset();
    response.status(code);
    (void)response.header("content-type", "text/plain");
    char body[96];
    ftl::fmt::TextBuilder builder(body, sizeof(body));
    builder.AppendInt(static_cast<i64>(code));
    builder.AppendChar(' ');
    builder.Append(reasonPhrase(code));
    builder.AppendChar('\n');
    (void)response.body(builder.CStr(), builder.Length());
}

inline void h2CopyResponseHeaders(const httpResponse& source,
                                  ftl::protocol::http2Response& target) noexcept {
    char name[64];
    for (usize i = 0; i < source.headerCount(); ++i) {
        const headerField& field = source.headerAt(i);
        if (field.nameLength == 0 || field.nameLength >= sizeof(name)) {
            continue;
        }
        for (usize j = 0; j < field.nameLength; ++j) {
            char c = field.name[j];
            if (c >= 'A' && c <= 'Z') {
                c = static_cast<char>(c - 'A' + 'a');
            }
            name[j] = c;
        }
        if (ftl::protocol::http2Detail::isConnectionSpecific(
                name, static_cast<usize>(field.nameLength))) {
            continue;
        }
        if (ftl::protocol::http2Detail::equalsLiteral(
                name, static_cast<usize>(field.nameLength),
                "content-length")) {
            continue;
        }
        (void)target.header(name, static_cast<usize>(field.nameLength),
                            field.value,
                            static_cast<usize>(field.valueLength));
    }
}

inline void h2SetContentLength(ftl::protocol::http2Response& response,
                               u16 status, usize length) noexcept {
    if (status == 204u || status == 304u ||
        (status >= 100u && status < 200u)) {
        return;
    }
    char text[32];
    ftl::fmt::TextBuilder builder(text, sizeof(text));
    builder.AppendUint(static_cast<u64>(length));
    (void)response.header("content-length", builder.CStr());
}

inline constexpr u64 kH2LargeFileThreshold = 512u * 1024u;

struct httpOutput {
    ftl::net::Connection* conn = nullptr;
    tls::tlsServerSession* tlsSession = nullptr;
    char buffer[1024] = {};
    usize length = 0;
    u64 bytes = 0;
    bool ok = true;

    explicit httpOutput(ftl::net::Connection* connection,
                        tls::tlsServerSession* session = nullptr) noexcept
        : conn(connection), tlsSession(session) {}

    void flush() noexcept {
        if (!ok) {
            length = 0;
            return;
        }
        if (length == 0) {
            return;
        }
        if (httpTransportSend(conn, tlsSession, buffer, length)) {
            bytes += static_cast<u64>(length);
            length = 0;
        } else {
            ok = false;
            length = 0;
        }
    }
    void append(const char* data, usize size) noexcept {
        if (!ok || size == 0 || data == nullptr) {
            return;
        }
        if (size > sizeof(buffer) - length) {
            flush();
            if (!ok) {
                return;
            }
            if (size >= sizeof(buffer)) {
                if (httpTransportSend(conn, tlsSession, data, size)) {
                    bytes += static_cast<u64>(size);
                } else {
                    ok = false;
                }
                return;
            }
        }
        ftl::mem::Copy(buffer + length, data, size);
        length += size;
    }
    void appendUint(u64 value) noexcept {
        char temp[32];
        ftl::fmt::TextBuilder builder(temp, sizeof(temp));
        builder.AppendUint(value);
        append(builder.CStr(), builder.Length());
    }
    bool sendAll(const void* data, usize size) noexcept {
        if (!ok) {
            return false;
        }
        flush();
        if (!ok) {
            return false;
        }
        if (size == 0) {
            return true;
        }
        if (data == nullptr || conn == nullptr) {
            ok = false;
            return false;
        }
        if (!httpTransportSend(conn, tlsSession, data, size)) {
            ok = false;
            return false;
        }
        bytes += static_cast<u64>(size);
        return true;
    }
};

inline u64 httpNowMs() noexcept {
    return static_cast<u64>(ftl::time::now_ns() / 1000000ull);
}

inline bool resolveHost(const char* host, u16 port,
                        ftl::net::Address* out) noexcept {
    if (out == nullptr) {
        return false;
    }
    if (host == nullptr || host[0] == '\0' || ftl::cstr::Cmp(host, "*") == 0) {
        *out = ftl::net::Address::AnyIpv4(port);
        return true;
    }
    if (ftl::cstr::Cmp(host, "localhost") == 0) {
        *out = ftl::net::Address::LoopbackIpv4(port);
        return true;
    }
    ftl::net::Address parsed;
    if (ftl::net::ParseIpv4(host, &parsed, port)) {
        *out = parsed;
        return true;
    }
    if (ftl::net::ParseIpv6(host, &parsed, port)) {
        *out = parsed;
        return true;
    }
    return false;
}

inline bool validOptions(const httpServerOptions& options) noexcept {
    if (options.host.empty()) {
        return false;
    }
    if (options.workers > 256u) {
        return false;
    }
    if (options.backlog <= 0) {
        return false;
    }
    if (options.maxConnections == 0 || options.maxConnections > (1u << 20)) {
        return false;
    }
    if (options.maxHeaderBytes < 64 || options.maxHeaderBytes > 65536) {
        return false;
    }
    if (options.maxBodyBytes > (64u * 1024u * 1024u)) {
        return false;
    }
    if (options.maxStaticFileBytes == 0 ||
        options.maxStaticFileBytes > (1024u * 1024u * 1024u)) {
        return false;
    }
    if (options.bufferBlockSize != 0 &&
        (options.bufferBlockSize < 64 ||
         options.bufferBlockSize > (4u * 1024u * 1024u))) {
        return false;
    }
    if (options.maxFileBytes > (1024ull * 1024ull * 1024ull)) {
        return false;
    }
    if (options.fileRoot.empty()) {
        return false;
    }
    return true;
}

inline bool joinRoutePattern(const char* prefix, const char* subpath,
                             char* out, usize capacity) noexcept {
    if (out == nullptr || capacity < 2) {
        return false;
    }
    const char* prefixText = prefix != nullptr ? prefix : "";
    const char* subText = subpath != nullptr ? subpath : "";
    usize prefixLength = ftl::cstr::Len(prefixText);
    if (prefixLength != 0 && prefixText[0] != '/') {
        return false;
    }
    while (prefixLength > 1 && prefixText[prefixLength - 1u] == '/') {
        --prefixLength;
    }
    if (prefixLength == 1 && prefixText[0] == '/') {
        prefixLength = 0;
    }
    const usize subLength = ftl::cstr::Len(subText);
    if (subLength != 0 && subText[0] != '/') {
        return false;
    }
    if (prefixLength == 0 && subLength == 0) {
        if (capacity < 2) {
            return false;
        }
        out[0] = '/';
        out[1] = '\0';
        return true;
    }
    const usize needed = prefixLength + subLength + 1u;
    if (needed > capacity) {
        return false;
    }
    if (prefixLength != 0) {
        ftl::mem::Copy(out, prefixText, prefixLength);
    }
    if (subLength != 0) {
        ftl::mem::Copy(out + prefixLength, subText, subLength);
    }
    out[prefixLength + subLength] = '\0';
    return true;
}

} // namespace detail

struct httpServerHandler {
    httpConnState* states_ = nullptr;
    usize stateCount_ = 0;
    httpServer* server_ = nullptr;

    void OnWorkerStart(ftl::net::WorkerContext& worker) noexcept;
    void OnWorkerStop(ftl::net::WorkerContext& worker) noexcept;
    void OnOpen(ftl::net::WorkerContext& worker,
                ftl::net::Connection& conn) noexcept;
    void OnClose(ftl::net::WorkerContext& worker,
                 ftl::net::Connection& conn,
                 ftl::net::CloseReason reason) noexcept;
    usize OnData(ftl::net::WorkerContext& worker, ftl::net::Connection& conn,
                 ftl::net::ByteSpan data) noexcept;

    bool ensureHeaderBuffer(httpConnState& state, usize capacity) noexcept;
    bool ensureBodyBuffer(httpConnState& state, usize capacity) noexcept;
    void releaseBuffers(httpConnState& state) noexcept;
    void destroyH2Session(httpConnState& state) noexcept;
    void destroyTlsSession(httpConnState& state) noexcept;
    bool createH2Session(httpConnState& state) noexcept;
    bool flushH2Output(httpConnState& state,
                       ftl::net::Connection& conn) noexcept;
    static void http2RequestThunk(
        const ftl::protocol::http2Request& request,
        ftl::protocol::http2Response& response, void* context) noexcept;
    bool handleHttp2Request(const ftl::protocol::http2Request& request,
                            ftl::protocol::http2Response& response,
                            httpConnState* connState) noexcept;
    usize processPlain(httpConnState& state, ftl::net::Connection& conn,
                       const u8* data, usize length) noexcept;
    void resetRequestState(httpRequestState& request) noexcept;
    bool handleRequest(ftl::net::Connection& conn, httpConnState& state) noexcept;
    void runMiddleware(httpDispatchState& ds) noexcept;
    static void middlewareThunk(void* raw) noexcept;
    void finalDispatch(httpDispatchState& ds) noexcept;
    bool tryStatic(httpDispatchState& ds, bool* staticMatched,
                   u32* allowMask) noexcept;
    bool sendResponse(ftl::net::Connection& conn,
                      const httpRequestState& requestState,
                      httpResponse& response, bool keepOpen,
                      u64 deadlineMs,
                      tls::tlsServerSession* tlsSession = nullptr) noexcept;
    bool sendBuiltResponse(ftl::net::Connection& conn,
                           const httpRequestState* requestState,
                           httpResponse& response, bool keepOpen, bool head,
                           u64 deadlineMs,
                           tls::tlsServerSession* tlsSession = nullptr) noexcept;
    bool sendFileResponse(ftl::net::Connection& conn,
                          const httpRequestState& requestState,
                          httpResponse& response, bool keepOpen,
                          u64 deadlineMs,
                          tls::tlsServerSession* tlsSession = nullptr) noexcept;
    bool sendFileError(ftl::net::Connection& conn,
                       const httpRequestState& requestState, u16 code,
                       bool keepOpen,
                       tls::tlsServerSession* tlsSession = nullptr) noexcept;
    bool sendSimpleError(ftl::net::Connection& conn, u16 code, bool head,
                         const char* allow,
                         tls::tlsServerSession* tlsSession = nullptr) noexcept;
    void renderError(httpServer& server, const httpRequestState& requestState,
                     httpResponse& response, u16 code) noexcept;
    void setPlainError(httpResponse& response, u16 code) noexcept;
    void noteStatusCode(httpServer& server, u16 code) noexcept;
};

class httpServer {
private:
    httpServerOptions options_;
    httpRouter router_;
    ftl::vector<httpStaticMount> staticMounts_;
    routeHandler notFound_ = nullptr;
    void* notFoundContext_ = nullptr;
    routeHandler methodNotAllowed_ = nullptr;
    void* methodNotAllowedContext_ = nullptr;
    routeHandler errorHandler_ = nullptr;
    void* errorContext_ = nullptr;
    ftl::net::HighloadServer<httpServerHandler> backend_;
    tls::tlsServerContext* tlsContext_ = nullptr;
    tls::tlsServerContext* activeTlsContext_ = nullptr;
    ftl::mt::mutex lifecycleMutex_;
    ftl::atomic<u32> running_{0};
    ftl::atomic<u64> requests_{0};
    ftl::atomic<u64> responses_{0};
    ftl::atomic<u64> bytesSent_{0};
    ftl::atomic<u64> badRequests_{0};
    ftl::atomic<u64> notFoundCount_{0};
    ftl::atomic<u64> methodNotAllowedCount_{0};
    ftl::atomic<u64> payloadTooLarge_{0};
    ftl::atomic<u64> headersTooLarge_{0};
    ftl::atomic<u64> errors_{0};
    ftl::atomic<u32> activeConnections_{0};
    httpServerOptions activeOptions_;
    detail::httpEtagCache etagCache_;
    usize maxH2FileBytes_ = 4u * 1024u * 1024u;
    usize maxH2TotalBufferedBytes_ = 16u * 1024u * 1024u;
    usize maxH2ConcurrentLargeResponses_ = 4u;
    usize activeMaxH2FileBytes_ = 4u * 1024u * 1024u;
    usize activeMaxH2TotalBufferedBytes_ = 16u * 1024u * 1024u;
    usize activeMaxH2ConcurrentLargeResponses_ = 4u;
    ftl::mt::mutex h2BufferMutex_;
    usize h2BufferedBytes_ = 0;
    usize h2LargeResponses_ = 0;
    u16 port_ = 0;
    u32 workerCount_ = 0;
    ftl::net::ReactorError lastError_ = ftl::net::ReactorError::None;

    template <typename Fn>
    bool mutateConfiguration(Fn&& fn) noexcept {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
        if (running_.load(ftl::memoryOrder::acquire) != 0) {
            return false;
        }
        fn();
        return true;
    }

    [[nodiscard]] const httpServerOptions& liveOptions() const noexcept {
        return running_.load(ftl::memoryOrder::acquire) != 0 ? activeOptions_
                                                             : options_;
    }

    [[nodiscard]] tls::tlsServerContext* currentTls() const noexcept {
        return running_.load(ftl::memoryOrder::acquire) != 0
                   ? activeTlsContext_
                   : tlsContext_;
    }

public:
    httpServerSettings set;

    httpServer() noexcept : httpServer(httpServerOptions()) {}
    explicit httpServer(const httpServerOptions& options) noexcept
        : options_(options), router_(), staticMounts_(), notFound_(nullptr),
          notFoundContext_(nullptr), methodNotAllowed_(nullptr),
          methodNotAllowedContext_(nullptr), errorHandler_(nullptr),
          errorContext_(nullptr), backend_(), tlsContext_(nullptr),
          activeTlsContext_(nullptr), lifecycleMutex_(), running_(0),
          requests_(0), responses_(0), bytesSent_(0), badRequests_(0),
          notFoundCount_(0), methodNotAllowedCount_(0), payloadTooLarge_(0),
          headersTooLarge_(0), errors_(0), activeConnections_(0),
          activeOptions_(), etagCache_(), port_(0), workerCount_(0),
          lastError_(ftl::net::ReactorError::None),
          set(options_, &lifecycleMutex_, &running_) {}
    ~httpServer() noexcept { stop(); }
    httpServer(const httpServer&) = delete;
    httpServer& operator=(const httpServer&) = delete;

    httpServer& get(const char* pattern, routeHandler handler,
                    void* context = nullptr) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            (void)router_.get(pattern, handler, context);
        });
        return *this;
    }
    httpServer& post(const char* pattern, routeHandler handler,
                     void* context = nullptr) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            (void)router_.post(pattern, handler, context);
        });
        return *this;
    }
    httpServer& put(const char* pattern, routeHandler handler,
                    void* context = nullptr) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            (void)router_.put(pattern, handler, context);
        });
        return *this;
    }
    httpServer& patch(const char* pattern, routeHandler handler,
                      void* context = nullptr) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            (void)router_.patch(pattern, handler, context);
        });
        return *this;
    }
    httpServer& del(const char* pattern, routeHandler handler,
                    void* context = nullptr) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            (void)router_.del(pattern, handler, context);
        });
        return *this;
    }
    httpServer& delete_(const char* pattern, routeHandler handler,
                        void* context = nullptr) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            (void)router_.delete_(pattern, handler, context);
        });
        return *this;
    }
    httpServer& head(const char* pattern, routeHandler handler,
                     void* context = nullptr) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            (void)router_.head(pattern, handler, context);
        });
        return *this;
    }
    httpServer& options(const char* pattern, routeHandler handler,
                        void* context = nullptr) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            (void)router_.options(pattern, handler, context);
        });
        return *this;
    }

    httpRouteBuilder route(const char* pattern) noexcept;
    httpGroup group(const char* prefix) noexcept;

    httpServer& use(middlewareFn function, void* context = nullptr) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            (void)router_.use(function, context, "");
        });
        return *this;
    }
    httpServer& use(const middleware& item) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            (void)router_.use(item, "");
        });
        return *this;
    }
    httpServer& notFound(routeHandler handler, void* context = nullptr) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            notFound_ = handler;
            notFoundContext_ = context;
        });
        return *this;
    }
    httpServer& methodNotAllowed(routeHandler handler,
                                 void* context = nullptr) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            methodNotAllowed_ = handler;
            methodNotAllowedContext_ = context;
        });
        return *this;
    }
    httpServer& errorHandler(routeHandler handler,
                             void* context = nullptr) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            errorHandler_ = handler;
            errorContext_ = context;
        });
        return *this;
    }
    httpServer& staticDir(const char* prefix, const char* rootDir,
                          const httpStaticOptions& options = httpStaticOptions()) noexcept {
        (void)mutateConfiguration([&]() noexcept {
            if (prefix == nullptr || rootDir == nullptr || prefix[0] != '/' ||
                rootDir[0] == '\0' || ftl::cstr::Len(prefix) > kMaxPathBytes ||
                staticMounts_.size() >= 32) {
                router_.markInvalid();
                return;
            }
            httpStaticMount mount;
            mount.prefix = prefix;
            mount.root = rootDir;
            mount.options = options;
            if (!staticMounts_.push_back(
                    static_cast<httpStaticMount&&>(mount))) {
                router_.markInvalid();
            }
        });
        return *this;
    }

    [[nodiscard]] const httpRouter& router() const noexcept { return router_; }

    httpServer& tls(tls::tlsServerContext& context) noexcept {
        (void)mutateConfiguration([&]() noexcept { tlsContext_ = &context; });
        return *this;
    }
    httpServer& tls(tls::tlsServerContext* context) noexcept {
        (void)mutateConfiguration([&]() noexcept { tlsContext_ = context; });
        return *this;
    }
    [[nodiscard]] bool tlsEnabled() const noexcept {
        return currentTls() != nullptr;
    }
    [[nodiscard]] const tls::tlsServerContext* tlsContext() const noexcept {
        return currentTls();
    }

    httpServer& maxH2FileBytes(usize bytes) noexcept {
        (void)mutateConfiguration(
            [&]() noexcept { maxH2FileBytes_ = bytes; });
        return *this;
    }
    [[nodiscard]] usize maxH2FileBytes() const noexcept {
        return running_.load(ftl::memoryOrder::acquire) != 0
                   ? activeMaxH2FileBytes_
                   : maxH2FileBytes_;
    }
    httpServer& maxH2TotalBufferedBytes(usize bytes) noexcept {
        (void)mutateConfiguration(
            [&]() noexcept { maxH2TotalBufferedBytes_ = bytes; });
        return *this;
    }
    [[nodiscard]] usize maxH2TotalBufferedBytes() const noexcept {
        return running_.load(ftl::memoryOrder::acquire) != 0
                   ? activeMaxH2TotalBufferedBytes_
                   : maxH2TotalBufferedBytes_;
    }
    httpServer& maxH2ConcurrentLargeResponses(usize count) noexcept {
        (void)mutateConfiguration(
            [&]() noexcept { maxH2ConcurrentLargeResponses_ = count; });
        return *this;
    }
    [[nodiscard]] usize maxH2ConcurrentLargeResponses() const noexcept {
        return running_.load(ftl::memoryOrder::acquire) != 0
                   ? activeMaxH2ConcurrentLargeResponses_
                   : maxH2ConcurrentLargeResponses_;
    }
    [[nodiscard]] usize h2BufferedBytes() noexcept {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(h2BufferMutex_);
        return h2BufferedBytes_;
    }
    [[nodiscard]] usize h2LargeResponses() noexcept {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(h2BufferMutex_);
        return h2LargeResponses_;
    }
    u16 acquireH2Buffer(usize bytes, bool large) noexcept {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(h2BufferMutex_);
        if (large &&
            h2LargeResponses_ >= activeMaxH2ConcurrentLargeResponses_) {
            return 429u;
        }
        if (bytes > activeMaxH2TotalBufferedBytes_ ||
            h2BufferedBytes_ > activeMaxH2TotalBufferedBytes_ - bytes) {
            return 503u;
        }
        h2BufferedBytes_ += bytes;
        if (large) {
            ++h2LargeResponses_;
        }
        return 0u;
    }
    void releaseH2Buffer(usize bytes, bool large) noexcept {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(h2BufferMutex_);
        if (h2BufferedBytes_ >= bytes) {
            h2BufferedBytes_ -= bytes;
        } else {
            h2BufferedBytes_ = 0;
        }
        if (large && h2LargeResponses_ != 0) {
            --h2LargeResponses_;
        }
    }

    static void releaseH2Lease(void* context, u64 bytes, u64 large) noexcept {
        if (context == nullptr) {
            return;
        }
        httpServer* server = static_cast<httpServer*>(context);
        server->releaseH2Buffer(static_cast<usize>(bytes), large != 0u);
    }

    bool start() noexcept {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
        if (running_.load(ftl::memoryOrder::acquire) != 0 ||
            backend_.running()) {
            lastError_ = ftl::net::ReactorError::Busy;
            return false;
        }
        lastError_ = ftl::net::ReactorError::None;
        if (!router_.valid() || !detail::validOptions(options_)) {
            lastError_ = ftl::net::ReactorError::InvalidArgument;
            return false;
        }
        if (tlsContext_ != nullptr && !tlsContext_->isValid()) {
            lastError_ = ftl::net::ReactorError::InvalidArgument;
            return false;
        }
        activeOptions_ = options_;
        if (!detail::validOptions(activeOptions_)) {
            lastError_ = ftl::net::ReactorError::InvalidArgument;
            return false;
        }
        activeTlsContext_ = tlsContext_;
        activeMaxH2FileBytes_ = maxH2FileBytes_;
        activeMaxH2TotalBufferedBytes_ = maxH2TotalBufferedBytes_;
        activeMaxH2ConcurrentLargeResponses_ = maxH2ConcurrentLargeResponses_;
        {
            ftl::mt::lockGuard<ftl::mt::mutex> h2Guard(h2BufferMutex_);
            h2BufferedBytes_ = 0;
            h2LargeResponses_ = 0;
        }
        ftl::net::Address bind;
        if (!detail::resolveHost(activeOptions_.host.c_str(),
                                 activeOptions_.port, &bind)) {
            lastError_ = ftl::net::ReactorError::InvalidArgument;
            return false;
        }
        usize blockSize = activeOptions_.bufferBlockSize != 0
                              ? activeOptions_.bufferBlockSize
                              : 8192u;
        if (blockSize < activeOptions_.maxHeaderBytes + 64u) {
            blockSize = activeOptions_.maxHeaderBytes + 64u;
        }
        backend_.set.reset();
        backend_.set.address(bind)
            .port(activeOptions_.port)
            .workers(activeOptions_.workers)
            .backlog(activeOptions_.backlog)
            .maxConnections(activeOptions_.maxConnections)
            .bufferBlockSize(blockSize)
            .bufferBlocks(activeOptions_.bufferBlocks)
            .maxInput(0)
            .maxOutput(activeOptions_.maxOutputBytes)
            .headerTimeoutMs(activeOptions_.headerTimeoutMs)
            .bodyTimeoutMs(activeOptions_.bodyTimeoutMs)
            .readTimeoutMs(activeOptions_.idleTimeoutMs)
            .writeTimeoutMs(activeOptions_.writeTimeoutMs)
            .processingTimeoutMs(activeOptions_.processingTimeoutMs)
            .idleTimeoutMs(activeOptions_.idleTimeoutMs)
            .slowlorisTimeoutMs(activeOptions_.slowlorisTimeoutMs)
            .keepAlive(activeOptions_.keepAlive
                           ? activeOptions_.keepAliveMaxRequests
                           : 1u)
            .reusePort(activeOptions_.reusePort)
            .tcpNoDelay(activeOptions_.tcpNoDelay)
            .frameCodec(false)
            .context(static_cast<void*>(this));
        etagCache_.clear();
        const ftl::net::ReactorError startError = backend_.start();
        if (startError != ftl::net::ReactorError::None) {
            activeTlsContext_ = nullptr;
            lastError_ = startError;
            return false;
        }
        port_ = backend_.port();
        workerCount_ = backend_.workerCount();
        requests_.store(0, ftl::memoryOrder::relaxed);
        responses_.store(0, ftl::memoryOrder::relaxed);
        bytesSent_.store(0, ftl::memoryOrder::relaxed);
        badRequests_.store(0, ftl::memoryOrder::relaxed);
        notFoundCount_.store(0, ftl::memoryOrder::relaxed);
        methodNotAllowedCount_.store(0, ftl::memoryOrder::relaxed);
        payloadTooLarge_.store(0, ftl::memoryOrder::relaxed);
        headersTooLarge_.store(0, ftl::memoryOrder::relaxed);
        errors_.store(0, ftl::memoryOrder::relaxed);
        running_.store(1, ftl::memoryOrder::release);
        return true;
    }

    void stop() noexcept {
        // Core HighloadServer exposes no per-worker connection drain hook, so
        // active connections (including TLS/h2) are closed by workers here
        // rather than by a graceful GOAWAY/close_notify phase.
        ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
        running_.store(0, ftl::memoryOrder::release);
        if (backend_.running()) {
            (void)backend_.stop();
        }
        activeTlsContext_ = nullptr;
        activeConnections_.store(0, ftl::memoryOrder::relaxed);
        port_ = 0;
        workerCount_ = 0;
    }

    [[nodiscard]] bool isRunning() const noexcept {
        return running_.load(ftl::memoryOrder::acquire) != 0;
    }
    [[nodiscard]] u16 port() const noexcept { return port_; }
    [[nodiscard]] u32 workerCount() const noexcept { return workerCount_; }
    [[nodiscard]] const httpServerOptions& options() const noexcept {
        return liveOptions();
    }
    [[nodiscard]] const httpServerOptions& config() const noexcept {
        return liveOptions();
    }
    [[nodiscard]] void* context() const noexcept {
        return liveOptions().context;
    }
    [[nodiscard]] ftl::net::ReactorError lastError() const noexcept {
        return lastError_;
    }
    [[nodiscard]] bool valid() const noexcept {
        return router_.valid() && detail::validOptions(liveOptions());
    }
    [[nodiscard]] httpStats stats() const noexcept {
        httpStats result;
        result.requests = requests_.load(ftl::memoryOrder::relaxed);
        result.responses = responses_.load(ftl::memoryOrder::relaxed);
        result.bytesSent = bytesSent_.load(ftl::memoryOrder::relaxed);
        result.badRequests = badRequests_.load(ftl::memoryOrder::relaxed);
        result.notFound = notFoundCount_.load(ftl::memoryOrder::relaxed);
        result.methodNotAllowed =
            methodNotAllowedCount_.load(ftl::memoryOrder::relaxed);
        result.payloadTooLarge =
            payloadTooLarge_.load(ftl::memoryOrder::relaxed);
        result.headersTooLarge =
            headersTooLarge_.load(ftl::memoryOrder::relaxed);
        result.errors = errors_.load(ftl::memoryOrder::relaxed);
        result.activeConnections =
            activeConnections_.load(ftl::memoryOrder::relaxed);
        return result;
    }

    friend struct httpServerHandler;
    friend class httpGroup;
    friend class httpRouteBuilder;
};

class httpGroup {
public:
    httpGroup() noexcept = default;
    httpGroup(httpServer* server, const char* prefix) noexcept
        : server_(server), prefix_(prefix != nullptr ? prefix : "") {}

    httpGroup& use(middlewareFn function, void* context = nullptr) noexcept {
        if (server_ != nullptr) {
            (void)server_->mutateConfiguration([&]() noexcept {
                (void)server_->router_.use(function, context, prefix_.c_str());
            });
        }
        return *this;
    }
    httpGroup& use(const middleware& item) noexcept {
        if (server_ != nullptr) {
            (void)server_->mutateConfiguration([&]() noexcept {
                (void)server_->router_.use(item, prefix_.c_str());
            });
        }
        return *this;
    }
    httpGroup& get(const char* path, routeHandler handler,
                   void* context = nullptr) noexcept {
        return add(httpMethod::get, path, handler, context);
    }
    httpGroup& post(const char* path, routeHandler handler,
                    void* context = nullptr) noexcept {
        return add(httpMethod::post, path, handler, context);
    }
    httpGroup& put(const char* path, routeHandler handler,
                   void* context = nullptr) noexcept {
        return add(httpMethod::put, path, handler, context);
    }
    httpGroup& patch(const char* path, routeHandler handler,
                     void* context = nullptr) noexcept {
        return add(httpMethod::patch, path, handler, context);
    }
    httpGroup& del(const char* path, routeHandler handler,
                   void* context = nullptr) noexcept {
        return add(httpMethod::del, path, handler, context);
    }
    httpGroup& delete_(const char* path, routeHandler handler,
                       void* context = nullptr) noexcept {
        return add(httpMethod::del, path, handler, context);
    }
    httpGroup& head(const char* path, routeHandler handler,
                    void* context = nullptr) noexcept {
        return add(httpMethod::head, path, handler, context);
    }
    httpGroup& options(const char* path, routeHandler handler,
                       void* context = nullptr) noexcept {
        return add(httpMethod::options, path, handler, context);
    }
    httpGroup& staticDir(const char* path, const char* rootDir,
                         const httpStaticOptions& options = httpStaticOptions()) noexcept {
        if (server_ != nullptr) {
            char combined[kMaxPathBytes + 1];
            if (!detail::joinRoutePattern(prefix_.c_str(), path, combined,
                                          sizeof(combined))) {
                (void)server_->mutateConfiguration([&]() noexcept {
                    server_->router_.markInvalid();
                });
            } else {
                (void)server_->staticDir(combined, rootDir, options);
            }
        }
        return *this;
    }
    [[nodiscard]] const ftl::string& prefix() const noexcept { return prefix_; }

private:
    httpGroup& add(httpMethod method, const char* path, routeHandler handler,
                   void* context) noexcept {
        if (server_ != nullptr) {
            (void)server_->mutateConfiguration([&]() noexcept {
                char combined[kMaxPathBytes + 1];
                if (!detail::joinRoutePattern(prefix_.c_str(), path, combined,
                                              sizeof(combined))) {
                    server_->router_.markInvalid();
                } else {
                    (void)server_->router_.add(method, combined, handler,
                                               context);
                }
            });
        }
        return *this;
    }
    httpServer* server_ = nullptr;
    ftl::string prefix_;
};

class httpRouteBuilder {
public:
    httpRouteBuilder() noexcept = default;
    httpRouteBuilder(httpServer* server, const char* pattern) noexcept
        : server_(server), pattern_(pattern != nullptr ? pattern : "") {}

    httpRouteBuilder& get(routeHandler handler, void* context = nullptr) noexcept {
        return add(httpMethod::get, handler, context);
    }
    httpRouteBuilder& post(routeHandler handler, void* context = nullptr) noexcept {
        return add(httpMethod::post, handler, context);
    }
    httpRouteBuilder& put(routeHandler handler, void* context = nullptr) noexcept {
        return add(httpMethod::put, handler, context);
    }
    httpRouteBuilder& patch(routeHandler handler, void* context = nullptr) noexcept {
        return add(httpMethod::patch, handler, context);
    }
    httpRouteBuilder& del(routeHandler handler, void* context = nullptr) noexcept {
        return add(httpMethod::del, handler, context);
    }
    httpRouteBuilder& delete_(routeHandler handler, void* context = nullptr) noexcept {
        return add(httpMethod::del, handler, context);
    }
    httpRouteBuilder& head(routeHandler handler, void* context = nullptr) noexcept {
        return add(httpMethod::head, handler, context);
    }
    httpRouteBuilder& options(routeHandler handler,
                              void* context = nullptr) noexcept {
        return add(httpMethod::options, handler, context);
    }
    [[nodiscard]] const ftl::string& pattern() const noexcept {
        return pattern_;
    }

private:
    httpRouteBuilder& add(httpMethod method, routeHandler handler,
                          void* context) noexcept {
        if (server_ != nullptr) {
            (void)server_->mutateConfiguration([&]() noexcept {
                (void)server_->router_.add(method, pattern_.c_str(), handler,
                                           context);
            });
        }
        return *this;
    }
    httpServer* server_ = nullptr;
    ftl::string pattern_;
};

inline httpRouteBuilder httpServer::route(const char* pattern) noexcept {
    return httpRouteBuilder(this, pattern);
}

inline httpGroup httpServer::group(const char* prefix) noexcept {
    return httpGroup(this, prefix);
}

inline bool httpServerHandler::ensureHeaderBuffer(httpConnState& state,
                                                  usize capacity) noexcept {
    const usize needed = capacity + 1u;
    if (state.headerCapacity >= needed) {
        return true;
    }
    u8* fresh = static_cast<u8*>(ftl::mt::alloc(needed, alignof(u64)));
    if (fresh == nullptr) {
        return false;
    }
    if (state.headerBuf != nullptr) {
        ftl::mt::dealloc(state.headerBuf);
    }
    state.headerBuf = fresh;
    state.headerCapacity = needed;
    return true;
}

inline bool httpServerHandler::ensureBodyBuffer(httpConnState& state,
                                                usize capacity) noexcept {
    if (state.bodyCapacity >= capacity) {
        return true;
    }
    u8* fresh = static_cast<u8*>(ftl::mt::alloc(capacity, alignof(u64)));
    if (fresh == nullptr) {
        return false;
    }
    if (state.bodyBuf != nullptr) {
        ftl::mt::dealloc(state.bodyBuf);
    }
    state.bodyBuf = fresh;
    state.bodyCapacity = capacity;
    return true;
}

inline void httpServerHandler::releaseBuffers(httpConnState& state) noexcept {
    if (state.headerBuf != nullptr) {
        ftl::mt::dealloc(state.headerBuf);
        state.headerBuf = nullptr;
    }
    state.headerCapacity = 0;
    if (state.bodyBuf != nullptr) {
        ftl::mt::dealloc(state.bodyBuf);
        state.bodyBuf = nullptr;
    }
    state.bodyCapacity = 0;
    state.bodyLength = 0;
    state.bodyRemaining = 0;
    state.readingBody = false;
}

inline void httpServerHandler::destroyH2Session(httpConnState& state) noexcept {
    if (state.h2Session != nullptr) {
        state.h2Session->~http2Session();
        ftl::mt::dealloc(state.h2Session);
        state.h2Session = nullptr;
    }
    state.h2Checked = false;
    state.handler = nullptr;
}

inline void httpServerHandler::destroyTlsSession(httpConnState& state) noexcept {
    destroyH2Session(state);
    if (state.tlsSession != nullptr) {
        state.tlsSession->~tlsServerSession();
        ftl::mt::dealloc(state.tlsSession);
        state.tlsSession = nullptr;
    }
    state.tlsPlain.clear();
    state.tlsPlainOffset = 0;
}

inline bool httpServerHandler::createH2Session(httpConnState& state) noexcept {
    if (server_ == nullptr) {
        return false;
    }
    void* raw = ftl::mt::alloc(sizeof(ftl::protocol::http2Session),
                               alignof(ftl::protocol::http2Session));
    if (raw == nullptr) {
        return false;
    }
    ftl::protocol::http2Session* session =
        ftl::ConstructAt<ftl::protocol::http2Session>(raw);
    ftl::protocol::http2SessionConfig config;
    config.maxBodyBytes = server_->activeOptions_.maxBodyBytes;
    config.maxConcurrentStreams = 16u;
    // HTTP/2 keep-alive: disabled means one request per connection; a
    // non-zero keepAliveMaxRequests caps requests when keep-alive is enabled.
    if (!server_->activeOptions_.keepAlive) {
        config.maxRequests = 1u;
    } else if (server_->activeOptions_.keepAliveMaxRequests != 0) {
        config.maxRequests = server_->activeOptions_.keepAliveMaxRequests;
    }
    if (server_->activeOptions_.maxHeaderBytes != 0) {
        config.maxHeaderListSize =
            static_cast<u32>(server_->activeOptions_.maxHeaderBytes);
    }
    session->configure(config);
    session->setRequestHandler(&httpServerHandler::http2RequestThunk, &state);
    state.h2Session = session;
    session->start();
    return true;
}

inline bool httpServerHandler::flushH2Output(
    httpConnState& state, ftl::net::Connection& conn) noexcept {
    if (state.h2Session == nullptr || state.tlsSession == nullptr) {
        return false;
    }
    while (state.h2Session->hasOutput()) {
        usize chunk = state.h2Session->outputSize();
        if (chunk > 16384u) {
            chunk = 16384u;
        }
        tls::tlsOutput sink =
            tls::tlsOutput::toCallback(&detail::httpTlsSinkWrite, &conn);
        if (!state.tlsSession->write(
                ftl::net::ByteSpan(state.h2Session->outputData(), chunk),
                sink)) {
            state.h2Session->clearOutput();
            state.closing = true;
            conn.CloseNow(ftl::net::CloseReason::OutputBackpressure);
            return false;
        }
        state.h2Session->consumeOutput(chunk);
        if (server_ != nullptr) {
            (void)server_->bytesSent_.fetch_add(
                static_cast<u64>(chunk), ftl::memoryOrder::relaxed);
        }
    }
    return true;
}

inline void httpServerHandler::resetRequestState(httpRequestState& request) noexcept {
    request.method = httpMethod::unknown;
    request.version = httpVersion::http11;
    request.keepAlive = true;
    request.expectContinue = false;
    request.contentLength = 0;
    request.headerBlock = nullptr;
    request.headerBlockLength = 0;
    request.headerCount = 0;
    request.targetLength = 0;
    request.target[0] = '\0';
    request.pathLength = 0;
    request.path[0] = '\0';
    request.queryLength = 0;
    request.queryCount = 0;
    request.paramCount = 0;
    request.body = nullptr;
    request.bodyLength = 0;
}

inline void httpServerHandler::OnWorkerStart(
    ftl::net::WorkerContext& worker) noexcept {
    server_ = static_cast<httpServer*>(worker.Config().Context);
    states_ = nullptr;
    stateCount_ = 0;
    if (server_ == nullptr) {
        return;
    }
    const usize count = worker.Config().MaxConnectionsPerWorker;
    if (count == 0 || count > (1u << 20)) {
        return;
    }
    void* raw = ftl::mt::alloc(sizeof(httpConnState) * count,
                               alignof(httpConnState));
    if (raw == nullptr) {
        return;
    }
    httpConnState* states = static_cast<httpConnState*>(raw);
    for (usize i = 0; i < count; ++i) {
        ::new (ftl::Place, states + i) httpConnState();
    }
    states_ = states;
    stateCount_ = count;
}

inline void httpServerHandler::OnWorkerStop(
    ftl::net::WorkerContext& worker) noexcept {
    (void)worker;
    if (states_ != nullptr) {
        for (usize i = 0; i < stateCount_; ++i) {
            destroyTlsSession(states_[i]);
            releaseBuffers(states_[i]);
            states_[i].~httpConnState();
        }
        ftl::mt::dealloc(states_);
    }
    states_ = nullptr;
    stateCount_ = 0;
    server_ = nullptr;
}

inline void httpServerHandler::OnOpen(ftl::net::WorkerContext& worker,
                                      ftl::net::Connection& conn) noexcept {
    (void)worker;
    const usize index = static_cast<usize>(conn.Index());
    if (states_ == nullptr || index >= stateCount_) {
        conn.SetPhase(ftl::net::ConnectionPhase::Header);
        return;
    }
    httpConnState& state = states_[index];
    destroyTlsSession(state);
    state.handler = this;
    releaseBuffers(state);
    state.closing = false;
    state.activeCounted = false;
    state.requestsHandled = 0;
    resetRequestState(state.request);
    if (server_ != nullptr && server_->activeTlsContext_ != nullptr) {
        void* raw = ftl::mt::alloc(sizeof(tls::tlsServerSession),
                                   alignof(tls::tlsServerSession));
        if (raw == nullptr) {
            conn.CloseNow(ftl::net::CloseReason::Error);
            return;
        }
        tls::tlsServerSession* session =
            ftl::ConstructAt<tls::tlsServerSession>(raw);
        if (!session->init(*server_->activeTlsContext_)) {
            session->~tlsServerSession();
            ftl::mt::dealloc(raw);
            conn.CloseNow(ftl::net::CloseReason::Error);
            return;
        }
        session->setOutput(tls::tlsOutput::toCallback(
            &detail::httpTlsSinkWrite, &conn));
        state.tlsSession = session;
    }
    const ftl::net::Address& peer = conn.PeerAddress();
    state.request.address = peer;
    char text[64];
    state.request.remoteTextLength = 0;
    state.request.remoteText[0] = '\0';
    if (peer.Format(text, sizeof(text))) {
        const usize length = ftl::cstr::Len(text);
        if (length < sizeof(state.request.remoteText)) {
            ftl::mem::Copy(state.request.remoteText, text, length);
            state.request.remoteText[length] = '\0';
            state.request.remoteTextLength = length;
        }
    }
    if (server_ != nullptr) {
        state.activeCounted = true;
        (void)server_->activeConnections_.fetch_add(
            1u, ftl::memoryOrder::relaxed);
    }
    conn.SetPhase(ftl::net::ConnectionPhase::Header);
}

inline void httpServerHandler::OnClose(ftl::net::WorkerContext& worker,
                                       ftl::net::Connection& conn,
                                       ftl::net::CloseReason reason) noexcept {
    (void)worker;
    (void)reason;
    const usize index = static_cast<usize>(conn.Index());
    if (states_ != nullptr && index < stateCount_) {
        httpConnState& state = states_[index];
        destroyTlsSession(state);
        releaseBuffers(state);
        state.closing = true;
        if (state.activeCounted && server_ != nullptr) {
            state.activeCounted = false;
            (void)server_->activeConnections_.fetch_sub(
                1u, ftl::memoryOrder::relaxed);
        }
    }
}

inline void httpServerHandler::setPlainError(httpResponse& response,
                                             u16 code) noexcept {
    char body[96];
    ftl::fmt::TextBuilder builder(body, sizeof(body));
    builder.AppendInt(static_cast<i64>(code));
    builder.AppendChar(' ');
    builder.Append(reasonPhrase(code));
    builder.AppendChar('\n');
    response.text(body, builder.Length());
}

inline void httpServerHandler::renderError(httpServer& server,
                                           const httpRequestState& requestState,
                                           httpResponse& response,
                                           u16 code) noexcept {
    (void)server.errors_.fetch_add(1u, ftl::memoryOrder::relaxed);
    response = httpResponse();
    response.status(code);
    if (server.errorHandler_ != nullptr) {
        httpRequest request(&requestState);
        server.errorHandler_(request, response, server.errorContext_);
        if (response.failed()) {
            response = httpResponse();
            response.status(code);
            setPlainError(response, code);
        } else if (response.statusCode() == 200) {
            response = httpResponse();
            response.status(code);
            setPlainError(response, code);
        }
    } else {
        setPlainError(response, code);
    }
}

inline void httpServerHandler::noteStatusCode(httpServer& server,
                                              u16 code) noexcept {
    if (code == 400 || code == 414) {
        (void)server.badRequests_.fetch_add(1u, ftl::memoryOrder::relaxed);
    } else if (code == 404) {
        (void)server.notFoundCount_.fetch_add(1u, ftl::memoryOrder::relaxed);
    } else if (code == 405) {
        (void)server.methodNotAllowedCount_.fetch_add(
            1u, ftl::memoryOrder::relaxed);
    } else if (code == 413) {
        (void)server.payloadTooLarge_.fetch_add(1u, ftl::memoryOrder::relaxed);
    } else if (code == 431) {
        (void)server.headersTooLarge_.fetch_add(1u, ftl::memoryOrder::relaxed);
    } else if (code == 500 || code == 501) {
        (void)server.errors_.fetch_add(1u, ftl::memoryOrder::relaxed);
    }
}

inline bool httpServerHandler::sendSimpleError(ftl::net::Connection& conn,
                                               u16 code, bool head,
                                               const char* allow,
                                               tls::tlsServerSession* tlsSession) noexcept {
    httpResponse response;
    response.status(code);
    if (allow != nullptr) {
        (void)response.header("Allow", allow);
    }
    if (code == 500 && server_ != nullptr) {
        httpRequestState emptyState;
        renderError(*server_, emptyState, response, code);
    } else {
        setPlainError(response, code);
    }
    (void)sendBuiltResponse(conn, nullptr, response, false, head, 0,
                            tlsSession);
    if (tlsSession != nullptr && tlsSession->isHandshaked()) {
        (void)tlsSession->close();
    }
    conn.Close();
    return false;
}

inline bool httpServerHandler::sendBuiltResponse(
    ftl::net::Connection& conn, const httpRequestState* requestState,
    httpResponse& response, bool keepOpen, bool head, u64 deadlineMs,
    tls::tlsServerSession* tlsSession) noexcept {
    (void)deadlineMs;
    httpServer& server = *server_;
    const bool headOnly =
        head || (requestState != nullptr &&
                 requestState->method == httpMethod::head);
    const u16 code = response.statusCode();
    const bool statusNoBody =
        code == 204 || code == 304 || (code >= 100 && code < 200);
    const usize bodyLength = statusNoBody ? 0 : response.bodyLength();
    detail::httpOutput out(&conn, tlsSession);
    out.append("HTTP/1.1 ", 9);
    out.appendUint(static_cast<u64>(code));
    out.append(" ", 1);
    stringRef reason = response.reason();
    if (reason.empty()) {
        reason = stringRef(reasonPhrase(code));
    }
    out.append(reason.data, reason.length);
    out.append("\r\n", 2);
    for (usize i = 0; i < response.headerCount(); ++i) {
        const headerField& field = response.headerAt(i);
        if (detail::equalsNoCase(field.name, field.nameLength,
                                 "content-length", 14) ||
            detail::equalsNoCase(field.name, field.nameLength, "connection",
                                 10) ||
            detail::equalsNoCase(field.name, field.nameLength,
                                 "transfer-encoding", 17)) {
            continue;
        }
        out.append(field.name, field.nameLength);
        out.append(": ", 2);
        out.append(field.value, field.valueLength);
        out.append("\r\n", 2);
    }
    if (!statusNoBody) {
        out.append("Content-Length: ", 16);
        out.appendUint(static_cast<u64>(bodyLength));
        out.append("\r\n", 2);
    }
    if (keepOpen) {
        out.append("Connection: keep-alive\r\n", 24);
    } else {
        out.append("Connection: close\r\n", 19);
    }
    out.append("\r\n", 2);
    out.flush();
    if (out.ok && !headOnly && bodyLength != 0) {
        (void)out.sendAll(response.bodyData(), bodyLength);
    }
    out.flush();
    (void)server.bytesSent_.fetch_add(out.bytes, ftl::memoryOrder::relaxed);
    if (!out.ok) {
        return false;
    }
    return keepOpen;
}

inline bool httpServerHandler::sendFileError(
    ftl::net::Connection& conn, const httpRequestState& requestState, u16 code,
    bool keepOpen, tls::tlsServerSession* tlsSession) noexcept {
    httpResponse response;
    response.status(code);
    if (code == 500) {
        renderError(*server_, requestState, response, code);
    } else {
        noteStatusCode(*server_, code);
        setPlainError(response, code);
    }
    return sendBuiltResponse(conn, &requestState, response, keepOpen,
                             requestState.method == httpMethod::head, 0,
                             tlsSession);
}

inline bool httpServerHandler::sendFileResponse(
    ftl::net::Connection& conn, const httpRequestState& requestState,
    httpResponse& response, bool keepOpen, u64 deadlineMs,
    tls::tlsServerSession* tlsSession) noexcept {
    httpServer& server = *server_;
    const bool head = requestState.method == httpMethod::head;
    const char* root = response.hasFileRootOverride()
                           ? response.fileRootOverride()
                           : server.activeOptions_.fileRoot.c_str();
    const httpStaticOptions* fileOptions = response.fileOptions();
    const u64 maxBytes = (fileOptions != nullptr &&
                          fileOptions->maxFileBytes != 0)
                             ? fileOptions->maxFileBytes
                             : server.activeOptions_.maxFileBytes;
    const bool useEtag = fileOptions != nullptr ? fileOptions->etag
                                                : server.activeOptions_.etag;
    const char* cacheControl =
        (fileOptions != nullptr && !fileOptions->cacheControl.empty())
            ? fileOptions->cacheControl.c_str()
            : nullptr;
    const char* index =
        fileOptions != nullptr ? fileOptions->index.c_str() : nullptr;
    const stringRef rawPath = response.filePath();
    char normalized[kMaxPathBytes + 1];
    const detail::httpPathResult normalizeResult = detail::staticPathNormalize(
        rawPath.data, rawPath.length, nullptr, normalized, sizeof(normalized));
    if (normalizeResult == detail::httpPathResult::forbidden) {
        return sendFileError(conn, requestState, 403, keepOpen, tlsSession);
    }
    if (normalizeResult != detail::httpPathResult::ok) {
        return sendFileError(conn, requestState, 400, keepOpen, tlsSession);
    }
    detail::fileHandle handle;
    char resolved[kMaxPathBytes + 1];
    const detail::fileOpenStatus openStatus = detail::openBeneath(
        root, normalized, index, &handle, resolved, sizeof(resolved));
    if (openStatus == detail::fileOpenStatus::forbidden) {
        return sendFileError(conn, requestState, 403, keepOpen, tlsSession);
    }
    if (openStatus == detail::fileOpenStatus::notFound) {
        return sendFileError(conn, requestState, 404, keepOpen, tlsSession);
    }
    if (openStatus == detail::fileOpenStatus::badRequest) {
        return sendFileError(conn, requestState, 400, keepOpen, tlsSession);
    }
    if (openStatus != detail::fileOpenStatus::ok || !handle.valid) {
        return sendFileError(conn, requestState, 500, keepOpen, tlsSession);
    }
    const u64 fileSize = handle.size;
    if (fileSize > maxBytes) {
        return sendFileError(conn, requestState, 413, keepOpen, tlsSession);
    }
    char etag[160] = {};
    if (useEtag) {
        char cacheKey[2048];
        const char* key = resolved;
        if (detail::joinPath(root, resolved, cacheKey, sizeof(cacheKey))) {
            key = cacheKey;
        }
        server.etagCache_.lookupOrBuild(
            key, fileSize, handle.mtimeSeconds, handle.mtimeNanoseconds,
            handle.inode, handle.device, etag, sizeof(etag));
        httpRequest request(&requestState);
        const stringRef ifNoneMatch = request.header("if-none-match");
        if (detail::etagMatches(ifNoneMatch.data, ifNoneMatch.length, etag)) {
            response = httpResponse();
            response.status(httpStatus::notModified);
            (void)response.header("ETag", etag);
            if (cacheControl != nullptr) {
                (void)response.header("Cache-Control", cacheControl);
            }
            return sendBuiltResponse(conn, &requestState, response, keepOpen,
                                     head, deadlineMs, tlsSession);
        }
    }
    if (fileSize > static_cast<u64>(server.activeOptions_.maxStaticFileBytes)) {
        // Hard cap for inline worker-callback streaming: large files must not
        // monopolize a reactor worker. Configurable before start through
        // set.maxStaticFileBytes()/set.maxInlineFileBytes().
        return sendFileError(conn, requestState, 413, keepOpen, tlsSession);
    }
    detail::httpOutput out(&conn, tlsSession);
    out.append("HTTP/1.1 ", 9);
    out.appendUint(static_cast<u64>(response.statusCode()));
    out.append(" ", 1);
    stringRef reason = response.reason();
    if (reason.empty()) {
        reason = stringRef(reasonPhrase(response.statusCode()));
    }
    out.append(reason.data, reason.length);
    out.append("\r\n", 2);
    for (usize i = 0; i < response.headerCount(); ++i) {
        const headerField& field = response.headerAt(i);
        if (detail::equalsNoCase(field.name, field.nameLength,
                                 "content-length", 14) ||
            detail::equalsNoCase(field.name, field.nameLength, "connection",
                                 10) ||
            detail::equalsNoCase(field.name, field.nameLength,
                                 "transfer-encoding", 17)) {
            continue;
        }
        out.append(field.name, field.nameLength);
        out.append(": ", 2);
        out.append(field.value, field.valueLength);
        out.append("\r\n", 2);
    }
    if (!response.hasHeader("Content-Type")) {
        out.append("Content-Type: ", 14);
        const char* mime = detail::mimeTypeForPath(resolved);
        out.append(mime, ftl::cstr::Len(mime));
        out.append("\r\n", 2);
    }
    out.append("Content-Length: ", 16);
    out.appendUint(fileSize);
    out.append("\r\n", 2);
    if (useEtag && etag[0] != '\0' && !response.hasHeader("ETag")) {
        out.append("ETag: ", 6);
        out.append(etag, ftl::cstr::Len(etag));
        out.append("\r\n", 2);
    }
    if (cacheControl != nullptr && !response.hasHeader("Cache-Control")) {
        out.append("Cache-Control: ", 15);
        out.append(cacheControl, ftl::cstr::Len(cacheControl));
        out.append("\r\n", 2);
    }
    if (keepOpen) {
        out.append("Connection: keep-alive\r\n", 24);
    } else {
        out.append("Connection: close\r\n", 19);
    }
    out.append("\r\n", 2);
    out.flush();
    if (out.ok && !head && fileSize > 0) {
        u64 remaining = fileSize;
        u8 buffer[4096];
        while (remaining > 0) {
            if (deadlineMs != 0 && detail::httpNowMs() >= deadlineMs) {
                out.ok = false;
                break;
            }
            const usize want =
                remaining < static_cast<u64>(sizeof(buffer))
                    ? static_cast<usize>(remaining)
                    : sizeof(buffer);
            usize got = 0;
            if (!handle.read(buffer, want, &got) || got == 0) {
                out.ok = false;
                break;
            }
            if (!out.sendAll(buffer, got)) {
                break;
            }
            remaining -= static_cast<u64>(got);
        }
    }
    (void)server.bytesSent_.fetch_add(out.bytes, ftl::memoryOrder::relaxed);
    if (!out.ok) {
        return false;
    }
    return keepOpen;
}

inline bool httpServerHandler::sendResponse(
    ftl::net::Connection& conn, const httpRequestState& requestState,
    httpResponse& response, bool keepOpen, u64 deadlineMs,
    tls::tlsServerSession* tlsSession) noexcept {
    httpServer& server = *server_;
    const bool head = requestState.method == httpMethod::head;
    if (response.failed()) {
        renderError(server, requestState, response, 500);
    }
    if (response.isFile()) {
        return sendFileResponse(conn, requestState, response, keepOpen,
                                deadlineMs, tlsSession);
    }
    return sendBuiltResponse(conn, &requestState, response, keepOpen, head,
                             deadlineMs, tlsSession);
}

inline bool httpServerHandler::tryStatic(httpDispatchState& ds,
                                         bool* staticMatched,
                                         u32* allowMask) noexcept {
    httpServer& server = *ds.server;
    const httpRequestState& request = *ds.requestState;
    const stringRef path(request.path, request.pathLength);
    for (usize i = 0; i < server.staticMounts_.size(); ++i) {
        const httpStaticMount& mount = server.staticMounts_[i];
        if (!detail::prefixMatches(mount.prefix, path)) {
            continue;
        }
        if (staticMatched != nullptr) {
            *staticMatched = true;
        }
        if (allowMask != nullptr) {
            *allowMask |= detail::methodBit(httpMethod::get) |
                          detail::methodBit(httpMethod::head);
        }
        if (request.method != httpMethod::get &&
            request.method != httpMethod::head) {
            continue;
        }
        usize prefixLength = mount.prefix.size();
        while (prefixLength > 1 &&
               mount.prefix.c_str()[prefixLength - 1u] == '/') {
            --prefixLength;
        }
        if (prefixLength == 1 && mount.prefix.c_str()[0] == '/') {
            prefixLength = 0;
        }
        if (prefixLength > path.length) {
            prefixLength = path.length;
        }
        const char* relativeData = path.data + prefixLength;
        const usize relativeLength = path.length - prefixLength;
        char relative[kMaxPathBytes + 1];
        const detail::httpPathResult normalizeResult =
            detail::staticPathNormalize(
                relativeData, relativeLength, mount.options.index.c_str(),
                relative, sizeof(relative));
        if (normalizeResult == detail::httpPathResult::forbidden) {
            ds.response->status(httpStatus::forbidden);
            ds.response->text("403 Forbidden\n");
            return true;
        }
        if (normalizeResult != detail::httpPathResult::ok) {
            ds.response->status(httpStatus::badRequest);
            ds.response->text("400 Bad Request\n");
            (void)server.badRequests_.fetch_add(
                1u, ftl::memoryOrder::relaxed);
            return true;
        }
        // Actual open/stat/read happens once in sendFileResponse through
        // openBeneath(root): no separate Stat/Open and no symlink following.
        (void)ds.response->fileAt(mount.root.c_str(), relative,
                                  mount.options);
        return true;
    }
    return false;
}

inline void httpServerHandler::finalDispatch(httpDispatchState& ds) noexcept {
    if (ds.finalRan) {
        return;
    }
    ds.finalRan = true;
    httpServer& server = *ds.server;
    const httpMethod method = ds.requestState->method;
    bool pathMatched = false;
    u32 allowMask = 0;
    const httpRoute* route = server.router_.select(
        method, *ds.requestState, &pathMatched, &allowMask);
    if (route != nullptr) {
        (void)server.router_.bindParams(*route, *ds.requestState);
        route->handler(*ds.request, *ds.response, route->context);
        return;
    }
    bool staticMatched = false;
    if (tryStatic(ds, &staticMatched, &allowMask)) {
        return;
    }
    if (pathMatched || staticMatched) {
        if (method == httpMethod::options) {
            allowMask |= detail::methodBit(httpMethod::options);
            char allow[64];
            detail::appendAllowMethods(allowMask, allow, sizeof(allow));
            ds.response->status(httpStatus::noContent);
            (void)ds.response->header("Allow", allow);
            return;
        }
        (void)server.methodNotAllowedCount_.fetch_add(
            1u, ftl::memoryOrder::relaxed);
        char allow[64];
        detail::appendAllowMethods(
            allowMask | detail::methodBit(httpMethod::options), allow,
            sizeof(allow));
        ds.response->status(httpStatus::methodNotAllowed);
        (void)ds.response->header("Allow", allow);
        if (server.methodNotAllowed_ != nullptr) {
            server.methodNotAllowed_(*ds.request, *ds.response,
                                     server.methodNotAllowedContext_);
        } else {
            ds.response->text("405 Method Not Allowed\n");
        }
        return;
    }
    (void)server.notFoundCount_.fetch_add(1u, ftl::memoryOrder::relaxed);
    ds.response->status(httpStatus::notFound);
    if (server.notFound_ != nullptr) {
        server.notFound_(*ds.request, *ds.response, server.notFoundContext_);
    } else {
        ds.response->text("404 Not Found\n");
    }
}

inline void httpServerHandler::middlewareThunk(void* raw) noexcept {
    httpDispatchState* ds = static_cast<httpDispatchState*>(raw);
    if (ds != nullptr && ds->handler != nullptr) {
        ds->handler->runMiddleware(*ds);
    }
}

inline void httpServerHandler::runMiddleware(httpDispatchState& ds) noexcept {
    httpServer& server = *ds.server;
    while (ds.middlewareIndex < server.router_.middlewareCount()) {
        const httpMiddlewareEntry* entry =
            server.router_.middlewareAt(ds.middlewareIndex);
        ++ds.middlewareIndex;
        if (entry == nullptr || entry->function == nullptr) {
            continue;
        }
        const stringRef path(ds.requestState->path, ds.requestState->pathLength);
        if (!detail::prefixMatches(entry->prefix, path)) {
            continue;
        }
        httpNext next(&httpServerHandler::middlewareThunk, &ds);
        entry->function(*ds.request, *ds.response, entry->context, next);
        return;
    }
    finalDispatch(ds);
}

inline void httpServerHandler::http2RequestThunk(
    const ftl::protocol::http2Request& request,
    ftl::protocol::http2Response& response, void* context) noexcept {
    if (context == nullptr) {
        return;
    }
    httpConnState* state = static_cast<httpConnState*>(context);
    if (state->handler != nullptr) {
        (void)state->handler->handleHttp2Request(request, response, state);
    }
}

inline bool httpServerHandler::handleHttp2Request(
    const ftl::protocol::http2Request& request,
    ftl::protocol::http2Response& response,
    httpConnState* connState) noexcept {
    if (server_ == nullptr) {
        detail::h2SetPlainError(response, 500);
        return false;
    }
    httpServer& server = *server_;
    response.reset();
    if (request.method.size() == 0 || request.path.size() == 0 ||
        request.path.data()[0] != '/') {
        noteStatusCode(server, 400);
        detail::h2SetPlainError(response, 400);
        return false;
    }
    ftl::vector<u8> block;
    if (!detail::h2AppendBytes(block, request.method.data(),
                               request.method.size()) ||
        !detail::h2AppendByte(block, ' ') ||
        !detail::h2AppendBytes(block, request.path.data(),
                               request.path.size()) ||
        !detail::h2AppendLiteral(block, " HTTP/1.1\r\nHost: ", 17u)) {
        detail::h2SetPlainError(response, 500);
        return false;
    }
    const char* hostData = nullptr;
    usize hostLength = 0;
    if (request.authority.size() != 0) {
        hostData = request.authority.data();
        hostLength = request.authority.size();
    } else {
        for (usize i = 0; i < request.headers.size(); ++i) {
            const ftl::protocol::http2Header& header = request.headers[i];
            if (header.name.size() == 4 &&
                detail::equalsNoCase(header.name.data(), 4, "host", 4)) {
                hostData = header.value.data();
                hostLength = header.value.size();
                break;
            }
        }
    }
    if (hostData == nullptr || hostLength == 0) {
        hostData = "localhost";
        hostLength = 9;
    }
    if (!detail::h2AppendBytes(block, hostData, hostLength) ||
        !detail::h2AppendLiteral(block, "\r\n", 2u)) {
        detail::h2SetPlainError(response, 500);
        return false;
    }
    for (usize i = 0; i < request.headers.size(); ++i) {
        const ftl::protocol::http2Header& header = request.headers[i];
        if (header.name.size() == 0 || header.name.data()[0] == ':') {
            continue;
        }
        if (header.name.size() == 4 &&
            detail::equalsNoCase(header.name.data(), 4, "host", 4)) {
            continue;
        }
        if (detail::equalsNoCase(header.name.data(), header.name.size(),
                                 "connection", 10) ||
            detail::equalsNoCase(header.name.data(), header.name.size(),
                                 "keep-alive", 10) ||
            detail::equalsNoCase(header.name.data(), header.name.size(),
                                 "proxy-connection", 16) ||
            detail::equalsNoCase(header.name.data(), header.name.size(),
                                 "transfer-encoding", 17) ||
            detail::equalsNoCase(header.name.data(), header.name.size(),
                                 "upgrade", 7)) {
            continue;
        }
        if (!detail::h2AppendBytes(block, header.name.data(),
                                   header.name.size()) ||
            !detail::h2AppendLiteral(block, ": ", 2u) ||
            !detail::h2AppendBytes(block, header.value.data(),
                                   header.value.size()) ||
            !detail::h2AppendLiteral(block, "\r\n", 2u)) {
            detail::h2SetPlainError(response, 500);
            return false;
        }
    }
    if (!detail::h2AppendLiteral(block, "\r\n", 2u)) {
        detail::h2SetPlainError(response, 500);
        return false;
    }
    if (block.size() > server.activeOptions_.maxHeaderBytes) {
        noteStatusCode(server, 431);
        detail::h2SetPlainError(response, 431);
        return false;
    }
    httpRequestState state{};
    resetRequestState(state);
    if (connState != nullptr) {
        state.address = connState->request.address;
        state.remoteTextLength = connState->request.remoteTextLength;
        for (usize i = 0;
             i < state.remoteTextLength &&
             i + 1u < sizeof(state.remoteText);
             ++i) {
            state.remoteText[i] = connState->request.remoteText[i];
        }
        if (state.remoteTextLength >= sizeof(state.remoteText)) {
            state.remoteTextLength = sizeof(state.remoteText) - 1u;
        }
        state.remoteText[state.remoteTextLength] = '\0';
    }
    const u16 parseError = detail::parseRequestHeader(
        block.data(), block.size(), server.activeOptions_.maxBodyBytes,
        state);
    if (parseError != 0) {
        noteStatusCode(server, parseError);
        detail::h2SetPlainError(response, parseError);
        return false;
    }
    state.body = request.body.data();
    state.bodyLength = request.body.size();
    state.contentLength = request.body.size();
    (void)server.requests_.fetch_add(1u, ftl::memoryOrder::relaxed);
    httpRequest parsedRequest(&state);
    httpResponse parsedResponse;
    httpDispatchState ds;
    ds.server = &server;
    ds.handler = this;
    ds.request = &parsedRequest;
    ds.response = &parsedResponse;
    ds.requestState = &state;
    ds.middlewareIndex = 0;
    ds.finalRan = false;
    runMiddleware(ds);
    if (parsedResponse.failed()) {
        renderError(server, state, parsedResponse, 500);
    }
    if (parsedResponse.isFile()) {
        const char* root = parsedResponse.hasFileRootOverride()
                               ? parsedResponse.fileRootOverride()
                               : server.activeOptions_.fileRoot.c_str();
        const httpStaticOptions* fileOptions =
            parsedResponse.fileOptions();
        const u64 maxBytes =
            (fileOptions != nullptr && fileOptions->maxFileBytes != 0)
                ? fileOptions->maxFileBytes
                : server.activeOptions_.maxFileBytes;
        const char* cacheControl =
            (fileOptions != nullptr && !fileOptions->cacheControl.empty())
                ? fileOptions->cacheControl.c_str()
                : nullptr;
        const char* index =
            fileOptions != nullptr ? fileOptions->index.c_str() : nullptr;
        const stringRef rawPath = parsedResponse.filePath();
        char normalized[kMaxPathBytes + 1];
        const detail::httpPathResult normalizeResult =
            detail::staticPathNormalize(rawPath.data, rawPath.length,
                                        nullptr, normalized,
                                        sizeof(normalized));
        if (normalizeResult == detail::httpPathResult::forbidden) {
            noteStatusCode(server, 403);
            detail::h2SetPlainError(response, 403);
        } else if (normalizeResult != detail::httpPathResult::ok) {
            noteStatusCode(server, 400);
            detail::h2SetPlainError(response, 400);
        } else {
            detail::fileHandle handle;
            char resolved[kMaxPathBytes + 1];
            const detail::fileOpenStatus openStatus = detail::openBeneath(
                root, normalized, index, &handle, resolved,
                sizeof(resolved));
            if (openStatus == detail::fileOpenStatus::forbidden) {
                noteStatusCode(server, 403);
                detail::h2SetPlainError(response, 403);
            } else if (openStatus == detail::fileOpenStatus::notFound) {
                noteStatusCode(server, 404);
                detail::h2SetPlainError(response, 404);
            } else if (openStatus == detail::fileOpenStatus::badRequest) {
                noteStatusCode(server, 400);
                detail::h2SetPlainError(response, 400);
            } else if (openStatus != detail::fileOpenStatus::ok ||
                       !handle.valid) {
                noteStatusCode(server, 500);
                detail::h2SetPlainError(response, 500);
            } else if (handle.size > maxBytes ||
                       handle.size >
                           static_cast<u64>(0x7FFFFFFFu)) {
                noteStatusCode(server, 413);
                detail::h2SetPlainError(response, 413);
            } else if (handle.size >
                       static_cast<u64>(server.activeMaxH2FileBytes_)) {
                noteStatusCode(server, 413);
                detail::h2SetPlainError(response, 413);
            } else {
                ftl::protocol::http2BodyLease lease;
                const bool large =
                    handle.size >= detail::kH2LargeFileThreshold;
                const u16 acquireStatus = server.acquireH2Buffer(
                    static_cast<usize>(handle.size), large);
                if (acquireStatus != 0u) {
                    noteStatusCode(server, acquireStatus);
                    detail::h2SetPlainError(response, acquireStatus);
                } else {
                    lease.arm(&server, static_cast<u64>(handle.size),
                              large ? 1ull : 0ull,
                              &httpServer::releaseH2Lease);
                    ftl::vector<u8> data;
                    bool loaded = true;
                    if (handle.size != 0 &&
                        !data.resize(static_cast<usize>(handle.size))) {
                        loaded = false;
                    }
                    usize offset = 0;
                    while (loaded && offset < data.size()) {
                        usize want = data.size() - offset;
                        if (want > 65536u) {
                            want = 65536u;
                        }
                        usize got = 0;
                        if (!handle.read(data.data() + offset, want,
                                         &got) ||
                            got == 0) {
                            loaded = false;
                            break;
                        }
                        offset += got;
                    }
                    if (!loaded) {
                        noteStatusCode(server, 500);
                        detail::h2SetPlainError(response, 500);
                    } else {
                        const usize fileLength = data.size();
                        response.status(parsedResponse.statusCode());
                        detail::h2CopyResponseHeaders(parsedResponse,
                                                      response);
                        detail::h2SetContentLength(
                            response, response.statusCode(), fileLength);
                        if (!parsedResponse.hasHeader("Content-Type")) {
                            const char* mime =
                                detail::mimeTypeForPath(resolved);
                            (void)response.header("content-type", mime);
                        }
                        if (cacheControl != nullptr &&
                            !parsedResponse.hasHeader("Cache-Control")) {
                            (void)response.header("cache-control",
                                                  cacheControl);
                        }
                        if (fileLength != 0) {
                            (void)response.body(
                                static_cast<ftl::vector<u8>&&>(data));
                        }
                        response.setBodyLease(
                            static_cast<ftl::protocol::http2BodyLease&&>(
                                lease));
                    }
                }
            }
        }
    } else {
        response.status(parsedResponse.statusCode());
        detail::h2CopyResponseHeaders(parsedResponse, response);
        detail::h2SetContentLength(response, response.statusCode(),
                                   parsedResponse.bodyLength());
        if (parsedResponse.bodyLength() != 0 &&
            parsedResponse.bodyData() != nullptr) {
            (void)response.body(parsedResponse.bodyData(),
                                parsedResponse.bodyLength());
        }
    }
    (void)server.responses_.fetch_add(1u, ftl::memoryOrder::relaxed);
    return true;
}

inline bool httpServerHandler::handleRequest(
    ftl::net::Connection& conn, httpConnState& state) noexcept {
    httpServer& server = *server_;
    httpRequestState& requestState = state.request;
    const u64 limit = server.activeOptions_.keepAliveMaxRequests;
    const u32 counted = state.requestsHandled + 1u;
    state.requestsHandled = counted;
    bool keep = requestState.keepAlive && server.activeOptions_.keepAlive;
    if (limit != 0 && static_cast<u64>(counted) >= limit) {
        keep = false;
    }
    (void)server.requests_.fetch_add(1u, ftl::memoryOrder::relaxed);
    conn.MarkRequestComplete();
    conn.SetPhase(ftl::net::ConnectionPhase::Processing);
    u64 deadlineMs = 0;
    if (server.activeOptions_.processingTimeoutMs != 0) {
        deadlineMs = detail::httpNowMs() + server.activeOptions_.processingTimeoutMs;
    }
    httpRequest request(&requestState);
    httpResponse response;
    httpDispatchState ds;
    ds.server = &server;
    ds.handler = this;
    ds.request = &request;
    ds.response = &response;
    ds.requestState = &requestState;
    ds.middlewareIndex = 0;
    ds.finalRan = false;
    runMiddleware(ds);
    const bool keepResult =
        sendResponse(conn, requestState, response, keep, deadlineMs,
                     state.tlsSession);
    conn.SetPhase(ftl::net::ConnectionPhase::Header);
    if (keepResult) {
        (void)server.responses_.fetch_add(1u, ftl::memoryOrder::relaxed);
        return true;
    }
    return false;
}

inline usize httpServerHandler::processPlain(httpConnState& state,
                                           ftl::net::Connection& conn,
                                           const u8* dataPtr,
                                           usize dataLength) noexcept {
    if (server_ == nullptr || dataPtr == nullptr || dataLength == 0) {
        return dataLength;
    }
    httpServer& server = *server_;
    usize consumedTotal = 0;
    while (consumedTotal < dataLength) {
        if (state.readingBody) {
            const usize remaining = dataLength - consumedTotal;
            const usize take =
                state.bodyRemaining < static_cast<u64>(remaining)
                    ? static_cast<usize>(state.bodyRemaining)
                    : remaining;
            if (take == 0) {
                return consumedTotal;
            }
            if (state.bodyBuf == nullptr ||
                state.bodyLength + take + 1u > state.bodyCapacity) {
                state.closing = true;
                conn.CloseNow(ftl::net::CloseReason::Error);
                return dataLength;
            }
            ftl::mem::Copy(state.bodyBuf + state.bodyLength,
                           dataPtr + consumedTotal, take);
            state.bodyLength += take;
            state.bodyRemaining -= static_cast<u64>(take);
            consumedTotal += take;
            if (state.bodyRemaining != 0) {
                return consumedTotal;
            }
            state.readingBody = false;
            state.bodyBuf[state.bodyLength] = 0;
            state.request.body = state.bodyBuf;
            state.request.bodyLength = state.bodyLength;
            const bool keep = handleRequest(conn, state);
            if (!keep) {
                state.closing = true;
                if (state.tlsSession != nullptr &&
                    state.tlsSession->isHandshaked()) {
                    (void)state.tlsSession->close();
                }
                conn.Close();
                return dataLength;
            }
            continue;
        }
        const usize remaining = dataLength - consumedTotal;
        const usize maxHeader = server.activeOptions_.maxHeaderBytes;
        const usize searchLength = remaining < maxHeader ? remaining : maxHeader;
        const usize headerEnd = detail::findHeaderEnd(
            dataPtr + consumedTotal, searchLength);
        if (headerEnd == 0) {
            if (remaining >= maxHeader) {
                (void)server.headersTooLarge_.fetch_add(
                    1u, ftl::memoryOrder::relaxed);
                (void)sendSimpleError(conn, 431, false, nullptr, state.tlsSession);
                state.closing = true;
                return dataLength;
            }
            return consumedTotal;
        }
        if (!ensureHeaderBuffer(state, maxHeader)) {
            (void)sendSimpleError(conn, 500, false, nullptr, state.tlsSession);
            state.closing = true;
            return dataLength;
        }
        ftl::mem::Copy(state.headerBuf, dataPtr + consumedTotal, headerEnd);
        state.headerBuf[headerEnd] = 0;
        resetRequestState(state.request);
        state.request.headerBlock = state.headerBuf;
        state.request.headerBlockLength = headerEnd;
        const u16 parseError = detail::parseRequestHeader(
            state.headerBuf, headerEnd, server.activeOptions_.maxBodyBytes,
            state.request);
        if (parseError != 0) {
            noteStatusCode(server, parseError);
            (void)sendSimpleError(
                conn, parseError,
                state.request.method == httpMethod::head, nullptr,
                state.tlsSession);
            state.closing = true;
            return dataLength;
        }
        consumedTotal += headerEnd;
        if (state.request.expectContinue && state.request.contentLength > 0) {
            static constexpr char kContinueResponse[] =
                "HTTP/1.1 100 Continue\r\n\r\n";
            (void)detail::httpTransportSend(
                &conn, state.tlsSession, kContinueResponse,
                sizeof(kContinueResponse) - 1u);
        }
        if (state.request.contentLength > 0) {
            const u64 bodySize = state.request.contentLength;
            if (bodySize >= static_cast<u64>(state.bodyCapacity) ||
                state.bodyCapacity == 0) {
                const usize needed = static_cast<usize>(bodySize) + 1u;
                if (!ensureBodyBuffer(state, needed)) {
                    (void)sendSimpleError(
                        conn, 500, state.request.method == httpMethod::head,
                        nullptr, state.tlsSession);
                    state.closing = true;
                    return dataLength;
                }
            }
            state.bodyLength = 0;
            state.bodyRemaining = bodySize;
            state.readingBody = true;
            continue;
        }
        state.request.body = nullptr;
        state.request.bodyLength = 0;
        const bool keep = handleRequest(conn, state);
        if (!keep) {
            state.closing = true;
            if (state.tlsSession != nullptr &&
                state.tlsSession->isHandshaked()) {
                (void)state.tlsSession->close();
            }
            conn.Close();
            return dataLength;
        }
    }
    return consumedTotal;
}

inline usize httpServerHandler::OnData(ftl::net::WorkerContext& worker,
                                       ftl::net::Connection& conn,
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
    httpConnState& state = states_[index];
    if (state.closing) {
        return data.Length;
    }
    if (server_->activeTlsContext_ == nullptr) {
        return processPlain(state, conn, data.Data, data.Length);
    }
    if (state.tlsSession == nullptr) {
        state.closing = true;
        conn.CloseNow(ftl::net::CloseReason::Error);
        return data.Length;
    }
    (void)state.tlsSession->feed(data);
    if (state.tlsSession->state() == tls::tlsState::failed) {
        state.closing = true;
        conn.CloseAfterWrite(ftl::net::CloseReason::Error);
        return data.Length;
    }
    if (state.tlsSession->isHandshaked() && !state.h2Checked) {
        state.h2Checked = true;
        if (state.tlsSession->selectedAlpn() == "h2") {
            if (!createH2Session(state)) {
                state.closing = true;
                conn.CloseAfterWrite(ftl::net::CloseReason::Error);
                return data.Length;
            }
            conn.SetPhase(ftl::net::ConnectionPhase::Read);
            if (!flushH2Output(state, conn)) {
                return data.Length;
            }
        }
    }
    (void)state.tlsSession->read(state.tlsPlain);
    if (state.h2Session != nullptr) {
        if (state.tlsPlainOffset < state.tlsPlain.size()) {
            const usize available =
                state.tlsPlain.size() - state.tlsPlainOffset;
            state.h2Session->onInput(
                state.tlsPlain.data() + state.tlsPlainOffset, available);
            state.tlsPlain.clear();
            state.tlsPlainOffset = 0;
        }
        if (!flushH2Output(state, conn)) {
            return data.Length;
        }
        if (state.h2Session->closeRequested() && !state.closing) {
            state.closing = true;
            const ftl::net::CloseReason reason =
                state.h2Session->lastError() !=
                        ftl::protocol::http2Error::none
                    ? ftl::net::CloseReason::Error
                    : ftl::net::CloseReason::LocalClose;
            if (state.tlsSession->isHandshaked()) {
                (void)state.tlsSession->close();
            }
            conn.CloseAfterWrite(reason);
            return data.Length;
        }
    } else if (state.tlsPlainOffset < state.tlsPlain.size()) {
        const usize available = state.tlsPlain.size() - state.tlsPlainOffset;
        const usize consumed = processPlain(
            state, conn, state.tlsPlain.data() + state.tlsPlainOffset,
            available);
        state.tlsPlainOffset += consumed;
        if (state.tlsPlainOffset >= state.tlsPlain.size()) {
            state.tlsPlain.clear();
            state.tlsPlainOffset = 0;
        } else if (state.tlsPlainOffset != 0) {
            const usize remaining =
                state.tlsPlain.size() - state.tlsPlainOffset;
            for (usize i = 0; i < remaining; ++i) {
                state.tlsPlain[i] = state.tlsPlain[state.tlsPlainOffset + i];
            }
            (void)state.tlsPlain.resize(remaining);
            state.tlsPlainOffset = 0;
        }
    }
    if (state.tlsSession->isClosed() && !state.closing) {
        state.closing = true;
        conn.CloseAfterWrite(ftl::net::CloseReason::LocalClose);
    }
    return data.Length;
}

} // namespace ftl::http
