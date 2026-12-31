#include "../protocol/wss.hpp"
#include "../time.hpp"
#include "TlsTestPems.hpp"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <unistd.h>

using namespace ftl;
using namespace ftl::protocol;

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

struct wsState {
    std::atomic<int> opens{0};
    std::atomic<int> messages{0};
    std::atomic<int> closes{0};
    std::atomic<int> pings{0};
    std::atomic<u16> lastClose{0};
};

void onOpen(wsConnection& connection, void* context) noexcept {
    wsState* state = static_cast<wsState*>(context);
    if (state != nullptr) {
        state->opens.fetch_add(1, std::memory_order_relaxed);
    }
    (void)connection.sendText("welcome");
}

void onMessage(wsConnection& connection, const wsMessage& message,
               void* context) noexcept {
    wsState* state = static_cast<wsState*>(context);
    if (state != nullptr) {
        state->messages.fetch_add(1, std::memory_order_relaxed);
    }
    if (message.isText()) {
        (void)connection.sendText(message.payload);
    } else if (message.isBinary()) {
        (void)connection.sendBinary(message.payload);
    }
}

void onClose(wsConnection& connection, u16 code, void* context) noexcept {
    (void)connection;
    wsState* state = static_cast<wsState*>(context);
    if (state != nullptr) {
        state->closes.fetch_add(1, std::memory_order_relaxed);
        state->lastClose.store(code, std::memory_order_relaxed);
    }
}

void onPing(wsConnection&, ftl::net::ByteSpan, void* context) noexcept {
    wsState* state = static_cast<wsState*>(context);
    if (state != nullptr) {
        state->pings.fetch_add(1, std::memory_order_relaxed);
    }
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

void waitForClose(wssServer& server) {
    for (int i = 0; i < 100 && server.activeConnections() != 0; ++i) {
        ftl::time::sleep::nano(10ull * 1000000ull);
    }
}

void testWssClientServer() {
    wsState state;
    wssServer server;
    server.set
        .bind("127.0.0.1", 0)
        .workers(2)
        .backlog(128)
        .maxConnections(64)
        .headerTimeoutMs(3000)
        .writeTimeoutMs(3000)
        .keepAlive(0)
        .maxHeaderBytes(16384)
        .maxFrameBytes(1u << 20)
        .maxMessageBytes(4u << 20)
        .path("/ws")
        .subprotocol("chat")
        .certPem(serverCertPem)
        .keyPem(serverKeyPem)
        .alpn("http/1.1")
        .context(&state);
    server.onOpen(onOpen);
    server.onMessage(onMessage);
    server.onClose(onClose);
    server.onPing(onPing);
    CHECK(server.tlsEnabled());
    CHECK(server.start() == ftl::net::ReactorError::None);
    CHECK(server.running());
    const u16 port = server.port();
    CHECK(port != 0);

    tlsClientContext clientContext;
    CHECK(clientContext.setCaPem(caCertPem));
    CHECK(clientContext.addAlpn("http/1.1"));
    wssClient client;
    CHECK(client.connect("localhost", port, "/ws", clientContext, "chat",
                         5000));
    CHECK(client.transport().handshakeComplete());
    CHECK(client.transport().session().selectedAlpn() == "http/1.1");
    wssClientMessage message;
    CHECK(client.receive(&message, 3000));
    CHECK(message.opcode == wsOpcode::text);
    CHECK(std::string(reinterpret_cast<const char*>(message.payload.data()),
                      message.payload.size()) == "welcome");
    CHECK(client.sendText("hello-wss"));
    CHECK(client.receive(&message, 3000));
    CHECK(message.opcode == wsOpcode::text);
    CHECK(std::string(reinterpret_cast<const char*>(message.payload.data()),
                      message.payload.size()) == "hello-wss");

    const u8 binaryData[] = {0u, 1u, 2u, 127u, 128u, 254u, 255u};
    CHECK(client.sendBinary(binaryData, sizeof(binaryData)));
    CHECK(client.receive(&message, 3000));
    CHECK(message.opcode == wsOpcode::binary);
    CHECK(message.payload.size() == sizeof(binaryData));
    CHECK(ftl::mem::Compare(message.payload.data(), binaryData,
                            sizeof(binaryData)) == 0);

    CHECK(client.sendPing("hi"));
    CHECK(client.sendText("after-ping"));
    CHECK(client.receive(&message, 3000));
    CHECK(message.opcode == wsOpcode::text);
    CHECK(std::string(reinterpret_cast<const char*>(message.payload.data()),
                      message.payload.size()) == "after-ping");

    std::string large(70000, 'x');
    for (usize i = 0; i < large.size(); ++i) {
        large[i] = static_cast<char>('a' + (i % 26u));
    }
    CHECK(client.sendText(large.c_str()));
    CHECK(client.receive(&message, 5000));
    CHECK(message.opcode == wsOpcode::text);
    CHECK(message.payload.size() == large.size());
    CHECK(ftl::mem::Compare(message.payload.data(), large.data(),
                            large.size()) == 0);

    CHECK(client.close(1000, "client-bye"));
    CHECK(client.receive(&message, 3000));
    CHECK(message.opcode == wsOpcode::close);
    client.closeNow();
    waitForClose(server);
    CHECK(state.opens.load() == 1);
    CHECK(state.messages.load() >= 4);
    CHECK(state.closes.load() == 1);
    CHECK(state.pings.load() == 1);
    CHECK(server.activeConnections() == 0);

    tlsClientContext wrongContext;
    CHECK(wrongContext.setCaPem(rogueCaCertPem));
    wssClient wrongClient;
    CHECK(!wrongClient.connect("localhost", port, "/ws", wrongContext,
                               nullptr, 3000));
    CHECK(wrongClient.error() != tlsError::none);

    CHECK(server.stop() == ftl::net::ReactorError::None);
}

struct fakeTlsSink {
    ftl::net::TcpStream* stream = nullptr;
};

bool fakeTlsSinkWrite(void* context, const u8* data, usize length) noexcept {
    fakeTlsSink* sink = static_cast<fakeTlsSink*>(context);
    if (sink == nullptr || sink->stream == nullptr) {
        return false;
    }
    return sink->stream->SendAll(data, length, 5000).Ok();
}

enum class fakeWssMode : u8 {
    maskedFrame = 0,
    badStatus,
    missingUpgrade,
    missingConnection,
    wrongSubprotocol
};

struct fakeWssOutcome {
    bool accepted = false;
    bool handshaked = false;
    bool responded = false;
};

void fakeWssServerThread(ftl::net::TcpListener* listener,
                         const tlsServerContext* context, fakeWssMode mode,
                         fakeWssOutcome* outcome) {
    ftl::net::TcpStream connection;
    if (!listener->Accept(nullptr, &connection, 5000).Ok()) {
        return;
    }
    outcome->accepted = true;
    fakeTlsSink sink;
    sink.stream = &connection;
    tlsServerSession session;
    if (!session.init(*context)) {
        return;
    }
    session.setOutput(
        tlsOutput::toCallback(&fakeTlsSinkWrite, &sink));
    u8 buffer[4096];
    std::string request;
    for (int i = 0;
         i < 100 && request.find("\r\n\r\n") == std::string::npos; ++i) {
        const auto received =
            connection.RecvSome(buffer, sizeof(buffer), 3000);
        if (!received.Ok() || received.Bytes == 0) {
            return;
        }
        (void)session.feed(ftl::net::ByteSpan(buffer, received.Bytes));
        if (session.state() == tlsState::failed) {
            return;
        }
        char app[1024];
        for (;;) {
            const usize got = session.read(
                reinterpret_cast<u8*>(app), sizeof(app));
            if (got == 0) {
                break;
            }
            request.append(app, got);
        }
    }
    outcome->handshaked = session.isHandshaked();
    const std::size_t headerEnd = request.find("\r\n\r\n");
    if (headerEnd == std::string::npos || !session.isHandshaked()) {
        return;
    }
    wsHandshakeRequest parsed;
    usize headerLength = 0;
    if (wsParseHttpUpgrade(
            ftl::net::ByteSpan(request.data(), headerEnd + 4u), &parsed,
            &headerLength, 16384) != wsHandshakeError::ok) {
        return;
    }
    char accept[29] = {};
    if (!wsComputeAccept(parsed.key, parsed.keyLength, accept,
                         sizeof(accept))) {
        return;
    }
    std::string response;
    if (mode == fakeWssMode::badStatus) {
        response = "HTTP/1.1 1010 Switched\r\nUpgrade: websocket\r\n"
                   "Connection: Upgrade\r\nSec-WebSocket-Accept: ";
        response += accept;
        response += "\r\n\r\n";
    } else {
        response = "HTTP/1.1 101 Switching Protocols\r\n";
        if (mode != fakeWssMode::missingUpgrade) {
            response += "Upgrade: websocket\r\n";
        }
        if (mode != fakeWssMode::missingConnection) {
            response += "Connection: Upgrade\r\n";
        }
        response += "Sec-WebSocket-Accept: ";
        response += accept;
        response += "\r\n";
        if (mode == fakeWssMode::wrongSubprotocol) {
            response += "Sec-WebSocket-Protocol: other\r\n";
        }
        response += "\r\n";
    }
    ftl::vector<u8> encrypted;
    if (!session.write(ftl::net::ByteSpan(response.data(), response.size()),
                       encrypted) ||
        !connection.SendAll(encrypted.data(), encrypted.size(), 3000).Ok()) {
        return;
    }
    outcome->responded = true;
    if (mode == fakeWssMode::maskedFrame) {
        wsFrame frame;
        frame.opcode = wsOpcode::text;
        frame.fin = true;
        frame.masked = true;
        frame.rsv = 0;
        frame.maskKey[0] = 1u;
        frame.maskKey[1] = 2u;
        frame.maskKey[2] = 3u;
        frame.maskKey[3] = 4u;
        const char* text = "masked-server";
        frame.payload = ftl::net::ByteSpan(text, 13u);
        u8 encoded[128];
        usize written = 0;
        if (wsEncodeFrame(frame,
                          ftl::net::MutableByteSpan(encoded, sizeof(encoded)),
                          &written)) {
            ftl::vector<u8> frameEncrypted;
            if (session.write(ftl::net::ByteSpan(encoded, written),
                              frameEncrypted)) {
                (void)connection.SendAll(frameEncrypted.data(),
                                         frameEncrypted.size(), 3000).Ok();
            }
        }
    }
    ftl::time::sleep::nano(80ull * 1000000ull);
    (void)connection.Close();
}

void testWssStrictHandshake() {
    tlsServerContext serverContext;
    CHECK(serverContext.setCertificatePem(serverCertPem));
    CHECK(serverContext.setPrivateKeyPem(serverKeyPem));
    tlsClientContext clientContext;
    CHECK(clientContext.setCaPem(caCertPem));
    CHECK(clientContext.addAlpn("http/1.1"));

    auto runCase = [&](fakeWssMode mode, bool expectConnect,
                       bool expectReceiveFail) {
        ftl::net::TcpListener listener;
        CHECK(listener.OpenIpv4().Ok());
        CHECK(listener.SetReuseAddress(true).Ok());
        CHECK(listener.Bind(ftl::net::Address::LoopbackIpv4(0)).Ok());
        CHECK(listener.Listen(4).Ok());
        u16 port = 0;
        CHECK(listener.LocalPort(&port).Ok());
        fakeWssOutcome outcome;
        std::thread thread(fakeWssServerThread, &listener, &serverContext,
                           mode, &outcome);
        wssClient client;
        const bool connected = client.connect("localhost", port, "/ws",
                                              clientContext, "chat", 4000);
        CHECK(connected == expectConnect);
        if (!expectConnect) {
            CHECK(client.error() == tlsError::badHandshake);
        }
        if (connected && expectReceiveFail) {
            wssClientMessage message;
            CHECK(!client.receive(&message, 2000));
            CHECK(client.error() != tlsError::none);
        }
        client.closeNow();
        thread.join();
        CHECK(outcome.accepted);
        CHECK(outcome.handshaked);
        CHECK(outcome.responded);
        (void)listener.Close();
    };

    runCase(fakeWssMode::badStatus, false, false);
    runCase(fakeWssMode::missingUpgrade, false, false);
    runCase(fakeWssMode::missingConnection, false, false);
    runCase(fakeWssMode::wrongSubprotocol, false, false);
    runCase(fakeWssMode::maskedFrame, true, true);
}

void testNodeInterop() {
    if (std::system("command -v node >/dev/null 2>&1") != 0) {
        std::fprintf(stderr, "WssTest: node not found, interop skipped\n");
        return;
    }
    if (std::system("node -e \"process.exit(typeof WebSocket==='function'?0:1)\" "
                    ">/dev/null 2>&1") != 0) {
        std::fprintf(stderr, "WssTest: node WebSocket unavailable, skipped\n");
        return;
    }
    wsState state;
    wssServer server;
    server.set
        .bind("127.0.0.1", 0)
        .workers(1)
        .backlog(64)
        .maxConnections(32)
        .headerTimeoutMs(5000)
        .writeTimeoutMs(5000)
        .path("/ws")
        .certPem(serverCertPem)
        .keyPem(serverKeyPem)
        .alpn("http/1.1")
        .context(&state);
    server.onOpen(onOpen);
    server.onMessage(onMessage);
    server.onClose(onClose);
    CHECK(server.start() == ftl::net::ReactorError::None);
    const u16 port = server.port();
    const std::string scriptPath =
        "/tmp/ftl_wss_node_" + std::to_string(static_cast<long>(getpid())) +
        ".js";
    const char* script = R"JS(
const url = process.argv[2];
const timer = setTimeout(() => { console.error('NODE_TIMEOUT'); process.exit(2); }, 6000);
let gotWelcome = false;
let gotEcho = false;
const ws = new WebSocket(url);
ws.onmessage = (ev) => {
  if (!gotWelcome) {
    gotWelcome = true;
    ws.send('node-hello');
    return;
  }
  if (ev.data === 'node-hello') {
    gotEcho = true;
    console.log('NODE_OK');
    ws.close(1000, 'done');
  }
};
ws.onclose = () => {
  clearTimeout(timer);
  process.exit(gotWelcome && gotEcho ? 0 : 3);
};
ws.onerror = (err) => {
  console.error('NODE_ERR ' + (err && err.message ? err.message : 'error'));
  process.exit(4);
};
)JS";
    CHECK(writeFile(scriptPath, script));
    int exitStatus = -1;
    const std::string command =
        "NODE_TLS_REJECT_UNAUTHORIZED=0 node " + scriptPath + " wss://localhost:" +
        std::to_string(static_cast<unsigned>(port)) + "/ws 2>&1";
    const std::string output = runCommand(command, &exitStatus);
    CHECK(exitStatus == 0);
    CHECK(contains(output, "NODE_OK"));
    if (exitStatus != 0) {
        std::fprintf(stderr, "node output (%d):\n%s\n", exitStatus,
                     output.c_str());
    }
    for (int i = 0; i < 100 && server.activeConnections() != 0; ++i) {
        ftl::time::sleep::nano(10ull * 1000000ull);
    }
    CHECK(server.activeConnections() == 0);
    (void)::unlink(scriptPath.c_str());
    CHECK(server.stop() == ftl::net::ReactorError::None);
}

} // namespace

int main() {
    testWssClientServer();
    testWssStrictHandshake();
    testNodeInterop();
    std::printf("WssTest: checks=%d failures=%d\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
