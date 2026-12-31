#define FTL_TLS_TEST_HOOKS 1
#include "../protocol/tls.hpp"
#include "TlsTestPems.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <signal.h>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace ftl;
using namespace ftl::protocol;
using namespace ftl::protocol::tls;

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

void sleepMs(int ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

struct streamSink {
    ftl::net::TcpStream* stream = nullptr;
    bool ok = true;
};

bool streamSinkWrite(void* context, const u8* data, usize length) noexcept {
    streamSink* sink = static_cast<streamSink*>(context);
    if (sink == nullptr || sink->stream == nullptr) {
        return false;
    }
    if (!sink->stream->SendAll(data, length, 5000).Ok()) {
        sink->ok = false;
        return false;
    }
    return true;
}

struct callbackState {
    int handshakes = 0;
    int closes = 0;
    int errors = 0;
    std::string data;
};

void onDataCallback(void* context, const u8* data, usize length) noexcept {
    callbackState* state = static_cast<callbackState*>(context);
    if (state != nullptr) {
        state->data.append(reinterpret_cast<const char*>(data), length);
    }
}

void onHandshakeCallback(void* context) noexcept {
    callbackState* state = static_cast<callbackState*>(context);
    if (state != nullptr) {
        ++state->handshakes;
    }
}

void onCloseCallback(void* context) noexcept {
    callbackState* state = static_cast<callbackState*>(context);
    if (state != nullptr) {
        ++state->closes;
    }
}

void onErrorCallback(void* context, tlsError) noexcept {
    callbackState* state = static_cast<callbackState*>(context);
    if (state != nullptr) {
        ++state->errors;
    }
}

void feedServer(tlsServerSession& session, ftl::vector<u8>& buffer,
                usize chunk = 0) {
    if (buffer.empty()) {
        return;
    }
    if (chunk == 0 || chunk >= buffer.size()) {
        (void)session.feed(ftl::net::ByteSpan(buffer.data(), buffer.size()));
    } else {
        usize offset = 0;
        while (offset < buffer.size()) {
            usize take = buffer.size() - offset;
            if (take > chunk) {
                take = chunk;
            }
            (void)session.feed(
                ftl::net::ByteSpan(buffer.data() + offset, take));
            offset += take;
        }
    }
    buffer.clear();
}

void feedClient(tlsClientSession& session, ftl::vector<u8>& buffer,
                usize chunk = 0) {
    if (buffer.empty()) {
        return;
    }
    if (chunk == 0 || chunk >= buffer.size()) {
        (void)session.feed(ftl::net::ByteSpan(buffer.data(), buffer.size()));
    } else {
        usize offset = 0;
        while (offset < buffer.size()) {
            usize take = buffer.size() - offset;
            if (take > chunk) {
                take = chunk;
            }
            (void)session.feed(
                ftl::net::ByteSpan(buffer.data() + offset, take));
            offset += take;
        }
    }
    buffer.clear();
}

bool pumpPair(tlsServerSession& server, tlsClientSession& client,
              ftl::vector<u8>& clientOut, ftl::vector<u8>& serverOut,
              usize chunk = 0, int maxRounds = 64) {
    for (int round = 0; round < maxRounds; ++round) {
        bool moved = false;
        if (!clientOut.empty()) {
            feedServer(server, clientOut, chunk);
            moved = true;
        }
        if (!serverOut.empty()) {
            feedClient(client, serverOut, chunk);
            moved = true;
        }
        if (!moved) {
            break;
        }
    }
    return server.isHandshaked() && client.isHandshaked();
}

std::string readServerText(tlsServerSession& session) {
    std::string result;
    char buffer[4096];
    for (;;) {
        const usize got = session.read(reinterpret_cast<u8*>(buffer), sizeof(buffer));
        if (got == 0) {
            break;
        }
        result.append(buffer, got);
    }
    return result;
}

std::string readClientText(tlsClientSession& session) {
    std::string result;
    char buffer[4096];
    for (;;) {
        const usize got = session.read(reinterpret_cast<u8*>(buffer), sizeof(buffer));
        if (got == 0) {
            break;
        }
        result.append(buffer, got);
    }
    return result;
}

bool initServer(tlsServerContext& context, const char* certPem,
                const char* keyPem, const char* alpn = "http/1.1") {
    if (!context.setCertificatePem(certPem) ||
        !context.setPrivateKeyPem(keyPem)) {
        return false;
    }
    if (alpn != nullptr && !context.setAlpn(alpn)) {
        return false;
    }
    return context.isValid();
}

bool initClient(tlsClientContext& context, const char* caPem,
                bool verifyPeer = true) {
    if (verifyPeer) {
        if (!context.setCaPem(caPem)) {
            return false;
        }
    } else {
        if (!context.setVerifyPeer(false)) {
            return false;
        }
    }
    return context.isValid();
}

std::vector<u8> buildClientHello(u16 suite, bool withSupportedVersions,
                                 u16 supportedVersion) {
    std::vector<u8> extensions;
    auto push16 = [](std::vector<u8>& out, u16 value) {
        out.push_back(static_cast<u8>((value >> 8) & 0xffu));
        out.push_back(static_cast<u8>(value & 0xffu));
    };
    auto push24 = [](std::vector<u8>& out, u32 value) {
        out.push_back(static_cast<u8>((value >> 16) & 0xffu));
        out.push_back(static_cast<u8>((value >> 8) & 0xffu));
        out.push_back(static_cast<u8>(value & 0xffu));
    };
    auto addExtension = [&](u16 type, const std::vector<u8>& data) {
        push16(extensions, type);
        push16(extensions, static_cast<u16>(data.size()));
        extensions.insert(extensions.end(), data.begin(), data.end());
    };
    if (withSupportedVersions) {
        std::vector<u8> data = {0x02u,
                                static_cast<u8>((supportedVersion >> 8) & 0xffu),
                                static_cast<u8>(supportedVersion & 0xffu)};
        addExtension(43u, data);
    }
    addExtension(13u, {0x00u, 0x02u, 0x08u, 0x07u});
    u8 secret[32] = {};
    u8 publicKey[32] = {};
    (void)x25519::generate(secret, publicKey);
    std::vector<u8> share;
    push16(share, 36u);
    push16(share, kGroupX25519);
    push16(share, 32u);
    share.insert(share.end(), publicKey, publicKey + 32);
    addExtension(51u, share);

    std::vector<u8> body;
    push16(body, kLegacyVersion);
    body.insert(body.end(), 32, 0x33u);
    body.push_back(0u);
    push16(body, 2u);
    push16(body, suite);
    body.push_back(1u);
    body.push_back(0u);
    push16(body, static_cast<u16>(extensions.size()));
    body.insert(body.end(), extensions.begin(), extensions.end());

    std::vector<u8> handshake;
    handshake.push_back(1u);
    push24(handshake, static_cast<u32>(body.size()));
    handshake.insert(handshake.end(), body.begin(), body.end());
    std::vector<u8> record;
    record.push_back(22u);
    record.push_back(3u);
    record.push_back(3u);
    push16(record, static_cast<u16>(handshake.size()));
    record.insert(record.end(), handshake.begin(), handshake.end());
    return record;
}

void testHandshakeAndData() {
    tlsServerContext serverContext;
    CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
    tlsClientContext clientContext;
    CHECK(initClient(clientContext, caCertPem));
    CHECK(clientContext.addAlpn("h2"));
    CHECK(clientContext.addAlpn("http/1.1"));

    tlsServerSession server;
    tlsClientSession client;
    CHECK(server.init(serverContext));
    CHECK(client.init(clientContext));
    ftl::vector<u8> clientOut;
    ftl::vector<u8> serverOut;
    server.setOutput(tlsOutput::toBuffer(serverOut));
    client.setOutput(tlsOutput::toBuffer(clientOut));
    CHECK(client.start("localhost"));
    CHECK(!clientOut.empty());
    CHECK(pumpPair(server, client, clientOut, serverOut));
    CHECK(server.isHandshaked());
    CHECK(client.isHandshaked());
    CHECK(server.error() == tlsError::none);
    CHECK(client.error() == tlsError::none);
    CHECK(server.state() == tlsState::handshaked);
    CHECK(client.state() == tlsState::handshaked);
    CHECK(server.selectedAlpn() == "http/1.1");
    CHECK(client.selectedAlpn() == "http/1.1");
    CHECK(static_cast<u16>(server.cipherSuite()) == kSuiteAes128GcmSha256);
    CHECK(static_cast<u16>(client.cipherSuite()) == kSuiteAes128GcmSha256);
    CHECK(server.serverName() == "localhost");

    ftl::vector<u8> wire;
    CHECK(client.write(ftl::net::ByteSpan("hello-server", 12), wire));
    CHECK(!wire.empty());
    feedServer(server, wire);
    CHECK(readServerText(server) == "hello-server");

    CHECK(server.write(ftl::net::ByteSpan("hello-client", 12), wire));
    feedClient(client, wire);
    CHECK(readClientText(client) == "hello-client");

    std::vector<u8> large;
    large.reserve(50000);
    for (usize i = 0; i < 50000; ++i) {
        large.push_back(static_cast<u8>((i * 37u + 11u) & 0xffu));
    }
    CHECK(client.write(ftl::net::ByteSpan(large.data(), large.size()), wire));
    CHECK(wire.size() > large.size() + 16);
    feedServer(server, wire, 7);
    std::vector<u8> received;
    for (;;) {
        char buffer[4096];
        const usize got = server.read(
            reinterpret_cast<u8*>(buffer), sizeof(buffer));
        if (got == 0) {
            break;
        }
        received.insert(received.end(), buffer, buffer + got);
    }
    CHECK(received.size() == large.size());
    CHECK(received == large);

    CHECK(server.write(ftl::net::ByteSpan("bye", 3), wire));
    feedClient(client, wire);
    CHECK(readClientText(client) == "bye");

    CHECK(client.close());
    feedServer(server, clientOut);
    CHECK(server.isClosed());
    CHECK(server.state() == tlsState::closed);
    CHECK(server.error() == tlsError::none);
    CHECK(server.alertReceived());
    CHECK(server.lastAlert() == tlsAlert::closeNotify);
    CHECK(!client.write(ftl::net::ByteSpan("x", 1), wire));
    CHECK(server.close());
    feedClient(client, serverOut);
    CHECK(client.isClosed());
    CHECK(client.state() == tlsState::closed);
}

void testFragmentedTransportAndCallbacks() {
    tlsServerContext serverContext;
    CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
    tlsClientContext clientContext;
    CHECK(initClient(clientContext, caCertPem));
    tlsServerSession server;
    tlsClientSession client;
    CHECK(server.init(serverContext));
    CHECK(client.init(clientContext));
    callbackState state;
    tlsCallbacks callbacks;
    callbacks.onData = &onDataCallback;
    callbacks.onHandshake = &onHandshakeCallback;
    callbacks.onClose = &onCloseCallback;
    callbacks.onError = &onErrorCallback;
    callbacks.context = &state;
    server.setCallbacks(callbacks);
    client.setCallbacks(callbacks);
    ftl::vector<u8> clientOut;
    ftl::vector<u8> serverOut;
    server.setOutput(tlsOutput::toBuffer(serverOut));
    client.setOutput(tlsOutput::toBuffer(clientOut));
    CHECK(client.start("127.0.0.1"));
    CHECK(pumpPair(server, client, clientOut, serverOut, 1));
    CHECK(state.handshakes == 2);
    ftl::vector<u8> wire;
    CHECK(client.write(ftl::net::ByteSpan("frag-data", 9), wire));
    feedServer(server, wire, 1);
    CHECK(state.data == "frag-data");
    CHECK(readServerText(server) == "frag-data");
    CHECK(client.close());
    feedServer(server, clientOut, 1);
    CHECK(state.closes >= 1);
}

void testBadCertificates() {
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, rogueServerCertPem, rogueServerKeyPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(!pumpPair(server, client, clientOut, serverOut));
        CHECK(client.error() == tlsError::badCertificate);
        CHECK(client.state() == tlsState::failed);
        CHECK(server.error() == tlsError::alertReceived);
        CHECK(server.lastAlert() == tlsAlert::badCertificate);
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, expiredCertPem, expiredKeyPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(!pumpPair(server, client, clientOut, serverOut));
        CHECK(client.error() == tlsError::certificateExpired);
        CHECK(server.error() == tlsError::alertReceived);
        CHECK(server.lastAlert() == tlsAlert::certificateExpired);
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("wrong.example"));
        CHECK(!pumpPair(server, client, clientOut, serverOut));
        CHECK(client.error() == tlsError::badHostname);
        CHECK(server.error() == tlsError::alertReceived);
        CHECK(server.lastAlert() == tlsAlert::badCertificate);
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem, false));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(pumpPair(server, client, clientOut, serverOut));
        CHECK(client.isHandshaked());
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        tlsClientContext clientContext;
        CHECK(clientContext.setVerifyPeer(true));
        u8 der[2048];
        usize derLength = 0;
        CHECK(x509::loadCertificatePem(serverCertPem,
                                       ftl::cstr::Len(serverCertPem), der,
                                       sizeof(der), &derLength));
        x509::x509Certificate certificate;
        CHECK(certificate.parseDer(der, derLength));
        CHECK(clientContext.addTrustedPublicKey(certificate.publicKey));
        CHECK(clientContext.isValid());
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(pumpPair(server, client, clientOut, serverOut));
    }
}

void testCertificateConstraints() {
    auto expectBad = [](const char* leafPem, const char* issuerPem,
                        const char* leafKeyPem, const char* anchorPem,
                        const char* host) {
        tlsServerContext serverContext;
        CHECK(serverContext.setCertificatePem(leafPem));
        if (issuerPem != nullptr) {
            CHECK(serverContext.addCertificatePem(issuerPem));
        }
        CHECK(serverContext.setPrivateKeyPem(leafKeyPem));
        CHECK(serverContext.isValid());
        tlsClientContext clientContext;
        CHECK(clientContext.setCaPem(anchorPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start(host));
        CHECK(!pumpPair(server, client, clientOut, serverOut));
        CHECK(client.error() == tlsError::badCertificate);
        CHECK(client.state() == tlsState::failed);
        CHECK(server.error() == tlsError::alertReceived);
        CHECK(server.lastAlert() == tlsAlert::badCertificate);
    };
    // Trusted end-entity (CA:FALSE) certificate signs another leaf.
    expectBad(evilCertPem, serverCertPem, evilKeyPem, caCertPem,
              "evil.local");
    // CA:FALSE with keyCertSign still cannot act as an issuer.
    expectBad(evilFalseCertPem, caFalseSignCertPem, evilKeyPem,
              caFalseSignCertPem, "evil.local");
    // CA:TRUE but KeyUsage lacks keyCertSign.
    expectBad(leafNoCertSignPem, caNoCertSignPem, leafNoCertSignKeyPem,
              caNoCertSignPem, "localhost");
    // pathLenConstraint=0 at root forbids an intermediate CA.
    expectBad(leafPathPem, interPathPem, leafPathKeyPem, rootPathPem,
              "localhost");

    // A self-signed leaf pinned as an exact trust anchor still works.
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, selfSignedCertPem, serverKeyPem));
        tlsClientContext clientContext;
        CHECK(clientContext.setCaPem(selfSignedCertPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(pumpPair(server, client, clientOut, serverOut));
        CHECK(server.isHandshaked());
        CHECK(client.isHandshaked());
    }
}

void testExtendedKeyUsage() {
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverEkuClientCertPem,
                         serverEkuClientKeyPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(!pumpPair(server, client, clientOut, serverOut));
        CHECK(client.error() == tlsError::badCertificate);
        CHECK(server.error() == tlsError::alertReceived);
        CHECK(server.lastAlert() == tlsAlert::badCertificate);
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverEkuAnyCertPem,
                         serverEkuAnyKeyPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(pumpPair(server, client, clientOut, serverOut));
        CHECK(server.isHandshaked());
        CHECK(client.isHandshaked());
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        CHECK(serverContext.setVerifyClient(true));
        CHECK(serverContext.setClientCaPem(caCertPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        CHECK(clientContext.setClientCertificatePem(clientEkuServerCertPem,
                                                    clientEkuServerKeyPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(!pumpPair(server, client, clientOut, serverOut));
        CHECK(server.error() == tlsError::badCertificate);
        CHECK(client.error() == tlsError::alertReceived);
        CHECK(client.lastAlert() == tlsAlert::badCertificate);
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        CHECK(serverContext.setVerifyClient(true));
        CHECK(serverContext.setClientCaPem(caCertPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        CHECK(clientContext.setClientCertificatePem(serverEkuAnyCertPem,
                                                    serverEkuAnyKeyPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(pumpPair(server, client, clientOut, serverOut));
        CHECK(server.isHandshaked());
        CHECK(client.isHandshaked());
    }
}

void testChainEkuConstraints() {
    auto expectServerChain = [](const char* leafPem, const char* interPem,
                                const char* rootPem, bool expectOk) {
        tlsServerContext serverContext;
        CHECK(serverContext.setCertificatePem(leafPem));
        if (interPem != nullptr) {
            CHECK(serverContext.addCertificatePem(interPem));
        }
        CHECK(serverContext.setPrivateKeyPem(ekuServerLeafKeyPem));
        CHECK(serverContext.isValid());
        tlsClientContext clientContext;
        CHECK(clientContext.setCaPem(rootPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        const bool ok =
            pumpPair(server, client, clientOut, serverOut);
        CHECK(ok == expectOk);
        if (expectOk) {
            CHECK(server.isHandshaked());
            CHECK(client.isHandshaked());
        } else {
            CHECK(client.error() == tlsError::badCertificate);
            CHECK(server.error() == tlsError::alertReceived);
            CHECK(server.lastAlert() == tlsAlert::badCertificate);
        }
    };
    expectServerChain(ekuServerLeafClientPem, ekuInterClientPem,
                      ekuRootPem, false);
    expectServerChain(ekuServerLeafServerPem, ekuInterServerPem,
                      ekuRootPem, true);
    expectServerChain(ekuServerLeafAnyPem, ekuInterAnyPem, ekuRootPem,
                      true);
    expectServerChain(ekuServerLeafNonePem, ekuInterNonePem, ekuRootPem,
                      true);
    expectServerChain(ekuServerLeafRootClientPem, nullptr,
                      ekuRootClientOnlyPem, false);

    auto expectClientChain = [](const char* leafPem, const char* interPem,
                                const char* rootPem, bool expectOk) {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        CHECK(serverContext.setVerifyClient(true));
        CHECK(serverContext.setClientCaPem(rootPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        std::string chainPem = leafPem;
        if (interPem != nullptr) {
            chainPem += interPem;
        }
        CHECK(clientContext.setClientCertificatePem(
            chainPem.c_str(), chainPem.size(), ekuClientLeafKeyPem,
            ftl::cstr::Len(ekuClientLeafKeyPem)));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        const bool ok =
            pumpPair(server, client, clientOut, serverOut);
        CHECK(ok == expectOk);
        if (expectOk) {
            CHECK(server.isHandshaked());
            CHECK(client.isHandshaked());
        } else {
            CHECK(server.error() == tlsError::badCertificate);
            CHECK(client.error() == tlsError::alertReceived);
            CHECK(client.lastAlert() == tlsAlert::badCertificate);
        }
    };
    expectClientChain(ekuClientLeafServerPem, ekuInterServerPem,
                      ekuRootPem, false);
    expectClientChain(ekuClientLeafClientPem, ekuInterClientPem,
                      ekuRootPem, true);
    expectClientChain(ekuClientLeafAnyPem, ekuInterAnyPem, ekuRootPem,
                      true);
    expectClientChain(ekuClientLeafNonePem, ekuInterNonePem, ekuRootPem,
                      true);
    expectClientChain(ekuClientLeafRootClientPem, nullptr,
                      ekuRootClientOnlyPem, true);
}

void testAlpnAndMtls() {
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        CHECK(clientContext.setAlpn("h2"));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(!pumpPair(server, client, clientOut, serverOut));
        CHECK(server.error() == tlsError::noApplicationProtocol);
        CHECK(client.error() == tlsError::alertReceived);
        CHECK(client.lastAlert() == tlsAlert::noApplicationProtocol);
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        CHECK(serverContext.setVerifyClient(true));
        CHECK(serverContext.setClientCaPem(caCertPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        CHECK(clientContext.setClientCertificatePem(clientCertPem,
                                                    clientKeyPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(pumpPair(server, client, clientOut, serverOut));
        ftl::vector<u8> wire;
        CHECK(client.write(ftl::net::ByteSpan("mtls", 4), wire));
        feedServer(server, wire);
        CHECK(readServerText(server) == "mtls");
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        CHECK(serverContext.setVerifyClient(true));
        CHECK(serverContext.setClientCaPem(caCertPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(!pumpPair(server, client, clientOut, serverOut));
        CHECK(server.error() == tlsError::certificateRequired);
        CHECK(client.error() == tlsError::alertReceived);
        CHECK(client.lastAlert() == tlsAlert::certificateRequired);
    }
}

void testMalformedAndAlerts() {
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        const std::vector<u8> hello =
            buildClientHello(0x1302u, true, kTls13Version);
        tlsServerSession server;
        CHECK(server.init(serverContext));
        ftl::vector<u8> out;
        server.setOutput(tlsOutput::toBuffer(out));
        (void)server.feed(ftl::net::ByteSpan(hello.data(), hello.size()));
        CHECK(server.error() == tlsError::badCipher);
        CHECK(server.state() == tlsState::failed);
        CHECK(out.size() == 7u);
        CHECK(out[0] == kContentAlert && out[5] == 2u &&
              out[6] == static_cast<u8>(tlsAlert::handshakeFailure));
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        const std::vector<u8> hello =
            buildClientHello(kSuiteAes128GcmSha256, true, kLegacyVersion);
        tlsServerSession server;
        CHECK(server.init(serverContext));
        ftl::vector<u8> out;
        server.setOutput(tlsOutput::toBuffer(out));
        (void)server.feed(ftl::net::ByteSpan(hello.data(), hello.size()));
        CHECK(server.error() == tlsError::badVersion);
        CHECK(out.size() == 7u);
        CHECK(out[0] == kContentAlert && out[5] == 2u &&
              out[6] == static_cast<u8>(tlsAlert::protocolVersion));
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        tlsServerSession server;
        CHECK(server.init(serverContext));
        ftl::vector<u8> out;
        server.setOutput(tlsOutput::toBuffer(out));
        const u8 oversized[5] = {23u, 3u, 3u, 0xffu, 0xffu};
        (void)server.feed(ftl::net::ByteSpan(oversized, sizeof(oversized)));
        CHECK(server.error() == tlsError::recordOverflow);
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(pumpPair(server, client, clientOut, serverOut));
        ftl::vector<u8> wire;
        CHECK(client.write(ftl::net::ByteSpan("tamper", 6), wire));
        CHECK(!wire.empty());
        wire[wire.size() - 1u] =
            static_cast<u8>(wire[wire.size() - 1u] ^ 0x40u);
        feedServer(server, wire);
        CHECK(server.error() == tlsError::badRecordMac);
        CHECK(server.state() == tlsState::failed);
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(pumpPair(server, client, clientOut, serverOut));
        CHECK(client.write(ftl::net::ByteSpan("x", 1), clientOut));
        feedServer(server, clientOut);
        CHECK(server.error() == tlsError::none);
        CHECK(readServerText(server) == "x");
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(pumpPair(server, client, clientOut, serverOut));
        const u8 plaintextClose[7] = {21u, 3u, 3u, 0u, 2u, 1u, 0u};
        (void)server.feed(
            ftl::net::ByteSpan(plaintextClose, sizeof(plaintextClose)));
        CHECK(server.state() == tlsState::failed);
        CHECK(server.error() == tlsError::unexpectedMessage ||
              server.error() == tlsError::badRecordMac);
        CHECK(!server.isClosed());
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(pumpPair(server, client, clientOut, serverOut));
        const u8 plaintextClose[7] = {21u, 3u, 3u, 0u, 2u, 1u, 0u};
        (void)client.feed(
            ftl::net::ByteSpan(plaintextClose, sizeof(plaintextClose)));
        CHECK(client.state() == tlsState::failed);
        CHECK(client.error() == tlsError::unexpectedMessage ||
              client.error() == tlsError::badRecordMac);
        CHECK(!client.isClosed());
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        callbackState state;
        tlsCallbacks callbacks;
        callbacks.onData = &onDataCallback;
        callbacks.context = &state;
        server.setCallbacks(callbacks);
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(pumpPair(server, client, clientOut, serverOut));
        ftl::vector<u8> records;
        tlsOutput sink = tlsOutput::toBuffer(records);
        const u8 closeAlert[2] = {1u, 0u};
        const u8 afterData[4] = {'e', 'v', 'i', 'l'};
        CHECK(client.testSealRecord(kContentAlert,
                                    ftl::net::ByteSpan(closeAlert, 2), sink));
        CHECK(client.testSealRecord(
            kContentApplicationData, ftl::net::ByteSpan(afterData, 4), sink));
        CHECK(!records.empty());
        feedServer(server, records);
        CHECK(server.state() == tlsState::failed);
        CHECK(server.error() == tlsError::unexpectedMessage);
        CHECK(!server.isClosed());
        CHECK(server.available() == 0);
        CHECK(state.data.empty());
    }
    {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        tlsServerSession server;
        tlsClientSession client;
        CHECK(server.init(serverContext));
        CHECK(client.init(clientContext));
        callbackState state;
        tlsCallbacks callbacks;
        callbacks.onData = &onDataCallback;
        callbacks.context = &state;
        client.setCallbacks(callbacks);
        ftl::vector<u8> clientOut;
        ftl::vector<u8> serverOut;
        server.setOutput(tlsOutput::toBuffer(serverOut));
        client.setOutput(tlsOutput::toBuffer(clientOut));
        CHECK(client.start("localhost"));
        CHECK(pumpPair(server, client, clientOut, serverOut));
        ftl::vector<u8> records;
        tlsOutput sink = tlsOutput::toBuffer(records);
        const u8 closeAlert[2] = {1u, 0u};
        const u8 afterData[4] = {'e', 'v', 'i', 'l'};
        CHECK(server.testSealRecord(kContentAlert,
                                    ftl::net::ByteSpan(closeAlert, 2), sink));
        CHECK(server.testSealRecord(
            kContentApplicationData, ftl::net::ByteSpan(afterData, 4), sink));
        CHECK(!records.empty());
        feedClient(client, records);
        CHECK(client.state() == tlsState::failed);
        CHECK(client.error() == tlsError::unexpectedMessage);
        CHECK(!client.isClosed());
        CHECK(client.available() == 0);
        CHECK(state.data.empty());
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

struct echoServerResult {
    bool accepted = false;
    bool handshaked = false;
    bool gotPing = false;
    bool wrotePong = false;
    tlsError error = tlsError::none;
};

void echoServerThread(ftl::net::TcpListener* listener,
                      const tlsServerContext* context,
                      echoServerResult* result) {
    ftl::net::TcpStream conn;
    if (!listener->Accept(nullptr, &conn, 8000).Ok()) {
        return;
    }
    result->accepted = true;
    (void)conn.SetNoDelay(true);
    streamSink sink;
    sink.stream = &conn;
    tlsServerSession session;
    if (!session.init(*context)) {
        result->error = session.error();
        return;
    }
    session.setOutput(tlsOutput::toCallback(&streamSinkWrite, &sink));
    u8 buffer[8192];
    for (int i = 0; i < 20 && !session.isHandshaked(); ++i) {
        if (session.state() == tlsState::failed) {
            break;
        }
        const auto received = conn.RecvSome(buffer, sizeof(buffer), 2000);
        if (!received.Ok() || received.Bytes == 0) {
            break;
        }
        (void)session.feed(ftl::net::ByteSpan(buffer, received.Bytes));
    }
    result->handshaked = session.isHandshaked();
    result->error = session.error();
    if (!session.isHandshaked()) {
        return;
    }
    std::string receivedText;
    for (int i = 0; i < 20; ++i) {
        const usize got = session.read(reinterpret_cast<u8*>(buffer), sizeof(buffer));
        if (got != 0) {
            receivedText.append(reinterpret_cast<const char*>(buffer), got);
            if (receivedText.find('\n') != std::string::npos) {
                break;
            }
            continue;
        }
        const auto received = conn.RecvSome(buffer, sizeof(buffer), 2000);
        if (!received.Ok() || received.Bytes == 0) {
            break;
        }
        (void)session.feed(ftl::net::ByteSpan(buffer, received.Bytes));
    }
    result->gotPing = receivedText.find("ping") != std::string::npos;
    if (result->gotPing) {
        const char reply[] = "pong\n";
        ftl::vector<u8> encrypted;
        if (session.write(ftl::net::ByteSpan(reply, 5), encrypted) &&
            conn.SendAll(encrypted.data(), encrypted.size(), 3000).Ok()) {
            result->wrotePong = true;
        }
        (void)session.close();
        sleepMs(30);
    }
    (void)conn.Close();
}

std::string runShellCommand(const std::string& command, int* exitStatus) {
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

void testContextFormatsAndOverloads() {
    const std::string chainPem = std::string(serverCertPem) + caCertPem;
    tlsServerContext chainContext;
    CHECK(chainContext.setCertificatePem(chainPem.data(), chainPem.size()));
    CHECK(chainContext.setPrivateKeyPem(serverKeyPem));
    CHECK(chainContext.certificateChain().size() == 2u);
    CHECK(chainContext.isValid());
    tlsClientContext clientContext;
    CHECK(initClient(clientContext, caCertPem));
    tlsServerSession server;
    tlsClientSession client;
    CHECK(server.init(chainContext));
    ftl::vector<u8> clientOut;
    ftl::vector<u8> serverOut;
    server.setOutput(tlsOutput::toBuffer(serverOut));
    CHECK(client.start(clientContext, "localhost",
                       tlsOutput::toBuffer(clientOut)));
    CHECK(client.isHandshaked() == false);
    CHECK(pumpPair(server, client, clientOut, serverOut));
    CHECK(server.isHandshaked());
    CHECK(client.isHandshaked());

    u8 der[2048];
    usize derLength = 0;
    CHECK(x509::loadCertificatePem(serverCertPem, ftl::cstr::Len(serverCertPem),
                                   der, sizeof(der), &derLength));
    tlsServerContext derContext;
    CHECK(derContext.setCertificateDer(der, derLength));
    CHECK(derContext.setPrivateKeyPem(serverKeyPem));
    CHECK(derContext.isValid());
    tlsServerSession derServer;
    tlsClientSession derClient;
    CHECK(derServer.init(derContext));
    CHECK(derClient.init(clientContext));
    ftl::vector<u8> derClientOut;
    ftl::vector<u8> derServerOut;
    derServer.setOutput(tlsOutput::toBuffer(derServerOut));
    derClient.setOutput(tlsOutput::toBuffer(derClientOut));
    CHECK(derClient.start("localhost"));
    CHECK(pumpPair(derServer, derClient, derClientOut, derServerOut));
    CHECK(derServer.isHandshaked());
    CHECK(derClient.isHandshaked());
    CHECK(clientContext.setSni(false));
    CHECK(!clientContext.sni());

    tlsClientContext noSniContext;
    CHECK(initClient(noSniContext, caCertPem));
    CHECK(noSniContext.setSni(false));
    tlsServerSession noSniServer;
    tlsClientSession noSniClient;
    CHECK(noSniServer.init(chainContext));
    CHECK(noSniClient.init(noSniContext));
    ftl::vector<u8> noSniClientOut;
    ftl::vector<u8> noSniServerOut;
    noSniServer.setOutput(tlsOutput::toBuffer(noSniServerOut));
    noSniClient.setOutput(tlsOutput::toBuffer(noSniClientOut));
    CHECK(noSniClient.start("localhost"));
    CHECK(pumpPair(noSniServer, noSniClient, noSniClientOut, noSniServerOut));
    CHECK(noSniServer.serverName().empty());
}

void testOpenSslInterop() {
    if (std::system("command -v openssl >/dev/null 2>&1") != 0) {
        std::fprintf(stderr, "TlsTest: openssl not found, interop skipped\n");
        return;
    }
    const std::string dir =
        "/tmp/ftl_tls_interop_" + std::to_string(static_cast<long>(getpid()));
    (void)::mkdir(dir.c_str(), 0700);
    const std::string caPath = dir + "/ca.pem";
    const std::string certPath = dir + "/server.pem";
    const std::string keyPath = dir + "/server.key";
    CHECK(writeFile(caPath, caCertPem));
    CHECK(writeFile(certPath, serverCertPem));
    CHECK(writeFile(keyPath, serverKeyPem));

    for (int mode = 0; mode < 2; ++mode) {
        tlsServerContext serverContext;
        CHECK(initServer(serverContext, serverCertPem, serverKeyPem));
        ftl::net::TcpListener listener;
        CHECK(listener.OpenIpv4().Ok());
        CHECK(listener.SetReuseAddress(true).Ok());
        CHECK(listener.Bind(ftl::net::Address::LoopbackIpv4(0)).Ok());
        CHECK(listener.Listen(16).Ok());
        u16 port = 0;
        CHECK(listener.LocalPort(&port).Ok());
        echoServerResult result;
        std::thread serverThread(echoServerThread, &listener,
                                 &serverContext, &result);
        std::string command =
            "(printf 'ping\\n'; sleep 1) | timeout 8 openssl s_client -tls1_3 -connect "
            "127.0.0.1:" +
            std::to_string(static_cast<unsigned>(port)) + " -CAfile " +
            caPath + " -alpn http/1.1 ";
        if (mode == 1) {
            command += "-ciphersuites TLS_CHACHA20_POLY1305_SHA256 ";
        }
        command += "2>&1";
        int exitStatus = -1;
        const std::string output = runShellCommand(command, &exitStatus);
        serverThread.join();
        CHECK(result.accepted);
        CHECK(result.handshaked);
        CHECK(result.gotPing);
        CHECK(result.wrotePong);
        CHECK(contains(output, "pong"));
        CHECK(contains(output, "Verify return code: 0 (ok)"));
        CHECK(contains(output, "ALPN protocol: http/1.1"));
        CHECK(contains(output, "TLSv1.3"));
        if (mode == 1) {
            CHECK(contains(output, "TLS_CHACHA20_POLY1305_SHA256"));
        } else {
            CHECK(contains(output, "TLS_AES_128_GCM_SHA256"));
        }
        if (exitStatus != 0) {
            std::fprintf(stderr, "s_client output (%d):\n%s\n", exitStatus,
                         output.c_str());
        }
    }

    for (int mode = 0; mode < 2; ++mode) {
        u16 port = 0;
        {
            ftl::net::TcpListener probe;
            if (probe.OpenIpv4().Ok() &&
                probe.Bind(ftl::net::Address::LoopbackIpv4(0)).Ok() &&
                probe.Listen(1).Ok()) {
                (void)probe.LocalPort(&port);
            }
            (void)probe.Close();
        }
        CHECK(port != 0);
        const pid_t child = ::fork();
        CHECK(child >= 0);
        if (child == 0) {
            const int devnull = ::open("/dev/null", O_WRONLY);
            if (devnull >= 0) {
                (void)::dup2(devnull, 1);
                (void)::dup2(devnull, 2);
                (void)::close(devnull);
            }
            const std::string portText =
                std::to_string(static_cast<unsigned>(port));
            if (mode == 0) {
                ::execlp("openssl", "openssl", "s_server", "-tls1_3",
                         "-accept", portText.c_str(), "-cert", certPath.c_str(),
                         "-key", keyPath.c_str(), "-alpn", "http/1.1", "-www",
                         "-naccept", "1", static_cast<char*>(nullptr));
            } else {
                ::execlp("openssl", "openssl", "s_server", "-tls1_3",
                         "-accept", portText.c_str(), "-cert", certPath.c_str(),
                         "-key", keyPath.c_str(), "-alpn", "http/1.1",
                         "-ciphersuites", "TLS_CHACHA20_POLY1305_SHA256",
                         "-www", "-naccept", "1",
                         static_cast<char*>(nullptr));
            }
            _exit(127);
        }
        sleepMs(300);
        tlsClientContext clientContext;
        CHECK(initClient(clientContext, caCertPem));
        CHECK(clientContext.addAlpn("http/1.1"));
        tlsClientStream stream;
        bool connected = false;
        for (int attempt = 0; attempt < 30; ++attempt) {
            if (stream.connect("localhost", port, clientContext, 1500)) {
                connected = true;
                break;
            }
            sleepMs(100);
        }
        CHECK(connected);
        if (connected) {
            CHECK(stream.handshakeComplete());
            CHECK(stream.session().selectedAlpn() == "http/1.1");
            if (mode == 1) {
                CHECK(static_cast<u16>(stream.session().cipherSuite()) ==
                      kSuiteChacha20Poly1305Sha256);
            } else {
                CHECK(static_cast<u16>(stream.session().cipherSuite()) ==
                      kSuiteAes128GcmSha256);
            }
            const char request[] = "GET / HTTP/1.0\r\nHost: localhost\r\n\r\n";
            CHECK(stream.write(request, sizeof(request) - 1u, 3000) ==
                  static_cast<i32>(sizeof(request) - 1u));
            std::string response;
            char buffer[4096];
            for (int i = 0; i < 8 && response.size() < 64u; ++i) {
                const i32 got = stream.read(buffer, sizeof(buffer), 2000);
                if (got <= 0) {
                    break;
                }
                response.append(buffer, static_cast<std::size_t>(got));
            }
            CHECK(contains(response, "HTTP/1.0 200 ok"));
            (void)stream.close();
        }
        int status = 0;
        bool reaped = false;
        for (int i = 0; i < 30; ++i) {
            const pid_t waited = ::waitpid(child, &status, WNOHANG);
            if (waited == child || waited < 0) {
                reaped = true;
                break;
            }
            sleepMs(50);
        }
        if (!reaped) {
            (void)::kill(child, SIGKILL);
            (void)::waitpid(child, &status, 0);
        }
    }

    (void)::unlink(caPath.c_str());
    (void)::unlink(certPath.c_str());
    (void)::unlink(keyPath.c_str());
    (void)::rmdir(dir.c_str());
}

} // namespace

int main() {
    testHandshakeAndData();
    testFragmentedTransportAndCallbacks();
    testBadCertificates();
    testCertificateConstraints();
    testExtendedKeyUsage();
    testChainEkuConstraints();
    testAlpnAndMtls();
    testMalformedAndAlerts();
    testContextFormatsAndOverloads();
    testOpenSslInterop();
    std::printf("TlsTest: checks=%d failures=%d\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
