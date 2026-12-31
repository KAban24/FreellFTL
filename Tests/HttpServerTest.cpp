#if defined(_WIN32)
#include <cstdio>
int main() {
    std::printf("HttpServerTest skipped on Windows\n");
    return 0;
}
#else

#include "protocol/http.hpp"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

namespace {

int gChecks = 0;
int gFailures = 0;

void check(bool condition, const char* expression, int line) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        std::fprintf(stderr, "CHECK failed %s:%d: %s\n", __FILE__, line,
                     expression);
    }
}

#define CHECK(condition) check((condition), #condition, __LINE__)

bool contains(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}

void sleepMs(int milliseconds) {
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
}

bool createSparseFile(const std::string& path, long long size) {
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        return false;
    }
    const bool ok = ::ftruncate(::fileno(file), static_cast<off_t>(size)) == 0;
    std::fclose(file);
    return ok;
}

bool writeFile(const std::string& path, const std::string& content) {
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        return false;
    }
    const size_t written = std::fwrite(content.data(), 1, content.size(), file);
    std::fclose(file);
    return written == content.size();
}

class rawClient {
public:
    explicit rawClient(ftl::u16 port) : fd_(-1) {
        fd_ = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd_ < 0) {
            return;
        }
        timeval timeout{};
        timeout.tv_sec = 5;
        timeout.tv_usec = 0;
        (void)::setsockopt(fd_, SOL_SOCKET, SO_RCVTIMEO, &timeout,
                           sizeof(timeout));
        (void)::setsockopt(fd_, SOL_SOCKET, SO_SNDTIMEO, &timeout,
                           sizeof(timeout));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(port);
        (void)::inet_pton(AF_INET, "127.0.0.1", &address.sin_addr);
        if (::connect(fd_, reinterpret_cast<sockaddr*>(&address),
                      sizeof(address)) != 0) {
            ::close(fd_);
            fd_ = -1;
        }
    }
    ~rawClient() {
        if (fd_ >= 0) {
            ::close(fd_);
        }
    }
    rawClient(const rawClient&) = delete;
    rawClient& operator=(const rawClient&) = delete;

    bool valid() const { return fd_ >= 0; }

    bool send(const std::string& data) {
        if (fd_ < 0) {
            return false;
        }
        size_t sent = 0;
        while (sent < data.size()) {
            const ssize_t result =
                ::send(fd_, data.data() + sent, data.size() - sent, 0);
            if (result <= 0) {
                return false;
            }
            sent += static_cast<size_t>(result);
        }
        return true;
    }

    bool readMore() {
        char chunk[4096];
        const ssize_t result = ::recv(fd_, chunk, sizeof(chunk), 0);
        if (result <= 0) {
            return false;
        }
        buffer_.append(chunk, static_cast<size_t>(result));
        return true;
    }

    std::string readResponse(bool headOnly = false) {
        size_t headerEnd = std::string::npos;
        while ((headerEnd = buffer_.find("\r\n\r\n")) == std::string::npos) {
            if (!readMore()) {
                std::string partial = buffer_;
                buffer_.clear();
                return partial;
            }
            if (buffer_.size() > (1u << 20)) {
                return std::string();
            }
        }
        std::string response = buffer_.substr(0, headerEnd + 4);
        buffer_.erase(0, headerEnd + 4);
        const int code = statusCode(response);
        const std::string lengthText = headerValue(response, "Content-Length");
        size_t contentLength = 0;
        if (!lengthText.empty()) {
            contentLength = static_cast<size_t>(
                std::strtoull(lengthText.c_str(), nullptr, 10));
        }
        const bool noBody = headOnly || (code >= 100 && code < 200) ||
                            code == 204 || code == 304;
        if (!noBody && contentLength > 0) {
            while (buffer_.size() < contentLength) {
                if (!readMore()) {
                    break;
                }
            }
            const size_t take = std::min(contentLength, buffer_.size());
            response.append(buffer_.data(), take);
            buffer_.erase(0, take);
        }
        return response;
    }

    bool expectClosed() {
        char byte = 0;
        const ssize_t result = ::recv(fd_, &byte, 1, 0);
        return result == 0;
    }

private:
    static int statusCode(const std::string& response) {
        if (response.size() < 12 || response.compare(0, 9, "HTTP/1.1 ") != 0) {
            return 0;
        }
        return std::atoi(response.c_str() + 9);
    }

    static std::string headerValue(const std::string& response,
                                   const char* name) {
        const size_t lineEnd = response.find("\r\n");
        if (lineEnd == std::string::npos) {
            return std::string();
        }
        const size_t headerEnd = response.find("\r\n\r\n");
        size_t pos = lineEnd + 2;
        const size_t limit =
            headerEnd == std::string::npos ? response.size() : headerEnd;
        const size_t nameLength = std::strlen(name);
        while (pos + 2 <= limit) {
            const size_t end = response.find("\r\n", pos);
            if (end == std::string::npos || end > limit) {
                break;
            }
            const size_t colon = response.find(':', pos);
            if (colon != std::string::npos && colon < end &&
                colon - pos == nameLength) {
                bool match = true;
                for (size_t i = 0; i < nameLength; ++i) {
                    const char a = response[pos + i];
                    const char b = name[i];
                    const char lowerA =
                        (a >= 'A' && a <= 'Z') ? static_cast<char>(a - 'A' + 'a')
                                               : a;
                    const char lowerB =
                        (b >= 'A' && b <= 'Z') ? static_cast<char>(b - 'A' + 'a')
                                               : b;
                    if (lowerA != lowerB) {
                        match = false;
                        break;
                    }
                }
                if (match) {
                    size_t valueStart = colon + 1;
                    while (valueStart < end &&
                           (response[valueStart] == ' ' ||
                            response[valueStart] == '\t')) {
                        ++valueStart;
                    }
                    return response.substr(valueStart, end - valueStart);
                }
            }
            pos = end + 2;
        }
        return std::string();
    }

    int fd_;
    std::string buffer_;
};

int responseStatus(const std::string& response) {
    if (response.size() < 12) {
        return 0;
    }
    return std::atoi(response.c_str() + 9);
}

std::string responseBody(const std::string& response) {
    const size_t pos = response.find("\r\n\r\n");
    if (pos == std::string::npos) {
        return std::string();
    }
    return response.substr(pos + 4);
}

std::string responseHeader(const std::string& response, const char* name) {
    const size_t lineEnd = response.find("\r\n");
    if (lineEnd == std::string::npos) {
        return std::string();
    }
    const size_t headerEnd = response.find("\r\n\r\n");
    const size_t limit =
        headerEnd == std::string::npos ? response.size() : headerEnd;
    const size_t nameLength = std::strlen(name);
    size_t pos = lineEnd + 2;
    while (pos < limit) {
        const size_t end = response.find("\r\n", pos);
        if (end == std::string::npos || end > limit) {
            break;
        }
        const size_t colon = response.find(':', pos);
        if (colon != std::string::npos && colon < end &&
            colon - pos == nameLength) {
            bool match = true;
            for (size_t i = 0; i < nameLength; ++i) {
                const char a = response[pos + i];
                const char b = name[i];
                const char lowerA =
                    (a >= 'A' && a <= 'Z') ? static_cast<char>(a - 'A' + 'a') : a;
                const char lowerB =
                    (b >= 'A' && b <= 'Z') ? static_cast<char>(b - 'A' + 'a') : b;
                if (lowerA != lowerB) {
                    match = false;
                    break;
                }
            }
            if (match) {
                size_t valueStart = colon + 1;
                while (valueStart < end &&
                       (response[valueStart] == ' ' ||
                        response[valueStart] == '\t')) {
                    ++valueStart;
                }
                return response.substr(valueStart, end - valueStart);
            }
        }
        pos = end + 2;
    }
    return std::string();
}

// Shared test state and handlers.
struct testContext {
    std::atomic<ftl::u64> handlerCalls{0};
    std::atomic<ftl::u64> contextCalls{0};
};

struct middlewareContext {
    const char* tag;
};

std::atomic<int> gOrderState{0};
std::atomic<bool> gBlockReached{false};
std::string gStaticRoot;

bool pathIs(const ftl::http::httpRequest& request, const char* path) {
    return request.path().equals(path);
}

void appendRef(std::string& out, ftl::http::stringRef value) {
    if (value.data != nullptr && value.length != 0) {
        out.append(value.data, value.length);
    }
}

void healthHandler(ftl::http::httpRequest&, ftl::http::httpResponse& response,
                   void*) noexcept {
    response.json("{\"status\":\"ok\"}");
}

void helloHandler(ftl::http::httpRequest& request,
                  ftl::http::httpResponse& response, void*) noexcept {
    std::string body = "name=";
    appendRef(body, request.param("name"));
    body += ";x=";
    appendRef(body, request.query("x"));
    body += ";y=";
    appendRef(body, request.query("y"));
    body += ";h=";
    appendRef(body, request.header("x-test"));
    body += ";c=";
    appendRef(body, request.cookie("sid"));
    body += ";v=";
    body += request.isHttp11() ? "1.1" : "1.0";
    body += ";m=";
    appendRef(body, request.methodName());
    body += ";r=";
    appendRef(body, request.remoteAddress());
    body += ";p=";
    body += std::to_string(static_cast<unsigned>(request.address().Port()));
    body += ";";
    response.header("X-Hello", "ok").text(body.c_str(), body.size());
}

void echoHandler(ftl::http::httpRequest& request,
                 ftl::http::httpResponse& response, void*) noexcept {
    response.header("X-Method", "POST");
    const std::string length = std::to_string(request.contentLength());
    response.header("X-Content-Length", length.c_str());
    response.text(request.text().data, request.text().length);
}

void putHandler(ftl::http::httpRequest& request,
                ftl::http::httpResponse& response, void*) noexcept {
    std::string body = "put:";
    appendRef(body, request.param("id"));
    response.text(body.c_str(), body.size());
}

void patchHandler(ftl::http::httpRequest& request,
                  ftl::http::httpResponse& response, void*) noexcept {
    std::string body = "patch:";
    appendRef(body, request.param("id"));
    response.text(body.c_str(), body.size());
}

void deleteHandler(ftl::http::httpRequest& request,
                   ftl::http::httpResponse& response, void*) noexcept {
    std::string body = "delete:";
    appendRef(body, request.param("id"));
    response.text(body.c_str(), body.size());
}

void headHandler(ftl::http::httpRequest&, ftl::http::httpResponse& response,
                 void*) noexcept {
    response.header("X-Head", "yes").json("{\"head\":true}");
}

void optionsHandler(ftl::http::httpRequest&,
                    ftl::http::httpResponse& response, void*) noexcept {
    response.status(ftl::http::httpStatus::noContent)
        .header("Allow", "GET, POST, OPTIONS");
}

void htmlHandler(ftl::http::httpRequest&, ftl::http::httpResponse& response,
                 void*) noexcept {
    response.html("<h1>hi</h1>");
}

void bytesHandler(ftl::http::httpRequest&, ftl::http::httpResponse& response,
                  void*) noexcept {
    const unsigned char data[] = {1, 2, 3, 4};
    response.header("X-Bytes", "4").bytes(data, sizeof(data),
                                          "application/octet-stream");
}

void redirectHandler(ftl::http::httpRequest&,
                     ftl::http::httpResponse& response, void*) noexcept {
    response.redirect(ftl::http::httpStatus::found, "/health");
}

void noContentHandler(ftl::http::httpRequest&,
                      ftl::http::httpResponse& response, void*) noexcept {
    response.noContent();
}

void wildcardHandler(ftl::http::httpRequest& request,
                     ftl::http::httpResponse& response, void*) noexcept {
    std::string body = "wild:";
    appendRef(body, request.param("path"));
    response.text(body.c_str(), body.size());
}

void multiGetHandler(ftl::http::httpRequest&,
                     ftl::http::httpResponse& response, void*) noexcept {
    response.text("multi-get");
}

void multiPostHandler(ftl::http::httpRequest&,
                      ftl::http::httpResponse& response, void*) noexcept {
    response.text("multi-post");
}

void apiHandler(ftl::http::httpRequest& request,
                ftl::http::httpResponse& response, void*) noexcept {
    std::string body = "api:";
    appendRef(body, request.param("id"));
    body += ";q=";
    appendRef(body, request.query("q"));
    response.text(body.c_str(), body.size());
}

void orderHandler(ftl::http::httpRequest&, ftl::http::httpResponse& response,
                  void*) noexcept {
    if (gOrderState.load(std::memory_order_acquire) == 123) {
        response.text("123H");
    } else {
        response.text("bad-order");
    }
}

void blockedHandler(ftl::http::httpRequest&,
                    ftl::http::httpResponse& response, void*) noexcept {
    gBlockReached.store(true, std::memory_order_relaxed);
    response.status(500).text("unreachable");
}

void mwFirst(ftl::http::httpRequest& request,
             ftl::http::httpResponse& response, void*,
             ftl::http::httpNext& next) noexcept {
    if (pathIs(request, "/order")) {
        int expected = 0;
        (void)gOrderState.compare_exchange_strong(expected, 1);
    }
    response.header("X-Mw1", "1");
    next.next();
}

void mwSecond(ftl::http::httpRequest& request,
              ftl::http::httpResponse& response, void*,
              ftl::http::httpNext& next) noexcept {
    if (pathIs(request, "/order")) {
        int expected = 1;
        (void)gOrderState.compare_exchange_strong(expected, 12);
    }
    response.header("X-Mw2", "2");
    next.next();
}

void mwBlock(ftl::http::httpRequest& request,
             ftl::http::httpResponse& response, void*,
             ftl::http::httpNext& next) noexcept {
    if (pathIs(request, "/order")) {
        int expected = 12;
        (void)gOrderState.compare_exchange_strong(expected, 123);
    }
    if (pathIs(request, "/blocked")) {
        response.status(ftl::http::httpStatus::forbidden).text("blocked");
        return;
    }
    next.next();
}

void mwApi(ftl::http::httpRequest&, ftl::http::httpResponse& response,
           void* context, ftl::http::httpNext& next) noexcept {
    const middlewareContext* item = static_cast<const middlewareContext*>(context);
    response.header("X-Api", item != nullptr ? item->tag : "?");
    next.next();
}

void ctxHandler(ftl::http::httpRequest&, ftl::http::httpResponse& response,
                void* context) noexcept {
    testContext* ctx = static_cast<testContext*>(context);
    if (ctx != nullptr) {
        (void)ctx->handlerCalls.fetch_add(1u, std::memory_order_relaxed);
        (void)ctx->contextCalls.fetch_add(1u, std::memory_order_relaxed);
    }
    response.text("ctx");
}

void notFoundHandler(ftl::http::httpRequest&,
                     ftl::http::httpResponse& response, void*) noexcept {
    response.text("custom-404");
}

void methodNotAllowedHandler(ftl::http::httpRequest&,
                             ftl::http::httpResponse& response,
                             void*) noexcept {
    response.text("custom-405");
}

void errorHandlerFn(ftl::http::httpRequest&, ftl::http::httpResponse& response,
                    void*) noexcept {
    response.status(500).text("custom-500");
}

void failHandler(ftl::http::httpRequest&, ftl::http::httpResponse& response,
                 void*) noexcept {
    response.header("Bad Name", "x");
    response.text("never");
}

void sseHandler(ftl::http::httpRequest&, ftl::http::httpResponse& response,
                void*) noexcept {
    response.sseOpen()
        .sseRetry(1500)
        .sseEvent("1", "tick", "line1\nline2")
        .sseEvent("2", "done", "bye")
        .sseComment("note");
}

void escapeHandler(ftl::http::httpRequest&, ftl::http::httpResponse& response,
                   void*) noexcept {
    const ftl::string escaped =
        ftl::http::jsonEscape(ftl::http::stringRef("a\"b\n\\"));
    std::string body = "\"";
    body.append(escaped.c_str(), escaped.size());
    body += "\"";
    response.json(body.c_str(), body.size());
}

void fileHandler(ftl::http::httpRequest&, ftl::http::httpResponse& response,
                 void*) noexcept {
    response.file("hello.txt");
}

void fileTraversalHandler(ftl::http::httpRequest&,
                          ftl::http::httpResponse& response,
                          void*) noexcept {
    response.file("../outside.txt");
}
void fileAtDefaultHandler(ftl::http::httpRequest&,
                          ftl::http::httpResponse& response,
                          void*) noexcept {
    response.fileAt(gStaticRoot.c_str(), "hello.txt");
}

void fileAtLocalHandler(ftl::http::httpRequest&,
                        ftl::http::httpResponse& response,
                        void*) noexcept {
    ftl::http::httpStaticOptions local;
    local.cacheControl = "private, max-age=1";
    response.fileAt(gStaticRoot.c_str(), "hello.txt", local);
}

void fileSymlinkHandler(ftl::http::httpRequest&,
                        ftl::http::httpResponse& response,
                        void*) noexcept {
    response.file("link-outside.txt");
}

void lateMiddleware(ftl::http::httpRequest&, ftl::http::httpResponse& response,
                    void*, ftl::http::httpNext& next) noexcept {
    response.header("X-Late", "1");
    next.next();
}

void lateNotFoundHandler(ftl::http::httpRequest&,
                         ftl::http::httpResponse& response,
                         void*) noexcept {
    response.status(404).text("late-404");
}

} // namespace

int main() {
    const char* tempRoot = std::getenv("TMPDIR");
    if (tempRoot == nullptr || tempRoot[0] == '\0') {
        tempRoot = "/tmp";
    }
    const std::string pidText = std::to_string(::getpid());
    const std::string parentDir =
        std::string(tempRoot) + "/ftl_http_proto_" + pidText;
    const std::string baseDir = parentDir + "/htdocs";
    const std::string outsideFile = parentDir + "/outside_" + pidText + ".txt";
    (void)::mkdir(parentDir.c_str(), 0755);
    (void)::mkdir(baseDir.c_str(), 0755);
    (void)::mkdir((baseDir + "/sub").c_str(), 0755);
    CHECK(writeFile(baseDir + "/index.html", "<h1>index</h1>"));
    CHECK(writeFile(baseDir + "/hello.txt", "hello static file"));
    CHECK(writeFile(baseDir + "/sub/data.json", "{\"x\":1}"));
    CHECK(writeFile(baseDir + "/cache.txt", "cache-one"));
    const std::string bigStaticPath = baseDir + "/big-static.bin";
    CHECK(createSparseFile(bigStaticPath, 64ll * 1024ll * 1024ll));
    CHECK(writeFile(outsideFile, "outside secret"));
    const std::string linkFile = baseDir + "/link-outside.txt";
    const std::string linkDir = baseDir + "/linkdir";
    (void)::unlink(linkFile.c_str());
    (void)::unlink(linkDir.c_str());
    CHECK(::symlink(outsideFile.c_str(), linkFile.c_str()) == 0);
    CHECK(::symlink(parentDir.c_str(), linkDir.c_str()) == 0);
    gStaticRoot = baseDir;

    ftl::http::httpServerOptions options;
    options.host = "127.0.0.1";
    options.port = 0;
    options.workers = 2;
    options.maxConnections = 64;
    options.maxHeaderBytes = 1024;
    options.maxBodyBytes = 4096;
    options.headerTimeoutMs = 3000;
    options.bodyTimeoutMs = 3000;
    options.idleTimeoutMs = 5000;
    options.processingTimeoutMs = 5000;
    options.writeTimeoutMs = 3000;
    options.fileRoot = baseDir.c_str();

    testContext context;
    testContext serverContext;
    middlewareContext apiMiddleware{"A"};
    ftl::http::httpServer server(options);
    static_assert(std::is_const_v<std::remove_reference_t<
                      decltype(server.router())>>);
    static_assert(std::is_const_v<std::remove_pointer_t<
                      decltype(server.tlsContext())>>);
    server.set.context(&serverContext).etag(true);
    CHECK(server.context() == &serverContext);

    server.get("/health", healthHandler)
        .get("/hello/{name}", helloHandler)
        .post("/echo", echoHandler)
        .put("/items/{id}", putHandler)
        .patch("/items/{id}", patchHandler)
        .del("/items/{id}", deleteHandler)
        .delete_("/items2/{id}", deleteHandler)
        .head("/head", headHandler)
        .options("/opt", optionsHandler)
        .get("/html", htmlHandler)
        .get("/bytes", bytesHandler)
        .get("/redir", redirectHandler)
        .get("/empty", noContentHandler)
        .get("/files/*path", wildcardHandler)
        .get("/order", orderHandler)
        .get("/blocked", blockedHandler)
        .get("/ctx", ctxHandler, &context)
        .get("/fail", failHandler)
        .get("/events", sseHandler)
        .get("/escape", escapeHandler)
        .get("/file", fileHandler)
        .get("/file-traversal", fileTraversalHandler)
        .get("/file-at-default", fileAtDefaultHandler)
        .get("/file-at-local", fileAtLocalHandler)
        .get("/file-symlink", fileSymlinkHandler);

    server.route("/multi").get(multiGetHandler).post(multiPostHandler);
    server.group("/api").use(mwApi, &apiMiddleware).get("/v1/{id}", apiHandler);

    server.use(mwFirst).use(mwSecond).use(mwBlock);
    server.notFound(notFoundHandler).methodNotAllowed(methodNotAllowedHandler);
    server.errorHandler(errorHandlerFn);

    ftl::http::httpStaticOptions staticOptions;
    staticOptions.cacheControl = "public, max-age=30";
    server.staticDir("/static", baseDir.c_str(), staticOptions);

    CHECK(server.valid());
    CHECK(server.start());
    CHECK(server.isRunning());
    CHECK(server.port() != 0);
    CHECK(server.workerCount() == 2);
    const ftl::u16 port = server.port();
    CHECK(!server.start());
    CHECK(server.lastError() == ftl::net::ReactorError::Busy);

    // Basic GET + headers + middleware + not found.
    {
        rawClient client(port);
        CHECK(client.valid());
        CHECK(client.send("GET /health HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string response = client.readResponse();
        CHECK(responseStatus(response) == 200);
        CHECK(responseBody(response) == "{\"status\":\"ok\"}");
        CHECK(responseHeader(response, "Content-Type") ==
              "application/json; charset=utf-8");
        CHECK(responseHeader(response, "Connection") == "keep-alive");
        CHECK(responseHeader(response, "X-Mw1") == "1");
        CHECK(responseHeader(response, "X-Mw2") == "2");

        CHECK(client.send("GET /missing HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string missing = client.readResponse();
        CHECK(responseStatus(missing) == 404);
        CHECK(responseBody(missing) == "custom-404");
    }


    // Configuration, middleware and route registration freeze while running.
    const ftl::usize routesBeforeFreeze = server.router().routeCount();
    {
        const ftl::usize originalHeaderLimit = server.options().maxHeaderBytes;
        const ftl::usize routesBefore = routesBeforeFreeze;
        const ftl::usize middlewaresBefore = server.router().middlewareCount();
        server.set.context(nullptr).maxHeaderBytes(64);
        CHECK(server.context() == &serverContext);
        CHECK(server.options().maxHeaderBytes == originalHeaderLimit);
        server.get("/late", healthHandler);
        server.post("/late", healthHandler);
        server.use(lateMiddleware);
        server.notFound(lateNotFoundHandler);
        server.staticDir("/late-static", baseDir.c_str());
        server.group("/late-group").get("/x", healthHandler);
        server.route("/late-route").get(healthHandler);
        CHECK(server.router().routeCount() == routesBefore);
        CHECK(server.router().middlewareCount() == middlewaresBefore);

        rawClient client(port);
        CHECK(client.send("GET /late HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 404);
        CHECK(client.send("GET /late-group/x HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 404);
        CHECK(client.send("GET /late-route HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 404);
        CHECK(client.send("GET /late-static/hello.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 404);
        CHECK(client.send("GET /health HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string health = client.readResponse();
        CHECK(responseStatus(health) == 200);
        CHECK(responseHeader(health, "X-Late").empty());
        CHECK(client.send("GET /missing-late HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string missing = client.readResponse();
        CHECK(responseStatus(missing) == 404);
        CHECK(responseBody(missing) == "custom-404");
    }

    // Params, query decoding, headers, cookies, remote address, version.
    {
        rawClient client(port);
        CHECK(client.send(
            "GET /hello/wo%20rld?x=a%20b%2Bc&y=1+2 HTTP/1.1\r\n"
            "Host: t\r\nX-TeSt: Value\r\nCookie: sid=abc123; theme=dark\r\n"
            "\r\n"));
        const std::string response = client.readResponse();
        CHECK(responseStatus(response) == 200);
        const std::string body = responseBody(response);
        CHECK(contains(body, "name=wo rld;"));
        CHECK(contains(body, "x=a b+c;"));
        CHECK(contains(body, "y=1 2;"));
        CHECK(contains(body, "h=Value;"));
        CHECK(contains(body, "c=abc123;"));
        CHECK(contains(body, "v=1.1;"));
        CHECK(contains(body, "m=GET;"));
        CHECK(contains(body, "r=127.0.0.1:"));
        CHECK(responseHeader(response, "X-Hello") == "ok");
    }

    // POST body, content length, split request body and Expect: 100-continue.
    {
        rawClient client(port);
        const std::string body = "hello body";
        CHECK(client.send("POST /echo HTTP/1.1\r\nHost: t\r\nContent-Length: " +
                          std::to_string(body.size()) + "\r\n\r\n" + body));
        const std::string response = client.readResponse();
        CHECK(responseStatus(response) == 200);
        CHECK(responseBody(response) == body);
        CHECK(responseHeader(response, "X-Method") == "POST");
        CHECK(responseHeader(response, "X-Content-Length") ==
              std::to_string(body.size()));
    }
    {
        rawClient client(port);
        CHECK(client.send(
            "POST /echo HTTP/1.1\r\nHost: t\r\nContent-Length: 10\r\n"
            "Expect: 100-continue\r\n\r\n"));
        const std::string cont = client.readResponse();
        CHECK(responseStatus(cont) == 100);
        CHECK(client.send("part1"));
        sleepMs(20);
        CHECK(client.send("part2"));
        const std::string response = client.readResponse();
        CHECK(responseStatus(response) == 200);
        CHECK(responseBody(response) == "part1part2");
    }
    {
        rawClient client(port);
        std::string body(3000, 'x');
        body[0] = 'A';
        body[2999] = 'Z';
        CHECK(client.send("POST /echo HTTP/1.1\r\nHost: t\r\nContent-Length: " +
                          std::to_string(body.size()) + "\r\n\r\n"));
        for (size_t offset = 0; offset < body.size(); offset += 700) {
            CHECK(client.send(body.substr(offset, 700)));
        }
        const std::string response = client.readResponse();
        CHECK(responseStatus(response) == 200);
        CHECK(responseBody(response) == body);
    }

    // PUT, PATCH, DELETE, explicit OPTIONS, HEAD, auto OPTIONS.
    {
        rawClient client(port);
        CHECK(client.send("PUT /items/42 HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseBody(client.readResponse()) == "put:42");
        CHECK(client.send("PATCH /items/7 HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseBody(client.readResponse()) == "patch:7");
        CHECK(client.send("DELETE /items/9 HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseBody(client.readResponse()) == "delete:9");
        CHECK(client.send("DELETE /items2/10 HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseBody(client.readResponse()) == "delete:10");
        CHECK(client.send("OPTIONS /opt HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string optResponse = client.readResponse();
        CHECK(responseStatus(optResponse) == 204);
        CHECK(responseHeader(optResponse, "Allow") == "GET, POST, OPTIONS");
        CHECK(responseBody(optResponse).empty());
        CHECK(client.send("OPTIONS /health HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string autoOptions = client.readResponse();
        CHECK(responseStatus(autoOptions) == 204);
        CHECK(contains(responseHeader(autoOptions, "Allow"), "GET"));
        CHECK(contains(responseHeader(autoOptions, "Allow"), "HEAD"));
        CHECK(contains(responseHeader(autoOptions, "Allow"), "OPTIONS"));
    }
    {
        rawClient client(port);
        CHECK(client.send("HEAD /head HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string response = client.readResponse(true);
        CHECK(responseStatus(response) == 200);
        CHECK(responseBody(response).empty());
        CHECK(responseHeader(response, "Content-Length") == "13");
        CHECK(responseHeader(response, "X-Head") == "yes");
        // Next response on the same keep-alive connection proves no extra body.
        CHECK(client.send("GET /health HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string next = client.readResponse();
        CHECK(responseStatus(next) == 200);
        CHECK(responseBody(next) == "{\"status\":\"ok\"}");
    }
    {
        rawClient client(port);
        CHECK(client.send("HEAD /static/hello.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string response = client.readResponse(true);
        CHECK(responseStatus(response) == 200);
        CHECK(responseBody(response).empty());
        CHECK(responseHeader(response, "Content-Length") ==
              std::to_string(std::string("hello static file").size()));
    }

    // html / bytes / redirect / noContent / wildcard / route builder / group.
    {
        rawClient client(port);
        CHECK(client.send("GET /html HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string html = client.readResponse();
        CHECK(responseHeader(html, "Content-Type") == "text/html; charset=utf-8");
        CHECK(responseBody(html) == "<h1>hi</h1>");

        CHECK(client.send("GET /bytes HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string bytes = client.readResponse();
        CHECK(responseHeader(bytes, "Content-Type") ==
              "application/octet-stream");
        CHECK(responseBody(bytes) == std::string("\x01\x02\x03\x04", 4));

        CHECK(client.send("GET /redir HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string redirect = client.readResponse();
        CHECK(responseStatus(redirect) == 302);
        CHECK(responseHeader(redirect, "Location") == "/health");
        CHECK(responseBody(redirect).empty());

        CHECK(client.send("GET /empty HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string empty = client.readResponse();
        CHECK(responseStatus(empty) == 204);
        CHECK(responseBody(empty).empty());

        CHECK(client.send("GET /files/a/b/c.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseBody(client.readResponse()) == "wild:a/b/c.txt");

        CHECK(client.send("GET /multi HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseBody(client.readResponse()) == "multi-get");
        CHECK(client.send("POST /multi HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseBody(client.readResponse()) == "multi-post");

        CHECK(client.send("GET /api/v1/55?q=hello%20world HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string api = client.readResponse();
        CHECK(responseStatus(api) == 200);
        CHECK(responseBody(api) == "api:55;q=hello world");
        CHECK(responseHeader(api, "X-Api") == "A");
        CHECK(client.send("GET /health HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string plain = client.readResponse();
        CHECK(responseHeader(plain, "X-Api").empty());
    }

    // Middleware order, short-circuit, 405, custom error handler.
    {
        rawClient client(port);
        gOrderState.store(0, std::memory_order_release);
        CHECK(client.send("GET /order HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string order = client.readResponse();
        CHECK(responseStatus(order) == 200);
        CHECK(responseBody(order) == "123H");

        gBlockReached.store(false, std::memory_order_release);
        CHECK(client.send("GET /blocked HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string blocked = client.readResponse();
        CHECK(responseStatus(blocked) == 403);
        CHECK(responseBody(blocked) == "blocked");
        CHECK(!gBlockReached.load(std::memory_order_acquire));

        CHECK(client.send("DELETE /health HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string notAllowed = client.readResponse();
        CHECK(responseStatus(notAllowed) == 405);
        CHECK(responseBody(notAllowed) == "custom-405");
        CHECK(contains(responseHeader(notAllowed, "Allow"), "GET"));
        CHECK(contains(responseHeader(notAllowed, "Allow"), "OPTIONS"));

        CHECK(client.send("GET /fail HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string failed = client.readResponse();
        CHECK(responseStatus(failed) == 500);
        CHECK(responseBody(failed) == "custom-500");
    }

    // SSE, JSON escape, file response and traversal denial.
    {
        rawClient client(port);
        CHECK(client.send("GET /events HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string events = client.readResponse();
        CHECK(responseStatus(events) == 200);
        CHECK(responseHeader(events, "Content-Type") == "text/event-stream");
        CHECK(responseHeader(events, "Cache-Control") == "no-cache");
        const std::string body = responseBody(events);
        CHECK(contains(body, "retry: 1500"));
        CHECK(contains(body, "id: 1\nevent: tick\ndata: line1\ndata: line2\n\n"));
        CHECK(contains(body, "id: 2\nevent: done\ndata: bye\n\n"));
        CHECK(contains(body, ": note\n\n"));

        CHECK(client.send("GET /escape HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string escaped = client.readResponse();
        CHECK(responseBody(escaped) == "\"a\\\"b\\n\\\\\"");

        CHECK(client.send("GET /file HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string file = client.readResponse();
        CHECK(responseStatus(file) == 200);
        CHECK(responseBody(file) == "hello static file");
        CHECK(responseHeader(file, "Content-Type") ==
              "text/plain; charset=utf-8");
        CHECK(!responseHeader(file, "ETag").empty());

        CHECK(client.send("GET /file-traversal HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 403);
    }

    // fileAt options lifetime: default temporary and local variable.
    {
        rawClient client(port);
        CHECK(client.send("GET /file-at-default HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string first = client.readResponse();
        CHECK(responseStatus(first) == 200);
        CHECK(responseBody(first) == "hello static file");
        CHECK(client.send("GET /file-at-local HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string second = client.readResponse();
        CHECK(responseStatus(second) == 200);
        CHECK(responseBody(second) == "hello static file");
        CHECK(responseHeader(second, "Cache-Control") == "private, max-age=1");
        CHECK(client.send("GET /file-symlink HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string link = client.readResponse();
        CHECK(responseStatus(link) == 403 || responseStatus(link) == 404);
        CHECK(!contains(responseBody(link), "outside secret"));
    }

    // Static mount: index, MIME, nested, missing, ETag 304, traversal.
    {
        rawClient client(port);
        CHECK(client.send("GET /static/ HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string index = client.readResponse();
        CHECK(responseStatus(index) == 200);
        CHECK(responseBody(index) == "<h1>index</h1>");
        CHECK(responseHeader(index, "Content-Type") == "text/html; charset=utf-8");
        CHECK(responseHeader(index, "Cache-Control") == "public, max-age=30");

        CHECK(client.send("GET /static/hello.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string text = client.readResponse();
        CHECK(responseStatus(text) == 200);
        CHECK(responseBody(text) == "hello static file");
        CHECK(responseHeader(text, "Content-Type") ==
              "text/plain; charset=utf-8");
        const std::string etag = responseHeader(text, "ETag");
        CHECK(!etag.empty());
        CHECK(responseHeader(text, "Content-Length") ==
              std::to_string(std::string("hello static file").size()));

        CHECK(client.send("GET /static/hello.txt HTTP/1.1\r\nHost: t\r\n"
                          "If-None-Match: " + etag + "\r\n\r\n"));
        const std::string cached = client.readResponse();
        CHECK(responseStatus(cached) == 304);
        CHECK(responseBody(cached).empty());

        CHECK(client.send("GET /static/sub/data.json HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string json = client.readResponse();
        CHECK(responseStatus(json) == 200);
        CHECK(responseBody(json) == "{\"x\":1}");
        CHECK(responseHeader(json, "Content-Type") ==
              "application/json; charset=utf-8");

        CHECK(client.send("GET /static/sub/ HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 404);

        CHECK(client.send("GET /static/missing.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 404);

        CHECK(client.send("GET /static/link-outside.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string linkResp = client.readResponse();
        CHECK(responseStatus(linkResp) == 403 || responseStatus(linkResp) == 404);
        CHECK(!contains(responseBody(linkResp), "outside secret"));
        CHECK(client.send(
            "GET /static/linkdir/outside_" + std::to_string(::getpid()) +
            ".txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string linkDirResp = client.readResponse();
        CHECK(responseStatus(linkDirResp) == 403 ||
              responseStatus(linkDirResp) == 404);

        // ETag is cached by path/size/mtime and matches on repeat requests.
        CHECK(client.send("GET /static/hello.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string textAgain = client.readResponse();
        CHECK(responseHeader(textAgain, "ETag") == etag);
        CHECK(client.send("GET /static/cache.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string cacheFirst = client.readResponse();
        const std::string cacheEtag = responseHeader(cacheFirst, "ETag");
        CHECK(!cacheEtag.empty());
        CHECK(responseBody(cacheFirst) == "cache-one");
        CHECK(writeFile(baseDir + "/cache.txt", "cache-two-longer"));
        CHECK(client.send("GET /static/cache.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string cacheSecond = client.readResponse();
        CHECK(responseBody(cacheSecond) == "cache-two-longer");
        const std::string cacheEtag2 = responseHeader(cacheSecond, "ETag");
        CHECK(!cacheEtag2.empty());
        CHECK(cacheEtag2 != cacheEtag);
        CHECK(client.send("GET /static/cache.txt HTTP/1.1\r\nHost: t\r\n"
                          "If-None-Match: " + cacheEtag2 + "\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 304);
        CHECK(client.send("GET /static/cache.txt HTTP/1.1\r\nHost: t\r\n"
                          "If-None-Match: " + cacheEtag + "\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 200);

        CHECK(client.send("POST /static/hello.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string postStatic = client.readResponse();
        CHECK(responseStatus(postStatic) == 405);
        CHECK(contains(responseHeader(postStatic, "Allow"), "GET"));

        CHECK(client.send("GET /static/../outside.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 403);
        CHECK(client.send(
            "GET /static/%2e%2e/outside.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 403);
        CHECK(client.send(
            "GET /static/..%2foutside.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 403);
        CHECK(client.send("GET /static/%00 HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 400);
    }

    // Hard inline static cap: a 64 MiB file is rejected without streaming.
    {
        rawClient client(port);
        CHECK(client.send("GET /static/big-static.bin HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string big = client.readResponse();
        CHECK(responseStatus(big) == 413 || responseStatus(big) == 507);
    }
    {
        ftl::http::httpServerOptions streamOptions;
        streamOptions.host = "127.0.0.1";
        streamOptions.port = 0;
        streamOptions.workers = 1;
        streamOptions.maxConnections = 16;
        streamOptions.maxHeaderBytes = 1024;
        streamOptions.maxBodyBytes = 1024;
        streamOptions.fileRoot = baseDir.c_str();
        ftl::http::httpServer streamServer(streamOptions);
        streamServer.get("/health", healthHandler);
        streamServer.staticDir("/static", baseDir.c_str());
        CHECK(streamServer.start());
        const ftl::u16 streamPort = streamServer.port();
        rawClient bigClient(streamPort);
        CHECK(bigClient.valid());
        CHECK(bigClient.send("GET /static/big-static.bin HTTP/1.1\r\nHost: t\r\n"
                             "Connection: close\r\n\r\n"));
        sleepMs(20);
        rawClient healthClient(streamPort);
        CHECK(healthClient.valid());
        const auto healthStart = std::chrono::steady_clock::now();
        CHECK(healthClient.send("GET /health HTTP/1.1\r\nHost: t\r\n"
                                "Connection: close\r\n\r\n"));
        const std::string health = healthClient.readResponse();
        const auto healthEnd = std::chrono::steady_clock::now();
        const auto elapsedMs =
            std::chrono::duration_cast<std::chrono::milliseconds>(
                healthEnd - healthStart)
                .count();
        CHECK(responseStatus(health) == 200);
        CHECK(responseBody(health) == "{\"status\":\"ok\"}");
        CHECK(elapsedMs < 1000);
        const std::string big = bigClient.readResponse();
        CHECK(responseStatus(big) == 413 || responseStatus(big) == 507);

        rawClient smallClient(streamPort);
        CHECK(smallClient.send("GET /static/hello.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string small = smallClient.readResponse();
        CHECK(responseStatus(small) == 200);
        CHECK(responseBody(small) == "hello static file");
        const std::string etag = responseHeader(small, "ETag");
        CHECK(!etag.empty());
        CHECK(smallClient.send("GET /static/hello.txt HTTP/1.1\r\nHost: t\r\n"
                               "If-None-Match: " + etag + "\r\n\r\n"));
        CHECK(responseStatus(smallClient.readResponse()) == 304);
        streamServer.stop();
    }
    {
        ftl::http::httpServerOptions capOptions;
        capOptions.host = "127.0.0.1";
        capOptions.port = 0;
        capOptions.workers = 1;
        capOptions.maxConnections = 8;
        capOptions.maxHeaderBytes = 1024;
        ftl::http::httpServer capServer(capOptions);
        capServer.set.maxInlineFileBytes(8);
        capServer.staticDir("/static", baseDir.c_str());
        CHECK(capServer.start());
        rawClient client(capServer.port());
        CHECK(client.send("GET /static/hello.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string capped = client.readResponse();
        CHECK(responseStatus(capped) == 413 || responseStatus(capped) == 507);
        capServer.set.maxInlineFileBytes(1024);
        CHECK(capServer.options().maxStaticFileBytes == 8u);
        capServer.stop();
        capServer.set.maxInlineFileBytes(1024);
        CHECK(capServer.options().maxStaticFileBytes == 1024u);
        CHECK(capServer.start());
        rawClient restarted(capServer.port());
        CHECK(restarted.send("GET /static/hello.txt HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseStatus(restarted.readResponse()) == 200);
        capServer.stop();
    }

    // Limited request buffering: 431 headers, 413 body, 400 malformed,
    // 405 unknown method, 501 chunked.
    {
        rawClient client(port);
        std::string bigHeader = "GET /health HTTP/1.1\r\nHost: t\r\nX-Big: ";
        bigHeader.append(1500, 'a');
        bigHeader += "\r\n\r\n";
        CHECK(client.send(bigHeader));
        CHECK(responseStatus(client.readResponse()) == 431);
    }
    {
        rawClient client(port);
        CHECK(client.send("POST /echo HTTP/1.1\r\nHost: t\r\n"
                          "Content-Length: 5000\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 413);
    }
    {
        rawClient client(port);
        CHECK(client.send("POST /echo HTTP/1.1\r\nHost: t\r\n"
                          "Transfer-Encoding: chunked\r\n\r\n"
                          "5\r\nhello\r\n0\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 501);
    }
    {
        rawClient client(port);
        const ftl::u64 before =
            context.contextCalls.load(std::memory_order_relaxed);
        CHECK(client.send(
            "POST /echo HTTP/1.1\r\nHost: t\r\n"
            "Transfer-Encoding: identity\r\n\r\n"
            "GET /ctx HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string response = client.readResponse();
        CHECK(responseStatus(response) == 501);
        CHECK(responseHeader(response, "Connection") == "close");
        CHECK(client.expectClosed());
        sleepMs(20);
        CHECK(context.contextCalls.load(std::memory_order_relaxed) == before);
    }
    {
        rawClient client(port);
        const ftl::u64 before =
            context.contextCalls.load(std::memory_order_relaxed);
        CHECK(client.send(
            "POST /echo HTTP/1.1\r\nHost: t\r\n"
            "Transfer-Encoding: gzip\r\n\r\n"
            "GET /ctx HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string response = client.readResponse();
        CHECK(responseStatus(response) == 501);
        CHECK(responseHeader(response, "Connection") == "close");
        CHECK(client.expectClosed());
        sleepMs(20);
        CHECK(context.contextCalls.load(std::memory_order_relaxed) == before);
    }
    {
        rawClient client(port);
        CHECK(client.send("TRACE /health HTTP/1.1\r\nHost: t\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 405);
    }
    {
        rawClient client(port);
        CHECK(client.send("BROKEN\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 400);
    }

    // Keep-alive pipelining, Connection: close, HTTP/1.0 behavior.
    {
        rawClient client(port);
        const std::string pipeline =
            "GET /health HTTP/1.1\r\nHost: t\r\n\r\n"
            "GET /hello/pipe?x=1 HTTP/1.1\r\nHost: t\r\n\r\n";
        CHECK(client.send(pipeline));
        const std::string first = client.readResponse();
        const std::string second = client.readResponse();
        CHECK(responseStatus(first) == 200);
        CHECK(responseBody(first) == "{\"status\":\"ok\"}");
        CHECK(responseStatus(second) == 200);
        CHECK(contains(responseBody(second), "name=pipe;"));
        CHECK(contains(responseBody(second), "x=1;"));
    }
    {
        rawClient client(port);
        CHECK(client.send(
            "GET /health HTTP/1.1\r\nHost: t\r\nConnection: close\r\n\r\n"));
        const std::string response = client.readResponse();
        CHECK(responseStatus(response) == 200);
        CHECK(responseHeader(response, "Connection") == "close");
        CHECK(client.expectClosed());
    }
    {
        rawClient client(port);
        CHECK(client.send("GET /health HTTP/1.0\r\nHost: t\r\n\r\n"));
        const std::string response = client.readResponse();
        CHECK(responseStatus(response) == 200);
        CHECK(responseHeader(response, "Connection") == "close");
        CHECK(client.expectClosed());
    }
    {
        rawClient client(port);
        CHECK(client.send("GET /health HTTP/1.0\r\nHost: t\r\n"
                          "Connection: keep-alive\r\n\r\n"));
        const std::string response = client.readResponse();
        CHECK(responseStatus(response) == 200);
        CHECK(responseHeader(response, "Connection") == "keep-alive");
        CHECK(client.send("GET /health HTTP/1.0\r\nHost: t\r\n"
                          "Connection: keep-alive\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 200);
    }

    // Concurrency across multiple worker threads and shared context.
    {
        context.handlerCalls.store(0, std::memory_order_relaxed);
        context.contextCalls.store(0, std::memory_order_relaxed);
        const int threadCount = 6;
        const int requestsPerThread = 15;
        std::atomic<int> clientFailures{0};
        std::vector<std::thread> threads;
        for (int t = 0; t < threadCount; ++t) {
            threads.emplace_back([port, &clientFailures]() {
                rawClient client(port);
                if (!client.valid()) {
                    ++clientFailures;
                    return;
                }
                for (int i = 0; i < requestsPerThread; ++i) {
                    if (!client.send("GET /ctx HTTP/1.1\r\nHost: t\r\n\r\n")) {
                        ++clientFailures;
                        return;
                    }
                    const std::string response = client.readResponse();
                    if (responseStatus(response) != 200 ||
                        responseBody(response) != "ctx") {
                        ++clientFailures;
                        return;
                    }
                }
            });
        }
        for (std::thread& thread : threads) {
            thread.join();
        }
        CHECK(clientFailures.load() == 0);
        const ftl::u64 expected = static_cast<ftl::u64>(threadCount *
                                                        requestsPerThread);
        CHECK(context.handlerCalls.load() == expected);
        CHECK(context.contextCalls.load() == expected);
    }

    // Stats and clean shutdown.
    sleepMs(20);
    bool drained = false;
    for (int i = 0; i < 200; ++i) {
        if (server.stats().activeConnections == 0) {
            drained = true;
            break;
        }
        sleepMs(10);
    }
    CHECK(drained);
    const ftl::http::httpStats stats = server.stats();
    CHECK(stats.requests > 60);
    CHECK(stats.responses > 0);
    CHECK(stats.bytesSent > 0);
    CHECK(stats.notFound >= 3);
    CHECK(stats.methodNotAllowed >= 2);
    CHECK(stats.payloadTooLarge >= 1);
    CHECK(stats.headersTooLarge >= 1);
    CHECK(stats.errors >= 2);
    server.stop();
    CHECK(!server.isRunning());
    // After stop configuration and route registration are writable again.
    server.set.context(&serverContext).maxHeaderBytes(2048);
    server.get("/after-restart", healthHandler);
    CHECK(server.options().maxHeaderBytes == 2048);
    CHECK(server.router().routeCount() == routesBeforeFreeze + 1);
    CHECK(server.start());
    CHECK(server.isRunning());
    CHECK(server.port() != 0);
    {
        rawClient client(server.port());
        CHECK(client.valid());
        CHECK(client.send("GET /health HTTP/1.1\r\nHost: t\r\n\r\n"));
        const std::string restarted = client.readResponse();
        CHECK(responseStatus(restarted) == 200);
        CHECK(responseBody(restarted) == "{\"status\":\"ok\"}");
        CHECK(client.send("GET /after-restart HTTP/1.1\r\nHost: t\r\n"
                          "Connection: close\r\n\r\n"));
        CHECK(responseStatus(client.readResponse()) == 200);
    }
    server.stop();
    CHECK(!server.isRunning());

    // Invalid configuration rejects start.
    {
        ftl::http::httpServer bad;
        bad.set.host("not-an-address").port(0).workers(1).maxConnections(4);
        CHECK(!bad.start());
        CHECK(bad.lastError() != ftl::net::ReactorError::None);
    }
    {
        ftl::http::httpServer bad;
        bad.set.port(0).maxConnections(4);
        bad.get("missing-slash", healthHandler);
        CHECK(!bad.valid());
        CHECK(!bad.start());
    }
    {
        ftl::http::httpServer bad;
        bad.set.port(0).maxConnections(4).maxHeaderBytes(8);
        CHECK(!bad.valid());
        CHECK(!bad.start());
    }

    (void)::unlink(bigStaticPath.c_str());
    (void)::unlink((baseDir + "/index.html").c_str());
    (void)::unlink((baseDir + "/hello.txt").c_str());
    (void)::unlink((baseDir + "/sub/data.json").c_str());
    (void)::unlink((baseDir + "/cache.txt").c_str());
    (void)::unlink(outsideFile.c_str());
    (void)::unlink(linkFile.c_str());
    (void)::unlink(linkDir.c_str());
    (void)::rmdir((baseDir + "/sub").c_str());
    (void)::rmdir(baseDir.c_str());
    (void)::rmdir(parentDir.c_str());
    std::printf("HttpServerTest: %d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}

#endif
