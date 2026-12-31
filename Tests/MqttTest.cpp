#include "protocol/mqtt.hpp"

#include <arpa/inet.h>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <netinet/in.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {

using namespace ftl;
using namespace ftl::protocol;

int gChecks = 0;
int gFailures = 0;

void check(bool condition, const char* message) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        std::fprintf(stderr, "MQTT CHECK failed: %s\n", message);
    }
}

std::string toStd(const ftl::string& value) {
    return std::string(value.data(), value.size());
}

std::string toStd(const ftl::vector<u8>& value) {
    return std::string(reinterpret_cast<const char*>(value.data()),
                       value.size());
}

mqttError encodePacket(const mqttPacket& packet, std::string* wire,
                       u32 maxPacketSize = kMqttMaxRemainingLength) {
    ftl::vector<u8> bytes;
    const mqttError status = mqttEncode(packet, &bytes, maxPacketSize);
    if (wire != nullptr) {
        *wire = toStd(bytes);
    }
    return status;
}

mqttError decodePacket(const std::string& bytes, mqttPacket* out,
                       usize* consumed = nullptr,
                       u32 maxPacketSize = kMqttMaxRemainingLength) {
    return mqttDecode(reinterpret_cast<const u8*>(bytes.data()),
                      bytes.size(), out, consumed, maxPacketSize);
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

class mqttTestBroker {
public:
    explicit mqttTestBroker(bool silent = false) : silent_(silent) {
        listenFd_ = ::socket(AF_INET, SOCK_STREAM, 0);
        int reuse = 1;
        (void)::setsockopt(listenFd_, SOL_SOCKET, SO_REUSEADDR, &reuse,
                           static_cast<socklen_t>(sizeof(reuse)));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = htons(0);
        (void)::bind(listenFd_, reinterpret_cast<sockaddr*>(&address),
                     static_cast<socklen_t>(sizeof(address)));
        (void)::listen(listenFd_, 16);
        socklen_t length = static_cast<socklen_t>(sizeof(address));
        (void)::getsockname(listenFd_, reinterpret_cast<sockaddr*>(&address),
                            &length);
        port_ = ntohs(address.sin_port);
        acceptThread_ = std::thread([this]() { acceptLoop(); });
    }

    ~mqttTestBroker() {
        stop_.store(true);
        if (acceptThread_.joinable()) {
            acceptThread_.join();
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (const auto& conn : clients_) {
                (void)::shutdown(conn->fd, SHUT_RDWR);
            }
        }
        for (auto& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
        if (listenFd_ >= 0) {
            (void)::close(listenFd_);
        }
    }

    mqttTestBroker(const mqttTestBroker&) = delete;
    mqttTestBroker& operator=(const mqttTestBroker&) = delete;

    uint16_t port() const { return port_; }
    int connects() const { return connects_.load(); }
    int subscribes() const { return subscribes_.load(); }
    int unsubscribes() const { return unsubscribes_.load(); }
    int publishes() const { return publishes_.load(); }
    int pings() const { return pings_.load(); }
    int disconnects() const { return disconnects_.load(); }
    int pubrecs() const { return pubrecs_.load(); }
    int pubrels() const { return pubrels_.load(); }
    int pubcomps() const { return pubcomps_.load(); }

    void setDuplicateQos2(bool enabled) {
        duplicateQos2_.store(enabled);
    }

    void setFragmentPublish(bool enabled) {
        fragmentPublish_.store(enabled);
    }

    std::string lastWillTopic() {
        std::lock_guard<std::mutex> lock(mutex_);
        return lastWillTopic_;
    }

    std::string lastWillPayload() {
        std::lock_guard<std::mutex> lock(mutex_);
        return lastWillPayload_;
    }

    int lastWillQos() {
        std::lock_guard<std::mutex> lock(mutex_);
        return lastWillQos_;
    }

    bool lastWillRetain() {
        std::lock_guard<std::mutex> lock(mutex_);
        return lastWillRetain_;
    }

private:
    struct clientConn {
        int fd = -1;
        std::mutex sendMutex;
        std::string clientId;
        std::vector<std::string> subscriptions;
        std::vector<mqttQos> subQos;
        std::map<uint16_t, mqttPacket> pendingInbound;
        int duplicatePubrecCount = 0;
    };

    void acceptLoop() {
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
            const int fd = ::accept(
                listenFd_, reinterpret_cast<sockaddr*>(&peer), &peerLength);
            if (fd < 0) {
                continue;
            }
            workers_.emplace_back([this, fd]() { serveClient(fd); });
        }
    }

    bool sendRaw(const std::shared_ptr<clientConn>& conn, const void* data,
                 size_t size) {
        std::lock_guard<std::mutex> lock(conn->sendMutex);
        return sendAllFd(conn->fd, data, size);
    }

    bool sendPacketTo(const std::shared_ptr<clientConn>& conn,
                      const mqttPacket& packet) {
        ftl::vector<u8> bytes;
        if (mqttEncode(packet, &bytes) != mqttError::ok) {
            return false;
        }
        return sendRaw(conn, bytes.data(), bytes.size());
    }

    bool sendPacketFragmented(const std::shared_ptr<clientConn>& conn,
                              const mqttPacket& packet) {
        ftl::vector<u8> bytes;
        if (mqttEncode(packet, &bytes) != mqttError::ok) {
            return false;
        }
        if (bytes.size() < 4u) {
            return sendRaw(conn, bytes.data(), bytes.size());
        }
        const size_t half = bytes.size() / 2u;
        {
            std::lock_guard<std::mutex> lock(conn->sendMutex);
            if (!sendAllFd(conn->fd, bytes.data(), half)) {
                return false;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
        {
            std::lock_guard<std::mutex> lock(conn->sendMutex);
            return sendAllFd(conn->fd, bytes.data() + half,
                             bytes.size() - half);
        }
    }

    bool sendOutgoingPublish(const std::shared_ptr<clientConn>& conn,
                             const mqttPacket& packet) {
        if (fragmentPublish_.load()) {
            return sendPacketFragmented(conn, packet);
        }
        return sendPacketTo(conn, packet);
    }

    void sendAck(const std::shared_ptr<clientConn>& conn,
                 mqttPacketType type, u16 packetId) {
        mqttPacket ack;
        ack.type = type;
        ack.packetId = packetId;
        (void)sendPacketTo(conn, ack);
    }

    void sendConnack(const std::shared_ptr<clientConn>& conn, u8 code) {
        mqttPacket ack;
        ack.type = mqttPacketType::connack;
        ack.connectReturnCode = code;
        ack.sessionPresent = false;
        (void)sendPacketTo(conn, ack);
    }

    void routePublish(const mqttPacket& packet) {
        struct target {
            std::shared_ptr<clientConn> conn;
            mqttQos qos;
            u16 packetId;
        };
        std::vector<target> targets;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (const auto& conn : clients_) {
                for (size_t i = 0; i < conn->subscriptions.size(); ++i) {
                    if (mqttTopicMatches(conn->subscriptions[i].c_str(),
                                         packet.topic.c_str())) {
                        const u8 pubQos = static_cast<u8>(packet.qos);
                        const u8 subQos =
                            static_cast<u8>(conn->subQos[i]);
                        const u8 granted = pubQos < subQos ? pubQos : subQos;
                        u16 id = 0;
                        if (granted > 0) {
                            id = nextPacketId_;
                            nextPacketId_ = nextPacketId_ == 65535u
                                                ? static_cast<u16>(1u)
                                                : static_cast<u16>(
                                                      nextPacketId_ + 1u);
                        }
                        targets.push_back(target{
                            conn, static_cast<mqttQos>(granted), id});
                        break;
                    }
                }
            }
        }
        for (const target& item : targets) {
            mqttPacket out;
            out.type = mqttPacketType::publish;
            out.topic = packet.topic;
            out.payload = packet.payload;
            out.qos = item.qos;
            out.retain = packet.retain;
            out.packetId = item.packetId;
            (void)sendOutgoingPublish(item.conn, out);
            if (item.qos == mqttQos::exactlyOnce &&
                duplicateQos2_.load()) {
                mqttPacket duplicate = out;
                duplicate.dup = true;
                (void)sendOutgoingPublish(item.conn, duplicate);
            }
        }
    }

    bool handlePacket(const std::shared_ptr<clientConn>& conn,
                      const mqttPacket& packet) {
        switch (packet.type) {
            case mqttPacketType::connect: {
                connects_.fetch_add(1);
                if (packet.clientId == "rejected") {
                    sendConnack(conn, 5u);
                    return true;
                }
                if (packet.clientId == "malformed") {
                    const u8 bad[2] = {0xF0u, 0x00u};
                    (void)sendRaw(conn, bad, sizeof(bad));
                    return false;
                }
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    conn->clientId = toStd(packet.clientId);
                    lastWillTopic_ = toStd(packet.willTopic);
                    lastWillPayload_ = toStd(packet.willPayload);
                    lastWillQos_ = packet.willFlag
                                       ? static_cast<int>(packet.willQos)
                                       : -1;
                    lastWillRetain_ = packet.willRetain;
                }
                sendConnack(conn, 0u);
                return true;
            }
            case mqttPacketType::subscribe: {
                subscribes_.fetch_add(1);
                mqttPacket ack;
                ack.type = mqttPacketType::suback;
                ack.packetId = packet.packetId;
                for (size_t i = 0; i < packet.subscriptions.size(); ++i) {
                    const mqttTopicSubscription& sub =
                        packet.subscriptions[i];
                    u8 code = static_cast<u8>(sub.qos);
                    if (sub.filter == "denied") {
                        code = 0x80u;
                    }
                    if (!ack.returnCodes.push_back(code)) {
                        return false;
                    }
                    if (code != 0x80u) {
                        std::lock_guard<std::mutex> lock(mutex_);
                        conn->subscriptions.push_back(toStd(sub.filter));
                        conn->subQos.push_back(sub.qos);
                    }
                }
                (void)sendPacketTo(conn, ack);
                return true;
            }
            case mqttPacketType::unsubscribe: {
                unsubscribes_.fetch_add(1);
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    for (size_t s = 0; s < packet.subscriptions.size(); ++s) {
                        const std::string filter =
                            toStd(packet.subscriptions[s].filter);
                        for (size_t i = 0; i < conn->subscriptions.size();) {
                            if (conn->subscriptions[i] == filter) {
                                conn->subscriptions.erase(
                                    conn->subscriptions.begin() +
                                    static_cast<std::ptrdiff_t>(i));
                                conn->subQos.erase(
                                    conn->subQos.begin() +
                                    static_cast<std::ptrdiff_t>(i));
                            } else {
                                ++i;
                            }
                        }
                    }
                }
                mqttPacket ack;
                ack.type = mqttPacketType::unsuback;
                ack.packetId = packet.packetId;
                (void)sendPacketTo(conn, ack);
                return true;
            }
            case mqttPacketType::publish: {
                publishes_.fetch_add(1);
                if (packet.qos == mqttQos::exactlyOnce) {
                    if (conn->pendingInbound.find(packet.packetId) ==
                        conn->pendingInbound.end()) {
                        conn->pendingInbound.emplace(packet.packetId, packet);
                    }
                    sendAck(conn, mqttPacketType::pubrec, packet.packetId);
                    return true;
                }
                if (packet.qos == mqttQos::atLeastOnce) {
                    sendAck(conn, mqttPacketType::puback, packet.packetId);
                }
                routePublish(packet);
                return true;
            }
            case mqttPacketType::pubrel: {
                pubrels_.fetch_add(1);
                mqttPacket pending;
                bool hasPending = false;
                const auto found =
                    conn->pendingInbound.find(packet.packetId);
                if (found != conn->pendingInbound.end()) {
                    pending = found->second;
                    conn->pendingInbound.erase(found);
                    hasPending = true;
                }
                sendAck(conn, mqttPacketType::pubcomp, packet.packetId);
                if (hasPending) {
                    routePublish(pending);
                }
                return true;
            }
            case mqttPacketType::pubrec: {
                pubrecs_.fetch_add(1);
                if (duplicateQos2_.load()) {
                    ++conn->duplicatePubrecCount;
                    if (conn->duplicatePubrecCount < 2) {
                        return true;
                    }
                    conn->duplicatePubrecCount = 0;
                }
                mqttPacket rel;
                rel.type = mqttPacketType::pubrel;
                rel.packetId = packet.packetId;
                (void)sendPacketTo(conn, rel);
                return true;
            }
            case mqttPacketType::pubcomp: {
                pubcomps_.fetch_add(1);
                return true;
            }
            case mqttPacketType::pingreq: {
                pings_.fetch_add(1);
                mqttPacket response;
                response.type = mqttPacketType::pingresp;
                (void)sendPacketTo(conn, response);
                return true;
            }
            case mqttPacketType::disconnect: {
                disconnects_.fetch_add(1);
                return false;
            }
            default:
                return true;
        }
    }

    void serveClient(int fd) {
        auto conn = std::make_shared<clientConn>();
        conn->fd = fd;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            clients_.push_back(conn);
        }
        std::string rx;
        bool running = true;
        while (running && !stop_.load()) {
            for (;;) {
                mqttPacket packet;
                usize consumed = 0;
                const mqttError status = mqttDecode(
                    reinterpret_cast<const u8*>(rx.data()), rx.size(),
                    &packet, &consumed);
                if (status == mqttError::ok) {
                    rx.erase(0, consumed);
                    if (!silent_) {
                        if (!handlePacket(conn, packet)) {
                            running = false;
                            break;
                        }
                    }
                    continue;
                }
                if (status != mqttError::incomplete) {
                    running = false;
                }
                break;
            }
            if (!running) {
                break;
            }
            pollfd descriptor{};
            descriptor.fd = fd;
            descriptor.events = POLLIN;
            const int ready = ::poll(&descriptor, 1, 20);
            if (ready == 0) {
                continue;
            }
            if (ready < 0) {
                if (errno == EINTR) {
                    continue;
                }
                break;
            }
            char buffer[4096];
            const ssize_t got = ::recv(fd, buffer, sizeof(buffer), 0);
            if (got < 0) {
                if (errno == EINTR) {
                    continue;
                }
                break;
            }
            if (got == 0) {
                break;
            }
            rx.append(buffer, static_cast<size_t>(got));
        }
        {
            std::lock_guard<std::mutex> lock(mutex_);
            for (size_t i = 0; i < clients_.size(); ++i) {
                if (clients_[i] == conn) {
                    clients_.erase(
                        clients_.begin() +
                        static_cast<std::ptrdiff_t>(i));
                    break;
                }
            }
        }
        (void)::close(fd);
    }

    bool silent_ = false;
    int listenFd_ = -1;
    uint16_t port_ = 0;
    std::atomic<bool> stop_{false};
    std::thread acceptThread_;
    std::vector<std::thread> workers_;
    std::mutex mutex_;
    std::vector<std::shared_ptr<clientConn>> clients_;
    u16 nextPacketId_ = 1;
    std::string lastWillTopic_;
    std::string lastWillPayload_;
    int lastWillQos_ = -1;
    bool lastWillRetain_ = false;
    std::atomic<int> connects_{0};
    std::atomic<int> subscribes_{0};
    std::atomic<int> unsubscribes_{0};
    std::atomic<int> publishes_{0};
    std::atomic<int> pings_{0};
    std::atomic<int> disconnects_{0};
    std::atomic<int> pubrecs_{0};
    std::atomic<int> pubrels_{0};
    std::atomic<int> pubcomps_{0};
    std::atomic<bool> duplicateQos2_{false};
    std::atomic<bool> fragmentPublish_{false};
};

void testRemainingLength() {
    struct boundary {
        u32 value;
        usize bytes;
        u8 wire[4];
    };
    const boundary boundaries[] = {
        {0u, 1u, {0x00u, 0u, 0u, 0u}},
        {127u, 1u, {0x7Fu, 0u, 0u, 0u}},
        {128u, 2u, {0x80u, 0x01u, 0u, 0u}},
        {16383u, 2u, {0xFFu, 0x7Fu, 0u, 0u}},
        {16384u, 3u, {0x80u, 0x80u, 0x01u, 0u}},
        {2097151u, 3u, {0xFFu, 0xFFu, 0x7Fu, 0u}},
        {2097152u, 4u, {0x80u, 0x80u, 0x80u, 0x01u}},
        {268435455u, 4u, {0xFFu, 0xFFu, 0xFFu, 0x7Fu}},
    };
    for (const boundary& item : boundaries) {
        u8 encoded[4] = {0u, 0u, 0u, 0u};
        usize encodedSize = 0;
        check(mqttEncodeRemainingLength(item.value, encoded,
                                        &encodedSize) == mqttError::ok,
              "encode remaining length ok");
        check(encodedSize == item.bytes, "remaining length byte count");
        for (usize i = 0; i < item.bytes; ++i) {
            check(encoded[i] == item.wire[i], "remaining length bytes");
        }
        u32 decoded = 0;
        usize consumed = 0;
        check(mqttDecodeRemainingLength(encoded, encodedSize, &decoded,
                                        &consumed) == mqttError::ok,
              "decode remaining length ok");
        check(decoded == item.value && consumed == encodedSize,
              "remaining length roundtrip");
    }
    u8 overflow[4] = {0u, 0u, 0u, 0u};
    usize overflowSize = 0;
    check(mqttEncodeRemainingLength(268435456u, overflow, &overflowSize) ==
              mqttError::remainingLengthOverflow,
          "encode remaining length overflow");
    const u8 fiveBytes[5] = {0x80u, 0x80u, 0x80u, 0x80u, 0x01u};
    u32 value = 0;
    usize consumed = 0;
    check(mqttDecodeRemainingLength(fiveBytes, 5u, &value, &consumed) ==
              mqttError::remainingLengthOverflow,
          "decode five byte remaining length");
    const u8 fourCont[4] = {0xFFu, 0xFFu, 0xFFu, 0xFFu};
    check(mqttDecodeRemainingLength(fourCont, 4u, &value, &consumed) ==
              mqttError::remainingLengthOverflow,
          "decode four continuation bytes");
    const u8 truncated[1] = {0x80u};
    check(mqttDecodeRemainingLength(truncated, 1u, &value, &consumed) ==
              mqttError::incomplete,
          "decode truncated remaining length");
}

void testConnectCodec() {
    mqttPacket connect;
    connect.type = mqttPacketType::connect;
    connect.cleanSession = true;
    connect.keepAliveSeconds = 60u;
    connect.clientId.clear();
    (void)connect.clientId.append("client-1");
    connect.willFlag = true;
    connect.willTopic.clear();
    (void)connect.willTopic.append("will/topic");
    connect.willPayload = ftl::string("\0bye", 4);
    connect.willQos = mqttQos::atLeastOnce;
    connect.willRetain = true;
    connect.usernameFlag = true;
    connect.username.clear();
    (void)connect.username.append("user");
    connect.passwordFlag = true;
    connect.password = ftl::string("p\0w", 3);

    std::string wire;
    check(encodePacket(connect, &wire) == mqttError::ok, "connect encode");
    check(!wire.empty() && static_cast<u8>(wire[0]) == 0x10u,
          "connect fixed header");

    mqttPacket decoded;
    usize consumed = 0;
    check(decodePacket(wire, &decoded, &consumed) == mqttError::ok,
          "connect decode");
    check(consumed == wire.size(), "connect consumed");
    check(decoded.type == mqttPacketType::connect &&
              decoded.protocolName == "MQTT" &&
              decoded.protocolLevel == 4u &&
              decoded.cleanSession && decoded.keepAliveSeconds == 60u &&
              decoded.clientId == "client-1" && decoded.willFlag &&
              decoded.willTopic == "will/topic" &&
              decoded.willPayload.size() == 4u &&
              decoded.willPayload.data()[0] == '\0' &&
              decoded.willQos == mqttQos::atLeastOnce &&
              decoded.willRetain && decoded.usernameFlag &&
              decoded.passwordFlag && decoded.username == "user" &&
              decoded.password.size() == 3u &&
              decoded.password.data()[1] == '\0',
          "connect fields roundtrip");

    mqttPacket minimal;
    minimal.type = mqttPacketType::connect;
    minimal.cleanSession = true;
    minimal.clientId.clear();
    (void)minimal.clientId.append("c");
    minimal.keepAliveSeconds = 0u;
    check(encodePacket(minimal, &wire) == mqttError::ok,
          "minimal connect encode");
    check(decodePacket(wire, &decoded) == mqttError::ok &&
              decoded.clientId == "c" && !decoded.willFlag &&
              !decoded.usernameFlag && !decoded.passwordFlag,
          "minimal connect roundtrip");

    mqttPacket invalid = minimal;
    invalid.cleanSession = false;
    invalid.clientId.clear();
    check(encodePacket(invalid, &wire) == mqttError::invalidArgument,
          "empty persistent clientId rejected");

    invalid = minimal;
    invalid.passwordFlag = true;
    invalid.password.clear();
    (void)invalid.password.append("secret");
    check(encodePacket(invalid, &wire) == mqttError::invalidFlags,
          "password without username rejected");

    invalid = minimal;
    invalid.protocolLevel = 3u;
    check(encodePacket(invalid, &wire) == mqttError::malformed,
          "protocol level rejected");

    invalid = minimal;
    invalid.clientId = ftl::string("a\0b", 3);
    check(encodePacket(invalid, &wire) == mqttError::invalidUtf8,
          "NUL clientId rejected");

    // Mutate encoded minimal connect: level at offset 8, flags at 9.
    // Layout: 1 fixed + 1 length + 2+4 protocol + level + flags + keepalive.
    {
        std::string raw;
        check(encodePacket(minimal, &raw) == mqttError::ok,
              "minimal connect wire");
        raw[8] = static_cast<char>(3);
        check(decodePacket(raw, &decoded) == mqttError::malformed,
              "decode bad protocol level");
        raw = wire;
        check(encodePacket(minimal, &raw) == mqttError::ok,
              "minimal connect wire reset");
        raw[9] = static_cast<char>(0x01);
        check(decodePacket(raw, &decoded) == mqttError::invalidFlags,
              "decode reserved connect bit");
        check(encodePacket(minimal, &raw) == mqttError::ok,
              "minimal connect wire reset 2");
        raw[9] = static_cast<char>(0x42);
        check(decodePacket(raw, &decoded) == mqttError::invalidFlags,
              "decode password flag without username");
        check(encodePacket(minimal, &raw) == mqttError::ok,
              "minimal connect wire reset 3");
        raw[14] = static_cast<char>(0xFF);
        check(decodePacket(raw, &decoded) == mqttError::invalidUtf8,
              "decode invalid clientId utf8");
    }

    const u8 emptyPersistent[] = {
        0x10u, 0x0Cu, 0x00u, 0x04u, 'M', 'Q', 'T', 'T',
        0x04u, 0x00u, 0x00u, 0x3Cu, 0x00u, 0x00u
    };
    check(mqttDecode(emptyPersistent, sizeof(emptyPersistent), &decoded) ==
              mqttError::malformed,
          "decode empty persistent clientId");

    mqttPacket connack;
    connack.type = mqttPacketType::connack;
    connack.sessionPresent = true;
    connack.connectReturnCode = 0u;
    check(encodePacket(connack, &wire) == mqttError::ok,
          "connack encode");
    check(decodePacket(wire, &decoded) == mqttError::ok &&
              decoded.sessionPresent && decoded.connectReturnCode == 0u,
          "connack roundtrip");

    connack.sessionPresent = false;
    connack.connectReturnCode = 5u;
    check(encodePacket(connack, &wire) == mqttError::ok &&
              decodePacket(wire, &decoded) == mqttError::ok &&
              !decoded.sessionPresent && decoded.connectReturnCode == 5u,
          "connack refused roundtrip");

    connack.connectReturnCode = 6u;
    check(encodePacket(connack, &wire) == mqttError::invalidReturnCode,
          "connack bad code encode");

    const u8 badConnackCode[] = {0x20u, 0x02u, 0x00u, 0x06u};
    check(mqttDecode(badConnackCode, sizeof(badConnackCode), &decoded) ==
              mqttError::invalidReturnCode,
          "connack bad code decode");
    const u8 badConnackFlags[] = {0x20u, 0x02u, 0x02u, 0x00u};
    check(mqttDecode(badConnackFlags, sizeof(badConnackFlags), &decoded) ==
              mqttError::invalidFlags,
          "connack reserved flags decode");
    const u8 refusedWithSession[] = {0x20u, 0x02u, 0x01u, 0x05u};
    check(mqttDecode(refusedWithSession, sizeof(refusedWithSession),
                     &decoded) == mqttError::invalidFlags,
          "connack refused with session present");
}

void testPublishCodec() {
    mqttPacket publish;
    publish.type = mqttPacketType::publish;
    publish.topic.clear();
    (void)publish.topic.append("a/b");
    publish.payload = ftl::string("x\0y", 3);
    publish.qos = mqttQos::atMostOnce;
    std::string wire;
    check(encodePacket(publish, &wire) == mqttError::ok,
          "publish qos0 encode");
    mqttPacket decoded;
    check(decodePacket(wire, &decoded) == mqttError::ok &&
              decoded.topic == "a/b" && decoded.payload.size() == 3u &&
              decoded.payload.data()[1] == '\0' &&
              decoded.qos == mqttQos::atMostOnce &&
              decoded.packetId == 0u,
          "publish qos0 roundtrip");

    publish.qos = mqttQos::atLeastOnce;
    publish.packetId = 77u;
    publish.dup = true;
    publish.retain = true;
    check(encodePacket(publish, &wire) == mqttError::ok,
          "publish qos1 encode");
    check((static_cast<u8>(wire[0]) & 0x0Fu) == 0x0Bu,
          "publish qos1 flags");
    check(decodePacket(wire, &decoded) == mqttError::ok &&
              decoded.qos == mqttQos::atLeastOnce &&
              decoded.packetId == 77u && decoded.dup && decoded.retain &&
              decoded.payload == publish.payload,
          "publish qos1 roundtrip");

    publish.qos = mqttQos::exactlyOnce;
    publish.packetId = 5u;
    publish.dup = false;
    check(encodePacket(publish, &wire) == mqttError::ok &&
              decodePacket(wire, &decoded) == mqttError::ok &&
              decoded.qos == mqttQos::exactlyOnce &&
              decoded.packetId == 5u,
          "publish qos2 roundtrip");

    publish.qos = mqttQos::atLeastOnce;
    publish.packetId = 0u;
    check(encodePacket(publish, &wire) == mqttError::invalidPacketId,
          "publish qos1 zero packetId rejected");

    publish.packetId = 3u;
    publish.qos = static_cast<mqttQos>(3);
    check(encodePacket(publish, &wire) == mqttError::invalidQos,
          "publish qos3 rejected");

    publish.qos = mqttQos::atMostOnce;
    publish.dup = true;
    check(encodePacket(publish, &wire) == mqttError::invalidFlags,
          "publish qos0 dup rejected");

    publish.qos = mqttQos::atMostOnce;
    publish.dup = false;
    publish.topic.clear();
    (void)publish.topic.append("a/+");
    check(encodePacket(publish, &wire) == mqttError::invalidTopic,
          "publish wildcard topic rejected");

    publish.topic.clear();
    check(encodePacket(publish, &wire) == mqttError::invalidTopic,
          "publish empty topic rejected");

    const u8 qos3Flags[] = {0x36u, 2u, 0, 1, 'a', 0, 1};
    check(mqttDecode(qos3Flags, sizeof(qos3Flags), &decoded) ==
              mqttError::invalidQos,
          "decode publish qos3");

    const u8 zeroPacketId[] = {0x32u, 5u, 0, 1, 'a', 0, 0};
    check(mqttDecode(zeroPacketId, sizeof(zeroPacketId), &decoded) ==
              mqttError::invalidPacketId,
          "decode publish qos1 zero packetId");
}

void testAckSubscribeCodec() {
    std::string wire;
    mqttPacket decoded;
    const mqttPacketType ackTypes[] = {
        mqttPacketType::puback, mqttPacketType::pubrec,
        mqttPacketType::pubrel, mqttPacketType::pubcomp
    };
    for (mqttPacketType type : ackTypes) {
        mqttPacket ack;
        ack.type = type;
        ack.packetId = 42u;
        check(encodePacket(ack, &wire) == mqttError::ok, "ack encode");
        if (type == mqttPacketType::pubrel) {
            check(static_cast<u8>(wire[0]) == 0x62u, "pubrel flags");
        }
        check(decodePacket(wire, &decoded) == mqttError::ok &&
                  decoded.type == type && decoded.packetId == 42u,
              "ack roundtrip");
        ack.packetId = 0u;
        check(encodePacket(ack, &wire) == mqttError::invalidPacketId,
              "ack zero packetId encode");
    }
    const u8 badPubrelFlags[] = {0x60u, 2u, 0u, 1u};
    check(mqttDecode(badPubrelFlags, sizeof(badPubrelFlags), &decoded) ==
              mqttError::invalidFlags,
          "pubrel bad flags decode");

    mqttPacket unsubscribe;
    unsubscribe.type = mqttPacketType::unsubscribe;
    unsubscribe.packetId = 15u;
    mqttTopicSubscription filter;
    filter.filter.clear();
    (void)filter.filter.append("a/+/b");
    check(unsubscribe.subscriptions.push_back(filter),
          "unsubscribe push");
    check(encodePacket(unsubscribe, &wire) == mqttError::ok &&
              static_cast<u8>(wire[0]) == 0xA2u,
          "unsubscribe encode");
    check(decodePacket(wire, &decoded) == mqttError::ok &&
              decoded.type == mqttPacketType::unsubscribe &&
              decoded.packetId == 15u &&
              decoded.subscriptions.size() == 1u &&
              decoded.subscriptions[0].filter == "a/+/b",
          "unsubscribe roundtrip");

    mqttPacket unsuback;
    unsuback.type = mqttPacketType::unsuback;
    unsuback.packetId = 15u;
    check(encodePacket(unsuback, &wire) == mqttError::ok &&
              decodePacket(wire, &decoded) == mqttError::ok &&
              decoded.type == mqttPacketType::unsuback &&
              decoded.packetId == 15u,
          "unsuback roundtrip");

    mqttPacket subscribe;
    subscribe.type = mqttPacketType::subscribe;
    subscribe.packetId = 9u;
    const char* filters[] = {"a/b", "sensors/+/temp", "alerts/#"};
    const mqttQos qoses[] = {
        mqttQos::atMostOnce, mqttQos::atLeastOnce, mqttQos::exactlyOnce
    };
    for (int i = 0; i < 3; ++i) {
        mqttTopicSubscription sub;
        sub.filter.clear();
        (void)sub.filter.append(filters[i]);
        sub.qos = qoses[i];
        check(subscribe.subscriptions.push_back(sub), "subscribe push");
    }
    check(encodePacket(subscribe, &wire) == mqttError::ok &&
              static_cast<u8>(wire[0]) == 0x82u,
          "subscribe encode");
    check(decodePacket(wire, &decoded) == mqttError::ok &&
              decoded.packetId == 9u && decoded.subscriptions.size() == 3u &&
              decoded.subscriptions[0].filter == "a/b" &&
              decoded.subscriptions[1].qos == mqttQos::atLeastOnce &&
              decoded.subscriptions[2].filter == "alerts/#" &&
              decoded.subscriptions[2].qos == mqttQos::exactlyOnce,
          "subscribe roundtrip");

    mqttTopicSubscription badFilter;
    badFilter.filter.clear();
    (void)badFilter.filter.append("a/#/b");
    subscribe.subscriptions.clear();
    check(subscribe.subscriptions.push_back(badFilter),
          "bad filter push");
    check(encodePacket(subscribe, &wire) == mqttError::invalidTopicFilter,
          "subscribe bad filter encode");

    subscribe.subscriptions.clear();
    check(encodePacket(subscribe, &wire) == mqttError::invalidArgument,
          "subscribe empty rejected");

    mqttPacket suback;
    suback.type = mqttPacketType::suback;
    suback.packetId = 9u;
    check(suback.returnCodes.push_back(0u) &&
              suback.returnCodes.push_back(1u) &&
              suback.returnCodes.push_back(2u) &&
              suback.returnCodes.push_back(0x80u),
          "suback push");
    check(encodePacket(suback, &wire) == mqttError::ok &&
              decodePacket(wire, &decoded) == mqttError::ok &&
              decoded.packetId == 9u &&
              decoded.returnCodes.size() == 4u &&
              decoded.returnCodes[2] == 2u &&
              decoded.returnCodes[3] == 0x80u,
          "suback roundtrip");
    suback.returnCodes.clear();
    check(suback.returnCodes.push_back(3u), "suback bad push");
    check(encodePacket(suback, &wire) == mqttError::invalidReturnCode,
          "suback bad code encode");
    const u8 badSubackCode[] = {0x90u, 3u, 0u, 1u, 3u};
    check(mqttDecode(badSubackCode, sizeof(badSubackCode), &decoded) ==
              mqttError::invalidReturnCode,
          "suback bad code decode");
}

void testControlAndLimits() {
    std::string wire;
    mqttPacket decoded;
    const mqttPacketType controls[] = {
        mqttPacketType::pingreq, mqttPacketType::pingresp,
        mqttPacketType::disconnect
    };
    for (mqttPacketType type : controls) {
        mqttPacket packet;
        packet.type = type;
        check(encodePacket(packet, &wire) == mqttError::ok,
              "control encode");
        check(decodePacket(wire, &decoded) == mqttError::ok &&
                  decoded.type == type,
              "control roundtrip");
    }
    const u8 pingWithBody[] = {0xC0u, 0x01u, 0x00u};
    check(mqttDecode(pingWithBody, sizeof(pingWithBody), &decoded) ==
              mqttError::malformed,
          "pingreq with body malformed");

    const u8 fixedHeaderMutations[][2] = {
        {0x00u, 0x00u},
        {0xF0u, 0x00u},
        {0x11u, 0x00u},
        {0x60u, 0x02u},
        {0x80u, 0x02u},
    };
    for (const auto& item : fixedHeaderMutations) {
        const u8 raw[] = {item[0], item[1], 0x00u, 0x00u};
        const mqttError status = mqttDecode(raw, sizeof(raw), &decoded);
        check(status == mqttError::invalidType ||
                  status == mqttError::invalidFlags,
              "fixed header type/flags rejected");
    }

    mqttPacket publish;
    publish.type = mqttPacketType::publish;
    publish.topic.clear();
    (void)publish.topic.append("x");
    publish.payload.clear();
    (void)publish.payload.append("data");
    for (int i = 0; i < 500; ++i) {
        (void)publish.payload.push_back('a');
    }
    check(encodePacket(publish, &wire, 100u) == mqttError::packetTooLarge,
          "encode max packet size");
    check(encodePacket(publish, &wire) == mqttError::ok,
          "encode large packet");
    check(decodePacket(wire, &decoded, nullptr, 100u) ==
              mqttError::packetTooLarge,
          "decode max packet size");

    mqttPacket connect;
    connect.type = mqttPacketType::connect;
    connect.cleanSession = true;
    connect.clientId.clear();
    (void)connect.clientId.append("partial-client");
    std::string connectWire;
    check(encodePacket(connect, &connectWire) == mqttError::ok,
          "partial connect encode");
    for (size_t cut = 0; cut < connectWire.size(); ++cut) {
        mqttPacket partial;
        check(decodePacket(connectWire.substr(0, cut), &partial) ==
                  mqttError::incomplete,
              "connect partial feed");
    }
    mqttPacket qos1Publish = publish;
    qos1Publish.qos = mqttQos::atLeastOnce;
    qos1Publish.packetId = 8u;
    std::string publishWire;
    check(encodePacket(qos1Publish, &publishWire) == mqttError::ok,
          "partial publish encode");
    for (size_t cut = 0; cut < publishWire.size(); ++cut) {
        mqttPacket partial;
        check(decodePacket(publishWire.substr(0, cut), &partial) ==
                  mqttError::incomplete,
              "publish partial feed");
    }
    mqttPacket subscribe;
    subscribe.type = mqttPacketType::subscribe;
    subscribe.packetId = 4u;
    mqttTopicSubscription sub;
    sub.filter.clear();
    (void)sub.filter.append("a/+/b");
    sub.qos = mqttQos::atLeastOnce;
    check(subscribe.subscriptions.push_back(sub), "subscribe partial push");
    std::string subscribeWire;
    check(encodePacket(subscribe, &subscribeWire) == mqttError::ok,
          "partial subscribe encode");
    for (size_t cut = 0; cut < subscribeWire.size(); ++cut) {
        mqttPacket partial;
        check(decodePacket(subscribeWire.substr(0, cut), &partial) ==
                  mqttError::incomplete,
              "subscribe partial feed");
    }

    mqttPacket truncated;
    const std::string declared = "\x30\x7F" "abc";
    check(decodePacket(declared, &truncated) == mqttError::incomplete,
          "declared body incomplete");
}

void testValidation() {
    check(mqttValidateUtf8("hello", 5u), "utf8 ascii");
    const std::string cyrillic("\xD0\xBF\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82");
    check(mqttValidateUtf8(cyrillic.data(), cyrillic.size()),
          "utf8 cyrillic");
    const std::string emoji("\xF0\x9F\x98\x80");
    check(mqttValidateUtf8(emoji.data(), emoji.size()), "utf8 emoji");
    check(mqttValidateUtf8("", 0u), "utf8 empty");

    const std::string nul("a\0b", 3u);
    check(!mqttValidateUtf8(nul.data(), nul.size()), "utf8 NUL rejected");
    const std::string overlong("\xC0\x80", 2u);
    check(!mqttValidateUtf8(overlong.data(), overlong.size()),
          "utf8 overlong rejected");
    const std::string surrogate("\xED\xA0\x80", 3u);
    check(!mqttValidateUtf8(surrogate.data(), surrogate.size()),
          "utf8 surrogate rejected");
    const std::string tooHigh("\xF4\x90\x80\x80", 4u);
    check(!mqttValidateUtf8(tooHigh.data(), tooHigh.size()),
          "utf8 max rejected");
    const std::string lone("\x80", 1u);
    check(!mqttValidateUtf8(lone.data(), lone.size()),
          "utf8 lone continuation rejected");
    const std::string cut2("\xC2", 1u);
    check(!mqttValidateUtf8(cut2.data(), cut2.size()),
          "utf8 truncated rejected");
    const std::string ff("\xFF", 1u);
    check(!mqttValidateUtf8(ff.data(), ff.size()), "utf8 FF rejected");

    check(mqttValidateTopicName("a/b", 3u), "topic name valid");
    check(mqttValidateTopicName(cyrillic.data(), cyrillic.size()),
          "topic name unicode valid");
    check(!mqttValidateTopicName("", 0u), "topic name empty");
    check(!mqttValidateTopicName("a/+/b", 5u), "topic name plus rejected");
    check(!mqttValidateTopicName("a/#", 3u), "topic name hash rejected");
    const std::string badTopic("a/\xFF", 3u);
    check(!mqttValidateTopicName(badTopic.data(), badTopic.size()),
          "topic name bad utf8");

    check(mqttValidateTopicFilter("#", 1u), "filter hash");
    check(mqttValidateTopicFilter("+", 1u), "filter plus");
    check(mqttValidateTopicFilter("a/#", 3u), "filter a/#");
    check(mqttValidateTopicFilter("a/+/b", 5u), "filter a/+/b");
    check(mqttValidateTopicFilter("+/+/#", 5u), "filter +/+/#");
    check(!mqttValidateTopicFilter("", 0u), "filter empty");
    check(!mqttValidateTopicFilter("a/#/b", 5u), "filter hash middle");
    check(!mqttValidateTopicFilter("a#", 2u), "filter hash suffix");
    check(!mqttValidateTopicFilter("a+b", 3u), "filter plus suffix");
    check(!mqttValidateTopicFilter("a/+b", 4u), "filter plus level");
    check(!mqttValidateTopicFilter("a/b+", 4u), "filter plus tail");
    check(!mqttValidateTopicFilter("#/a", 3u), "filter hash prefix");
    check(!mqttValidateTopicFilter("a/++", 4u), "filter double plus");
    std::string longFilter(65536u, 'a');
    check(!mqttValidateTopicFilter(longFilter.data(), longFilter.size()),
          "filter too long");

    check(mqttTopicMatches("a/#", "a"), "match a/# with a");
    check(mqttTopicMatches("a/#", "a/b/c"), "match a/# with deep");
    check(mqttTopicMatches("a/+", "a/b"), "match a/+");
    check(!mqttTopicMatches("a/+", "a"), "no match a/+ with a");
    check(!mqttTopicMatches("a/+", "a/b/c"), "no match a/+ deep");
    check(mqttTopicMatches("#", "anything/here"), "match #");
    check(mqttTopicMatches("+/+", "/finance"), "match +/+ empty level");
    check(mqttTopicMatches("sport/tennis/#", "sport/tennis/player1"),
          "match sport tennis");
    check(!mqttTopicMatches("#", "$SYS/x"), "no match # against $SYS");
    check(!mqttTopicMatches("+/x", "$SYS/x"), "no match + against $SYS");
    check(!mqttTopicMatches("a/b", "a/c"), "no match different");
}

void testClient() {
    mqttTestBroker broker;
    mqttClient c1;
    c1.set.host("127.0.0.1").port(broker.port()).clientId("c1")
        .timeout(2000);
    check(c1.connect() == mqttError::ok, "c1 connect");
    check(c1.isConnected(), "c1 connected");
    check(broker.connects() == 1, "broker connect count");
    check(c1.connackReturnCode() == 0u && !c1.sessionPresent(),
          "c1 connack");

    mqttClient c2;
    c2.set.host("localhost").port(broker.port()).clientId("c2")
        .timeout(2000);
    check(c2.connect() == mqttError::ok, "c2 connect");

    mqttSuback suback;
    u16 subId = 0;
    check(c2.subscribe("sensors/+/temp", mqttQos::atLeastOnce, &suback,
                       &subId) == mqttError::ok,
          "c2 subscribe");
    check(suback.ok() && suback.returnCodes.size() == 1u &&
              suback.returnCodes[0] == 1u && subId != 0u &&
              suback.packetId == subId && broker.subscribes() == 1,
          "suback fields");

    u16 pubId = 0;
    check(c1.publish("sensors/room1/temp", "21.5",
                     mqttQos::atLeastOnce, false, &pubId) == mqttError::ok,
          "c1 publish qos1");
    check(pubId != 0u && broker.publishes() == 1, "publish packet id");
    mqttMessage message;
    check(c2.receive(&message, 2000) == mqttError::ok, "c2 receive qos1");
    check(message.topic == "sensors/room1/temp" &&
              message.payload == "21.5" &&
              message.qos == mqttQos::atLeastOnce && !message.retain &&
              message.packetId != 0u,
          "received qos1 message");

    u16 qos0Id = 123u;
    check(c1.publish("sensors/room1/temp", "22", mqttQos::atMostOnce,
                     true, &qos0Id) == mqttError::ok,
          "c1 publish qos0");
    check(qos0Id == 0u, "qos0 packet id zero");
    check(c2.receive(&message, 2000) == mqttError::ok,
          "c2 receive qos0");
    check(message.payload == "22" && message.qos == mqttQos::atMostOnce &&
              message.retain && message.packetId == 0u,
          "received qos0 message");

    check(c2.subscribe("alerts/#", mqttQos::atMostOnce, &suback) ==
              mqttError::ok &&
              suback.returnCodes.size() == 1u &&
              suback.returnCodes[0] == 0u,
          "c2 wildcard subscribe");
    check(c1.publish("alerts/fire/floor1", "hot", mqttQos::atMostOnce) ==
              mqttError::ok,
          "publish wildcard match");
    check(c2.receive(&message, 2000) == mqttError::ok &&
              message.topic == "alerts/fire/floor1" &&
              message.payload == "hot",
          "receive wildcard message");

    const char binaryPayload[] = {'a', '\0', 'b'};
    check(c1.publish("alerts/bin", binaryPayload, 3u,
                     mqttQos::atMostOnce) == mqttError::ok,
          "publish binary payload");
    check(c2.receive(&message, 2000) == mqttError::ok &&
              message.topic == "alerts/bin" && message.payload.size() == 3u &&
              message.payload.data()[1] == '\0',
          "receive binary payload");

    u16 unsubId = 0;
    check(c2.unsubscribe("sensors/+/temp", &unsubId) == mqttError::ok &&
              unsubId != 0u && broker.unsubscribes() == 1,
          "c2 unsubscribe");
    check(c1.publish("sensors/room1/temp", "99", mqttQos::atMostOnce) ==
              mqttError::ok,
          "publish after unsubscribe");
    check(c2.receive(&message, 150) == mqttError::timeout,
          "no message after unsubscribe");
    check(c1.publish("alerts/x", "y", mqttQos::atMostOnce) ==
              mqttError::ok &&
              c2.receive(&message, 2000) == mqttError::ok &&
              message.payload == "y",
          "other subscription still active");

    check(c2.subscribe("denied", mqttQos::atMostOnce, &suback) ==
              mqttError::subscribeFailed,
          "subscribe denied");
    check(!suback.ok() && suback.returnCodes.size() == 1u &&
              suback.returnCodes[0] == 0x80u,
          "denied suback code");

    const int pingsBefore = broker.pings();
    check(c1.ping() == mqttError::ok, "explicit ping");
    check(broker.pings() == pingsBefore + 1, "broker ping count");

    mqttClient c3;
    c3.set.host("127.0.0.1").port(broker.port()).clientId("c3")
        .timeout(2000).keepAliveSeconds(1u);
    check(c3.connect() == mqttError::ok, "c3 keepalive connect");
    std::this_thread::sleep_for(std::chrono::milliseconds(550));
    const int keepPingsBefore = broker.pings();
    check(c3.poll(1000) == mqttError::ok, "c3 poll keepalive");
    check(broker.pings() >= keepPingsBefore + 1, "keepalive ping sent");
    check(c3.isConnected(), "keepalive still connected");
    check(c3.disconnect() == mqttError::ok, "c3 disconnect");
    check(!c3.isConnected(), "c3 disconnected");
    for (int i = 0; i < 50 && broker.disconnects() < 1; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    check(broker.disconnects() >= 1, "broker disconnect count");

    mqttClient cWill;
    cWill.set.host("127.0.0.1").port(broker.port()).clientId("cwill")
        .timeout(2000).willTopic("will/c1").willPayload("bye")
        .willQos(mqttQos::atLeastOnce).willRetain(true)
        .username("user").password("pass");
    check(cWill.connect() == mqttError::ok, "will client connect");
    check(broker.lastWillTopic() == "will/c1" &&
              broker.lastWillPayload() == "bye" &&
              broker.lastWillQos() == 1 && broker.lastWillRetain(),
          "will fields on wire");
    check(cWill.disconnect() == mqttError::ok, "will client disconnect");

    mqttClient rejected;
    rejected.set.host("127.0.0.1").port(broker.port())
        .clientId("rejected").timeout(2000);
    check(rejected.connect() == mqttError::connackRefused,
          "connack refused");
    check(rejected.connackReturnCode() == 5u && !rejected.isConnected(),
          "connack refused code");

    mqttClient malformed;
    malformed.set.host("127.0.0.1").port(broker.port())
        .clientId("malformed").timeout(2000);
    check(malformed.connect() != mqttError::ok &&
              !malformed.isConnected(),
          "malformed connack rejected");

    mqttClient smallLimit;
    smallLimit.set.host("127.0.0.1").port(broker.port())
        .clientId("small").timeout(2000).maxPacketSize(32u);
    check(smallLimit.connect() == mqttError::ok, "small limit connect");
    std::string bigPayload(100u, 'z');
    check(smallLimit.publish("x", bigPayload.c_str(), mqttQos::atMostOnce) ==
              mqttError::packetTooLarge,
          "client publish packet limit");
    check(smallLimit.lastError() == mqttError::packetTooLarge,
          "client last error");
    check(smallLimit.disconnect() == mqttError::ok,
          "small limit disconnect");

    mqttClient disconnected;
    check(disconnected.publish("x", "y", mqttQos::atMostOnce) ==
              mqttError::notConnected,
          "publish not connected");
    check(disconnected.subscribe("x", mqttQos::atMostOnce) ==
              mqttError::notConnected,
          "subscribe not connected");
    check(disconnected.disconnect() == mqttError::notConnected,
          "disconnect not connected");

    check(c1.disconnect() == mqttError::ok, "c1 disconnect");
    check(c2.disconnect() == mqttError::ok, "c2 disconnect");

    mqttTestBroker silent(true);
    mqttClient timed;
    timed.set.host("127.0.0.1").port(silent.port()).clientId("timed")
        .timeout(150);
    check(timed.connect() == mqttError::timeout, "connect timeout");
    check(!timed.isConnected(), "timeout disconnected");

    mqttClient refusedConn;
    refusedConn.set.host("127.0.0.1").port(1).timeout(150);
    const mqttError refused = refusedConn.connect();
    check(refused == mqttError::connectFailed || refused == mqttError::timeout,
          "connect refused");

    mqttClient emptyHost;
    emptyHost.set.host("").timeout(100);
    check(emptyHost.connect() == mqttError::invalidArgument,
          "empty host rejected");
}

void testQos2() {
    mqttTestBroker broker;
    mqttClient publisher;
    publisher.set.host("127.0.0.1").port(broker.port()).clientId("qpub")
        .timeout(3000);
    check(publisher.connect() == mqttError::ok, "qos2 publisher connect");
    mqttClient subscriber;
    subscriber.set.host("127.0.0.1").port(broker.port()).clientId("qsub")
        .timeout(3000);
    check(subscriber.connect() == mqttError::ok, "qos2 subscriber connect");

    mqttSuback suback;
    check(subscriber.subscribe("qos2/#", mqttQos::exactlyOnce, &suback) ==
              mqttError::ok &&
              suback.returnCodes.size() == 1u &&
              suback.returnCodes[0] == 2u,
          "qos2 subscribe");

    u16 pubId = 0;
    check(publisher.publish("qos2/topic", "payload-qos2",
                            mqttQos::exactlyOnce, false,
                            &pubId) == mqttError::ok &&
              pubId != 0u,
          "qos2 publish outbound");
    check(broker.publishes() == 1 && broker.pubrels() >= 1,
          "qos2 outbound handshake");

    mqttMessage message;
    check(subscriber.receive(&message, 3000) == mqttError::ok,
          "qos2 receive inbound");
    check(message.topic == "qos2/topic" &&
              message.payload == "payload-qos2" &&
              message.qos == mqttQos::exactlyOnce &&
              message.packetId != 0u && !message.dup,
          "qos2 inbound fields");
    check(subscriber.receive(&message, 150) == mqttError::timeout,
          "qos2 exactly once");
    for (int i = 0;
         i < 100 && (broker.pubrecs() < 1 || broker.pubcomps() < 1); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    check(broker.pubrecs() >= 1 && broker.pubcomps() >= 1,
          "qos2 inbound handshake");

    broker.setDuplicateQos2(true);
    broker.setFragmentPublish(true);
    check(publisher.publish("qos2/dup", "dup-payload",
                            mqttQos::exactlyOnce) == mqttError::ok,
          "qos2 duplicate publish");
    check(subscriber.receive(&message, 3000) == mqttError::ok &&
              message.topic == "qos2/dup" &&
              message.payload == "dup-payload" &&
              message.qos == mqttQos::exactlyOnce,
          "qos2 duplicate delivers once");
    check(subscriber.receive(&message, 250) == mqttError::timeout,
          "qos2 duplicate suppressed");
    check(broker.pubrecs() >= 3, "qos2 duplicate pubrec count");
    broker.setDuplicateQos2(false);

    check(publisher.publish("qos2/frag", "frag-payload",
                            mqttQos::exactlyOnce) == mqttError::ok,
          "qos2 fragmented publish");
    check(subscriber.receive(&message, 3000) == mqttError::ok &&
              message.topic == "qos2/frag" &&
              message.payload == "frag-payload" &&
              message.qos == mqttQos::exactlyOnce,
          "qos2 fragmented partial read");
    check(subscriber.receive(&message, 150) == mqttError::timeout,
          "qos2 fragmented once");
    broker.setFragmentPublish(false);

    check(subscriber.unsubscribe("qos2/#") == mqttError::ok,
          "qos2 unsubscribe");
    check(subscriber.disconnect() == mqttError::ok,
          "qos2 subscriber disconnect");
    check(publisher.disconnect() == mqttError::ok,
          "qos2 publisher disconnect");
}

} // namespace

int main() {
    std::signal(SIGPIPE, SIG_IGN);
    testRemainingLength();
    testConnectCodec();
    testPublishCodec();
    testAckSubscribeCodec();
    testControlAndLimits();
    testValidation();
    testClient();
    testQos2();
    std::printf("MqttTest: %d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
