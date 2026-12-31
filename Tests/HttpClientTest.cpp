#include "protocol/http_client.hpp"

#include <arpa/inet.h>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <netinet/in.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {

using namespace ftl;

int gChecks = 0;
int gFailures = 0;

void check(bool condition, const char* message) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        std::fprintf(stderr, "HTTP CHECK failed: %s\n", message);
    }
}

bool containsText(const std::string& text, const char* needle) {
    return text.find(needle) != std::string::npos;
}

char lowerChar(char value) {
    if (value >= 'A' && value <= 'Z') {
        return static_cast<char>(value - 'A' + 'a');
    }
    return value;
}

std::string lowerString(const std::string& text) {
    std::string result = text;
    for (size_t i = 0; i < result.size(); ++i) {
        result[i] = lowerChar(result[i]);
    }
    return result;
}

bool sendAllFd(int fd, const void* data, size_t size) {
    const uint8_t* bytes = static_cast<const uint8_t*>(data);
    size_t total = 0;
    while (total < size) {
        const ssize_t sent =
            ::send(fd, bytes + total, size - total, MSG_NOSIGNAL);
        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (sent == 0) {
            return false;
        }
        total += static_cast<size_t>(sent);
    }
    return true;
}

struct serverReply {
    std::string bytes;
    bool closeConnection = false;
    bool resetConnection = false;
};

class httpTestServer {
public:
    explicit httpTestServer(int delayMs = 200) : delayMs_(delayMs) {
        listenFd_ = ::socket(AF_INET, SOCK_STREAM, 0);
        int reuse = 1;
        (void)::setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &reuse,
                           static_cast<socklen_t>(sizeof(reuse)));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = htons(static_cast<uint16_t>(0));
        (void)::bind(listenFd_, reinterpret_cast<sockaddr*>(&address),
                     static_cast<socklen_t>(sizeof(address)));
        (void)::listen(listenFd_, 8);
        socklen_t length = static_cast<socklen_t>(sizeof(address));
        (void)::getsockname(listenFd_, reinterpret_cast<sockaddr*>(&address),
                            &length);
        port_ = ntohs(address.sin_port);
        thread_ = std::thread([this]() { run(); });
    }

    ~httpTestServer() {
        stop_.store(true);
        if (thread_.joinable()) {
            thread_.join();
        }
        if (listenFd_ >= 0) {
            (void)::close(listenFd_);
        }
    }

    httpTestServer(const httpTestServer&) = delete;
    httpTestServer& operator=(const httpTestServer&) = delete;

    uint16_t port() const { return port_; }
    int acceptedConnections() const { return accepted_.load(); }
    int servedRequests() const { return requests_.load(); }
    int droppedPosts() const { return droppedPosts_.load(); }

    void setRedirectTargetPort(uint16_t port) {
        redirectTargetPort_ = port;
    }

private:
    void run() {
        while (!stop_.load()) {
            pollfd descriptor{};
            descriptor.fd = listenFd_;
            descriptor.events = POLLIN;
            const int ready = ::poll(&descriptor, 1, 20);
            if (ready <= 0) {
                continue;
            }
            sockaddr_in peer{};
            socklen_t peerLength = static_cast<socklen_t>(sizeof(peer));
            const int client = ::accept(
                listenFd_, reinterpret_cast<sockaddr*>(&peer), &peerLength);
            if (client < 0) {
                continue;
            }
            accepted_.fetch_add(1);
            handleConnection(client);
            (void)::close(client);
        }
    }

    bool readChunk(int fd, std::string& pending) {
        for (;;) {
            pollfd descriptor{};
            descriptor.fd = fd;
            descriptor.events = POLLIN;
            const int ready = ::poll(&descriptor, 1, 20);
            if (ready == 0) {
                if (stop_.load()) {
                    return false;
                }
                continue;
            }
            if (ready < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return false;
            }
            char buffer[4096];
            const ssize_t got = ::recv(fd, buffer, sizeof(buffer), 0);
            if (got < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return false;
            }
            if (got == 0) {
                return false;
            }
            pending.append(buffer, static_cast<size_t>(got));
            return true;
        }
    }

    bool headerHasConnectionClose(const std::string& headerText) {
        const std::string lower = lowerString(headerText);
        size_t position = 0;
        while (position < lower.size()) {
            size_t lineEnd = lower.find("\r\n", position);
            if (lineEnd == std::string::npos) {
                lineEnd = lower.size();
            }
            const std::string line = lower.substr(position, lineEnd - position);
            const size_t colon = line.find(':');
            if (colon != std::string::npos) {
                const std::string name = line.substr(0, colon);
                if (name == "connection") {
                    const std::string value = line.substr(colon + 1);
                    if (value.find("close") != std::string::npos) {
                        return true;
                    }
                }
            }
            if (lineEnd == lower.size()) {
                break;
            }
            position = lineEnd + 2;
        }
        return false;
    }

    size_t parseContentLength(const std::string& headerText) {
        const std::string lower = lowerString(headerText);
        size_t position = 0;
        while (position < lower.size()) {
            size_t lineEnd = lower.find("\r\n", position);
            if (lineEnd == std::string::npos) {
                lineEnd = lower.size();
            }
            const std::string line = lower.substr(position, lineEnd - position);
            const size_t colon = line.find(':');
            if (colon != std::string::npos) {
                const std::string name = line.substr(0, colon);
                if (name == "content-length") {
                    size_t start = colon + 1;
                    while (start < line.size() &&
                           (line[start] == ' ' || line[start] == '\t')) {
                        ++start;
                    }
                    size_t value = 0;
                    for (size_t i = start; i < line.size(); ++i) {
                        if (line[i] < '0' || line[i] > '9') {
                            break;
                        }
                        value = value * 10u +
                                static_cast<size_t>(line[i] - '0');
                    }
                    return value;
                }
            }
            if (lineEnd == lower.size()) {
                break;
            }
            position = lineEnd + 2;
        }
        return 0;
    }

    static std::string statusLine(int status, const char* reason) {
        return "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\n";
    }

    static serverReply makeReply(int status, const char* reason,
                                 const std::string& body,
                                 const std::string& extraHeaders,
                                 bool closeConnection) {
        serverReply reply;
        reply.closeConnection = closeConnection;
        reply.bytes = statusLine(status, reason);
        reply.bytes += extraHeaders;
        reply.bytes += "Content-Length: " + std::to_string(body.size()) +
                       "\r\n";
        if (closeConnection) {
            reply.bytes += "Connection: close\r\n";
        }
        reply.bytes += "\r\n";
        reply.bytes += body;
        return reply;
    }

    serverReply buildReply(const std::string& method,
                           const std::string& target,
                           const std::string& headerText,
                           const std::string& requestBody) {
        std::string path = target;
        const size_t query = path.find('?');
        if (query != std::string::npos) {
            path.resize(query);
        }
        const bool requestClose = headerHasConnectionClose(headerText);
        if (path == "/hello") {
            return makeReply(200, "OK", "hello world",
                             "Content-Type: text/plain\r\nX-Test: one\r\n",
                             requestClose);
        }
        if (path == "/inspect") {
            const std::string body =
                method + " " + target + "\n" + headerText + "\n" + requestBody;
            return makeReply(200, "OK", body, "", requestClose);
        }
        if (path == "/echo") {
            return makeReply(200, "OK", requestBody,
                             "X-Method: " + method + "\r\n", requestClose);
        }
        if (path == "/method") {
            return makeReply(200, "OK", method,
                             "X-Method: " + method + "\r\n", requestClose);
        }
        if (path == "/head") {
            if (method == "HEAD") {
                serverReply reply;
                reply.closeConnection = requestClose;
                reply.bytes =
                    "HTTP/1.1 200 OK\r\nContent-Length: 10\r\n"
                    "Content-Type: text/plain\r\n";
                if (requestClose) {
                    reply.bytes += "Connection: close\r\n";
                }
                reply.bytes += "\r\n";
                return reply;
            }
            return makeReply(200, "OK", "0123456789", "", requestClose);
        }
        if (path == "/chunked") {
            serverReply reply;
            reply.closeConnection = requestClose;
            reply.bytes =
                "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"
                "6;ext=1\r\nhello \r\n7\r\nchunked\r\n0\r\nX-Trailer: yes\r\n\r\n";
            return reply;
        }
        if (path == "/no-content") {
            serverReply reply;
            reply.closeConnection = requestClose;
            reply.bytes = "HTTP/1.1 204 No Content\r\n\r\n";
            if (requestClose) {
                reply.bytes = "HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n";
            }
            return reply;
        }
        if (path == "/notfound") {
            return makeReply(404, "Not Found", "missing", "", requestClose);
        }
        if (path == "/headers") {
            return makeReply(200, "OK", "headers",
                             "X-Test: one\r\nX-Second: two\r\n"
                             "Content-Type: text/plain\r\n",
                             requestClose);
        }
        if (path == "/close") {
            return makeReply(200, "OK", "bye", "", true);
        }
        if (path == "/eof") {
            serverReply reply;
            reply.closeConnection = true;
            reply.bytes =
                "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nuntil-eof";
            return reply;
        }
        if (path == "/interim") {
            serverReply reply;
            reply.closeConnection = requestClose;
            reply.bytes =
                "HTTP/1.1 100 Continue\r\n\r\n"
                "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok";
            return reply;
        }
        if (path == "/redirect") {
            return makeReply(302, "Found", "",
                             "Location: /hello\r\n", requestClose);
        }
        if (path == "/redirect-303") {
            return makeReply(303, "See Other", "",
                             "Location: /method\r\n", requestClose);
        }
        if (path == "/redirect-307") {
            return makeReply(307, "Temporary Redirect", "",
                             "Location: /echo\r\n", requestClose);
        }
        if (path == "/redirect-abs") {
            return makeReply(
                301, "Moved Permanently", "",
                "Location: http://127.0.0.1:" + std::to_string(port_) +
                    "/hello\r\n",
                requestClose);
        }
        if (path == "/redirect-loop") {
            return makeReply(302, "Found", "",
                             "Location: /redirect-loop\r\n", requestClose);
        }
        if (path == "/redirect-https") {
            return makeReply(302, "Found", "",
                             "Location: https://127.0.0.1/x\r\n",
                             requestClose);
        }
        if (path == "/dir/page") {
            return makeReply(301, "Moved Permanently", "",
                             "Location: ../hello\r\n", requestClose);
        }
        if (path == "/redirect-origin") {
            return makeReply(
                302, "Found", "",
                "Location: http://127.0.0.1:" +
                    std::to_string(redirectTargetPort_) + "/inspect\r\n",
                requestClose);
        }
        if (path == "/redirect-same-origin") {
            return makeReply(302, "Found", "",
                             "Location: /inspect\r\n", requestClose);
        }
        if (path == "/stale-close") {
            serverReply reply = makeReply(200, "OK", "stale", "", false);
            reply.closeConnection = true;
            reply.resetConnection = true;
            return reply;
        }
        if (path == "/slow") {
            for (int i = 0; i < delayMs_ / 10 && !stop_.load(); ++i) {
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            return makeReply(200, "OK", "hello world", "", requestClose);
        }
        if (path == "/abrupt") {
            serverReply reply;
            reply.closeConnection = true;
            reply.bytes =
                "HTTP/1.1 200 OK\r\nContent-Length: 100\r\n"
                "Connection: close\r\n\r\nshort";
            return reply;
        }
        if (path == "/big") {
            std::string body;
            body.reserve(150000u);
            for (size_t i = 0; i < 150000u; ++i) {
                body.push_back(static_cast<char>('a' + (i % 26u)));
            }
            return makeReply(200, "OK", body, "", requestClose);
        }
        return makeReply(404, "Not Found", "missing", "", requestClose);
    }

    static void resetSocket(int fd) {
        struct linger resetLinger;
        resetLinger.l_onoff = 1;
        resetLinger.l_linger = 0;
        (void)::setsockopt(fd, SOL_SOCKET, SO_LINGER, &resetLinger,
                           static_cast<socklen_t>(sizeof(resetLinger)));
    }

    void handleConnection(int client) {
        std::string pending;
        while (!stop_.load()) {
            size_t headerEnd = std::string::npos;
            while (!stop_.load()) {
                headerEnd = pending.find("\r\n\r\n");
                if (headerEnd != std::string::npos) {
                    break;
                }
                if (!readChunk(client, pending)) {
                    return;
                }
            }
            if (stop_.load() || headerEnd == std::string::npos) {
                return;
            }
            const std::string headerText =
                pending.substr(0, headerEnd + 4u);
            pending.erase(0, headerEnd + 4u);
            const size_t firstLineEnd = headerText.find("\r\n");
            const std::string requestLine =
                headerText.substr(0, firstLineEnd);
            const size_t firstSpace = requestLine.find(' ');
            const size_t secondSpace =
                firstSpace == std::string::npos
                    ? std::string::npos
                    : requestLine.find(' ', firstSpace + 1);
            if (firstSpace == std::string::npos ||
                secondSpace == std::string::npos) {
                return;
            }
            const std::string method =
                requestLine.substr(0, firstSpace);
            const std::string target = requestLine.substr(
                firstSpace + 1, secondSpace - firstSpace - 1);
            const size_t contentLength = parseContentLength(headerText);
            if (target == "/drop-post") {
                droppedPosts_.fetch_add(1);
                resetSocket(client);
                return;
            }
            while (pending.size() < contentLength && !stop_.load()) {
                if (!readChunk(client, pending)) {
                    return;
                }
            }
            if (pending.size() < contentLength) {
                return;
            }
            const std::string requestBody =
                pending.substr(0, contentLength);
            pending.erase(0, contentLength);
            requests_.fetch_add(1);
            const serverReply reply =
                buildReply(method, target, headerText, requestBody);
            if (!sendAllFd(client, reply.bytes.data(), reply.bytes.size())) {
                return;
            }
            if (reply.closeConnection) {
                if (reply.resetConnection) {
                    std::this_thread::sleep_for(
                        std::chrono::milliseconds(20));
                    resetSocket(client);
                }
                return;
            }
            if (headerHasConnectionClose(headerText)) {
                return;
            }
        }
    }

    int listenFd_ = -1;
    uint16_t port_ = 0;
    int delayMs_ = 200;
    uint16_t redirectTargetPort_ = 0;
    std::atomic<bool> stop_{false};
    std::atomic<int> accepted_{0};
    std::atomic<int> requests_{0};
    std::atomic<int> droppedPosts_{0};
    std::thread thread_;
};

class fakeDnsServer {
public:
    fakeDnsServer() {
        fd_ = ::socket(AF_INET, SOCK_DGRAM, 0);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = htons(static_cast<uint16_t>(0));
        (void)::bind(fd_, reinterpret_cast<sockaddr*>(&address),
                     static_cast<socklen_t>(sizeof(address)));
        socklen_t length = static_cast<socklen_t>(sizeof(address));
        (void)::getsockname(fd_, reinterpret_cast<sockaddr*>(&address),
                            &length);
        port_ = ntohs(address.sin_port);
        thread_ = std::thread([this]() { run(); });
    }

    ~fakeDnsServer() {
        stop_.store(true);
        if (thread_.joinable()) {
            thread_.join();
        }
        if (fd_ >= 0) {
            (void)::close(fd_);
        }
    }

    fakeDnsServer(const fakeDnsServer&) = delete;
    fakeDnsServer& operator=(const fakeDnsServer&) = delete;

    uint16_t port() const { return port_; }

private:
    void run() {
        while (!stop_.load()) {
            pollfd descriptor{};
            descriptor.fd = fd_;
            descriptor.events = POLLIN;
            const int ready = ::poll(&descriptor, 1, 20);
            if (ready <= 0) {
                continue;
            }
            uint8_t query[1024] = {};
            sockaddr_in sender{};
            socklen_t senderLength = static_cast<socklen_t>(sizeof(sender));
            const ssize_t received = ::recvfrom(
                fd_, query, sizeof(query), 0,
                reinterpret_cast<sockaddr*>(&sender), &senderLength);
            if (received < 12) {
                continue;
            }
            size_t position = 12;
            while (position < static_cast<size_t>(received) &&
                   query[position] != 0u) {
                const size_t labelLength = static_cast<size_t>(query[position]);
                if (position + 1u + labelLength >=
                    static_cast<size_t>(received)) {
                    break;
                }
                position += 1u + labelLength;
            }
            if (position >= static_cast<size_t>(received)) {
                continue;
            }
            ++position;
            if (position + 4u > static_cast<size_t>(received)) {
                continue;
            }
            position += 4u;
            std::vector<uint8_t> reply;
            reply.push_back(query[0]);
            reply.push_back(query[1]);
            reply.push_back(0x81u);
            reply.push_back(0x80u);
            reply.push_back(0x00u);
            reply.push_back(0x01u);
            reply.push_back(0x00u);
            reply.push_back(0x01u);
            reply.push_back(0x00u);
            reply.push_back(0x00u);
            reply.push_back(0x00u);
            reply.push_back(0x00u);
            reply.insert(reply.end(), query + 12, query + position);
            reply.push_back(0xC0u);
            reply.push_back(0x0Cu);
            reply.push_back(0x00u);
            reply.push_back(0x01u);
            reply.push_back(0x00u);
            reply.push_back(0x01u);
            reply.push_back(0x00u);
            reply.push_back(0x00u);
            reply.push_back(0x00u);
            reply.push_back(0x3Cu);
            reply.push_back(0x00u);
            reply.push_back(0x04u);
            reply.push_back(127u);
            reply.push_back(0u);
            reply.push_back(0u);
            reply.push_back(1u);
            (void)::sendto(fd_, reply.data(), reply.size(), 0,
                           reinterpret_cast<sockaddr*>(&sender),
                           senderLength);
        }
    }

    int fd_ = -1;
    uint16_t port_ = 0;
    std::atomic<bool> stop_{false};
    std::thread thread_;
};

void testUrlParsing() {
    using namespace ftl::protocol;
    httpUrl url;
    check(httpParseUrl("http://example.com/path?x=1", &url), "parse absolute");
    check(url.valid && url.scheme == "http" && url.host == "example.com" &&
              url.port == 80u && url.path == "/path?x=1" && !url.secure,
          "parsed fields");
    check(httpParseUrl("http://[::1]:8080/a", &url), "parse ipv6 url");
    check(url.host == "::1" && url.port == 8080u && url.path == "/a",
          "parsed ipv6 fields");
    check(httpParseUrl("https://example.com/", &url), "parse https");
    check(url.valid && url.secure && url.port == 443u && url.path == "/",
          "parsed https fields");
    check(!httpParseUrl("example.com/path", &url), "reject relative");
    check(!httpParseUrl("http://example.com:0/", &url), "reject port zero");
    check(!httpParseUrl("http://example.com:70000/", &url),
          "reject port overflow");
    check(!httpParseUrl("http://user@example.com/", &url), "reject userinfo");
    check(!httpParseUrl("http://example.com/a b", &url), "reject space path");
    check(httpParseUrl("http://example.com?x=1", &url) &&
              url.path == "/?x=1",
          "query only path");

    httpUrl base;
    check(httpParseUrl("http://host:8080/a/b", &base), "parse base");
    httpUrl resolved;
    check(httpResolveUrl(base, "c", &resolved) &&
              resolved.path == "/a/c" && resolved.port == 8080u,
          "resolve relative");
    check(httpResolveUrl(base, "/root", &resolved) &&
              resolved.path == "/root",
          "resolve absolute path");
    check(httpResolveUrl(base, "?q=1", &resolved) &&
              resolved.path == "/a/b?q=1",
          "resolve query");
    check(httpResolveUrl(base, "//other:81/x", &resolved) &&
              resolved.host == "other" && resolved.port == 81u &&
              resolved.path == "/x",
          "resolve scheme relative");
    check(httpResolveUrl(base, "../x", &resolved) &&
              resolved.path == "/x",
          "resolve dot dot");
    check(httpResolveUrl(base, "/a/../b", &resolved) &&
              resolved.path == "/b",
          "normalize path");
}

void testBasicRequests() {
    using namespace ftl::protocol;
    httpTestServer server;
    httpClient client;
    client.set.host("127.0.0.1").port(server.port()).timeout(1000)
        .keepAlive(true).followRedirects(true).maxRedirects(5);
    const httpClientResponse hello = client.get("/hello");
    check(hello.error == httpClientStatus::ok, "get hello status");
    check(hello.status == 200u && hello.reason == "OK", "get hello line");
    check(hello.body() == "hello world" && hello.text() == "hello world",
          "get hello body");
    check(hello.ok(), "get hello ok");
    check(hello.header("Content-Length") != nullptr &&
              *hello.header("Content-Length") == "11",
          "response header content length");
    check(hello.header("content-length") != nullptr &&
              *hello.header("CONTENT-LENGTH") == "11",
          "header case insensitive");
    const ftl::string* contentType = hello.header("content-type");
    check(contentType != nullptr && *contentType == "text/plain",
          "response content type");
    bool sawTestHeader = false;
    for (usize i = 0; i < hello.headers().size(); ++i) {
        if (hello.headers()[i].name == "X-Test" &&
            hello.headers()[i].value == "one") {
            sawTestHeader = true;
        }
    }
    check(sawTestHeader, "headers iteration");

    ftl::string headerCopy;
    check(hello.header("x-test", &headerCopy) && headerCopy == "one",
          "header output overload");

    const httpClientResponse second = client.get("/hello");
    check(second.error == httpClientStatus::ok &&
              second.body() == "hello world",
          "second request on keepalive");
    check(server.acceptedConnections() == 1,
          "keepalive reused single connection");

    const httpClientResponse headersResponse = client.get("/headers");
    check(headersResponse.error == httpClientStatus::ok &&
              headersResponse.header("X-Second") != nullptr &&
              *headersResponse.header("X-Second") == "two",
          "header lookup second");
    check(client.get("/hello?x=1").body() == "hello world",
          "request with query");
    client.close();

    const std::string absoluteUrl =
        "http://127.0.0.1:" + std::to_string(server.port()) + "/hello";
    httpClient absoluteClient;
    absoluteClient.set.timeout(1000);
    check(absoluteClient.get(absoluteUrl.c_str()).body() == "hello world",
          "get absolute url");
    absoluteClient.close();

    httpClient localhostClient;
    const std::string localhostUrl =
        "http://localhost:" + std::to_string(server.port()) + "/hello";
    check(localhostClient.get(localhostUrl.c_str()).body() == "hello world",
          "get localhost url");
    localhostClient.close();
}

void testDnsResolutionInClient() {
    using namespace ftl::protocol;
    httpTestServer httpServer;
    fakeDnsServer dnsServer;
    dnsResolver resolver;
    resolver.set.server("127.0.0.1", dnsServer.port())
        .timeout(500)
        .retries(0)
        .tcpFallback(false);
    httpClient client;
    client.set.host("service.test").port(httpServer.port())
        .timeout(1000)
        .context(resolver);
    const httpClientResponse response = client.get("/hello");
    check(response.error == httpClientStatus::ok,
          "dns resolved request error");
    check(response.status == 200u && response.body() == "hello world",
          "dns resolved request body");
}

void testMethodsAndBodies() {
    using namespace ftl::protocol;
    httpTestServer server;
    httpClient client;
    client.set.host("127.0.0.1").port(server.port()).timeout(1000)
        .userAgent("test-agent/1").header("X-Default", "def");

    httpClientRequest inspectRequest;
    inspectRequest.method = "POST";
    inspectRequest.url = "/inspect";
    inspectRequest.header("X-Custom", "value");
    inspectRequest.body = "payload";
    const httpClientResponse inspect = client.send(inspectRequest);
    check(inspect.error == httpClientStatus::ok, "inspect request ok");
    const std::string inspectBody(inspect.text().c_str());
    check(containsText(inspectBody, "POST /inspect"), "inspect request line");
    check(containsText(inspectBody, "X-Custom: value"),
          "inspect custom header");
    check(containsText(inspectBody, "X-Default: def"),
          "inspect default header");
    check(containsText(inspectBody, "User-Agent: test-agent/1"),
          "inspect user agent");
    check(containsText(inspectBody, "Host: 127.0.0.1:"),
          "inspect host header");
    check(containsText(inspectBody, "Content-Length: 7"),
          "inspect content length");
    check(containsText(inspectBody, "payload"), "inspect request body");

    const httpClientResponse postResponse = client.post("/echo", "post-data");
    check(postResponse.error == httpClientStatus::ok &&
              postResponse.body() == "post-data",
          "post body");
    check(postResponse.header("X-Method") != nullptr &&
              *postResponse.header("X-Method") == "POST",
          "post method header");

    const ftl::string putBody("put-data");
    const httpClientResponse putResponse = client.put("/echo", putBody);
    check(putResponse.body() == "put-data" &&
              *putResponse.header("X-Method") == "PUT",
          "put body");

    const httpClientResponse patchResponse = client.patch("/echo", "patch");
    check(patchResponse.body() == "patch" &&
              *patchResponse.header("X-Method") == "PATCH",
          "patch body");

    const httpClientResponse deleteResponse = client.del("/echo");
    check(deleteResponse.error == httpClientStatus::ok &&
              *deleteResponse.header("X-Method") == "DELETE",
          "delete method");

    const httpClientResponse emptyPost = client.post("/echo");
    check(emptyPost.error == httpClientStatus::ok &&
              emptyPost.body().size() == 0u,
          "empty post");

    httpClientRequest customRequest;
    customRequest.method = "PUT";
    customRequest.url = "/inspect";
    customRequest.header("X-Custom", "override");
    customRequest.header("User-Agent", "custom-agent");
    customRequest.setBody(ftl::string("abc"));
    const httpClientResponse custom = client.send(customRequest);
    const std::string customBody(custom.text().c_str());
    check(containsText(customBody, "X-Custom: override"),
          "request header override");
    check(containsText(customBody, "User-Agent: custom-agent"),
          "request user agent override");
    check(containsText(customBody, "X-Default: def"),
          "client default header remains");
    check(custom.error == httpClientStatus::ok, "custom request ok");

    const httpClientResponse headResponse = client.head("/head");
    check(headResponse.error == httpClientStatus::ok &&
              headResponse.status == 200u && headResponse.body().size() == 0u,
          "head no body");
    check(headResponse.header("Content-Length") != nullptr &&
              *headResponse.header("Content-Length") == "10",
          "head content length header");
    const httpClientResponse afterHead = client.get("/head");
    check(afterHead.error == httpClientStatus::ok &&
              afterHead.body() == "0123456789",
          "get after head on keepalive");
}

void testFramingAndStatuses() {
    using namespace ftl::protocol;
    httpTestServer server;
    httpClient client;
    client.set.host("127.0.0.1").port(server.port()).timeout(1000);

    const httpClientResponse chunked = client.get("/chunked");
    check(chunked.error == httpClientStatus::ok &&
              chunked.body() == "hello chunked",
          "chunked body");
    const httpClientResponse noContent = client.get("/no-content");
    check(noContent.error == httpClientStatus::ok &&
              noContent.status == 204u &&
              noContent.reason == "No Content" &&
              noContent.body().size() == 0u,
          "204 no content");
    const httpClientResponse afterNoContent = client.get("/hello");
    check(afterNoContent.body() == "hello world",
          "keepalive after 204");
    const httpClientResponse notFound = client.get("/notfound");
    check(notFound.error == httpClientStatus::ok &&
              notFound.status == 404u && notFound.reason == "Not Found" &&
              notFound.body() == "missing" && !notFound.ok(),
          "404 response");
    const httpClientResponse interim = client.get("/interim");
    check(interim.error == httpClientStatus::ok &&
              interim.status == 200u && interim.body() == "ok",
          "1xx skipped");

    const httpClientResponse eof = client.get("/eof");
    check(eof.error == httpClientStatus::ok && eof.body() == "until-eof",
          "close delimited body");
    check(!client.connected(), "connection closed after eof");
    const httpClientResponse afterEof = client.get("/hello");
    check(afterEof.body() == "hello world", "reconnect after eof");

    const int acceptedBefore = server.acceptedConnections();
    const httpClientResponse closed = client.get("/close");
    check(closed.error == httpClientStatus::ok && closed.body() == "bye",
          "server close response");
    check(!client.connected(), "connection closed after close header");
    const httpClientResponse afterClose = client.get("/hello");
    check(afterClose.body() == "hello world", "reconnect after close");
    check(server.acceptedConnections() > acceptedBefore,
          "new connection after close");

    client.close();
    httpClient noKeepAlive;
    noKeepAlive.set.host("127.0.0.1").port(server.port()).timeout(1000)
        .keepAlive(false);
    const int acceptedNoKeep = server.acceptedConnections();
    check(noKeepAlive.get("/hello").body() == "hello world",
          "no keepalive first");
    check(noKeepAlive.get("/hello").body() == "hello world",
          "no keepalive second");
    check(server.acceptedConnections() >= acceptedNoKeep + 2,
          "no keepalive opens new connections");
}

void testRedirects() {
    using namespace ftl::protocol;
    httpTestServer server;
    httpClient client;
    client.set.host("127.0.0.1").port(server.port()).timeout(1000)
        .followRedirects(true).maxRedirects(5);

    const httpClientResponse redirect = client.get("/redirect");
    check(redirect.error == httpClientStatus::ok && redirect.status == 200u &&
              redirect.body() == "hello world",
          "relative redirect");
    check(client.get("/redirect-abs").body() == "hello world",
          "absolute redirect");
    check(client.get("/dir/page").body() == "hello world",
          "dot dot redirect");

    const httpClientResponse seeOther = client.post("/redirect-303", "abc");
    check(seeOther.error == httpClientStatus::ok &&
              seeOther.body() == "GET" &&
              *seeOther.header("X-Method") == "GET",
          "303 converts post to get");
    const httpClientResponse temporary = client.post("/redirect-307", "keepme");
    check(temporary.error == httpClientStatus::ok &&
              temporary.body() == "keepme" &&
              *temporary.header("X-Method") == "POST",
          "307 preserves post body");

    const httpClientResponse loop = client.get("/redirect-loop");
    check(loop.error == httpClientStatus::tooManyRedirects,
          "redirect limit");

    const httpClientResponse httpsRedirect = client.get("/redirect-https");
    check(httpsRedirect.error == httpClientStatus::notSupported,
          "https redirect not supported");

    client.close();
    httpClient noFollow;
    noFollow.set.host("127.0.0.1").port(server.port()).timeout(1000)
        .followRedirects(false);
    const httpClientResponse unfollowed = noFollow.get("/redirect");
    check(unfollowed.error == httpClientStatus::ok &&
              unfollowed.status == 302u &&
              unfollowed.header("Location") != nullptr &&
              *unfollowed.header("Location") == "/hello",
          "redirect not followed");
}

void testRedirectSecurity() {
    using namespace ftl::protocol;
    httpTestServer originA;
    httpTestServer originB;
    originA.setRedirectTargetPort(originB.port());
    httpClient client;
    client.set.host("127.0.0.1").port(originA.port()).timeout(1000)
        .followRedirects(true).maxRedirects(5)
        .header("Authorization", "Bearer default-token")
        .header("Proxy-Authorization", "Basic default-proxy")
        .header("Cookie", "session=default")
        .header("X-Public", "default-public");

    httpClientRequest sameOrigin;
    sameOrigin.url = "/redirect-same-origin";
    sameOrigin.header("Authorization", "Bearer request-token");
    sameOrigin.header("Cookie", "req=one");
    sameOrigin.header("X-Custom", "keepme");
    const httpClientResponse sameResponse = client.send(sameOrigin);
    const std::string sameBody(sameResponse.text().c_str());
    check(sameResponse.error == httpClientStatus::ok &&
              sameResponse.status == 200u,
          "same origin redirect ok");
    check(containsText(sameBody, "Authorization: Bearer request-token"),
          "same origin keeps authorization");
    check(containsText(sameBody, "Cookie: req=one"),
          "same origin keeps cookie");
    check(containsText(sameBody, "Proxy-Authorization: Basic default-proxy"),
          "same origin keeps default proxy auth");
    check(containsText(sameBody, "X-Custom: keepme"),
          "same origin keeps custom header");

    httpClientRequest crossOrigin;
    crossOrigin.url = "/redirect-origin";
    crossOrigin.header("Authorization", "Bearer request-token");
    crossOrigin.header("Proxy-Authorization", "Basic request-proxy");
    crossOrigin.header("Cookie", "req=secret");
    crossOrigin.header("Set-Cookie", "injected=1");
    crossOrigin.header("X-Custom", "keepme");
    const httpClientResponse crossResponse = client.send(crossOrigin);
    const std::string crossBody(crossResponse.text().c_str());
    check(crossResponse.error == httpClientStatus::ok &&
              crossResponse.status == 200u,
          "cross origin redirect ok");
    check(containsText(crossBody, "X-Custom: keepme"),
          "cross origin keeps non-sensitive header");
    check(containsText(crossBody, "X-Public: default-public"),
          "cross origin keeps non-sensitive default header");
    check(!containsText(crossBody, "Authorization"),
          "cross origin strips authorization");
    check(!containsText(crossBody, "Proxy-Authorization"),
          "cross origin strips proxy authorization");
    check(!containsText(crossBody, "Cookie"),
          "cross origin strips cookie");
    check(!containsText(crossBody, "Set-Cookie"),
          "cross origin strips set-cookie");
    check(!containsText(crossBody, "Bearer") &&
              !containsText(crossBody, "Basic") &&
              !containsText(crossBody, "req=secret") &&
              !containsText(crossBody, "session=default"),
          "cross origin strips secret values");

    httpClientRequest afterRedirect;
    afterRedirect.url = "/inspect";
    const httpClientResponse afterResponse = client.send(afterRedirect);
    const std::string afterBody(afterResponse.text().c_str());
    check(afterResponse.error == httpClientStatus::ok,
          "request after cross origin ok");
    check(containsText(afterBody, "Authorization: Bearer default-token") &&
              containsText(afterBody, "Cookie: session=default"),
          "client default headers preserved after cross origin");
    client.close();
}

void testRetryPolicy() {
    using namespace ftl::protocol;
    httpTestServer staleServer;
    httpClient staleClient;
    staleClient.set.host("127.0.0.1").port(staleServer.port()).timeout(1000);
    const httpClientResponse stale = staleClient.get("/stale-close");
    check(stale.error == httpClientStatus::ok && stale.body() == "stale",
          "stale close response");
    check(staleClient.connected(), "client keeps connection after stale reply");
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    const httpClientResponse retried = staleClient.get("/hello");
    check(retried.error == httpClientStatus::ok &&
              retried.body() == "hello world",
          "idempotent get retries broken keepalive");
    check(staleServer.acceptedConnections() >= 2,
          "retry opened a fresh connection");
    staleClient.close();

    httpTestServer dropServer;
    httpClient postClient;
    postClient.set.host("127.0.0.1").port(dropServer.port()).timeout(2000);
    check(postClient.get("/hello").body() == "hello world",
          "post retry setup keepalive");
    const size_t bigSize = 8u * 1024u * 1024u;
    std::string bigBody(bigSize, 'x');
    const httpClientResponse dropped =
        postClient.post("/drop-post", bigBody.c_str());
    check(dropped.error != httpClientStatus::ok,
          "post on broken keepalive reports error");
    check(dropServer.droppedPosts() == 1,
          "post not retried after transport failure");
    postClient.close();
}

void testUserAgentValidation() {
    using namespace ftl::protocol;
    httpTestServer server;
    httpClient injected;
    injected.set.host("127.0.0.1").port(server.port()).timeout(1000)
        .userAgent("bad\r\nX-Injected: yes");
    const httpClientResponse badCrlf = injected.get("/inspect");
    check(badCrlf.error == httpClientStatus::invalidArgument,
          "userAgent CRLF rejected");
    check(server.servedRequests() == 0,
          "userAgent CRLF request not sent");

    ftl::string nulUserAgent("bad");
    check(nulUserAgent.push_back('\0') && nulUserAgent.append("evil"),
          "build NUL userAgent");
    httpClient nulClient;
    nulClient.set.host("127.0.0.1").port(server.port()).timeout(1000)
        .userAgent(nulUserAgent);
    const httpClientResponse badNul = nulClient.get("/inspect");
    check(badNul.error == httpClientStatus::invalidArgument,
          "userAgent NUL rejected");
    check(server.servedRequests() == 0,
          "userAgent NUL request not sent");

    httpClient valid;
    valid.set.host("127.0.0.1").port(server.port()).timeout(1000)
        .userAgent("valid-agent/2.5");
    const httpClientResponse validResponse = valid.get("/inspect");
    check(validResponse.error == httpClientStatus::ok &&
              validResponse.status == 200u,
          "valid userAgent request ok");
    const std::string validBody(validResponse.text().c_str());
    check(containsText(validBody, "User-Agent: valid-agent/2.5"),
          "valid userAgent sent");
    check(!containsText(validBody, "X-Injected"),
          "no injected header");

    httpClientRequest badRequest;
    badRequest.url = "/inspect";
    badRequest.header("User-Agent", "bad\r\nX-Injected: yes");
    const httpClientResponse badHeader = valid.send(badRequest);
    check(badHeader.error == httpClientStatus::invalidArgument,
          "request userAgent CRLF rejected");
    check(server.servedRequests() == 1,
          "invalid request userAgent not sent");
    valid.close();
}

void testErrorsAndLimits() {
    using namespace ftl::protocol;
    httpTestServer server;
    httpClient client;
    client.set.host("127.0.0.1").port(server.port()).timeout(80);

    const httpClientResponse slow = client.get("/slow");
    check(slow.error == httpClientStatus::timeout &&
              slow.status == 0u,
          "read timeout");

    httpClient normal;
    normal.set.host("127.0.0.1").port(server.port()).timeout(2000);
    const httpClientResponse abrupt = normal.get("/abrupt");
    check(abrupt.error == httpClientStatus::closed &&
              abrupt.status == 200u,
          "abrupt close body error");

    check(normal.get("ftp://example.com/").error ==
              httpClientStatus::invalidUrl,
          "invalid scheme");
    check(normal.get("https://127.0.0.1/").error ==
              httpClientStatus::notSupported,
          "https not supported");
    httpClient noHost;
    check(noHost.get("/hello").error == httpClientStatus::invalidUrl,
          "relative without host");

    httpClient smallLimit;
    smallLimit.set.host("127.0.0.1").port(server.port()).timeout(2000)
        .maxBodySize(1024);
    const httpClientResponse tooLarge = smallLimit.get("/big");
    check(tooLarge.error == httpClientStatus::tooLarge,
          "max body limit");

    httpClient normalBig;
    normalBig.set.host("127.0.0.1").port(server.port()).timeout(2000)
        .maxBodySize(300000);
    const httpClientResponse big = normalBig.get("/big");
    check(big.error == httpClientStatus::ok && big.status == 200u &&
              big.body().size() == 150000u,
          "large body");
    if (big.body().size() == 150000u) {
        check(big.body().data()[0] == 'a' &&
                  big.body().data()[149999] ==
                      static_cast<char>('a' + (149999u % 26u)),
              "large body content");
    }
}

} // namespace

int main() {
    std::signal(SIGPIPE, SIG_IGN);
    testUrlParsing();
    testBasicRequests();
    testDnsResolutionInClient();
    testMethodsAndBodies();
    testFramingAndStatuses();
    testRedirects();
    testRedirectSecurity();
    testRetryPolicy();
    testUserAgentValidation();
    testErrorsAndLimits();
    std::printf("HttpClientTest: %d checks, %d failures\n", gChecks,
                gFailures);
    return gFailures == 0 ? 0 : 1;
}
