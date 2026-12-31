#include "protocol/dns.hpp"

#include <arpa/inet.h>
#include <atomic>
#include <cerrno>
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
        std::fprintf(stderr, "DNS CHECK failed: %s\n", message);
    }
}

void putU16(std::vector<uint8_t>& out, uint16_t value) {
    out.push_back(static_cast<uint8_t>((value >> 8u) & 0xFFu));
    out.push_back(static_cast<uint8_t>(value & 0xFFu));
}

uint16_t readU16(const uint8_t* data) {
    return static_cast<uint16_t>(
        (static_cast<uint16_t>(data[0]) << 8u) |
        static_cast<uint16_t>(data[1]));
}

void putU32(std::vector<uint8_t>& out, uint32_t value) {
    out.push_back(static_cast<uint8_t>((value >> 24u) & 0xFFu));
    out.push_back(static_cast<uint8_t>((value >> 16u) & 0xFFu));
    out.push_back(static_cast<uint8_t>((value >> 8u) & 0xFFu));
    out.push_back(static_cast<uint8_t>(value & 0xFFu));
}

void appendName(std::vector<uint8_t>& out, const char* name) {
    const char* cursor = name;
    while (*cursor != '\0') {
        const char* start = cursor;
        size_t length = 0;
        while (*cursor != '\0' && *cursor != '.') {
            ++cursor;
            ++length;
        }
        out.push_back(static_cast<uint8_t>(length));
        out.insert(out.end(), start, cursor);
        if (*cursor == '.') {
            ++cursor;
        }
    }
    out.push_back(0u);
}

std::vector<uint8_t> makeReply(const std::vector<uint8_t>& query,
                               uint16_t flags, uint16_t answerCount) {
    std::vector<uint8_t> bytes;
    putU16(bytes, readU16(query.data()));
    putU16(bytes, flags);
    putU16(bytes, 1u);
    putU16(bytes, answerCount);
    putU16(bytes, 0u);
    putU16(bytes, 0u);
    bytes.insert(bytes.end(), query.begin() + 12, query.end());
    return bytes;
}

void appendRecord(std::vector<uint8_t>& out, bool pointerOwner,
                  const char* owner, uint16_t type, uint32_t ttl,
                  const std::vector<uint8_t>& rdata) {
    if (pointerOwner) {
        out.push_back(0xC0u);
        out.push_back(0x0Cu);
    } else {
        appendName(out, owner);
    }
    putU16(out, type);
    putU16(out, 1u);
    putU32(out, ttl);
    putU16(out, static_cast<uint16_t>(rdata.size()));
    out.insert(out.end(), rdata.begin(), rdata.end());
}

std::vector<uint8_t> aRdata(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
    return std::vector<uint8_t>{a, b, c, d};
}

std::vector<uint8_t> aaaaRdata() {
    std::vector<uint8_t> bytes(16u, 0u);
    bytes[15] = 1u;
    return bytes;
}

std::vector<uint8_t> cnameRdata(const char* target) {
    std::vector<uint8_t> bytes;
    appendName(bytes, target);
    return bytes;
}

void appendA(std::vector<uint8_t>& out, bool pointerOwner,
             const char* owner, uint8_t a, uint8_t b, uint8_t c,
             uint8_t d) {
    appendRecord(out, pointerOwner, owner, 1u, 60u, aRdata(a, b, c, d));
}

void appendAaaa(std::vector<uint8_t>& out, bool pointerOwner,
                const char* owner) {
    appendRecord(out, pointerOwner, owner, 28u, 60u, aaaaRdata());
}

void appendCname(std::vector<uint8_t>& out, bool pointerOwner,
                 const char* owner, const char* target) {
    appendRecord(out, pointerOwner, owner, 5u, 300u, cnameRdata(target));
}

bool recvExactFd(int fd, uint8_t* data, size_t size) {
    size_t total = 0;
    while (total < size) {
        pollfd descriptor{};
        descriptor.fd = fd;
        descriptor.events = POLLIN;
        const int ready = ::poll(&descriptor, 1, 1000);
        if (ready <= 0) {
            return false;
        }
        const ssize_t got = ::recv(fd, data + total, size - total, 0);
        if (got < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (got == 0) {
            return false;
        }
        total += static_cast<size_t>(got);
    }
    return true;
}

bool sendAllFd(int fd, const uint8_t* data, size_t size) {
    size_t total = 0;
    while (total < size) {
        const ssize_t sent = ::send(fd, data + total, size - total, MSG_NOSIGNAL);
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

std::vector<uint8_t> buildServerReply(const std::vector<uint8_t>& query,
                                      bool tcp, int& retryDrops) {
    ftl::protocol::dnsMessage parsed;
    if (ftl::protocol::dnsParseMessage(query.data(), query.size(), &parsed) !=
            ftl::protocol::dnsError::ok ||
        parsed.questions.size() == 0u) {
        return {};
    }
    const std::string qname(parsed.questions[0].name.c_str());
    const uint16_t qtype =
        static_cast<uint16_t>(parsed.questions[0].type);
    const uint16_t okFlags = 0x8580u;
    const uint16_t tcFlags = 0x8780u;

    if (qname == "slow.test") {
        return {};
    }
    if (qname == "retry.test") {
        if (!tcp && retryDrops == 0) {
            ++retryDrops;
            return {};
        }
    }
    if (qname == "truncated.test" || qname == "big.test") {
        if (!tcp) {
            return makeReply(query, tcFlags, 0u);
        }
        if (qname == "truncated.test") {
            std::vector<uint8_t> reply = makeReply(query, okFlags, 1u);
            appendA(reply, true, "truncated.test", 7u, 7u, 7u, 7u);
            return reply;
        }
        std::vector<uint8_t> reply = makeReply(query, okFlags, 32u);
        for (unsigned i = 0; i < 32u; ++i) {
            appendRecord(reply, true, "big.test", 1u, 60u,
                         aRdata(10u, 1u,
                                static_cast<uint8_t>(i >> 8u),
                                static_cast<uint8_t>(i & 0xFFu)));
        }
        return reply;
    }
    if (qname == "nx.test") {
        return makeReply(query, static_cast<uint16_t>(okFlags | 3u), 0u);
    }
    if (qname == "servfail.test") {
        return makeReply(query, static_cast<uint16_t>(okFlags | 2u), 0u);
    }
    if (qname == "formerr.test") {
        return makeReply(query, static_cast<uint16_t>(okFlags | 1u), 0u);
    }
    if (qname == "a.test" || qname == "retry.test") {
        if (qtype != 1u) {
            return makeReply(query, okFlags, 0u);
        }
        std::vector<uint8_t> reply = makeReply(query, okFlags, 1u);
        appendA(reply, true, qname.c_str(), 1u, 2u, 3u, 4u);
        return reply;
    }
    if (qname == "aaaa.test") {
        if (qtype == 28u) {
            std::vector<uint8_t> reply = makeReply(query, okFlags, 1u);
            appendAaaa(reply, true, "aaaa.test");
            return reply;
        }
        return makeReply(query, okFlags, 0u);
    }
    if (qname == "both.test") {
        if (qtype == 1u) {
            std::vector<uint8_t> reply = makeReply(query, okFlags, 1u);
            appendA(reply, true, "both.test", 10u, 0u, 0u, 1u);
            return reply;
        }
        if (qtype == 28u) {
            std::vector<uint8_t> reply = makeReply(query, okFlags, 1u);
            appendAaaa(reply, true, "both.test");
            return reply;
        }
        return makeReply(query, okFlags, 0u);
    }
    if (qname == "multi.test") {
        if (qtype != 1u) {
            return makeReply(query, okFlags, 0u);
        }
        std::vector<uint8_t> reply = makeReply(query, okFlags, 3u);
        appendA(reply, true, "multi.test", 1u, 1u, 1u, 1u);
        appendA(reply, true, "multi.test", 1u, 1u, 1u, 2u);
        appendA(reply, true, "multi.test", 1u, 1u, 1u, 3u);
        return reply;
    }
    if (qname == "alias.test") {
        if (qtype != 1u) {
            return makeReply(query, okFlags, 0u);
        }
        std::vector<uint8_t> reply = makeReply(query, okFlags, 2u);
        appendCname(reply, true, "alias.test", "target.test");
        appendA(reply, false, "target.test", 5u, 6u, 7u, 8u);
        return reply;
    }
    if (qname == "chain.test") {
        if (qtype != 1u) {
            return makeReply(query, okFlags, 0u);
        }
        std::vector<uint8_t> reply = makeReply(query, okFlags, 3u);
        appendCname(reply, true, "chain.test", "mid.test");
        appendCname(reply, false, "mid.test", "target.test");
        appendA(reply, false, "target.test", 9u, 9u, 9u, 9u);
        return reply;
    }
    if (qname == "loop.test") {
        std::vector<uint8_t> reply = makeReply(query, okFlags, 1u);
        appendCname(reply, true, "loop.test", "loop.test");
        return reply;
    }
    if (qname == "nodata.test") {
        return makeReply(query, okFlags, 0u);
    }
    return makeReply(query, static_cast<uint16_t>(okFlags | 3u), 0u);
}

class fakeDnsServer {
public:
    fakeDnsServer() {
        tcpFd_ = ::socket(AF_INET, SOCK_STREAM, 0);
        int reuse = 1;
        (void)::setsockopt(tcpFd_, SOL_SOCKET, SO_REUSEADDR, &reuse,
                           static_cast<socklen_t>(sizeof(reuse)));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = htons(static_cast<uint16_t>(0));
        (void)::bind(tcpFd_, reinterpret_cast<sockaddr*>(&address),
                     static_cast<socklen_t>(sizeof(address)));
        (void)::listen(tcpFd_, 8);
        socklen_t length = static_cast<socklen_t>(sizeof(address));
        (void)::getsockname(tcpFd_, reinterpret_cast<sockaddr*>(&address),
                            &length);
        port_ = ntohs(address.sin_port);
        udpFd_ = ::socket(AF_INET, SOCK_DGRAM, 0);
        sockaddr_in udpAddress{};
        udpAddress.sin_family = AF_INET;
        udpAddress.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        udpAddress.sin_port = htons(port_);
        (void)::bind(udpFd_, reinterpret_cast<sockaddr*>(&udpAddress),
                     static_cast<socklen_t>(sizeof(udpAddress)));
        thread_ = std::thread([this]() { run(); });
    }

    ~fakeDnsServer() {
        stop_.store(true);
        if (thread_.joinable()) {
            thread_.join();
        }
        if (udpFd_ >= 0) {
            (void)::close(udpFd_);
        }
        if (tcpFd_ >= 0) {
            (void)::close(tcpFd_);
        }
    }

    fakeDnsServer(const fakeDnsServer&) = delete;
    fakeDnsServer& operator=(const fakeDnsServer&) = delete;

    uint16_t port() const { return port_; }
    int tcpRequests() const { return tcpRequests_.load(); }

private:
    void run() {
        pollfd descriptors[2] = {};
        descriptors[0].fd = udpFd_;
        descriptors[0].events = POLLIN;
        descriptors[1].fd = tcpFd_;
        descriptors[1].events = POLLIN;
        while (!stop_.load()) {
            const int ready = ::poll(descriptors, 2, 10);
            if (ready <= 0) {
                continue;
            }
            if ((descriptors[0].revents & POLLIN) != 0) {
                handleUdp();
            }
            if ((descriptors[1].revents & POLLIN) != 0) {
                handleTcp();
            }
        }
    }

    void handleUdp() {
        uint8_t buffer[2048] = {};
        sockaddr_in sender{};
        socklen_t senderLength = static_cast<socklen_t>(sizeof(sender));
        const ssize_t received = ::recvfrom(
            udpFd_, buffer, sizeof(buffer), 0,
            reinterpret_cast<sockaddr*>(&sender), &senderLength);
        if (received <= 0) {
            return;
        }
        std::vector<uint8_t> query(
            buffer, buffer + static_cast<size_t>(received));
        std::vector<uint8_t> reply =
            buildServerReply(query, false, retryDrops_);
        if (reply.empty()) {
            return;
        }
        (void)::sendto(udpFd_, reply.data(), reply.size(), 0,
                       reinterpret_cast<sockaddr*>(&sender), senderLength);
    }

    void handleTcp() {
        sockaddr_in peer{};
        socklen_t peerLength = static_cast<socklen_t>(sizeof(peer));
        const int client = ::accept(
            tcpFd_, reinterpret_cast<sockaddr*>(&peer), &peerLength);
        if (client < 0) {
            return;
        }
        uint8_t lengthBytes[2] = {};
        if (recvExactFd(client, lengthBytes, 2u)) {
            const uint16_t length = readU16(lengthBytes);
            std::vector<uint8_t> query(length);
            if (length != 0u &&
                recvExactFd(client, query.data(), query.size())) {
                tcpRequests_.fetch_add(1);
                std::vector<uint8_t> reply =
                    buildServerReply(query, true, retryDrops_);
                if (!reply.empty()) {
                    std::vector<uint8_t> framed;
                    putU16(framed, static_cast<uint16_t>(reply.size()));
                    framed.insert(framed.end(), reply.begin(), reply.end());
                    (void)sendAllFd(client, framed.data(), framed.size());
                }
            }
        }
        (void)::close(client);
    }

    int tcpFd_ = -1;
    int udpFd_ = -1;
    uint16_t port_ = 0;
    int retryDrops_ = 0;
    std::atomic<bool> stop_{false};
    std::atomic<int> tcpRequests_{0};
    std::thread thread_;
};

void testEncodeAndBuild() {
    using namespace ftl::protocol;
    ftl::vector<u8> query;
    check(dnsBuildQuery(0x1234u, "example.com", dnsRecordType::a, query) ==
              dnsError::ok,
          "build query");
    check(query.size() == 29u, "query size");
    const u8 expectedPrefix[12] = {0x12u, 0x34u, 0x01u, 0x00u, 0x00u,
                                   0x01u, 0x00u, 0x00u, 0x00u, 0x00u,
                                   0x00u, 0x00u};
    for (usize i = 0; i < 12u; ++i) {
        check(query[i] == expectedPrefix[i], "query header bytes");
    }
    check(query[12] == 7u && query[13] == 'e', "query first label");
    dnsMessage parsed;
    check(dnsParseMessage(query.data(), query.size(), &parsed) ==
              dnsError::ok,
          "parse built query");
    check(parsed.header.id == 0x1234u, "query id");
    check(!parsed.header.isResponse(), "query is not response");
    check(parsed.header.recursionDesired(), "rd flag");
    check(parsed.questions.size() == 1u, "question count");
    if (parsed.questions.size() == 1u) {
        check(parsed.questions[0].name == "example.com", "question name");
        check(parsed.questions[0].type == dnsRecordType::a, "question type");
        check(parsed.questions[0].questionClass == dnsClass::in,
              "question class");
    }

    ftl::vector<u8> encoded;
    check(dnsEncodeName("example.com.", encoded) == dnsError::ok,
          "encode trailing dot");
    check(encoded.size() == 13u, "encoded trailing dot size");
    check(dnsEncodeName(".", encoded) == dnsError::ok && encoded.size() == 1u &&
              encoded[0] == 0u,
          "encode root");
    check(dnsEncodeName("", encoded) == dnsError::invalidArgument,
          "encode empty");
    check(dnsEncodeName("a..b", encoded) == dnsError::malformed,
          "encode empty label");
    check(dnsEncodeName("..", encoded) == dnsError::malformed,
          "encode double dot");
    char longLabel[65];
    std::memset(longLabel, 'a', 64u);
    longLabel[64] = '\0';
    check(dnsEncodeName(longLabel, encoded) == dnsError::nameTooLong,
          "encode label too long");
    char longName[260];
    size_t pos = 0;
    for (int i = 0; i < 5; ++i) {
        for (int j = 0; j < 50; ++j) {
            longName[pos++] = 'a';
        }
        if (i != 4) {
            longName[pos++] = '.';
        }
    }
    longName[pos] = '\0';
    check(dnsEncodeName(longName, encoded) == dnsError::nameTooLong,
          "encode name too long");
}

void testParseRecordsAndCompression() {
    using namespace ftl::protocol;
    std::vector<uint8_t> packet;
    putU16(packet, 0xABCDu);
    putU16(packet, 0x8580u);
    putU16(packet, 1u);
    putU16(packet, 3u);
    putU16(packet, 0u);
    putU16(packet, 0u);
    appendName(packet, "www.example.com");
    putU16(packet, 1u);
    putU16(packet, 1u);
    // CNAME answer with pointer owner and pointer target suffix "example.com".
    packet.push_back(0xC0u);
    packet.push_back(0x0Cu);
    putU16(packet, 5u);
    putU16(packet, 1u);
    putU32(packet, 300u);
    putU16(packet, 2u);
    packet.push_back(0xC0u);
    packet.push_back(16u);
    // A answer for example.com.
    appendName(packet, "example.com");
    putU16(packet, 1u);
    putU16(packet, 1u);
    putU32(packet, 120u);
    putU16(packet, 4u);
    packet.push_back(93u);
    packet.push_back(184u);
    packet.push_back(216u);
    packet.push_back(34u);
    // AAAA answer with pointer owner to question.
    packet.push_back(0xC0u);
    packet.push_back(0x0Cu);
    putU16(packet, 28u);
    putU16(packet, 1u);
    putU32(packet, 45u);
    putU16(packet, 16u);
    for (int i = 0; i < 15; ++i) {
        packet.push_back(0u);
    }
    packet.push_back(1u);

    dnsMessage message;
    check(dnsParseMessage(packet.data(), packet.size(), &message) ==
              dnsError::ok,
          "parse compressed response");
    check(message.header.id == 0xABCDu && message.header.isResponse(),
          "response header");
    check(message.header.isAuthoritative() && message.header.recursionDesired() &&
              message.header.recursionAvailable(),
          "response flags");
    check(message.questions.size() == 1u, "parsed question count");
    check(message.answers.size() == 3u, "parsed answer count");
    if (message.questions.size() == 1u) {
        check(message.questions[0].name == "www.example.com",
              "parsed question name");
    }
    if (message.answers.size() == 3u) {
        const dnsRecord& cname = message.answers[0];
        check(cname.name == "www.example.com", "cname owner");
        check(cname.type == dnsRecordType::cname && cname.hasTarget,
              "cname type");
        check(cname.target == "example.com", "cname compressed target");
        check(cname.ttl == 300u, "cname ttl");
        const dnsRecord& a = message.answers[1];
        check(a.name == "example.com", "a owner");
        check(a.type == dnsRecordType::a && a.hasAddress, "a type");
        check(a.address.IsIpv4(), "a family");
        const u8* aBytes = a.address.AddressBytes();
        check(aBytes[0] == 93u && aBytes[1] == 184u && aBytes[2] == 216u &&
                  aBytes[3] == 34u,
              "a bytes");
        const dnsRecord& aaaa = message.answers[2];
        check(aaaa.type == dnsRecordType::aaaa && aaaa.hasAddress,
              "aaaa type");
        check(aaaa.address.IsIpv6(), "aaaa family");
        const u8* v6Bytes = aaaa.address.AddressBytes();
        check(v6Bytes[15] == 1u && v6Bytes[0] == 0u, "aaaa bytes");
    }
}

void testMalformedAndErrors() {
    using namespace ftl::protocol;
    ftl::string name;
    const u8 selfLoop[] = {0xC0u, 0x00u};
    check(dnsParseName(selfLoop, sizeof(selfLoop), 0u, &name) ==
              dnsError::pointerLoop,
          "self pointer loop");
    const u8 twoLoop[] = {0xC0u, 0x02u, 0xC0u, 0x00u};
    check(dnsParseName(twoLoop, sizeof(twoLoop), 0u, &name) ==
              dnsError::pointerLoop,
          "two pointer loop");
    const u8 outside[] = {0xC0u, 0x7Fu};
    check(dnsParseName(outside, sizeof(outside), 0u, &name) ==
              dnsError::outOfBounds,
          "pointer outside packet");
    const u8 reserved[] = {0x41u, 0x00u};
    check(dnsParseName(reserved, sizeof(reserved), 0u, &name) ==
              dnsError::malformed,
          "reserved label bits");
    const u8 overrun[] = {4u, 'a', 'b'};
    check(dnsParseName(overrun, sizeof(overrun), 0u, &name) ==
              dnsError::outOfBounds,
          "label overrun");
    const u8 truncated[] = {0x12u, 0x34u, 0x01u};
    dnsMessage message;
    check(dnsParseMessage(truncated, sizeof(truncated), &message) ==
              dnsError::truncated,
          "truncated header");
    const u8 shortQuestion[12] = {0x12u, 0x34u, 0x01u, 0x00u, 0x00u, 0x01u,
                                  0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u};
    check(dnsParseMessage(shortQuestion, sizeof(shortQuestion), &message) ==
              dnsError::outOfBounds,
          "missing question bytes");

    std::vector<uint8_t> badA;
    putU16(badA, 0x1111u);
    putU16(badA, 0x8180u);
    putU16(badA, 0u);
    putU16(badA, 1u);
    putU16(badA, 0u);
    putU16(badA, 0u);
    appendName(badA, "bad.test");
    putU16(badA, 1u);
    putU16(badA, 1u);
    putU32(badA, 30u);
    putU16(badA, 3u);
    badA.push_back(1u);
    badA.push_back(2u);
    badA.push_back(3u);
    check(dnsParseMessage(badA.data(), badA.size(), &message) ==
              dnsError::malformed,
          "bad a rdlength");

    std::vector<uint8_t> badCname;
    putU16(badCname, 0x2222u);
    putU16(badCname, 0x8180u);
    putU16(badCname, 0u);
    putU16(badCname, 1u);
    putU16(badCname, 0u);
    putU16(badCname, 0u);
    appendName(badCname, "bad.test");
    putU16(badCname, 5u);
    putU16(badCname, 1u);
    putU32(badCname, 30u);
    putU16(badCname, 4u);
    appendName(badCname, "x.test");
    check(dnsParseMessage(badCname.data(), badCname.size(), &message) ==
              dnsError::malformed,
          "bad cname rdlength");

    std::vector<uint8_t> nxDomain;
    putU16(nxDomain, 0x3333u);
    putU16(nxDomain, 0x8183u);
    putU16(nxDomain, 0u);
    putU16(nxDomain, 0u);
    putU16(nxDomain, 0u);
    putU16(nxDomain, 0u);
    check(dnsParseMessage(nxDomain.data(), nxDomain.size(), &message) ==
              dnsError::ok,
          "parse nxdomain");
    check(dnsCheckResponse(message, 0x3333u) == dnsError::nxDomain,
          "nxdomain rcode");
    check(dnsCheckResponse(message, 0x3334u) == dnsError::badId,
          "wrong id");
    check(dnsParseHeader(nxDomain.data(), nxDomain.size(), &message.header) ==
              dnsError::ok,
          "parse header");
    message.header.flags = static_cast<u16>(message.header.flags & 0x7FFFu);
    check(dnsCheckResponse(message, 0x3333u) == dnsError::notResponse,
          "not response");
    message.header.flags = 0x8181u;
    check(dnsCheckResponse(message, 0x3333u) == dnsError::formErr,
          "formerr rcode");
    message.header.flags = 0x8182u;
    check(dnsCheckResponse(message, 0x3333u) == dnsError::servFail,
          "servfail rcode");
    message.header.flags = 0x8184u;
    check(dnsCheckResponse(message, 0x3333u) == dnsError::notImpl,
          "notimpl rcode");
    message.header.flags = 0x8185u;
    check(dnsCheckResponse(message, 0x3333u) == dnsError::refused,
          "refused rcode");
    message.header.flags = 0x8189u;
    check(dnsCheckResponse(message, 0x3333u) == dnsError::otherRcode,
          "other rcode");
    message.header.flags = 0x8380u;
    check(dnsCheckResponse(message, 0x3333u) == dnsError::truncated,
          "truncated flag");
    check(message.header.isTruncated(), "truncated helper");

    check(std::strcmp(dnsErrorName(dnsError::nxDomain), "nxDomain") == 0,
          "dnsErrorName");
    check(std::strcmp(dnsRecordTypeName(dnsRecordType::aaaa), "AAAA") == 0,
          "dnsRecordTypeName");
}

void testExtractAddresses() {
    using namespace ftl::protocol;
    dnsMessage message;
    dnsRecord record1;
    record1.name = "a.test";
    record1.type = dnsRecordType::cname;
    record1.target = "b.test";
    record1.hasTarget = true;
    check(message.answers.push_back(record1), "push cname 1");
    dnsRecord record2;
    record2.name = "b.test";
    record2.type = dnsRecordType::cname;
    record2.target = "c.test";
    record2.hasTarget = true;
    check(message.answers.push_back(record2), "push cname 2");
    dnsRecord record3;
    record3.name = "c.test";
    record3.type = dnsRecordType::a;
    check(ftl::net::Address::FromIpv4Bytes(
              reinterpret_cast<const u8*>("\x01\x02\x03\x04"), 0u,
              &record3.address),
          "make address");
    record3.hasAddress = true;
    check(message.answers.push_back(record3), "push a");

    ftl::vector<ftl::net::Address> addresses;
    check(dnsExtractAddresses(message, "a.test", dnsRecordType::a, addresses) ==
              dnsError::ok,
          "extract cname chain");
    check(addresses.size() == 1u, "extract count");
    if (addresses.size() == 1u) {
        check(addresses[0].AddressBytes()[0] == 1u &&
                  addresses[0].AddressBytes()[3] == 4u,
              "extract address");
    }

    dnsMessage loopMessage;
    dnsRecord loop1;
    loop1.name = "x.test";
    loop1.type = dnsRecordType::cname;
    loop1.target = "y.test";
    loop1.hasTarget = true;
    check(loopMessage.answers.push_back(loop1), "push loop 1");
    dnsRecord loop2;
    loop2.name = "y.test";
    loop2.type = dnsRecordType::cname;
    loop2.target = "x.test";
    loop2.hasTarget = true;
    check(loopMessage.answers.push_back(loop2), "push loop 2");
    ftl::vector<ftl::net::Address> loopAddresses;
    check(dnsExtractAddresses(loopMessage, "x.test", dnsRecordType::a,
                              loopAddresses) == dnsError::cnameLoop,
          "extract cname loop");

    dnsMessage longMessage;
    for (int i = 0; i < 20; ++i) {
        dnsRecord hop;
        const std::string from = "n" + std::to_string(i) + ".test";
        const std::string to = "n" + std::to_string(i + 1) + ".test";
        hop.name = ftl::string(from.c_str());
        hop.type = dnsRecordType::cname;
        hop.target = ftl::string(to.c_str());
        hop.hasTarget = true;
        check(longMessage.answers.push_back(hop), "push long hop");
    }
    check(dnsExtractAddresses(longMessage, "n0.test", dnsRecordType::a,
                              loopAddresses) == dnsError::cnameLoop,
          "extract cname depth limit");
}

void testResolverWithServer() {
    using namespace ftl::protocol;
    fakeDnsServer server;
    check(server.port() != 0u, "server port");
    dnsResolver resolver;
    resolver.set.server("127.0.0.1", server.port())
        .timeout(150)
        .retries(1)
        .tcpFallback(true);
    check(resolver.serverCount() == 1u, "configured server count");
    check(resolver.timeoutMs() == 150, "configured timeout");
    check(resolver.retries() == 1u, "configured retries");
    check(resolver.tcpFallback(), "configured tcp fallback");

    ftl::net::Address addr;
    check(resolver.resolve("a.test", &addr, 500) == dnsError::ok,
          "resolve a.test");
    check(addr.IsIpv4(), "a.test ipv4");
    if (addr.IsIpv4()) {
        check(addr.AddressBytes()[0] == 1u && addr.AddressBytes()[1] == 2u &&
                  addr.AddressBytes()[2] == 3u &&
                  addr.AddressBytes()[3] == 4u,
              "a.test bytes");
    }

    check(resolver.resolve("aaaa.test", &addr) == dnsError::ok,
          "resolve default A then AAAA fallback");
    check(addr.IsIpv6(), "aaaa.test ipv6");
    if (addr.IsIpv6()) {
        check(addr.AddressBytes()[15] == 1u, "aaaa.test bytes");
    }
    check(resolver.resolve("aaaa.test", dnsRecordType::a, &addr) ==
              dnsError::noData,
          "explicit a for aaaa.test nodata");
    check(resolver.resolve("aaaa.test", dnsRecordType::aaaa, &addr) ==
              dnsError::ok,
          "explicit aaaa for aaaa.test");

    check(resolver.resolve("alias.test", &addr) == dnsError::ok,
          "resolve cname alias");
    check(addr.IsIpv4() && addr.AddressBytes()[0] == 5u &&
              addr.AddressBytes()[3] == 8u,
          "alias address");
    check(resolver.resolve("chain.test", &addr) == dnsError::ok,
          "resolve cname chain");
    check(addr.IsIpv4() && addr.AddressBytes()[0] == 9u,
          "chain address");
    check(resolver.resolve("loop.test", &addr) == dnsError::cnameLoop,
          "resolve cname loop");
    check(resolver.resolve("nx.test", &addr) == dnsError::nxDomain,
          "resolve nxdomain");
    check(resolver.resolve("servfail.test", &addr) == dnsError::servFail,
          "resolve servfail");
    check(resolver.resolve("formerr.test", &addr) == dnsError::formErr,
          "resolve formerr");
    check(resolver.resolve("nodata.test", &addr) == dnsError::noData,
          "resolve nodata");
    check(resolver.resolve("retry.test", &addr) == dnsError::ok,
          "resolve retry");
    check(addr.IsIpv4() && addr.AddressBytes()[0] == 1u,
          "retry address");

    const int tcpBefore = server.tcpRequests();
    check(resolver.resolve("truncated.test", &addr) == dnsError::ok,
          "resolve truncated via tcp");
    check(addr.IsIpv4() && addr.AddressBytes()[0] == 7u,
          "truncated address");
    check(server.tcpRequests() > tcpBefore, "tcp fallback used");

    ftl::vector<ftl::net::Address> bigAddresses;
    check(resolver.resolveAll("big.test", bigAddresses) == dnsError::ok,
          "resolveAll big via tcp");
    check(bigAddresses.size() == 32u, "big address count");
    if (bigAddresses.size() == 32u) {
        check(bigAddresses[31].AddressBytes()[2] == 0u &&
                  bigAddresses[31].AddressBytes()[3] == 31u,
              "big last address");
    }

    ftl::vector<ftl::net::Address> bothAddresses;
    check(resolver.resolveAll("both.test", bothAddresses) == dnsError::ok,
          "resolveAll both families");
    check(bothAddresses.size() == 2u, "both address count");
    bool sawV4 = false;
    bool sawV6 = false;
    for (usize i = 0; i < bothAddresses.size(); ++i) {
        if (bothAddresses[i].IsIpv4()) {
            sawV4 = true;
        }
        if (bothAddresses[i].IsIpv6()) {
            sawV6 = true;
        }
    }
    check(sawV4 && sawV6, "both families present");

    ftl::vector<ftl::net::Address> multiAddresses;
    check(resolver.resolveAll("multi.test", dnsRecordType::a,
                              multiAddresses) == dnsError::ok,
          "resolveAll multi");
    check(multiAddresses.size() == 3u, "multi count");
    if (multiAddresses.size() == 3u) {
        check(multiAddresses[2].AddressBytes()[3] == 3u, "multi last");
    }

    ftl::net::Address literal;
    check(resolver.resolve("192.0.2.7", &literal) == dnsError::ok,
          "literal resolve");
    check(literal.IsIpv4() && literal.AddressBytes()[0] == 192u &&
              literal.AddressBytes()[3] == 7u,
          "literal bytes");
    ftl::vector<ftl::net::Address> literalAll;
    check(resolver.resolveAll("2001:db8::1", literalAll) == dnsError::ok &&
              literalAll.size() == 1u && literalAll[0].IsIpv6(),
          "literal ipv6 resolveAll");

    dnsResolver noFallback;
    noFallback.set.server("127.0.0.1", server.port())
        .timeout(150)
        .retries(0)
        .tcpFallback(false);
    check(noFallback.resolve("truncated.test", &addr) == dnsError::truncated,
          "truncated without fallback");

    dnsResolver timeoutResolver;
    timeoutResolver.set.server("127.0.0.1", server.port())
        .timeout(80)
        .retries(0)
        .tcpFallback(true);
    check(timeoutResolver.resolve("slow.test", &addr, 80) == dnsError::timeout,
          "resolve timeout");
}

} // namespace

int main() {
    std::signal(SIGPIPE, SIG_IGN);
    testEncodeAndBuild();
    testParseRecordsAndCompression();
    testMalformedAndErrors();
    testExtractAddresses();
    testResolverWithServer();
    std::printf("DnsTest: %d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
