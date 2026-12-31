#define FTL_TLS_TEST_HOOKS 1
#include "../protocol/https.hpp"
#include "TlsTestPems.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <map>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <type_traits>
#include <unistd.h>
#include <vector>

using namespace ftl;
using namespace ftl::protocol;
using namespace ftl::http;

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

bool contains(const std::string& text, const char* needle) {
    return text.find(needle) != std::string::npos;
}

std::size_t countOccurrences(const std::string& text, const char* needle) {
    const std::size_t length = std::strlen(needle);
    if (length == 0) {
        return 0;
    }
    std::size_t count = 0;
    std::size_t position = 0;
    while ((position = text.find(needle, position)) != std::string::npos) {
        ++count;
        position += length;
    }
    return count;
}

bool writeFile(const std::string& path, const char* content) {
    FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        return false;
    }
    const std::size_t length = std::strlen(content);
    const std::size_t written = std::fwrite(content, 1, length, file);
    std::fclose(file);
    return written == length;
}

std::string runCommand(const std::string& command, int* exitStatus) {
    std::string output;
    FILE* pipe = ::popen(command.c_str(), "r");
    if (pipe == nullptr) {
        if (exitStatus != nullptr) {
            *exitStatus = -1;
        }
        return output;
    }
    char buffer[1024];
    while (std::fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        output += buffer;
    }
    const int status = ::pclose(pipe);
    if (exitStatus != nullptr) {
        *exitStatus = status;
    }
    return output;
}

std::string readFileText(const std::string& path) {
    std::string result;
    FILE* file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return result;
    }
    char buffer[512];
    std::size_t got = 0;
    while ((got = std::fread(buffer, 1, sizeof(buffer), file)) != 0) {
        result.append(buffer, got);
    }
    std::fclose(file);
    return result;
}

bool createSparseFile(const std::string& path, long long size) {
    const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) {
        return false;
    }
    const bool ok = ::ftruncate(fd, static_cast<off_t>(size)) == 0;
    (void)::close(fd);
    return ok;
}

void badLengthHandler(httpRequest&, httpResponse& response, void*) noexcept {
    (void)response.header("Content-Length", "999");
    response.text("ok");
}

void rawProbeHandler(httpRequest&, httpResponse& response,
                     void* context) noexcept {
    std::atomic<int>* counter = static_cast<std::atomic<int>*>(context);
    if (counter != nullptr) {
        counter->fetch_add(1, std::memory_order_relaxed);
    }
    response.text("raw-h2-ok");
}

ftl::vector<u8> buildRawH2Request(const char* path,
                                 const char* authority) {
    hpackEncoder encoder;
    encoder.setHuffman(true);
    ftl::vector<hpackField> fields;
    auto addField = [&](const char* name, const char* value) {
        hpackField field;
        field.name = ftl::string(name, std::strlen(name));
        field.value = ftl::string(value, std::strlen(value));
        (void)fields.push_back(static_cast<hpackField&&>(field));
    };
    addField(":method", "GET");
    addField(":scheme", "https");
    addField(":path", path);
    addField(":authority", authority);
    ftl::vector<u8> block;
    ftl::vector<u8> request;
    if (!encoder.encode(fields.data(), fields.size(), &block)) {
        return request;
    }
    auto append = [&](const u8* data, usize length) -> bool {
        if (!request.reserve(request.size() + length)) {
            return false;
        }
        for (usize i = 0; i < length; ++i) {
            if (!request.push_back(data[i])) {
                return false;
            }
        }
        return true;
    };
    if (!append(reinterpret_cast<const u8*>(http2ConnectionPreface),
                http2ConnectionPrefaceLength)) {
        return request;
    }
    const u8 settings[9] = {0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u, 0u};
    if (!append(settings, sizeof(settings))) {
        return request;
    }
    u8 header[9];
    const usize blockLength = block.size();
    header[0] = static_cast<u8>((blockLength >> 16) & 0xffu);
    header[1] = static_cast<u8>((blockLength >> 8) & 0xffu);
    header[2] = static_cast<u8>(blockLength & 0xffu);
    header[3] = 1u;
    header[4] = 0x5u;
    header[5] = 0u;
    header[6] = 0u;
    header[7] = 0u;
    header[8] = 1u;
    if (!append(header, sizeof(header)) ||
        !append(block.data(), block.size())) {
        return request;
    }
    return request;
}

bool rawH2Send(u16 port, const char* path, bool closeFirst) {
    ftl::net::Address address;
    if (!ftl::net::ParseIpv4("127.0.0.1", &address, port)) {
        return false;
    }
    ftl::net::TcpStream connection;
    if (!ftl::net::TcpStream::Connect(address, &connection, 5000).Ok()) {
        return false;
    }
    tlsClientContext context;
    if (!context.setCaPem(caCertPem) || !context.addAlpn("h2")) {
        return false;
    }
    tlsClientSession session;
    if (!session.init(context)) {
        return false;
    }
    ftl::vector<u8> outputBuffer;
    session.setOutput(tlsOutput::toBuffer(outputBuffer));
    if (!session.start("localhost")) {
        return false;
    }
    auto flush = [&]() noexcept -> bool {
        if (outputBuffer.empty()) {
            return true;
        }
        const bool ok = connection
                            .SendAll(outputBuffer.data(),
                                     outputBuffer.size(), 3000)
                            .Ok();
        outputBuffer.clear();
        return ok;
    };
    if (!flush()) {
        return false;
    }
    u8 buffer[4096];
    for (int i = 0; i < 50 && !session.isHandshaked(); ++i) {
        const auto received =
            connection.RecvSome(buffer, sizeof(buffer), 3000);
        if (!received.Ok() || received.Bytes == 0) {
            return false;
        }
        (void)session.feed(
            ftl::net::ByteSpan(buffer, received.Bytes));
        if (!flush()) {
            return false;
        }
        if (session.state() == tlsState::failed) {
            return false;
        }
    }
    if (!session.isHandshaked()) {
        return false;
    }
    const std::string authority =
        "localhost:" + std::to_string(static_cast<unsigned>(port));
    const ftl::vector<u8> request =
        buildRawH2Request(path, authority.c_str());
    if (request.empty()) {
        return false;
    }
    ftl::vector<u8> records;
    if (closeFirst) {
        tlsOutput sink = tlsOutput::toBuffer(records);
        const u8 closeAlert[2] = {1u, 0u};
        if (!session.testSealRecord(ftl::protocol::tls::kContentAlert,
                                    ftl::net::ByteSpan(closeAlert, 2),
                                    sink)) {
            return false;
        }
        if (!session.testSealRecord(
                ftl::protocol::tls::kContentApplicationData,
                ftl::net::ByteSpan(request.data(), request.size()), sink)) {
            return false;
        }
    } else if (!session.write(
                   ftl::net::ByteSpan(request.data(), request.size()),
                   records)) {
        return false;
    }
    if (!connection.SendAll(records.data(), records.size(), 3000).Ok()) {
        return false;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(120));
    for (int i = 0; i < 4; ++i) {
        const auto received =
            connection.RecvSome(buffer, sizeof(buffer), 30);
        if (!received.Ok() || received.Bytes == 0) {
            break;
        }
    }
    (void)connection.Close();
    return true;
}

struct rawH2Client {
    ftl::net::TcpStream connection;
    tlsClientContext context;
    tlsClientSession session;
    ftl::vector<u8> tlsOut;
    ftl::vector<u8> chunk;
    std::vector<std::uint8_t> plain;
    std::size_t offset = 0;
    hpackDecoder decoder;
    std::map<std::uint32_t, unsigned> statuses;
    std::vector<std::uint32_t> rsts;
    bool sawGoAway = false;
    std::uint32_t goAwayError = 0;
    std::uint32_t goAwayLastStream = 0;

    static void appendFrame(std::vector<std::uint8_t>& out,
                            std::uint8_t type, std::uint8_t flags,
                            std::uint32_t streamId,
                            const std::uint8_t* payload,
                            std::size_t length) {
        out.push_back(static_cast<std::uint8_t>((length >> 16u) & 0xFFu));
        out.push_back(static_cast<std::uint8_t>((length >> 8u) & 0xFFu));
        out.push_back(static_cast<std::uint8_t>(length & 0xFFu));
        out.push_back(type);
        out.push_back(flags);
        out.push_back(static_cast<std::uint8_t>((streamId >> 24u) & 0x7Fu));
        out.push_back(static_cast<std::uint8_t>((streamId >> 16u) & 0xFFu));
        out.push_back(static_cast<std::uint8_t>((streamId >> 8u) & 0xFFu));
        out.push_back(static_cast<std::uint8_t>(streamId & 0xFFu));
        if (length != 0 && payload != nullptr) {
            out.insert(out.end(), payload, payload + length);
        }
    }

    bool flush() {
        if (tlsOut.empty()) {
            return true;
        }
        const bool ok = connection
                            .SendAll(tlsOut.data(), tlsOut.size(), 3000)
                            .Ok();
        tlsOut.clear();
        return ok;
    }

    bool readTls(int timeoutMs) {
        u8 buffer[4096];
        const auto received =
            connection.RecvSome(buffer, sizeof(buffer), timeoutMs);
        if (!received.Ok() || received.Bytes == 0) {
            return false;
        }
        (void)session.feed(ftl::net::ByteSpan(buffer, received.Bytes));
        if (!flush()) {
            return false;
        }
        chunk.clear();
        (void)session.read(chunk);
        for (usize i = 0; i < chunk.size(); ++i) {
            plain.push_back(chunk[i]);
        }
        parseAvailable();
        return true;
    }

    bool connect(u16 port) {
        ftl::net::Address address;
        if (!ftl::net::ParseIpv4("127.0.0.1", &address, port)) {
            return false;
        }
        if (!ftl::net::TcpStream::Connect(address, &connection, 5000).Ok()) {
            return false;
        }
        if (!context.setCaPem(caCertPem) || !context.addAlpn("h2")) {
            return false;
        }
        if (!session.init(context)) {
            return false;
        }
        session.setOutput(tlsOutput::toBuffer(tlsOut));
        if (!session.start("localhost") || !flush()) {
            return false;
        }
        for (int i = 0; i < 50 && !session.isHandshaked(); ++i) {
            (void)readTls(3000);
            if (session.state() == tlsState::failed) {
                return false;
            }
        }
        return session.isHandshaked();
    }

    bool sendPlain(const std::vector<std::uint8_t>& bytes) {
        ftl::vector<u8> records;
        if (!session.write(ftl::net::ByteSpan(bytes.data(), bytes.size()),
                           records)) {
            return false;
        }
        return connection.SendAll(records.data(), records.size(), 3000).Ok();
    }

    bool sendRequests(const char* path, const char* authority,
                      std::size_t count) {
        hpackEncoder encoder;
        encoder.setHuffman(true);
        ftl::vector<hpackField> fields;
        auto addField = [&](const char* name, const char* value) {
            hpackField field;
            field.name = ftl::string(name, std::strlen(name));
            field.value = ftl::string(value, std::strlen(value));
            (void)fields.push_back(static_cast<hpackField&&>(field));
        };
        addField(":method", "GET");
        addField(":scheme", "https");
        addField(":path", path);
        addField(":authority", authority);
        std::vector<std::uint8_t> bytes;
        const char* preface = http2ConnectionPreface;
        bytes.insert(bytes.end(), preface, preface + http2ConnectionPrefaceLength);
        appendFrame(bytes, 4u, 0u, 0u, nullptr, 0u);
        for (std::size_t i = 0; i < count; ++i) {
            ftl::vector<u8> block;
            if (!encoder.encode(fields.data(), fields.size(), &block)) {
                return false;
            }
            const std::uint32_t streamId =
                static_cast<std::uint32_t>(1u + 2u * i);
            appendFrame(bytes, 1u, 0x5u, streamId, block.data(),
                        block.size());
        }
        return sendPlain(bytes);
    }

    bool sendRst(std::uint32_t streamId) {
        std::vector<std::uint8_t> bytes;
        const std::uint8_t payload[4] = {
            static_cast<std::uint8_t>((8u >> 24u) & 0xFFu),
            static_cast<std::uint8_t>((8u >> 16u) & 0xFFu),
            static_cast<std::uint8_t>((8u >> 8u) & 0xFFu),
            static_cast<std::uint8_t>(8u & 0xFFu)};
        appendFrame(bytes, 3u, 0u, streamId, payload, 4u);
        return sendPlain(bytes);
    }

    void parseAvailable() {
        while (offset + 9u <= plain.size()) {
            const std::size_t length =
                (static_cast<std::size_t>(plain[offset]) << 16u) |
                (static_cast<std::size_t>(plain[offset + 1u]) << 8u) |
                static_cast<std::size_t>(plain[offset + 2u]);
            if (offset + 9u + length > plain.size()) {
                break;
            }
            const std::uint8_t type = plain[offset + 3u];
            const std::uint32_t streamId =
                (static_cast<std::uint32_t>(plain[offset + 5u] & 0x7Fu)
                 << 24u) |
                (static_cast<std::uint32_t>(plain[offset + 6u]) << 16u) |
                (static_cast<std::uint32_t>(plain[offset + 7u]) << 8u) |
                static_cast<std::uint32_t>(plain[offset + 8u]);
            const std::uint8_t* payload = plain.data() + offset + 9u;
            if (type == 1u && streamId != 0u) {
                ftl::vector<hpackField> fields;
                if (decoder.decode(payload, length, &fields) ==
                    hpackError::none) {
                    for (usize i = 0; i < fields.size(); ++i) {
                        if (fields[i].name.size() == 7u &&
                            std::memcmp(fields[i].name.data(), ":status",
                                        7u) == 0 &&
                            fields[i].value.size() == 3u) {
                            const unsigned status =
                                static_cast<unsigned>(
                                    fields[i].value.data()[0] - '0') *
                                    100u +
                                static_cast<unsigned>(
                                    fields[i].value.data()[1] - '0') *
                                    10u +
                                static_cast<unsigned>(
                                    fields[i].value.data()[2] - '0');
                            statuses[streamId] = status;
                        }
                    }
                }
            } else if (type == 3u && length >= 4u) {
                rsts.push_back(streamId);
            } else if (type == 7u && length >= 8u) {
                sawGoAway = true;
                goAwayLastStream =
                    ((static_cast<std::uint32_t>(payload[0]) << 24u) |
                     (static_cast<std::uint32_t>(payload[1]) << 16u) |
                     (static_cast<std::uint32_t>(payload[2]) << 8u) |
                     static_cast<std::uint32_t>(payload[3])) &
                    0x7FFFFFFFu;
                goAwayError =
                    (static_cast<std::uint32_t>(payload[4]) << 24u) |
                    (static_cast<std::uint32_t>(payload[5]) << 16u) |
                    (static_cast<std::uint32_t>(payload[6]) << 8u) |
                    static_cast<std::uint32_t>(payload[7]);
            }
            offset += 9u + length;
        }
    }

    bool waitStatuses(std::size_t expected, int iterations = 400,
                      int timeoutMs = 20) {
        for (int i = 0; i < iterations && statuses.size() < expected; ++i) {
            if (!readTls(timeoutMs)) {
                std::this_thread::sleep_for(std::chrono::milliseconds(2));
            }
        }
        return statuses.size() >= expected;
    }

    std::size_t statusCount(unsigned status) const {
        std::size_t count = 0;
        for (const auto& item : statuses) {
            if (item.second == status) {
                ++count;
            }
        }
        return count;
    }

    std::vector<std::uint32_t> streamsWithStatus(unsigned status) const {
        std::vector<std::uint32_t> out;
        for (const auto& item : statuses) {
            if (item.second == status) {
                out.push_back(item.first);
            }
        }
        return out;
    }

    void close() { (void)connection.Close(); }
};

void runH2KeepAliveCase(bool keepAlive, u32 maxRequests,
                        std::size_t requestCount,
                        std::size_t expectedResponses) {
    std::atomic<int> calls{0};
    httpsServer server;
    server.set
        .bind("127.0.0.1", 0)
        .workers(1)
        .backlog(64)
        .maxConnections(16)
        .keepAlive(keepAlive)
        .keepAliveMaxRequests(maxRequests)
        .cert(serverCertPem)
        .key(serverKeyPem)
        .alpn("h2", "http/1.1");
    server.get("/probe", rawProbeHandler, &calls);
    CHECK(server.start());
    if (!server.running()) {
        return;
    }
    rawH2Client client;
    CHECK(client.connect(server.port()));
    const std::string authority =
        "localhost:" + std::to_string(static_cast<unsigned>(server.port()));
    CHECK(client.sendRequests("/probe", authority.c_str(), requestCount));
    CHECK(client.waitStatuses(expectedResponses));
    for (int i = 0; i < 100 && !client.sawGoAway; ++i) {
        (void)client.readTls(20);
    }
    for (int i = 0; i < 10; ++i) {
        (void)client.readTls(5);
    }
    CHECK(client.statuses.size() == expectedResponses);
    for (const auto& item : client.statuses) {
        CHECK(item.second == 200u);
    }
    CHECK(client.sawGoAway);
    CHECK(client.goAwayError == 0u);
    CHECK(static_cast<int>(calls.load()) ==
          static_cast<int>(expectedResponses));
    client.close();
    server.stop();
    CHECK(!server.running());
}

void healthHandler(httpRequest&, httpResponse& response, void*) noexcept {
    response.json("{\"status\":\"ok\",\"version\":2}");
}

void echoHandler(httpRequest& request, httpResponse& response,
                 void*) noexcept {
    response.status(201);
    (void)response.header("X-Echo", "yes");
    const ftl::net::ByteSpan body = request.body();
    if (body.Length != 0) {
        response.text(reinterpret_cast<const char*>(body.Data), body.Length);
    } else {
        response.text("");
    }
}

std::string bigPayload() {
    std::string text;
    text.reserve(200000);
    for (int i = 0; i < 200000; ++i) {
        text.push_back(static_cast<char>('a' + (i % 26)));
    }
    return text;
}

void bigHandler(httpRequest&, httpResponse& response, void*) noexcept {
    const std::string text = bigPayload();
    response.text(text.c_str(), text.size());
}

void itemHandler(httpRequest& request, httpResponse& response,
                 void*) noexcept {
    const stringRef id = request.param("id");
    const stringRef query = request.query("x");
    std::string text = "item=";
    if (id.data != nullptr) {
        text.append(id.data, id.length);
    }
    text += " q=";
    if (query.data != nullptr) {
        text.append(query.data, query.length);
    }
    response.text(text.c_str(), text.size());
}

void middlewareHandler(httpRequest&, httpResponse& response, void*,
                       httpNext& next) noexcept {
    (void)response.header("X-Mw", "h2");
    next.next();
}

void middlewareRoute(httpRequest&, httpResponse& response, void*) noexcept {
    response.text("mw-ok");
}

void notFoundHandler(httpRequest&, httpResponse& response, void*) noexcept {
    response.status(404);
    response.text("h2-not-found");
}

void methodNotAllowedHandler(httpRequest&, httpResponse& response,
                             void*) noexcept {
    response.status(405);
    response.text("h2-method-not-allowed");
}

void setupRoutes(httpsServer& server, const char* staticDir) {
    server.get("/health", healthHandler)
        .post("/echo", echoHandler)
        .get("/big", bigHandler)
        .get("/items/{id}", itemHandler)
        .get("/mw", middlewareRoute)
        .get("/wrong-length", badLengthHandler);
    server.group("/api").get("/info", healthHandler);
    server.use(middlewareHandler);
    server.notFound(notFoundHandler);
    server.methodNotAllowed(methodNotAllowedHandler);
    if (staticDir != nullptr) {
        server.staticDir("/static", staticDir);
    }
}

void testHttp2OverTls() {
    const std::string dir =
        "/tmp/ftl_https2_test_" + std::to_string(static_cast<long>(getpid()));
    (void)::mkdir(dir.c_str(), 0700);
    const std::string caPath = dir + "/ca.pem";
    const std::string certPath = dir + "/server.pem";
    const std::string keyPath = dir + "/server.key";
    const std::string staticFile = dir + "/hello.txt";
    const std::string mediumFile = dir + "/medium.bin";
    const std::string overTotalFile = dir + "/over-total.bin";
    const std::string bigFile = dir + "/big.bin";
    CHECK(writeFile(caPath, caCertPem));
    CHECK(writeFile(certPath, serverCertPem));
    CHECK(writeFile(keyPath, serverKeyPem));
    CHECK(writeFile(staticFile, "h2-static-file"));
    CHECK(createSparseFile(mediumFile, 600000));
    CHECK(createSparseFile(overTotalFile, 3ll * 1024ll * 1024ll));
    CHECK(createSparseFile(bigFile, 40ll * 1024ll * 1024ll));

    std::atomic<int> rawProbeCount{0};
    httpsServer server;
    server.set
        .bind("127.0.0.1", 0)
        .workers(2)
        .backlog(128)
        .maxConnections(64)
        .keepAlive(true)
        .maxHeader(16384)
        .maxBody(1024u * 1024u)
        .cert(serverCertPem)
        .key(serverKeyPem)
        .alpn("h2", "http/1.1");
    setupRoutes(server, dir.c_str());
    server.get("/raw-h2-probe", rawProbeHandler, &rawProbeCount);
    server.http()
        .maxH2FileBytes(4u * 1024u * 1024u)
        .maxH2TotalBufferedBytes(2u * 1024u * 1024u)
        .maxH2ConcurrentLargeResponses(2u);
    CHECK(server.tlsContext().alpn().size() == 2u);
    static_assert(std::is_const_v<std::remove_reference_t<
                      decltype(server.tlsContext())>>);
    static_assert(std::is_const_v<std::remove_reference_t<
                      decltype(server.http().router())>>);
    CHECK(server.start());
    CHECK(server.running());
    const u16 port = server.port();
    CHECK(port != 0);
    const std::string base =
        "https://localhost:" + std::to_string(static_cast<unsigned>(port));

    // TLS, h2 limits and routes freeze while the server is running.
    {
        const usize h2File = server.http().maxH2FileBytes();
        const usize h2Total = server.http().maxH2TotalBufferedBytes();
        const usize h2Large = server.http().maxH2ConcurrentLargeResponses();
        server.set.alpn("http/1.1")
            .certPem(caCertPem)
            .verifyClient(true);
        server.http()
            .maxH2FileBytes(1u)
            .maxH2TotalBufferedBytes(1u)
            .maxH2ConcurrentLargeResponses(0u);
        server.get("/late-freeze", healthHandler);
        CHECK(server.tlsContext().alpn().size() == 2u);
        CHECK(!server.tlsContext().verifyClient());
        CHECK(server.http().maxH2FileBytes() == h2File);
        CHECK(server.http().maxH2TotalBufferedBytes() == h2Total);
        CHECK(server.http().maxH2ConcurrentLargeResponses() == h2Large);
    }

    // Native HTTPS client (HTTP/1.1 ALPN) against the h2-capable server.
    {
        httpsClient client;
        client.set.caPem(caCertPem);
        const std::string url = base + "/health";
        const httpClientResponse response = client.get(url.c_str());
        CHECK(response.error == httpClientStatus::ok);
        CHECK(response.status == 200u);
        CHECK(response.body() == "{\"status\":\"ok\",\"version\":2}");
    }
    {
        httpsClient client;
        client.set.caPem(caCertPem);
        const std::string url = base + "/late-freeze";
        const httpClientResponse response = client.get(url.c_str());
        CHECK(response.error == httpClientStatus::ok);
        CHECK(response.status == 404u);
    }

    const int curlStatus = std::system(
        "command -v curl >/dev/null 2>&1");
    bool curlHttp2 = false;
    if (curlStatus == 0) {
        int versionStatus = -1;
        const std::string version =
            runCommand("curl --version 2>&1", &versionStatus);
        curlHttp2 = versionStatus == 0 && contains(version, "HTTP2");
        if (!curlHttp2) {
            std::fprintf(stderr,
                         "Https2Test: curl has no HTTP/2 support, h2 curl "
                         "checks skipped\n");
        }
    } else {
        std::fprintf(stderr, "Https2Test: curl not found, checks skipped\n");
    }

    if (curlHttp2) {
        int exitStatus = -1;
        std::string output;
        {
            const std::string command =
                "curl -sS -v --http2 --cacert " + caPath + " " + base +
                "/health 2>&1";
            output = runCommand(command, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(contains(output, "ALPN: server accepted h2"));
            CHECK(contains(output, "HTTP/2 200"));
            CHECK(contains(output, "{\"status\":\"ok\",\"version\":2}"));
        }
        {
            const std::string command =
                "curl -sS --http2 --cacert " + caPath +
                " -o /dev/null -w '%{http_code}' " + base +
                "/late-freeze";
            output = runCommand(command, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(output == "404");
        }
        {
            const std::string command =
                "curl -sS -v --http2 --cacert " + caPath +
                " -X POST -d 'h2-post-body' " + base + "/echo 2>&1";
            output = runCommand(command, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(contains(output, "HTTP/2 201"));
            CHECK(contains(output, "x-echo: yes"));
            CHECK(contains(output, "h2-post-body"));
        }
        {
            const std::string command =
                "curl -sS --http2 --cacert " + caPath + " " + base +
                "/big";
            output = runCommand(command, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(output == bigPayload());
        }
        {
            const std::string command =
                "curl -sS --http2 --parallel --parallel-max 2 --cacert " +
                caPath + " " + base + "/health " + base +
                "/items/7?x=9";
            output = runCommand(command, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(contains(output, "{\"status\":\"ok\",\"version\":2}"));
            CHECK(contains(output, "item=7 q=9"));
        }
        {
            const std::string command =
                "curl -sS --http2 --cacert " + caPath + " '" + base +
                "/items/42?x=hello'";
            output = runCommand(command, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(output == "item=42 q=hello");
        }
        {
            const std::string command =
                "curl -sS --http2 --cacert " + caPath + " -w '\\n%{http_code}' "
                "-o /dev/null " + base + "/health";
            (void)command;
            const std::string statusCommand =
                "curl -sS --http2 --cacert " + caPath +
                " -o /dev/null -w '%{http_code}' " + base + "/missing";
            output = runCommand(statusCommand, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(output == "404");
            const std::string bodyCommand =
                "curl -sS --http2 --cacert " + caPath + " " + base +
                "/missing";
            output = runCommand(bodyCommand, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(output == "h2-not-found");
            const std::string methodCommand =
                "curl -sS --http2 --cacert " + caPath +
                " -o /dev/null -w '%{http_code}' -X POST " + base + "/health";
            output = runCommand(methodCommand, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(output == "405");
            const std::string methodBodyCommand =
                "curl -sS --http2 --cacert " + caPath + " -X POST " + base +
                "/health";
            output = runCommand(methodBodyCommand, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(output == "h2-method-not-allowed");
        }
        {
            const std::string command =
                "curl -sS -v --http2 --cacert " + caPath + " " + base +
                "/health " + base + "/health " + base +
                "/items/5?x=1 2>&1";
            output = runCommand(command, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(countOccurrences(output, "HTTP/2 200") >= 3);
            CHECK(countOccurrences(output,
                                   "{\"status\":\"ok\",\"version\":2}") >= 2);
            CHECK(contains(output, "item=5 q=1"));
            CHECK(countOccurrences(output, "Established connection") == 1);
        }
        {
            const std::string command =
                "curl -sS --http2 --cacert " + caPath + " " + base +
                "/static/hello.txt";
            output = runCommand(command, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(output == "h2-static-file");
            const std::string commandVerbose =
                "curl -sS -v --http2 --cacert " + caPath + " " + base +
                "/static/hello.txt 2>&1";
            output = runCommand(commandVerbose, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(contains(output, "HTTP/2 200"));
            CHECK(contains(output, "h2-static-file"));
        }
        {
            const std::string command =
                "curl -sS -v --http2 --cacert " + caPath + " " + base +
                "/mw 2>&1";
            output = runCommand(command, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(contains(output, "x-mw: h2"));
            CHECK(contains(output, "mw-ok"));
        }
        {
            const std::string command =
                "curl -sS -v --http1.1 --cacert " + caPath + " " + base +
                "/health 2>&1";
            output = runCommand(command, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(contains(output, "ALPN: server accepted http/1.1"));
            CHECK(contains(output, "HTTP/1.1 200 OK"));
            CHECK(contains(output, "{\"status\":\"ok\",\"version\":2}"));
        }
        {
            const std::string command =
                "curl -sS -v --http1.1 --cacert " + caPath + " " + base +
                "/wrong-length 2>&1";
            output = runCommand(command, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(contains(output, "Content-Length: 2"));
            CHECK(contains(output, "ok"));
            CHECK(!contains(output, "999"));
            const std::string h2Command =
                "curl -sS -v --http2 --cacert " + caPath + " " + base +
                "/wrong-length 2>&1";
            output = runCommand(h2Command, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(contains(output, "HTTP/2 200"));
            CHECK(contains(output, "content-length: 2"));
            CHECK(contains(output, "ok"));
            CHECK(!contains(output, "999"));
        }
        {
            const std::string command =
                "curl -sS --http2 --cacert " + caPath +
                " -o /dev/null -w '%{http_code} %{size_download}' " + base +
                "/static/medium.bin";
            output = runCommand(command, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(output == "200 600000");
            const std::string overCommand =
                "curl -sS --http2 --cacert " + caPath +
                " -o /dev/null -w '%{http_code}' " + base +
                "/static/over-total.bin";
            output = runCommand(overCommand, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(output == "503");
            const std::string bigCommand =
                "curl -sS --http2 --cacert " + caPath +
                " -o /dev/null -w '%{http_code}' " + base +
                "/static/big.bin";
            output = runCommand(bigCommand, &exitStatus);
            CHECK(exitStatus == 0);
            CHECK(output == "413");
            std::string parallelCommand = "(";
            for (int i = 0; i < 4; ++i) {
                parallelCommand +=
                    "curl -sS --http2 --cacert " + caPath +
                    " -o /dev/null -w '%{http_code}' " + base +
                    "/static/big.bin > " + dir + "/parallel-" +
                    std::to_string(i) + ".txt & ";
            }
            parallelCommand += "wait)";
            output = runCommand(parallelCommand, &exitStatus);
            CHECK(exitStatus == 0);
            for (int i = 0; i < 4; ++i) {
                const std::string statusText = readFileText(
                    dir + "/parallel-" + std::to_string(i) + ".txt");
                CHECK(statusText == "413");
            }
            CHECK(server.http().h2BufferedBytes() == 0u);
            CHECK(server.http().h2LargeResponses() == 0u);
        }
        {
            CHECK(rawH2Send(port, "/raw-h2-probe", false));
            for (int i = 0;
                 i < 100 && rawProbeCount.load() == 0; ++i) {
                std::this_thread::sleep_for(
                    std::chrono::milliseconds(5));
            }
            CHECK(rawProbeCount.load() == 1);
            const int beforeClose = rawProbeCount.load();
            CHECK(rawH2Send(port, "/raw-h2-probe", true));
            std::this_thread::sleep_for(
                std::chrono::milliseconds(150));
            CHECK(rawProbeCount.load() == beforeClose);
        }
    }

    // Raw TLS/HTTP/2 checks: response-body lease retention, 429/503 limits,
    // RST_STREAM release, and close/session-destroy release.
    {
        const std::string authority =
            "localhost:" + std::to_string(static_cast<unsigned>(port));
        for (int i = 0;
             i < 200 &&
             (server.http().h2LargeResponses() != 0u ||
              server.http().h2BufferedBytes() != 0u);
             ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(server.http().h2LargeResponses() == 0u);
        CHECK(server.http().h2BufferedBytes() == 0u);
        rawH2Client client;
        CHECK(client.connect(port));
        CHECK(client.sendRequests("/static/medium.bin", authority.c_str(),
                                  5u));
        CHECK(client.waitStatuses(5u));
        CHECK(client.statusCount(200u) == 2u);
        CHECK(client.statusCount(429u) + client.statusCount(503u) == 3u);
        CHECK(server.http().h2LargeResponses() <= 2u);
        CHECK(server.http().h2LargeResponses() == 2u);
        CHECK(server.http().h2BufferedBytes() == 2u * 600000u);
        const std::vector<std::uint32_t> accepted =
            client.streamsWithStatus(200u);
        for (const std::uint32_t streamId : accepted) {
            CHECK(client.sendRst(streamId));
        }
        for (int i = 0;
             i < 200 &&
             (server.http().h2LargeResponses() != 0u ||
              server.http().h2BufferedBytes() != 0u);
             ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(server.http().h2LargeResponses() == 0u);
        CHECK(server.http().h2BufferedBytes() == 0u);
        client.close();

        rawH2Client smallClient;
        CHECK(smallClient.connect(port));
        CHECK(smallClient.sendRequests("/static/hello.txt",
                                       authority.c_str(), 2u));
        CHECK(smallClient.waitStatuses(2u));
        CHECK(smallClient.statusCount(200u) == 2u);
        for (int i = 0;
             i < 200 &&
             (server.http().h2LargeResponses() != 0u ||
              server.http().h2BufferedBytes() != 0u);
             ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(server.http().h2LargeResponses() == 0u);
        CHECK(server.http().h2BufferedBytes() == 0u);
        smallClient.close();
    }
    {
        httpsServer budgetServer;
        budgetServer.set
            .bind("127.0.0.1", 0)
            .workers(1)
            .backlog(64)
            .maxConnections(16)
            .cert(serverCertPem)
            .key(serverKeyPem)
            .alpn("h2", "http/1.1");
        budgetServer.staticDir("/static", dir.c_str());
        budgetServer.http()
            .maxH2FileBytes(4u * 1024u * 1024u)
            .maxH2TotalBufferedBytes(1024u * 1024u)
            .maxH2ConcurrentLargeResponses(4u);
        CHECK(budgetServer.start());
        CHECK(budgetServer.running());
        rawH2Client client;
        CHECK(client.connect(budgetServer.port()));
        const std::string authority =
            "localhost:" +
            std::to_string(static_cast<unsigned>(budgetServer.port()));
        CHECK(client.sendRequests("/static/medium.bin",
                                  authority.c_str(), 2u));
        CHECK(client.waitStatuses(2u));
        CHECK(client.statusCount(200u) == 1u);
        CHECK(client.statusCount(503u) == 1u);
        CHECK(budgetServer.http().h2LargeResponses() == 1u);
        CHECK(budgetServer.http().h2BufferedBytes() == 600000u);
        client.close();
        for (int i = 0;
             i < 200 &&
             (budgetServer.http().h2LargeResponses() != 0u ||
              budgetServer.http().h2BufferedBytes() != 0u);
             ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(budgetServer.http().h2LargeResponses() == 0u);
        CHECK(budgetServer.http().h2BufferedBytes() == 0u);
        budgetServer.stop();
    }
    runH2KeepAliveCase(false, 0u, 2u, 1u);
    runH2KeepAliveCase(true, 1u, 2u, 1u);
    runH2KeepAliveCase(true, 2u, 3u, 2u);

    const httpStats stats = server.stats();
    CHECK(stats.requests > 0u);
    CHECK(stats.responses > 0u);
    CHECK(stats.bytesSent > 0u);
    server.stop();
    // Configuration is writable again after stop.
    server.set.alpn("http/1.1");
    CHECK(server.tlsContext().alpn().size() == 1u);
    server.set.verifyClient(true);
    CHECK(server.tlsContext().verifyClient());
    server.http()
        .maxH2FileBytes(12345u)
        .maxH2TotalBufferedBytes(54321u)
        .maxH2ConcurrentLargeResponses(3u);
    CHECK(server.http().maxH2FileBytes() == 12345u);
    CHECK(server.http().maxH2TotalBufferedBytes() == 54321u);
    CHECK(server.http().maxH2ConcurrentLargeResponses() == 3u);

    // Server configured with HTTP/1.1 only: curl --http2 falls back.
    if (curlHttp2) {
        httpsServer http1Server;
        http1Server.set
            .bind("127.0.0.1", 0)
            .workers(1)
            .cert(serverCertPem)
            .key(serverKeyPem)
            .alpn("http/1.1");
        http1Server.get("/health", healthHandler);
        CHECK(http1Server.start());
        const std::string url =
            "https://localhost:" +
            std::to_string(static_cast<unsigned>(http1Server.port())) +
            "/health";
        int exitStatus = -1;
        const std::string command =
            "curl -sS -v --http2 --cacert " + caPath + " " + url + " 2>&1";
        const std::string output = runCommand(command, &exitStatus);
        CHECK(exitStatus == 0);
        CHECK(contains(output, "ALPN: server accepted http/1.1"));
        CHECK(contains(output, "HTTP/1.1 200 OK"));
        CHECK(!contains(output, "HTTP/2 200"));
        CHECK(contains(output, "{\"status\":\"ok\",\"version\":2}"));
        http1Server.stop();
    }

    // Server with default ALPN list (h2 + http/1.1) still serves curl h2.
    if (curlHttp2) {
        httpsServer defaultServer;
        defaultServer.set
            .bind("127.0.0.1", 0)
            .workers(1)
            .cert(serverCertPem)
            .key(serverKeyPem);
        defaultServer.get("/health", healthHandler);
        CHECK(defaultServer.start());
        CHECK(defaultServer.tlsContext().alpn().size() == 2u);
        const std::string url =
            "https://localhost:" +
            std::to_string(static_cast<unsigned>(defaultServer.port())) +
            "/health";
        int exitStatus = -1;
        const std::string command =
            "curl -sS -v --http2 --cacert " + caPath + " " + url + " 2>&1";
        const std::string output = runCommand(command, &exitStatus);
        CHECK(exitStatus == 0);
        CHECK(contains(output, "ALPN: server accepted h2"));
        CHECK(contains(output, "HTTP/2 200"));
        CHECK(contains(output, "{\"status\":\"ok\",\"version\":2}"));
        defaultServer.stop();
    }

    // Stopping a server with an active HTTP/2 connection aborts it promptly.
    if (curlHttp2) {
        httpsServer stopServer;
        stopServer.set
            .bind("127.0.0.1", 0)
            .workers(1)
            .cert(serverCertPem)
            .key(serverKeyPem)
            .alpn("h2", "http/1.1");
        stopServer.get("/big", bigHandler);
        CHECK(stopServer.start());
        const std::string url =
            "https://localhost:" +
            std::to_string(static_cast<unsigned>(stopServer.port())) +
            "/big";
        int curlExit = -2;
        std::thread stopClient([&]() {
            const std::string command =
                "curl -sS --http2 --cacert " + caPath +
                " --limit-rate 8k --max-time 5 " + url +
                " > /dev/null 2>&1";
            (void)runCommand(command, &curlExit);
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        const auto stopStart = std::chrono::steady_clock::now();
        stopServer.stop();
        const auto stopEnd = std::chrono::steady_clock::now();
        stopClient.join();
        const auto stopMs =
            std::chrono::duration_cast<std::chrono::milliseconds>(
                stopEnd - stopStart)
                .count();
        CHECK(!stopServer.running());
        CHECK(stopMs < 2000);
        CHECK(curlExit != -2);
    }

    if (curlHttp2) {
        httpsServer limitServer;
        limitServer.set
            .bind("127.0.0.1", 0)
            .workers(1)
            .cert(serverCertPem)
            .key(serverKeyPem)
            .alpn("h2", "http/1.1");
        limitServer.staticDir("/static", dir.c_str());
        limitServer.http()
            .maxH2FileBytes(4u * 1024u * 1024u)
            .maxH2TotalBufferedBytes(16u * 1024u * 1024u)
            .maxH2ConcurrentLargeResponses(0u);
        CHECK(limitServer.start());
        const std::string url =
            "https://localhost:" +
            std::to_string(static_cast<unsigned>(limitServer.port())) +
            "/static/medium.bin";
        int exitStatus = -1;
        const std::string command =
            "curl -sS --http2 --cacert " + caPath +
            " -o /dev/null -w '%{http_code}' " + url;
        const std::string output = runCommand(command, &exitStatus);
        CHECK(exitStatus == 0);
        CHECK(output == "429");
        CHECK(limitServer.http().h2BufferedBytes() == 0u);
        CHECK(limitServer.http().h2LargeResponses() == 0u);
        limitServer.stop();
    }

    (void)::unlink(staticFile.c_str());
    (void)::unlink(mediumFile.c_str());
    (void)::unlink(overTotalFile.c_str());
    (void)::unlink(bigFile.c_str());
    for (int i = 0; i < 4; ++i) {
        (void)::unlink(
            (dir + "/parallel-" + std::to_string(i) + ".txt").c_str());
    }
    (void)::unlink(caPath.c_str());
    (void)::unlink(certPath.c_str());
    (void)::unlink(keyPath.c_str());
    (void)::rmdir(dir.c_str());
}

} // namespace

int main() {
    testHttp2OverTls();
    std::printf("Https2Test: checks=%d failures=%d\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
