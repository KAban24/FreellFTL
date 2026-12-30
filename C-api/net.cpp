#include "net.h"
#include "internal.hpp"

#include "../core/net_facade.hpp"
#include "../core/string.hpp"

struct ftlNetServer {
    ftl::net::server server;
};

struct ftlNetConnect {
    char ip[64] = {};
    char path[256] = {};
    uint16_t port = 0u;
    ftlProtocol protocol = ftlProtocolTcp;
    uint32_t timeoutMs = 1000u;
    uint64_t sessionId = 0u;
    bool hasIp = false;
    bool hasPath = false;
};

struct ftlNetPacket {
    ftl::string data;
    ftl::string key;
    ftl::string nonce;
    uint16_t type = 0u;
    uint8_t flags = 0u;
    ftlCryptoAlgorithm algorithm = ftlCryptoAlgorithmNone;
    ftlStatus lastStatus = ftlStatusOk;
};

namespace {

ftl::net::protocol toProtocol(ftlProtocol value) noexcept {
    switch (value) {
        case ftlProtocolInvalid: return ftl::net::protocol::invalid;
        case ftlProtocolTcp: return ftl::net::protocol::tcp;
        case ftlProtocolUdp: return ftl::net::protocol::udp;
        case ftlProtocolIpc: return ftl::net::protocol::ipc;
        case ftlProtocolTls: return ftl::net::protocol::tls;
        case ftlProtocolHttps: return ftl::net::protocol::https;
        case ftlProtocolHttp: return ftl::net::protocol::http;
        case ftlProtocolQuic: return ftl::net::protocol::quic;
        case ftlProtocolWs: return ftl::net::protocol::ws;
        case ftlProtocolWss: return ftl::net::protocol::wss;
    }
    return ftl::net::protocol::invalid;
}

ftlProtocol fromProtocol(ftl::net::protocol value) noexcept {
    switch (value) {
        case ftl::net::protocol::invalid: return ftlProtocolInvalid;
        case ftl::net::protocol::tcp: return ftlProtocolTcp;
        case ftl::net::protocol::udp: return ftlProtocolUdp;
        case ftl::net::protocol::ipc: return ftlProtocolIpc;
        case ftl::net::protocol::tls: return ftlProtocolTls;
        case ftl::net::protocol::https: return ftlProtocolHttps;
        case ftl::net::protocol::http: return ftlProtocolHttp;
        case ftl::net::protocol::quic: return ftlProtocolQuic;
        case ftl::net::protocol::ws: return ftlProtocolWs;
        case ftl::net::protocol::wss: return ftlProtocolWss;
    }
    return ftlProtocolInvalid;
}

ftl::net::cryptoAlgorithm toAlgorithm(ftlCryptoAlgorithm value) noexcept {
    switch (value) {
        case ftlCryptoAlgorithmNone: return ftl::net::cryptoAlgorithm::none;
        case ftlCryptoAlgorithmSha256: return ftl::net::cryptoAlgorithm::sha256;
        case ftlCryptoAlgorithmSha512: return ftl::net::cryptoAlgorithm::sha512;
        case ftlCryptoAlgorithmBlake3: return ftl::net::cryptoAlgorithm::blake3;
        case ftlCryptoAlgorithmAes256Gcm:
            return ftl::net::cryptoAlgorithm::aes256Gcm;
        case ftlCryptoAlgorithmChaCha20Poly1305:
            return ftl::net::cryptoAlgorithm::chacha20Poly1305;
    }
    return ftl::net::cryptoAlgorithm::none;
}


bool isValidCryptoAlgorithm(ftlCryptoAlgorithm value) noexcept {
    switch (value) {
        case ftlCryptoAlgorithmNone:
        case ftlCryptoAlgorithmSha256:
        case ftlCryptoAlgorithmSha512:
        case ftlCryptoAlgorithmBlake3:
        case ftlCryptoAlgorithmAes256Gcm:
        case ftlCryptoAlgorithmChaCha20Poly1305:
            return true;
    }
    return false;
}

ftlStatus fromStatus(ftl::net::status value) noexcept {
    switch (value) {
        case ftl::net::status::ok: return ftlStatusOk;
        case ftl::net::status::invalidArgument: return ftlStatusInvalidArgument;
        case ftl::net::status::notSupported: return ftlStatusNotSupported;
        case ftl::net::status::outOfMemory: return ftlStatusOutOfMemory;
        case ftl::net::status::alreadyRunning: return ftlStatusAlreadyRunning;
        case ftl::net::status::notRunning: return ftlStatusNotRunning;
        case ftl::net::status::notConnected: return ftlStatusNotConnected;
        case ftl::net::status::timeout: return ftlStatusTimeout;
        case ftl::net::status::wouldBlock: return ftlStatusWouldBlock;
        case ftl::net::status::closed: return ftlStatusClosed;
        case ftl::net::status::ioError: return ftlStatusIoError;
        case ftl::net::status::cryptoError: return ftlStatusCryptoError;
        case ftl::net::status::protocolError: return ftlStatusProtocolError;
        case ftl::net::status::notFound: return ftlStatusNotFound;
        case ftl::net::status::messageTooLarge:
            return ftlStatusMessageTooLarge;
        case ftl::net::status::busy: return ftlStatusBusy;
        case ftl::net::status::notImplemented: return ftlStatusNotImplemented;
    }
    return ftlStatusIoError;
}

void applyConnect(ftl::net::connect& target, const ftlNetConnect& source) {
    if (source.hasIp) {
        (void)target.set.ip(source.ip);
    }
    (void)target.set.port(source.port);
    (void)target.set.protocol(toProtocol(source.protocol));
    if (source.hasPath) {
        (void)target.set.path(source.path);
    }
    (void)target.set.timeout(source.timeoutMs);
    if (source.sessionId != 0u) {
        (void)target.set.session(source.sessionId);
    }
}

void fillConnect(ftlNetConnect* destination, const ftl::net::connect& source) {
    destination->ip[0] = '\0';
    destination->path[0] = '\0';
    destination->hasIp = false;
    destination->hasPath = false;
    const char* ipText = source.ipText();
    if (ipText != nullptr && ipText[0] != '\0') {
        ftl::usize length = 0u;
        while (ipText[length] != '\0' && length + 1u < sizeof(destination->ip)) {
            destination->ip[length] = ipText[length];
            ++length;
        }
        destination->ip[length] = '\0';
        destination->hasIp = length != 0u;
    } else if (source.address().Valid()) {
        if (source.address().FormatIp(destination->ip,
                                      sizeof(destination->ip))) {
            destination->hasIp = destination->ip[0] != '\0';
        }
    }
    const char* pathText = source.pathText();
    if (pathText != nullptr && pathText[0] != '\0') {
        ftl::usize length = 0u;
        while (pathText[length] != '\0' &&
               length + 1u < sizeof(destination->path)) {
            destination->path[length] = pathText[length];
            ++length;
        }
        destination->path[length] = '\0';
        destination->hasPath = length != 0u;
    }
    destination->port = source.portValue();
    destination->protocol = fromProtocol(source.protoValue());
    destination->timeoutMs = source.timeoutMs();
    destination->sessionId = source.sessionId();
}

void configureCrypto(const ftlNetPacket& source,
                     ftl::net::packet<ftl::string>& destination) {
    if (source.algorithm == ftlCryptoAlgorithmNone) {
        return;
    }
    const ftl::net::cryptoAlgorithm algorithm = toAlgorithm(source.algorithm);
    if (source.key.size() != 0u || source.nonce.size() != 0u) {
        (void)destination.crypto.enc(
            algorithm, source.key.size() != 0u ? source.key.data() : nullptr,
            source.key.size(),
            source.nonce.size() != 0u ? source.nonce.data() : nullptr,
            source.nonce.size());
    } else {
        (void)destination.crypto.enc(algorithm);
    }
}

} // namespace

extern "C" {

const char* ftlProtocolName(ftlProtocol value) {
    return ftl::net::protocolName(toProtocol(value));
}

int ftlProtocolSupported(ftlProtocol value) {
    return ftl::net::isProtocolSupported(toProtocol(value)) ? 1 : 0;
}

ftlNetServer* ftlNetServerCreate(void) {
    return ftlCapi::createObject<ftlNetServer>();
}

void ftlNetServerDestroy(ftlNetServer* server) {
    ftlCapi::destroyObject(server);
}

ftlStatus ftlNetServerSetIp(ftlNetServer* server, const char* ip) {
    if (server == nullptr || ip == nullptr) {
        return ftlStatusInvalidArgument;
    }
    (void)server->server.set.ip(ip);
    return ftlStatusOk;
}

ftlStatus ftlNetServerSetPort(ftlNetServer* server, uint16_t port) {
    if (server == nullptr) {
        return ftlStatusInvalidArgument;
    }
    (void)server->server.set.port(port);
    return ftlStatusOk;
}

ftlStatus ftlNetServerSetProtocol(ftlNetServer* server, ftlProtocol value) {
    if (server == nullptr) {
        return ftlStatusInvalidArgument;
    }
    (void)server->server.set.protocol(toProtocol(value));
    return ftlStatusOk;
}

ftlStatus ftlNetServerSetPath(ftlNetServer* server, const char* path) {
    if (server == nullptr || path == nullptr) {
        return ftlStatusInvalidArgument;
    }
    (void)server->server.set.path(path);
    return ftlStatusOk;
}

ftlStatus ftlNetServerSetWorkers(ftlNetServer* server, uint32_t count) {
    if (server == nullptr || count == 0u || count > 256u) {
        return ftlStatusInvalidArgument;
    }
    (void)server->server.set.workers(count);
    return ftlStatusOk;
}

ftlStatus ftlNetServerSetBacklog(ftlNetServer* server, int32_t backlog) {
    if (server == nullptr || backlog <= 0) {
        return ftlStatusInvalidArgument;
    }
    (void)server->server.set.backlog(backlog);
    return ftlStatusOk;
}

ftlStatus ftlNetServerSetTimeout(ftlNetServer* server, uint32_t timeoutMs) {
    if (server == nullptr) {
        return ftlStatusInvalidArgument;
    }
    (void)server->server.set.timeout(timeoutMs);
    return ftlStatusOk;
}

ftlStatus ftlNetServerSetMaxPacket(ftlNetServer* server, uint32_t bytes) {
    if (server == nullptr || bytes == 0u) {
        return ftlStatusInvalidArgument;
    }
    (void)server->server.set.maxPacket(bytes);
    return ftlStatusOk;
}

ftlStatus ftlNetServerSetReusePort(ftlNetServer* server, int enabled) {
    if (server == nullptr) {
        return ftlStatusInvalidArgument;
    }
    (void)server->server.set.reusePort(enabled != 0);
    return ftlStatusOk;
}

ftlStatus ftlNetServerSetTcpNoDelay(ftlNetServer* server, int enabled) {
    if (server == nullptr) {
        return ftlStatusInvalidArgument;
    }
    (void)server->server.set.tcpNoDelay(enabled != 0);
    return ftlStatusOk;
}

ftlStatus ftlNetServerStart(ftlNetServer* server) {
    if (server == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return fromStatus(server->server.start());
}

ftlStatus ftlNetServerStop(ftlNetServer* server) {
    if (server == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return fromStatus(server->server.stop());
}

int ftlNetServerUpdate(ftlNetServer* server) {
    return server != nullptr && server->server.update() ? 1 : 0;
}

int ftlNetServerIsRunning(const ftlNetServer* server) {
    return server != nullptr && server->server.isRunning() ? 1 : 0;
}

uint16_t ftlNetServerBoundPort(const ftlNetServer* server) {
    return server == nullptr ? 0u : server->server.boundPort();
}

uint32_t ftlNetServerPeerCount(const ftlNetServer* server) {
    return server == nullptr
               ? 0u
               : static_cast<uint32_t>(server->server.peerCount());
}

ftlStatus ftlNetServerPeer(const ftlNetServer* server, uint32_t index,
                           ftlNetConnect* outConnect) {
    if (server == nullptr || outConnect == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::net::connect peer;
    if (!server->server.peer(index, &peer)) {
        return ftlStatusNotFound;
    }
    fillConnect(outConnect, peer);
    return ftlStatusOk;
}

ftlStatus ftlNetServerStats(const ftlNetServer* server, ftlNetStats* outStats) {
    if (server == nullptr || outStats == nullptr) {
        return ftlStatusInvalidArgument;
    }
    const ftl::net::serverStats stats = server->server.stats();
    outStats->packetsSent = stats.packetsSent;
    outStats->packetsReceived = stats.packetsReceived;
    outStats->bytesSent = stats.bytesSent;
    outStats->bytesReceived = stats.bytesReceived;
    outStats->peers = stats.peers;
    outStats->errors = stats.errors;
    return ftlStatusOk;
}

ftlNetConnect* ftlNetConnectCreate(void) {
    return ftlCapi::createObject<ftlNetConnect>();
}

void ftlNetConnectDestroy(ftlNetConnect* connect) {
    ftlCapi::destroyObject(connect);
}

ftlStatus ftlNetConnectSetIp(ftlNetConnect* connect, const char* ip) {
    if (connect == nullptr || ip == nullptr) {
        return ftlStatusInvalidArgument;
    }
    const ftl::Size length = ftlCapi::textLength(ip);
    if (length + 1u > sizeof(connect->ip)) {
        return ftlStatusInvalidArgument;
    }
    for (ftl::Size i = 0u; i <= length; ++i) {
        connect->ip[i] = ip[i];
    }
    connect->hasIp = true;
    return ftlStatusOk;
}

ftlStatus ftlNetConnectSetPort(ftlNetConnect* connect, uint16_t port) {
    if (connect == nullptr) {
        return ftlStatusInvalidArgument;
    }
    connect->port = port;
    return ftlStatusOk;
}

ftlStatus ftlNetConnectSetProtocol(ftlNetConnect* connect, ftlProtocol value) {
    if (connect == nullptr) {
        return ftlStatusInvalidArgument;
    }
    connect->protocol = value;
    return ftlStatusOk;
}

ftlStatus ftlNetConnectSetPath(ftlNetConnect* connect, const char* path) {
    if (connect == nullptr || path == nullptr) {
        return ftlStatusInvalidArgument;
    }
    const ftl::Size length = ftlCapi::textLength(path);
    if (length + 1u > sizeof(connect->path)) {
        return ftlStatusInvalidArgument;
    }
    for (ftl::Size i = 0u; i <= length; ++i) {
        connect->path[i] = path[i];
    }
    connect->hasPath = true;
    return ftlStatusOk;
}

ftlStatus ftlNetConnectSetTimeout(ftlNetConnect* connect, uint32_t timeoutMs) {
    if (connect == nullptr) {
        return ftlStatusInvalidArgument;
    }
    connect->timeoutMs = timeoutMs;
    return ftlStatusOk;
}

int ftlNetConnectIsValid(const ftlNetConnect* connect) {
    if (connect == nullptr) {
        return 0;
    }
    ftl::net::connect target;
    applyConnect(target, *connect);
    return target.valid() ? 1 : 0;
}

uint64_t ftlNetConnectSessionId(const ftlNetConnect* connect) {
    return connect == nullptr ? 0u : connect->sessionId;
}

ftlNetPacket* ftlNetPacketCreate(void) {
    return ftlCapi::createObject<ftlNetPacket>();
}

void ftlNetPacketDestroy(ftlNetPacket* packet) {
    ftlCapi::destroyObject(packet);
}

void ftlNetPacketClear(ftlNetPacket* packet) {
    if (packet == nullptr) {
        return;
    }
    packet->data.clear();
    packet->type = 0u;
    packet->flags = 0u;
    packet->lastStatus = ftlStatusOk;
}

ftlStatus ftlNetPacketSetData(ftlNetPacket* packet, const void* data,
                              size_t size) {
    if (packet == nullptr || (data == nullptr && size != 0u)) {
        return ftlStatusInvalidArgument;
    }
    ftl::string fresh;
    if (size != 0u) {
        fresh = ftl::string(static_cast<const char*>(data),
                            static_cast<ftl::Size>(size));
        if (fresh.size() != static_cast<ftl::Size>(size)) {
            return ftlStatusOutOfMemory;
        }
    }
    packet->data.swap(fresh);
    return ftlStatusOk;
}

ftlStatus ftlNetPacketSetString(ftlNetPacket* packet, const char* text) {
    if (text == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return ftlNetPacketSetData(packet, text, ftlCapi::textLength(text));
}

const void* ftlNetPacketData(const ftlNetPacket* packet) {
    return packet == nullptr ? nullptr : packet->data.data();
}

size_t ftlNetPacketSize(const ftlNetPacket* packet) {
    return packet == nullptr ? 0u : static_cast<size_t>(packet->data.size());
}

ftlStatus ftlNetPacketSetType(ftlNetPacket* packet, uint16_t value) {
    if (packet == nullptr) {
        return ftlStatusInvalidArgument;
    }
    packet->type = value;
    return ftlStatusOk;
}

uint16_t ftlNetPacketType(const ftlNetPacket* packet) {
    return packet == nullptr ? 0u : packet->type;
}

ftlStatus ftlNetPacketSetFlags(ftlNetPacket* packet, uint8_t value) {
    if (packet == nullptr) {
        return ftlStatusInvalidArgument;
    }
    packet->flags = value;
    return ftlStatusOk;
}

uint8_t ftlNetPacketFlags(const ftlNetPacket* packet) {
    return packet == nullptr ? 0u : packet->flags;
}

ftlStatus ftlNetPacketSetCrypto(ftlNetPacket* packet,
                                ftlCryptoAlgorithm algorithm,
                                const void* key, size_t keySize,
                                const void* nonce, size_t nonceSize) {
    if (packet == nullptr || (key == nullptr && keySize != 0u) ||
        (nonce == nullptr && nonceSize != 0u) ||
        !isValidCryptoAlgorithm(algorithm)) {
        return ftlStatusInvalidArgument;
    }
    if ((algorithm == ftlCryptoAlgorithmAes256Gcm ||
         algorithm == ftlCryptoAlgorithmChaCha20Poly1305) &&
        (key == nullptr || keySize != 32u ||
         (nonce != nullptr && nonceSize != 12u))) {
        return ftlStatusInvalidArgument;
    }
    ftl::string keyCopy;
    ftl::string nonceCopy;
    if (keySize != 0u) {
        keyCopy = ftl::string(static_cast<const char*>(key),
                              static_cast<ftl::Size>(keySize));
        if (keyCopy.size() != static_cast<ftl::Size>(keySize)) {
            return ftlStatusOutOfMemory;
        }
    }
    if (nonceSize != 0u) {
        nonceCopy = ftl::string(static_cast<const char*>(nonce),
                                static_cast<ftl::Size>(nonceSize));
        if (nonceCopy.size() != static_cast<ftl::Size>(nonceSize)) {
            return ftlStatusOutOfMemory;
        }
    }
    packet->key.swap(keyCopy);
    packet->nonce.swap(nonceCopy);
    packet->algorithm = algorithm;
    return ftlStatusOk;
}

ftlCryptoAlgorithm ftlNetPacketCrypto(const ftlNetPacket* packet) {
    return packet == nullptr ? ftlCryptoAlgorithmNone : packet->algorithm;
}

ftlStatus ftlNetPacketLastStatus(const ftlNetPacket* packet) {
    return packet == nullptr ? ftlStatusInvalidArgument : packet->lastStatus;
}

ftlStatus ftlNetServerOpen(ftlNetServer* server, const ftlNetConnect* target) {
    if (server == nullptr || target == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::net::connect endpoint;
    applyConnect(endpoint, *target);
    return fromStatus(server->server.open(endpoint));
}

ftlStatus ftlNetServerClose(ftlNetServer* server, const ftlNetConnect* target) {
    if (server == nullptr || target == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::net::connect endpoint;
    applyConnect(endpoint, *target);
    return fromStatus(server->server.close(endpoint));
}

ftlStatus ftlNetServerSend(ftlNetServer* server, const ftlNetConnect* target,
                           const ftlNetPacket* packet) {
    if (server == nullptr || target == nullptr || packet == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::net::connect endpoint;
    applyConnect(endpoint, *target);
    ftl::net::packet<ftl::string> outgoing;
    outgoing.value = packet->data;
    outgoing.type = packet->type;
    outgoing.flags = packet->flags;
    configureCrypto(*packet, outgoing);
    return fromStatus(server->server.send(endpoint, outgoing));
}

ftlStatus ftlNetServerWait(ftlNetServer* server, const ftlNetConnect* target,
                           ftlNetPacket* packet, uint32_t timeoutMs) {
    if (server == nullptr || target == nullptr || packet == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::net::connect endpoint;
    applyConnect(endpoint, *target);
    ftl::net::packet<ftl::string> incoming;
    if (packet->algorithm != ftlCryptoAlgorithmNone) {
        configureCrypto(*packet, incoming);
    } else if (packet->key.size() != 0u) {
        (void)incoming.crypto.key(packet->key.data(), packet->key.size());
    }
    const ftlStatus result =
        fromStatus(server->server.wait(endpoint, incoming, timeoutMs));
    packet->lastStatus = result;
    if (result != ftlStatusOk) {
        return result;
    }
    ftl::string fresh = incoming.value;
    if (fresh.size() != incoming.value.size()) {
        packet->lastStatus = ftlStatusOutOfMemory;
        return ftlStatusOutOfMemory;
    }
    packet->data.swap(fresh);
    packet->type = incoming.type;
    packet->flags = incoming.flags;
    return ftlStatusOk;
}

int ftlNetServerCheck(ftlNetServer* server, const ftlNetConnect* target,
                      ftlNetPacket* packet) {
    if (server == nullptr || target == nullptr || packet == nullptr) {
        return 0;
    }
    ftl::net::connect endpoint;
    applyConnect(endpoint, *target);
    ftl::net::packet<ftl::string> incoming;
    if (packet->algorithm != ftlCryptoAlgorithmNone) {
        configureCrypto(*packet, incoming);
    } else if (packet->key.size() != 0u) {
        (void)incoming.crypto.key(packet->key.data(), packet->key.size());
    }
    if (!server->server.check(endpoint, incoming)) {
        packet->lastStatus = fromStatus(incoming.lastStatus());
        return 0;
    }
    ftl::string fresh = incoming.value;
    if (fresh.size() != incoming.value.size()) {
        packet->lastStatus = ftlStatusOutOfMemory;
        return 0;
    }
    packet->data.swap(fresh);
    packet->type = incoming.type;
    packet->flags = incoming.flags;
    packet->lastStatus = ftlStatusOk;
    return 1;
}

ftlStatus ftlNetServerWaitAny(ftlNetServer* server, ftlNetPacket* packet,
                              ftlNetConnect* outFrom, uint32_t timeoutMs) {
    if (server == nullptr || packet == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::net::packet<ftl::string> incoming;
    if (packet->algorithm != ftlCryptoAlgorithmNone) {
        configureCrypto(*packet, incoming);
    } else if (packet->key.size() != 0u) {
        (void)incoming.crypto.key(packet->key.data(), packet->key.size());
    }
    ftl::net::connect from;
    const ftlStatus result = fromStatus(
        server->server.wait(incoming, outFrom != nullptr ? &from : nullptr,
                            timeoutMs));
    packet->lastStatus = result;
    if (result != ftlStatusOk) {
        return result;
    }
    ftl::string fresh = incoming.value;
    if (fresh.size() != incoming.value.size()) {
        packet->lastStatus = ftlStatusOutOfMemory;
        return ftlStatusOutOfMemory;
    }
    packet->data.swap(fresh);
    packet->type = incoming.type;
    packet->flags = incoming.flags;
    if (outFrom != nullptr) {
        fillConnect(outFrom, from);
    }
    return ftlStatusOk;
}

int ftlNetServerCheckAny(ftlNetServer* server, ftlNetPacket* packet,
                         ftlNetConnect* outFrom) {
    if (server == nullptr || packet == nullptr) {
        return 0;
    }
    ftl::net::packet<ftl::string> incoming;
    if (packet->algorithm != ftlCryptoAlgorithmNone) {
        configureCrypto(*packet, incoming);
    } else if (packet->key.size() != 0u) {
        (void)incoming.crypto.key(packet->key.data(), packet->key.size());
    }
    ftl::net::connect from;
    if (!server->server.check(incoming, outFrom != nullptr ? &from : nullptr)) {
        packet->lastStatus = fromStatus(incoming.lastStatus());
        return 0;
    }
    ftl::string fresh = incoming.value;
    if (fresh.size() != incoming.value.size()) {
        packet->lastStatus = ftlStatusOutOfMemory;
        return 0;
    }
    packet->data.swap(fresh);
    packet->type = incoming.type;
    packet->flags = incoming.flags;
    packet->lastStatus = ftlStatusOk;
    if (outFrom != nullptr) {
        fillConnect(outFrom, from);
    }
    return 1;
}

} // extern "C"
