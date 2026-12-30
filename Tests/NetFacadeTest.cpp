#include "core/net_facade.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#if !defined(_WIN32)
#  include <unistd.h>
#endif

namespace {

int gFailures = 0;

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            std::fprintf(stderr, "NetFacadeTest FAIL %s:%d: %s\n", __FILE__,   \
                         __LINE__, #condition);                                 \
            ++gFailures;                                                        \
        }                                                                       \
    } while (false)

void testTcp() {
    using namespace ftl::net;
    server back;
    back.set.ip("127.0.0.1");
    back.set.port(0);
    back.set.protocol(protocol::tcp);
    back.set.workers(2);
    back.set.backlog(128);
    CHECK(back.start() == status::ok);
    CHECK(back.isRunning());
    CHECK(back.boundPort() != 0u);
    CHECK(back.activeWorkers() == 2u);

    ftl::net::connect target;
    target.set.ip("127.0.0.1");
    target.set.port(back.boundPort());
    target.set.protocol(protocol::tcp);
    target.set.timeout(2000);
    CHECK(target.valid());

    server front;
    packet<ftl::int16_t> request;
    request = static_cast<ftl::int16_t>(123);
    request.type = 7;
    request.flags = 3;
    CHECK(front.send(target, request) == status::ok);
    CHECK(front.open(target) == status::ok);
    packet<ftl::int16_t> pending;
    CHECK(!front.check(target, pending));

    packet<ftl::int16_t> incoming;
    ftl::net::connect from;
    CHECK(back.wait(incoming, &from, 3000) == status::ok);
    CHECK(incoming.value == 123);
    CHECK(incoming.type == 7u);
    CHECK(incoming.flags == 3u);
    CHECK(from.valid());
    CHECK(from.sessionId() != 0u);

    packet<ftl::int16_t> reply;
    reply = static_cast<ftl::int16_t>(-9);
    CHECK(back.send(from, reply) == status::ok);
    packet<ftl::int16_t> answer;
    CHECK(front.wait(target, answer, 3000) == status::ok);
    CHECK(answer.value == -9);
    packet<ftl::int16_t> extra;
    CHECK(!front.check(target, extra));

    CHECK(back.peerCount() >= 1u);
    ftl::net::connect peer;
    CHECK(back.peer(0, &peer));
    CHECK(peer.valid());
    packet<ftl::int16_t> peerReply;
    peerReply = static_cast<ftl::int16_t>(77);
    CHECK(back.send(peer, peerReply) == status::ok);
    packet<ftl::int16_t> peerAnswer;
    bool peerChecked = false;
    packet<ftl::int16_t> peerCheck;
    for (int i = 0; i < 200; ++i) {
        if (front.check(target, peerCheck)) {
            peerChecked = true;
            peerAnswer = peerCheck;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(peerChecked);
    CHECK(peerAnswer.value == 77);

    packet<ftl::int16_t> sessionReply;
    sessionReply = static_cast<ftl::int16_t>(78);
    ftl::net::connect sessionOnly;
    sessionOnly.set.protocol(protocol::tcp);
    sessionOnly.set.session(peer.sessionId());
    CHECK(sessionOnly.valid());
    CHECK(back.send(sessionOnly, sessionReply) == status::ok);
    packet<ftl::int16_t> sessionAnswer;
    CHECK(front.wait(target, sessionAnswer, 3000) == status::ok);
    CHECK(sessionAnswer.value == 78);

    for (int i = 0; i < 3; ++i) {
        packet<ftl::int16_t> item;
        item = static_cast<ftl::int16_t>(i + 10);
        CHECK(front.send(target, item) == status::ok);
    }
    for (int i = 0; i < 3; ++i) {
        packet<ftl::int16_t> received;
        CHECK(back.wait(received, &from, 3000) == status::ok);
        CHECK(received.value == static_cast<ftl::int16_t>(i + 10));
    }

    packet<ftl::string> large;
    large.value = ftl::string();
    for (int i = 0; i < 10000; ++i) {
        CHECK(large.value.push_back(static_cast<char>('a' + (i % 26))));
    }
    CHECK(front.send(target, large) == status::ok);
    packet<ftl::string> receivedString;
    CHECK(back.wait(receivedString, &from, 3000) == status::ok);
    CHECK(receivedString.value.size() == large.value.size());
    CHECK(receivedString.value.size() == 10000u);
    for (usize i = 0u; i < large.value.size(); ++i) {
        if (receivedString.value.data()[i] != large.value.data()[i]) {
            CHECK(false);
            break;
        }
    }

    uint8_t key[32];
    uint8_t wrongKey[32];
    uint8_t nonce[12];
    for (int i = 0; i < 32; ++i) {
        key[i] = static_cast<uint8_t>(i * 3 + 1);
        wrongKey[i] = static_cast<uint8_t>(i * 5 + 7);
    }
    for (int i = 0; i < 12; ++i) {
        nonce[i] = static_cast<uint8_t>(i * 2 + 5);
    }
    packet<ftl::int16_t> aeadRequest;
    aeadRequest = static_cast<ftl::int16_t>(111);
    aeadRequest.crypto.enc(cryptoAlgorithm::aes256Gcm, key, sizeof(key), nonce,
                           sizeof(nonce));
    CHECK(front.send(target, aeadRequest) == status::ok);
    packet<ftl::int16_t> aeadIncoming;
    aeadIncoming.crypto.key(key, sizeof(key));
    CHECK(back.wait(aeadIncoming, &from, 3000) == status::ok);
    CHECK(aeadIncoming.value == 111);

    packet<ftl::int16_t> chachaRequest;
    chachaRequest = static_cast<ftl::int16_t>(222);
    chachaRequest.crypto.enc(cryptoAlgorithm::chacha20Poly1305, key,
                             sizeof(key), nonce, sizeof(nonce));
    CHECK(front.send(target, chachaRequest) == status::ok);
    packet<ftl::int16_t> chachaIncoming;
    chachaIncoming.crypto.key(key, sizeof(key));
    CHECK(back.wait(chachaIncoming, &from, 3000) == status::ok);
    CHECK(chachaIncoming.value == 222);

    packet<ftl::int16_t> badIncoming;
    badIncoming.crypto.key(wrongKey, sizeof(wrongKey));
    packet<ftl::int16_t> badRequest;
    badRequest = static_cast<ftl::int16_t>(333);
    badRequest.crypto.enc(cryptoAlgorithm::aes256Gcm, key, sizeof(key), nonce,
                          sizeof(nonce));
    CHECK(front.send(target, badRequest) == status::ok);
    CHECK(back.wait(badIncoming, &from, 3000) == status::cryptoError);

    packet<ftl::int16_t> badChaChaIncoming;
    badChaChaIncoming.crypto.key(wrongKey, sizeof(wrongKey));
    packet<ftl::int16_t> badChaChaRequest;
    badChaChaRequest = static_cast<ftl::int16_t>(334);
    badChaChaRequest.crypto.enc(cryptoAlgorithm::chacha20Poly1305, key,
                                sizeof(key), nonce, sizeof(nonce));
    CHECK(front.send(target, badChaChaRequest) == status::ok);
    CHECK(back.wait(badChaChaIncoming, &from, 3000) == status::cryptoError);

    packet<ftl::int16_t> randomNonceRequest;
    randomNonceRequest = static_cast<ftl::int16_t>(335);
    randomNonceRequest.crypto.enc(cryptoAlgorithm::chacha20Poly1305);
    randomNonceRequest.crypto.key = key;
    randomNonceRequest.crypto.keySize = sizeof(key);
    CHECK(front.send(target, randomNonceRequest) == status::ok);
    packet<ftl::int16_t> randomNonceIncoming;
    randomNonceIncoming.crypto.enc(cryptoAlgorithm::chacha20Poly1305, key,
                                   sizeof(key));
    CHECK(back.wait(randomNonceIncoming, &from, 3000) == status::ok);
    CHECK(randomNonceIncoming.value == 335);

    const cryptoAlgorithm hashAlgorithms[3] = {
        cryptoAlgorithm::sha256,
        cryptoAlgorithm::sha512,
        cryptoAlgorithm::blake3,
    };
    for (int index = 0; index < 3; ++index) {
        packet<ftl::int16_t> hashRequest;
        hashRequest = static_cast<ftl::int16_t>(444 + index);
        hashRequest.crypto.enc(hashAlgorithms[static_cast<usize>(index)]);
        CHECK(front.send(target, hashRequest) == status::ok);
        packet<ftl::int16_t> hashIncoming;
        CHECK(back.wait(hashIncoming, &from, 3000) == status::ok);
        CHECK(hashIncoming.value == static_cast<ftl::int16_t>(444 + index));
    }

    CHECK(back.stop() == status::ok);
    CHECK(front.stop() == status::ok);
    CHECK(!back.isRunning());
    CHECK(back.boundPort() == 0u);
    CHECK(back.activeWorkers() == 0u);
    CHECK(back.stop() == status::ok);
    CHECK(back.start() == status::ok);
    CHECK(back.boundPort() != 0u);
    ftl::net::connect restartTarget;
    restartTarget.set.ip("127.0.0.1");
    restartTarget.set.port(back.boundPort());
    restartTarget.set.protocol(protocol::tcp);
    CHECK(restartTarget.valid());
    packet<ftl::int16_t> restartRequest;
    restartRequest = static_cast<ftl::int16_t>(555);
    CHECK(front.send(restartTarget, restartRequest) == status::ok);
    packet<ftl::int16_t> restartIncoming;
    CHECK(back.wait(restartIncoming, &from, 3000) == status::ok);
    CHECK(restartIncoming.value == 555);
    CHECK(back.stop() == status::ok);
}

void testUdp() {
    using namespace ftl::net;
    server serverEndpoint;
    serverEndpoint.set.ip("127.0.0.1");
    serverEndpoint.set.port(0);
    serverEndpoint.set.protocol(protocol::udp);
    serverEndpoint.set.workers(1);
    CHECK(serverEndpoint.start() == status::ok);
    CHECK(serverEndpoint.boundPort() != 0u);

    ftl::net::connect target;
    target.set.ip("127.0.0.1");
    target.set.port(serverEndpoint.boundPort());
    target.set.protocol(protocol::udp);
    CHECK(target.valid());

    server client;
    client.set.protocol(protocol::udp);
    packet<ftl::string> outgoing;
    outgoing.value = "udp-payload";
    CHECK(client.send(target, outgoing) == status::ok);

    packet<ftl::string> incoming;
    ftl::net::connect from;
    CHECK(serverEndpoint.wait(incoming, &from, 3000) == status::ok);
    CHECK(incoming.value == "udp-payload");
    CHECK(from.protoValue() == protocol::udp);
    CHECK(from.portValue() != 0u);

    packet<ftl::string> pending;
    CHECK(!client.check(target, pending));

    packet<ftl::string> reply;
    reply.value = "udp-reply";
    CHECK(serverEndpoint.send(from, reply) == status::ok);
    packet<ftl::string> answer;
    bool udpChecked = false;
    for (int i = 0; i < 200; ++i) {
        if (client.check(target, answer)) {
            udpChecked = true;
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    CHECK(udpChecked);
    CHECK(answer.value == "udp-reply");
    CHECK(serverEndpoint.stop() == status::ok);
    CHECK(client.stop() == status::ok);
}

void testMultipleClients() {
    using namespace ftl::net;
    server srv;
    srv.set.ip("127.0.0.1");
    srv.set.port(0);
    srv.set.protocol(protocol::tcp);
    srv.set.workers(3);
    CHECK(srv.start() == status::ok);
    CHECK(srv.activeWorkers() == 3u);

    ftl::net::connect target;
    target.set.ip("127.0.0.1");
    target.set.port(srv.boundPort());
    target.set.protocol(protocol::tcp);

    server clients[3];
    for (int i = 0; i < 3; ++i) {
        packet<ftl::int16_t> request;
        request = static_cast<ftl::int16_t>(1000 + i);
        CHECK(clients[i].send(target, request) == status::ok);
    }
    ftl::net::connect senders[3];
    int receivedValues[3] = {0, 0, 0};
    for (int i = 0; i < 3; ++i) {
        packet<ftl::int16_t> incoming;
        ftl::net::connect from;
        CHECK(srv.wait(incoming, &from, 3000) == status::ok);
        const int value = static_cast<int>(incoming.value);
        CHECK(value >= 1000 && value <= 1002);
        const int slot = value - 1000;
        receivedValues[slot] = value;
        senders[slot] = from;
    }
    CHECK(receivedValues[0] == 1000);
    CHECK(receivedValues[1] == 1001);
    CHECK(receivedValues[2] == 1002);
    CHECK(srv.peerCount() >= 3u);
    for (int i = 0; i < 3; ++i) {
        packet<ftl::int16_t> reply;
        reply = static_cast<ftl::int16_t>(2000 + i);
        CHECK(srv.send(senders[i], reply) == status::ok);
    }
    for (int i = 0; i < 3; ++i) {
        packet<ftl::int16_t> answer;
        CHECK(clients[i].wait(target, answer, 3000) == status::ok);
        CHECK(answer.value == static_cast<ftl::int16_t>(2000 + i));
    }
    for (int i = 0; i < 3; ++i) {
        CHECK(clients[i].stop() == status::ok);
    }
    CHECK(srv.stop() == status::ok);
    CHECK(srv.peerCount() == 0u);
}

void testIpc() {
#if !defined(_WIN32)
    using namespace ftl::net;
    char path[128];
    std::snprintf(path, sizeof(path), "/tmp/ftl_ipc_%ld.sock",
                  static_cast<long>(::getpid()));
    ::unlink(path);
    server listener;
    listener.set.protocol(protocol::ipc);
    listener.set.path(path);
    listener.set.workers(1);
    CHECK(listener.start() == status::ok);
    CHECK(::access(path, F_OK) == 0);

    ftl::net::connect target;
    target.set.protocol(protocol::ipc);
    target.set.path(path);
    target.set.timeout(2000);
    CHECK(target.valid());

    server client;
    packet<ftl::int16_t> request;
    request = static_cast<ftl::int16_t>(77);
    CHECK(client.send(target, request) == status::ok);
    packet<ftl::int16_t> incoming;
    ftl::net::connect from;
    CHECK(listener.wait(incoming, &from, 3000) == status::ok);
    CHECK(incoming.value == 77);
    packet<ftl::int16_t> reply;
    reply = static_cast<ftl::int16_t>(88);
    CHECK(listener.send(from, reply) == status::ok);
    packet<ftl::int16_t> answer;
    CHECK(client.wait(target, answer, 3000) == status::ok);
    CHECK(answer.value == 88);
    CHECK(listener.stop() == status::ok);
    CHECK(client.stop() == status::ok);
    int exists = 0;
    for (int i = 0; i < 100 && !exists; ++i) {
        if (::access(path, F_OK) == 0) {
            exists = 1;
        } else {
            break;
        }
    }
    CHECK(exists == 0);
#endif
}

void testUnsupported() {
    using namespace ftl::net;
    CHECK(!isProtocolSupported(protocol::https));
    CHECK(!isProtocolSupported(protocol::quic));
    CHECK(!isProtocolSupported(protocol::http));
    CHECK(!isProtocolSupported(protocol::tls));
    CHECK(!isProtocolSupported(protocol::ws));
    CHECK(!isProtocolSupported(protocol::wss));
    CHECK(!isProtocolSupported(protocol::invalid));
    CHECK(isProtocolSupported(protocol::tcp));
    CHECK(isProtocolSupported(protocol::udp));
#if !defined(_WIN32)
    CHECK(isProtocolSupported(protocol::ipc));
#endif
    CHECK(std::strcmp(protocolName(protocol::https), "https") == 0);
    CHECK(std::strcmp(statusName(status::cryptoError), "cryptoError") == 0);

    server s;
    s.set.protocol(protocol::https);
    CHECK(s.start() == status::notSupported);
    ftl::net::connect goodTarget;
    goodTarget.set.protocol(protocol::tcp);
    goodTarget.set.ip("127.0.0.1");
    goodTarget.set.port(1);
    packet<ftl::int16_t> sensor;
    CHECK(s.send(goodTarget, sensor) == status::notSupported);
    CHECK(s.open(goodTarget) == status::notSupported);

    server quicServer;
    quicServer.set.protocol(protocol::quic);
    CHECK(quicServer.start() == status::notSupported);

    server supported;
    supported.set.ip("127.0.0.1");
    supported.set.port(0);
    supported.set.protocol(protocol::tcp);
    CHECK(supported.start() == status::ok);
    ftl::net::connect badTarget;
    badTarget.set.protocol(protocol::https);
    badTarget.set.ip("127.0.0.1");
    badTarget.set.port(supported.boundPort());
    CHECK(supported.send(badTarget, sensor) == status::notSupported);
    CHECK(supported.open(badTarget) == status::notSupported);
    CHECK(supported.stop() == status::ok);

    ftl::net::connect c;
    c.set.protocol(protocol::quic);
    c.set.ip("127.0.0.1");
    c.set.port(1);
    CHECK(!c.valid());

    server sizeServer;
    sizeServer.set.ip("127.0.0.1");
    sizeServer.set.port(0);
    sizeServer.set.protocol(protocol::tcp);
    sizeServer.set.maxPacket(16u);
    CHECK(sizeServer.start() == status::ok);
    ftl::net::connect sizeTarget;
    sizeTarget.set.ip("127.0.0.1");
    sizeTarget.set.port(sizeServer.boundPort());
    sizeTarget.set.protocol(protocol::tcp);
    packet<ftl::string> big;
    big.value = "this-payload-is-too-large-for-a-16-byte-limit";
    CHECK(sizeServer.send(sizeTarget, big) == status::messageTooLarge);
    CHECK(sizeServer.stop() == status::ok);
}

void testCryptoDowngradeAndSmallFrames() {
    using namespace ftl::net;
    server listener;
    listener.set.ip("127.0.0.1");
    listener.set.port(0);
    listener.set.protocol(protocol::tcp);
    listener.set.maxPacket(64u);
    listener.set.workers(1);
    CHECK(listener.start() == status::ok);
    ftl::net::connect target;
    target.set.ip("127.0.0.1");
    target.set.port(listener.boundPort());
    target.set.protocol(protocol::tcp);
    server client;

    uint8_t key[32];
    for (int i = 0; i < 32; ++i) {
        key[i] = static_cast<uint8_t>(i + 1);
    }
    packet<ftl::int16_t> plain;
    plain = static_cast<ftl::int16_t>(5);
    CHECK(client.send(target, plain) == status::ok);
    packet<ftl::int16_t> guarded;
    guarded.crypto.key(key, sizeof(key));
    CHECK(listener.wait(guarded, 3000) == status::cryptoError);

    packet<ftl::int16_t> hashed;
    hashed = static_cast<ftl::int16_t>(6);
    hashed.crypto.enc(sha256);
    CHECK(client.send(target, hashed) == status::ok);
    guarded.clear();
    guarded.crypto.key(key, sizeof(key));
    CHECK(listener.wait(guarded, 3000) == status::cryptoError);

    packet<ftl::int16_t> protectedPacket;
    protectedPacket = static_cast<ftl::int16_t>(7);
    protectedPacket.crypto.enc(cryptoAlgorithm::aes256Gcm, key, sizeof(key));
    CHECK(client.send(target, protectedPacket) == status::ok);
    packet<ftl::int16_t> opened;
    opened.crypto.key(key, sizeof(key));
    CHECK(listener.wait(opened, 3000) == status::ok);
    CHECK(opened.value == 7);

    CHECK(listener.stop() == status::ok);
    CHECK(client.stop() == status::ok);

    server smallListener;
    smallListener.set.ip("127.0.0.1");
    smallListener.set.port(0);
    smallListener.set.protocol(protocol::tcp);
    smallListener.set.maxPacket(16u);
    smallListener.set.workers(1);
    CHECK(smallListener.start() == status::ok);
    ftl::net::connect smallTarget;
    smallTarget.set.ip("127.0.0.1");
    smallTarget.set.port(smallListener.boundPort());
    smallTarget.set.protocol(protocol::tcp);
    server smallClient;
    for (int i = 0; i < 20; ++i) {
        packet<ftl::int16_t> small;
        small = static_cast<ftl::int16_t>(i + 100);
        CHECK(smallClient.send(smallTarget, small) == status::ok);
    }
    for (int i = 0; i < 20; ++i) {
        packet<ftl::int16_t> received;
        CHECK(smallListener.wait(received, 3000) == status::ok);
        CHECK(received.value == static_cast<ftl::int16_t>(i + 100));
    }
    CHECK(smallListener.stop() == status::ok);
    CHECK(smallClient.stop() == status::ok);
}

void testUdpLargeAndPeerClose() {
    using namespace ftl::net;
    server udpServer;
    udpServer.set.ip("127.0.0.1");
    udpServer.set.port(0);
    udpServer.set.protocol(protocol::udp);
    CHECK(udpServer.start() == status::ok);
    ftl::net::connect target;
    target.set.ip("127.0.0.1");
    target.set.port(udpServer.boundPort());
    target.set.protocol(protocol::udp);
    server udpClient;
    udpClient.set.protocol(protocol::udp);

    packet<ftl::string> big;
    for (int i = 0; i < 5000; ++i) {
        CHECK(big.value.push_back(static_cast<char>('a' + i % 26)));
    }
    CHECK(udpClient.send(target, big) == status::ok);
    packet<ftl::string> received;
    ftl::net::connect from;
    CHECK(udpServer.wait(received, &from, 3000) == status::ok);
    CHECK(received.value.size() == 5000u);
    packet<ftl::string> reply;
    for (int i = 0; i < 5000; ++i) {
        CHECK(reply.value.push_back(static_cast<char>('A' + i % 26)));
    }
    CHECK(udpServer.send(from, reply) == status::ok);
    packet<ftl::string> answer;
    CHECK(udpClient.wait(target, answer, 3000) == status::ok);
    CHECK(answer.value.size() == 5000u);
    CHECK(udpServer.stop() == status::ok);
    CHECK(udpClient.stop() == status::ok);

    server tcpServer;
    tcpServer.set.ip("127.0.0.1");
    tcpServer.set.port(0);
    tcpServer.set.protocol(protocol::tcp);
    tcpServer.set.maxPacket(1024u);
    CHECK(tcpServer.start() == status::ok);
    ftl::net::connect tcpTarget;
    tcpTarget.set.ip("127.0.0.1");
    tcpTarget.set.port(tcpServer.boundPort());
    tcpTarget.set.protocol(protocol::tcp);
    server tcpClient;
    packet<ftl::int16_t> last;
    last = static_cast<ftl::int16_t>(321);
    CHECK(tcpClient.send(tcpTarget, last) == status::ok);
    CHECK(tcpClient.stop() == status::ok);
    packet<ftl::int16_t> queued;
    CHECK(tcpServer.wait(queued, 3000) == status::ok);
    CHECK(queued.value == 321);
    CHECK(tcpServer.stop() == status::ok);
}

void testIpcStalePath() {
#if !defined(_WIN32)
    using namespace ftl::net;
    char path[128];
    std::snprintf(path, sizeof(path), "/tmp/ftl_ipc_dup_%ld.sock",
                  static_cast<long>(::getpid()));
    ::unlink(path);
    server first;
    first.set.protocol(protocol::ipc);
    first.set.path(path);
    first.set.workers(1);
    CHECK(first.start() == status::ok);
    server second;
    second.set.protocol(protocol::ipc);
    second.set.path(path);
    second.set.workers(1);
    CHECK(second.start() != status::ok);
    ftl::net::connect target;
    target.set.protocol(protocol::ipc);
    target.set.path(path);
    server client;
    packet<ftl::int16_t> request;
    request = static_cast<ftl::int16_t>(55);
    CHECK(client.send(target, request) == status::ok);
    packet<ftl::int16_t> incoming;
    ftl::net::connect from;
    CHECK(first.wait(incoming, &from, 3000) == status::ok);
    CHECK(incoming.value == 55);
    CHECK(first.stop() == status::ok);
    CHECK(client.stop() == status::ok);
#endif
}

void testConcurrentStop() {
    using namespace ftl::net;
    for (int round = 0; round < 2; ++round) {
        server listener;
        listener.set.ip("127.0.0.1");
        listener.set.port(0);
        listener.set.protocol(protocol::tcp);
        listener.set.workers(2);
        CHECK(listener.start() == status::ok);
        ftl::net::connect target;
        target.set.ip("127.0.0.1");
        target.set.port(listener.boundPort());
        target.set.protocol(protocol::tcp);
        server client;
        std::atomic<bool> active{true};
        std::thread sender([&]() noexcept {
            packet<ftl::string> packetValue;
            packetValue.value = "concurrent";
            for (int i = 0; i < 200 && active.load(); ++i) {
                (void)client.send(target, packetValue);
            }
        });
        std::thread receiver([&]() noexcept {
            packet<ftl::string> packetValue;
            for (int i = 0; i < 50; ++i) {
                (void)listener.check(packetValue);
            }
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        CHECK(listener.stop() == status::ok);
        CHECK(client.stop() == status::ok);
        active.store(false);
        sender.join();
        receiver.join();
    }
    for (int round = 0; round < 2; ++round) {
        server udp;
        udp.set.ip("127.0.0.1");
        udp.set.port(0);
        udp.set.protocol(protocol::udp);
        CHECK(udp.start() == status::ok);
        ftl::net::connect target;
        target.set.ip("127.0.0.1");
        target.set.port(udp.boundPort());
        target.set.protocol(protocol::udp);
        server client;
        client.set.protocol(protocol::udp);
        std::atomic<bool> active{true};
        std::thread sender([&]() noexcept {
            packet<ftl::int16_t> packetValue;
            packetValue = 1;
            for (int i = 0; i < 200 && active.load(); ++i) {
                (void)client.send(target, packetValue);
            }
        });
        std::thread serverSender([&]() noexcept {
            packet<ftl::int16_t> packetValue;
            packetValue = 2;
            for (int i = 0; i < 200 && active.load(); ++i) {
                (void)udp.send(target, packetValue);
            }
        });
        std::thread receiver([&]() noexcept {
            packet<ftl::int16_t> packetValue;
            for (int i = 0; i < 50; ++i) {
                (void)udp.check(packetValue);
            }
        });
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        CHECK(udp.stop() == status::ok);
        active.store(false);
        CHECK(udp.start() == status::ok);
        CHECK(udp.stop() == status::ok);
        CHECK(client.stop() == status::ok);
        sender.join();
        serverSender.join();
        receiver.join();
    }
}

} // namespace

int main() {
    testTcp();
    testUdp();
    testMultipleClients();
    testIpc();
    testUnsupported();
    testCryptoDowngradeAndSmallFrames();
    testUdpLargeAndPeerClose();
    testIpcStalePath();
    testConcurrentStop();
    if (gFailures != 0) {
        std::fprintf(stderr, "NetFacadeTest FAILED: %d\n", gFailures);
        return 1;
    }
    std::printf("NetFacadeTest PASS\n");
    return 0;
}
