#pragma once

// DNS wire codec and stub resolver over FTL sockets.
// DNS wire-кодек и stub-резолвер поверх сокетов FTL.

#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic push
#  pragma GCC diagnostic ignored "-Wshadow"
#endif
#include "../core/network.hpp"
#if defined(__GNUC__) && !defined(__clang__)
#  pragma GCC diagnostic pop
#endif
#include "../core/string.hpp"
#include "../core/vector.hpp"
#include "../filesystem.hpp"

namespace ftl::protocol {

inline constexpr u16 kDnsPort = 53;
inline constexpr usize kDnsHeaderSize = 12;
inline constexpr usize kDnsMaxNameLength = 255;
inline constexpr usize kDnsMaxUdpSize = 4096;
inline constexpr usize kDnsMaxCompressionJumps = 32;
inline constexpr usize kDnsMaxCnameChain = 16;
inline constexpr usize kDnsMaxServers = 4;
inline constexpr u32 kDnsMaxRetries = 8;

enum class dnsError : u8 {
    ok = 0,
    invalidArgument,
    malformed,
    truncated,
    nameTooLong,
    pointerLoop,
    outOfBounds,
    badId,
    notResponse,
    formErr,
    servFail,
    nxDomain,
    notImpl,
    refused,
    otherRcode,
    timeout,
    network,
    noData,
    tooLarge,
    cnameLoop,
    noMemory,
    notSupported
};

inline const char* dnsErrorName(dnsError value) noexcept {
    switch (value) {
        case dnsError::ok: return "ok";
        case dnsError::invalidArgument: return "invalidArgument";
        case dnsError::malformed: return "malformed";
        case dnsError::truncated: return "truncated";
        case dnsError::nameTooLong: return "nameTooLong";
        case dnsError::pointerLoop: return "pointerLoop";
        case dnsError::outOfBounds: return "outOfBounds";
        case dnsError::badId: return "badId";
        case dnsError::notResponse: return "notResponse";
        case dnsError::formErr: return "formErr";
        case dnsError::servFail: return "servFail";
        case dnsError::nxDomain: return "nxDomain";
        case dnsError::notImpl: return "notImpl";
        case dnsError::refused: return "refused";
        case dnsError::otherRcode: return "otherRcode";
        case dnsError::timeout: return "timeout";
        case dnsError::network: return "network";
        case dnsError::noData: return "noData";
        case dnsError::tooLarge: return "tooLarge";
        case dnsError::cnameLoop: return "cnameLoop";
        case dnsError::noMemory: return "noMemory";
        case dnsError::notSupported: return "notSupported";
    }
    return "unknown";
}

enum class dnsRecordType : u16 {
    unknown = 0,
    a = 1,
    cname = 5,
    aaaa = 28,
    any = 255
};

inline const char* dnsRecordTypeName(dnsRecordType value) noexcept {
    switch (value) {
        case dnsRecordType::a: return "A";
        case dnsRecordType::cname: return "CNAME";
        case dnsRecordType::aaaa: return "AAAA";
        case dnsRecordType::any: return "ANY";
        case dnsRecordType::unknown: return "UNKNOWN";
    }
    return "UNKNOWN";
}

enum class dnsClass : u16 {
    in = 1
};

struct dnsHeader {
    u16 id = 0;
    u16 flags = 0;
    u16 questionCount = 0;
    u16 answerCount = 0;
    u16 authorityCount = 0;
    u16 additionalCount = 0;

    bool isResponse() const noexcept { return (flags & 0x8000u) != 0u; }
    u8 opcode() const noexcept { return static_cast<u8>((flags >> 11u) & 0x0Fu); }
    bool isAuthoritative() const noexcept { return (flags & 0x0400u) != 0u; }
    bool isTruncated() const noexcept { return (flags & 0x0200u) != 0u; }
    bool recursionDesired() const noexcept { return (flags & 0x0100u) != 0u; }
    bool recursionAvailable() const noexcept { return (flags & 0x0080u) != 0u; }
    u8 rcode() const noexcept { return static_cast<u8>(flags & 0x000Fu); }
};

struct dnsQuestion {
    ftl::string name;
    dnsRecordType type = dnsRecordType::a;
    dnsClass questionClass = dnsClass::in;
};

struct dnsRecord {
    ftl::string name;
    dnsRecordType type = dnsRecordType::unknown;
    dnsClass recordClass = dnsClass::in;
    u32 ttl = 0;
    ftl::net::Address address{};
    ftl::string target;
    bool hasAddress = false;
    bool hasTarget = false;
};

struct dnsMessage {
    dnsHeader header{};
    ftl::vector<dnsQuestion> questions;
    ftl::vector<dnsRecord> answers;
    ftl::vector<dnsRecord> authorities;
    ftl::vector<dnsRecord> additionals;

    void clear() noexcept {
        header = dnsHeader{};
        questions.clear();
        answers.clear();
        authorities.clear();
        additionals.clear();
    }
};

inline u16 dnsReadU16(const u8* data) noexcept {
    return static_cast<u16>((static_cast<u16>(data[0]) << 8u) |
                            static_cast<u16>(data[1]));
}

inline u32 dnsReadU32(const u8* data) noexcept {
    return (static_cast<u32>(data[0]) << 24u) |
           (static_cast<u32>(data[1]) << 16u) |
           (static_cast<u32>(data[2]) << 8u) |
           static_cast<u32>(data[3]);
}

inline void dnsWriteU16(u8* data, u16 value) noexcept {
    data[0] = static_cast<u8>((value >> 8u) & 0xFFu);
    data[1] = static_cast<u8>(value & 0xFFu);
}

inline void dnsWriteU32(u8* data, u32 value) noexcept {
    data[0] = static_cast<u8>((value >> 24u) & 0xFFu);
    data[1] = static_cast<u8>((value >> 16u) & 0xFFu);
    data[2] = static_cast<u8>((value >> 8u) & 0xFFu);
    data[3] = static_cast<u8>(value & 0xFFu);
}

inline dnsError dnsParseHeader(const u8* data, usize size, dnsHeader* out) noexcept {
    if (data == nullptr || out == nullptr) {
        return dnsError::invalidArgument;
    }
    if (size < kDnsHeaderSize) {
        return dnsError::truncated;
    }
    dnsHeader result;
    result.id = dnsReadU16(data);
    result.flags = dnsReadU16(data + 2);
    result.questionCount = dnsReadU16(data + 4);
    result.answerCount = dnsReadU16(data + 6);
    result.authorityCount = dnsReadU16(data + 8);
    result.additionalCount = dnsReadU16(data + 10);
    *out = result;
    return dnsError::ok;
}

inline void dnsWriteHeader(u8* data, const dnsHeader& header) noexcept {
    dnsWriteU16(data, header.id);
    dnsWriteU16(data + 2, header.flags);
    dnsWriteU16(data + 4, header.questionCount);
    dnsWriteU16(data + 6, header.answerCount);
    dnsWriteU16(data + 8, header.authorityCount);
    dnsWriteU16(data + 10, header.additionalCount);
}

inline dnsError dnsParseMessage(const u8* data, usize size,
                                dnsMessage* out) noexcept;

inline dnsError dnsParseName(const u8* message, usize messageSize, usize offset,
                             ftl::string* out, usize* outNext = nullptr,
                             usize maxJumps = kDnsMaxCompressionJumps) noexcept {
    if (message == nullptr) {
        return dnsError::invalidArgument;
    }
    usize jumpLimit = maxJumps;
    if (jumpLimit == 0u || jumpLimit > kDnsMaxCompressionJumps) {
        jumpLimit = kDnsMaxCompressionJumps;
    }
    usize visited[kDnsMaxCompressionJumps] = {};
    usize jumpCount = 0;
    usize position = offset;
    usize next = offset;
    bool jumped = false;
    bool firstLabel = true;
    usize expandedWire = 1u;
    ftl::string collected;

    for (;;) {
        if (position >= messageSize) {
            return dnsError::outOfBounds;
        }
        const u8 length = message[position];
        if (length == 0u) {
            if (!jumped) {
                next = position + 1u;
            }
            if (out != nullptr) {
                *out = ftl::Move(collected);
            }
            if (outNext != nullptr) {
                *outNext = next;
            }
            return dnsError::ok;
        }
        const u8 kind = static_cast<u8>(length & 0xC0u);
        if (kind == 0xC0u) {
            if (position + 1u >= messageSize) {
                return dnsError::outOfBounds;
            }
            const usize target = static_cast<usize>(
                (static_cast<u16>(length & 0x3Fu) << 8u) |
                static_cast<u16>(message[position + 1u]));
            if (target >= messageSize) {
                return dnsError::outOfBounds;
            }
            if (!jumped) {
                next = position + 2u;
                jumped = true;
            }
            if (jumpCount >= jumpLimit) {
                return dnsError::pointerLoop;
            }
            for (usize i = 0; i < jumpCount; ++i) {
                if (visited[i] == target) {
                    return dnsError::pointerLoop;
                }
            }
            visited[jumpCount] = target;
            ++jumpCount;
            position = target;
            continue;
        }
        if (kind != 0u) {
            return dnsError::malformed;
        }
        const usize labelLength = static_cast<usize>(length);
        if (position + 1u > messageSize ||
            labelLength > messageSize - position - 1u) {
            return dnsError::outOfBounds;
        }
        expandedWire += 1u + labelLength;
        if (expandedWire > kDnsMaxNameLength) {
            return dnsError::nameTooLong;
        }
        if (!firstLabel) {
            if (!collected.push_back('.')) {
                return dnsError::noMemory;
            }
        }
        if (!collected.append(
                reinterpret_cast<const char*>(message + position + 1u),
                labelLength)) {
            return dnsError::noMemory;
        }
        firstLabel = false;
        position += 1u + labelLength;
    }
}

inline dnsError dnsEncodeName(const char* name, ftl::vector<u8>& out) noexcept {
    out.clear();
    if (name == nullptr || name[0] == '\0') {
        return dnsError::invalidArgument;
    }
    if (name[0] == '.' && name[1] == '\0') {
        return out.push_back(0u) ? dnsError::ok : dnsError::noMemory;
    }
    const char* cursor = name;
    usize wireLength = 0;
    for (;;) {
        const char* label = cursor;
        usize labelLength = 0;
        while (label[labelLength] != '\0' && label[labelLength] != '.') {
            ++labelLength;
        }
        if (labelLength == 0u) {
            return dnsError::malformed;
        }
        if (labelLength > 63u) {
            return dnsError::nameTooLong;
        }
        if (wireLength + 1u + labelLength + 1u > kDnsMaxNameLength) {
            return dnsError::nameTooLong;
        }
        if (!out.push_back(static_cast<u8>(labelLength))) {
            return dnsError::noMemory;
        }
        for (usize i = 0; i < labelLength; ++i) {
            if (!out.push_back(static_cast<u8>(label[i]))) {
                return dnsError::noMemory;
            }
        }
        wireLength += 1u + labelLength;
        cursor = label + labelLength;
        if (*cursor == '\0') {
            return out.push_back(0u) ? dnsError::ok : dnsError::noMemory;
        }
        ++cursor;
        if (*cursor == '\0') {
            return out.push_back(0u) ? dnsError::ok : dnsError::noMemory;
        }
    }
}

inline dnsError dnsBuildQuery(u16 id, const char* name, dnsRecordType type,
                              ftl::vector<u8>& out,
                              bool recursionDesired = true) noexcept {
    out.clear();
    if (name == nullptr) {
        return dnsError::invalidArgument;
    }
    ftl::vector<u8> encodedName;
    const dnsError nameError = dnsEncodeName(name, encodedName);
    if (nameError != dnsError::ok) {
        return nameError;
    }
    const usize total = kDnsHeaderSize + encodedName.size() + 4u;
    if (!out.reserve(total)) {
        return dnsError::noMemory;
    }
    const u16 flags = recursionDesired ? 0x0100u : 0x0000u;
    u8 header[kDnsHeaderSize] = {};
    dnsWriteU16(header, id);
    dnsWriteU16(header + 2, flags);
    dnsWriteU16(header + 4, 1u);
    for (usize i = 0; i < kDnsHeaderSize; ++i) {
        if (!out.push_back(header[i])) {
            return dnsError::noMemory;
        }
    }
    for (usize i = 0; i < encodedName.size(); ++i) {
        if (!out.push_back(encodedName[i])) {
            return dnsError::noMemory;
        }
    }
    const u16 qtype = static_cast<u16>(type);
    const u16 qclass = static_cast<u16>(dnsClass::in);
    u8 tail[4] = {};
    dnsWriteU16(tail, qtype);
    dnsWriteU16(tail + 2, qclass);
    for (usize i = 0; i < 4u; ++i) {
        if (!out.push_back(tail[i])) {
            return dnsError::noMemory;
        }
    }
    return dnsError::ok;
}

namespace detail {

inline dnsError dnsParseResourceRecord(
    const u8* message, usize messageSize, usize* offset,
    ftl::vector<dnsRecord>& section) noexcept {
    if (message == nullptr || offset == nullptr) {
        return dnsError::invalidArgument;
    }
    usize position = *offset;
    dnsRecord record;
    usize next = position;
    dnsError error = dnsParseName(message, messageSize, position,
                                  &record.name, &next);
    if (error != dnsError::ok) {
        return error;
    }
    position = next;
    if (position > messageSize || messageSize - position < 10u) {
        return dnsError::outOfBounds;
    }
    const u16 rawType = dnsReadU16(message + position);
    const u16 rawClass = dnsReadU16(message + position + 2u);
    const u32 ttl = dnsReadU32(message + position + 4u);
    const u16 rdLength = dnsReadU16(message + position + 8u);
    position += 10u;
    if (static_cast<usize>(rdLength) > messageSize - position) {
        return dnsError::outOfBounds;
    }
    record.type = static_cast<dnsRecordType>(rawType);
    record.recordClass = static_cast<dnsClass>(rawClass);
    record.ttl = ttl;
    const usize rdataOffset = position;
    if (rawType == static_cast<u16>(dnsRecordType::a)) {
        if (rdLength != 4u) {
            return dnsError::malformed;
        }
        if (!ftl::net::Address::FromIpv4Bytes(message + rdataOffset, 0u,
                                         &record.address)) {
            return dnsError::malformed;
        }
        record.hasAddress = true;
    } else if (rawType == static_cast<u16>(dnsRecordType::aaaa)) {
        if (rdLength != 16u) {
            return dnsError::malformed;
        }
        if (!ftl::net::Address::FromIpv6Bytes(message + rdataOffset, 0u, 0u,
                                         &record.address)) {
            return dnsError::malformed;
        }
        record.hasAddress = true;
    } else if (rawType == static_cast<u16>(dnsRecordType::cname)) {
        usize rdataNext = rdataOffset;
        error = dnsParseName(message, messageSize, rdataOffset,
                             &record.target, &rdataNext);
        if (error != dnsError::ok) {
            return error;
        }
        if (rdataNext != rdataOffset + static_cast<usize>(rdLength)) {
            return dnsError::malformed;
        }
        record.hasTarget = true;
    }
    position = rdataOffset + static_cast<usize>(rdLength);
    if (!section.push_back(ftl::Move(record))) {
        return dnsError::noMemory;
    }
    *offset = position;
    return dnsError::ok;
}

inline dnsError dnsParseQuestion(const u8* message, usize messageSize,
                                 usize* offset,
                                 ftl::vector<dnsQuestion>& section) noexcept {
    if (message == nullptr || offset == nullptr) {
        return dnsError::invalidArgument;
    }
    dnsQuestion question;
    usize next = *offset;
    const dnsError error = dnsParseName(message, messageSize, *offset,
                                        &question.name, &next);
    if (error != dnsError::ok) {
        return error;
    }
    if (next > messageSize || messageSize - next < 4u) {
        return dnsError::outOfBounds;
    }
    question.type = static_cast<dnsRecordType>(dnsReadU16(message + next));
    question.questionClass =
        static_cast<dnsClass>(dnsReadU16(message + next + 2u));
    if (!section.push_back(ftl::Move(question))) {
        return dnsError::noMemory;
    }
    *offset = next + 4u;
    return dnsError::ok;
}

inline char dnsAsciiLower(char value) noexcept {
    return value >= 'A' && value <= 'Z'
               ? static_cast<char>(value - 'A' + 'a')
               : value;
}

inline bool dnsNamesEqual(const char* left, const char* right) noexcept {
    if (left == nullptr || right == nullptr) {
        return false;
    }
    usize leftLength = ftl::cstr::Len(left);
    usize rightLength = ftl::cstr::Len(right);
    while (leftLength > 0u && left[leftLength - 1u] == '.') {
        --leftLength;
    }
    while (rightLength > 0u && right[rightLength - 1u] == '.') {
        --rightLength;
    }
    if (leftLength != rightLength) {
        return false;
    }
    for (usize i = 0; i < leftLength; ++i) {
        if (dnsAsciiLower(left[i]) != dnsAsciiLower(right[i])) {
            return false;
        }
    }
    return true;
}

inline dnsError dnsMapSocketError(ftl::net::SocketError error) noexcept {
    if (error == ftl::net::SocketError::None) {
        return dnsError::ok;
    }
    if (error == ftl::net::SocketError::Timeout ||
        error == ftl::net::SocketError::WouldBlock) {
        return dnsError::timeout;
    }
    return dnsError::network;
}

inline i64 dnsDeadlineNs(i32 timeoutMs) noexcept {
    const i64 now = ftl::sys::MonotonicNs();
    i64 delta = static_cast<i64>(timeoutMs) * 1000000LL;
    if (delta < 1000000LL) {
        delta = 1000000LL;
    }
    return now + delta;
}

inline i32 dnsRemainingMs(i64 deadlineNs) noexcept {
    const i64 now = ftl::sys::MonotonicNs();
    if (now >= deadlineNs) {
        return 0;
    }
    const i64 remainingNs = deadlineNs - now;
    i64 milliseconds = remainingNs / 1000000LL;
    if (milliseconds <= 0) {
        milliseconds = 1;
    }
    if (milliseconds > static_cast<i64>(0x7FFFFFFF)) {
        return 0x7FFFFFFF;
    }
    return static_cast<i32>(milliseconds);
}

inline dnsError dnsExchangeUdp(const ftl::net::Address& server,
                               const ftl::vector<u8>& query, u16 id,
                               i32 timeoutMs, bool tcpFallback,
                               dnsMessage* out) noexcept {
    if (out == nullptr) {
        return dnsError::invalidArgument;
    }
    ftl::net::UdpSocket socket;
    ftl::net::SocketResult opened = socket.Open(server.Family());
    if (!opened.Ok()) {
        return dnsError::network;
    }
    const i64 deadline = dnsDeadlineNs(timeoutMs);
    i32 remaining = dnsRemainingMs(deadline);
    if (remaining <= 0) {
        return dnsError::timeout;
    }
    ftl::net::SocketIoResult sent =
        socket.SendTo(query.data(), query.size(), server, remaining);
    if (!sent.Ok()) {
        return dnsMapSocketError(sent.Error);
    }
    if (sent.Bytes != query.size()) {
        return dnsError::network;
    }
    u8 buffer[kDnsMaxUdpSize] = {};
    for (;;) {
        remaining = dnsRemainingMs(deadline);
        if (remaining <= 0) {
            return dnsError::timeout;
        }
        ftl::net::Address sender;
        ftl::net::SocketIoResult received = socket.RecvFrom(
            buffer, sizeof(buffer), &sender, remaining);
        if (!received.Ok()) {
            return dnsMapSocketError(received.Error);
        }
        if (received.Bytes < 2u) {
            continue;
        }
        if (dnsReadU16(buffer) != id) {
            continue;
        }
        if (received.Bytes < kDnsHeaderSize) {
            return dnsError::truncated;
        }
        if (sender.Valid() && !(sender == server)) {
            continue;
        }
        if (received.Bytes >= kDnsMaxUdpSize) {
            if (tcpFallback) {
                return dnsError::truncated;
            }
            return dnsError::tooLarge;
        }
        const u16 rawFlags = dnsReadU16(buffer + 2u);
        if ((rawFlags & 0x8000u) == 0u) {
            continue;
        }
        if ((rawFlags & 0x0200u) != 0u) {
            if (tcpFallback) {
                return dnsError::truncated;
            }
            return dnsError::truncated;
        }
        dnsMessage parsed;
        const dnsError parseError = dnsParseMessage(
            buffer, static_cast<usize>(received.Bytes), &parsed);
        if (parseError != dnsError::ok) {
            return parseError;
        }
        *out = ftl::Move(parsed);
        return dnsError::ok;
    }
}

inline dnsError dnsExchangeTcp(const ftl::net::Address& server,
                               const ftl::vector<u8>& query, u16 id,
                               i32 timeoutMs, dnsMessage* out) noexcept {
    if (out == nullptr || query.size() > 0xFFFFu) {
        return dnsError::invalidArgument;
    }
    const i64 deadline = dnsDeadlineNs(timeoutMs);
    i32 remaining = dnsRemainingMs(deadline);
    if (remaining <= 0) {
        return dnsError::timeout;
    }
    ftl::net::TcpStream stream;
    ftl::net::SocketResult connected =
        ftl::net::TcpStream::Connect(server, &stream, remaining);
    if (!connected.Ok()) {
        return dnsMapSocketError(connected.Error);
    }
    u8 prefix[2] = {};
    dnsWriteU16(prefix, static_cast<u16>(query.size()));
    remaining = dnsRemainingMs(deadline);
    if (remaining <= 0) {
        return dnsError::timeout;
    }
    ftl::net::SocketResult writeResult =
        stream.SendAll(prefix, sizeof(prefix), remaining);
    if (!writeResult.Ok()) {
        return dnsMapSocketError(writeResult.Error);
    }
    remaining = dnsRemainingMs(deadline);
    if (remaining <= 0) {
        return dnsError::timeout;
    }
    writeResult = stream.SendAll(query.data(), query.size(), remaining);
    if (!writeResult.Ok()) {
        return dnsMapSocketError(writeResult.Error);
    }
    u8 lengthBytes[2] = {};
    remaining = dnsRemainingMs(deadline);
    if (remaining <= 0) {
        return dnsError::timeout;
    }
    ftl::net::SocketResult readResult =
        stream.RecvExact(lengthBytes, sizeof(lengthBytes), remaining);
    if (!readResult.Ok()) {
        return dnsMapSocketError(readResult.Error);
    }
    const usize responseLength = static_cast<usize>(dnsReadU16(lengthBytes));
    if (responseLength < kDnsHeaderSize) {
        return dnsError::malformed;
    }
    ftl::vector<u8> response;
    if (!response.resize(responseLength)) {
        return dnsError::noMemory;
    }
    remaining = dnsRemainingMs(deadline);
    if (remaining <= 0) {
        return dnsError::timeout;
    }
    readResult = stream.RecvExact(response.data(), response.size(), remaining);
    if (!readResult.Ok()) {
        return dnsMapSocketError(readResult.Error);
    }
    dnsMessage parsed;
    const dnsError parseError =
        dnsParseMessage(response.data(), response.size(), &parsed);
    if (parseError != dnsError::ok) {
        return parseError;
    }
    if (parsed.header.id != id) {
        return dnsError::badId;
    }
    if (!parsed.header.isResponse()) {
        return dnsError::notResponse;
    }
    if (parsed.header.isTruncated()) {
        return dnsError::truncated;
    }
    *out = ftl::Move(parsed);
    return dnsError::ok;
}

inline dnsError dnsExchangeServer(const ftl::net::Address& server,
                                  const ftl::vector<u8>& query, u16 id,
                                  i32 timeoutMs, bool tcpFallback,
                                  dnsMessage* out) noexcept {
    const dnsError udpResult = dnsExchangeUdp(
        server, query, id, timeoutMs, tcpFallback, out);
    if (udpResult == dnsError::ok) {
        return dnsError::ok;
    }
    if (udpResult == dnsError::truncated && tcpFallback) {
        return dnsExchangeTcp(server, query, id, timeoutMs, out);
    }
    return udpResult;
}

inline bool dnsAppendAddress(ftl::vector<ftl::net::Address>& list,
                             const ftl::net::Address& address) noexcept {
    for (usize i = 0; i < list.size(); ++i) {
        if (list[i] == address) {
            return true;
        }
    }
    return list.push_back(address);
}

} // namespace detail

inline dnsError dnsParseMessage(const u8* data, usize size,
                                dnsMessage* out) noexcept {
    if (data == nullptr || out == nullptr) {
        return dnsError::invalidArgument;
    }
    dnsHeader header;
    const dnsError headerError = dnsParseHeader(data, size, &header);
    if (headerError != dnsError::ok) {
        return headerError;
    }
    out->clear();
    out->header = header;
    usize offset = kDnsHeaderSize;
    for (u16 i = 0; i < header.questionCount; ++i) {
        const dnsError error = detail::dnsParseQuestion(
            data, size, &offset, out->questions);
        if (error != dnsError::ok) {
            return error;
        }
    }
    for (u16 i = 0; i < header.answerCount; ++i) {
        const dnsError error = detail::dnsParseResourceRecord(
            data, size, &offset, out->answers);
        if (error != dnsError::ok) {
            return error;
        }
    }
    for (u16 i = 0; i < header.authorityCount; ++i) {
        const dnsError error = detail::dnsParseResourceRecord(
            data, size, &offset, out->authorities);
        if (error != dnsError::ok) {
            return error;
        }
    }
    for (u16 i = 0; i < header.additionalCount; ++i) {
        const dnsError error = detail::dnsParseResourceRecord(
            data, size, &offset, out->additionals);
        if (error != dnsError::ok) {
            return error;
        }
    }
    return dnsError::ok;
}

inline dnsError dnsCheckResponse(const dnsMessage& message,
                                 u16 expectedId) noexcept {
    if (!message.header.isResponse()) {
        return dnsError::notResponse;
    }
    if (message.header.id != expectedId) {
        return dnsError::badId;
    }
    if (message.header.isTruncated()) {
        return dnsError::truncated;
    }
    const u8 rcode = message.header.rcode();
    if (rcode == 0u) {
        return dnsError::ok;
    }
    if (rcode == 1u) {
        return dnsError::formErr;
    }
    if (rcode == 2u) {
        return dnsError::servFail;
    }
    if (rcode == 3u) {
        return dnsError::nxDomain;
    }
    if (rcode == 4u) {
        return dnsError::notImpl;
    }
    if (rcode == 5u) {
        return dnsError::refused;
    }
    return dnsError::otherRcode;
}

inline dnsError dnsExtractAddresses(const dnsMessage& message,
                                    const char* queryName,
                                    dnsRecordType type,
                                    ftl::vector<ftl::net::Address>& out) noexcept {
    if (queryName == nullptr || queryName[0] == '\0') {
        return dnsError::invalidArgument;
    }
    if (type != dnsRecordType::a && type != dnsRecordType::aaaa) {
        return dnsError::invalidArgument;
    }
    ftl::string current(queryName);
    if (current.size() == 0u) {
        return dnsError::noMemory;
    }
    ftl::string visited[kDnsMaxCnameChain + 1u];
    visited[0] = current;
    usize depth = 0;
    for (;;) {
        bool foundAddress = false;
        bool foundCname = false;
        ftl::string nextName;
        for (usize i = 0; i < message.answers.size(); ++i) {
            const dnsRecord& record = message.answers[i];
            if (!detail::dnsNamesEqual(record.name.c_str(), current.c_str())) {
                continue;
            }
            if (record.type == type && record.hasAddress) {
                if (!detail::dnsAppendAddress(out, record.address)) {
                    return dnsError::noMemory;
                }
                foundAddress = true;
            } else if (record.type == dnsRecordType::cname &&
                       record.hasTarget && !foundCname) {
                nextName = record.target;
                foundCname = true;
            }
        }
        if (!foundCname) {
            (void)foundAddress;
            return dnsError::ok;
        }
        if (nextName.size() == 0u) {
            return dnsError::malformed;
        }
        for (usize i = 0; i <= depth; ++i) {
            if (detail::dnsNamesEqual(visited[i].c_str(), nextName.c_str())) {
                return dnsError::cnameLoop;
            }
        }
        if (depth >= kDnsMaxCnameChain) {
            return dnsError::cnameLoop;
        }
        ++depth;
        visited[depth] = nextName;
        current = ftl::Move(nextName);
    }
}

class dnsResolver {
public:
    struct settings {
        dnsResolver& owner;
        settings& set;

        explicit settings(dnsResolver& value) noexcept
            : owner(value), set(*this) {}
        settings(const settings& other) noexcept
            : owner(other.owner), set(*this) {}

        settings& server(const char* ip, u16 port = kDnsPort) noexcept {
            ftl::net::Address address;
            if (port == 0u || ip == nullptr) {
                return *this;
            }
            if (ftl::net::ParseIpv4(ip, &address, port) ||
                ftl::net::ParseIpv6(ip, &address, port)) {
                owner.addServer(address, true);
            }
            return *this;
        }

        settings& server(const ftl::net::Address& address) noexcept {
            if (address.Valid()) {
                owner.addServer(address, true);
            }
            return *this;
        }

        settings& timeout(i32 milliseconds) noexcept {
            if (milliseconds < 1) {
                milliseconds = 1;
            }
            owner.timeoutMs_ = milliseconds;
            return *this;
        }

        settings& retries(u32 value) noexcept {
            owner.retries_ = value > kDnsMaxRetries ? kDnsMaxRetries : value;
            return *this;
        }

        settings& tcpFallback(bool enabled) noexcept {
            owner.tcpFallback_ = enabled;
            return *this;
        }
    };

    dnsResolver() noexcept
        : set(*this),
          rngState_(static_cast<u32>(ftl::sys::MonotonicNs()) ^
                    0x9E3779B9u) {
        if (rngState_ == 0u) {
            rngState_ = 0x6D2B79F5u;
        }
    }
    dnsResolver(const dnsResolver&) = delete;
    dnsResolver& operator=(const dnsResolver&) = delete;

    settings set;

    dnsError query(const char* name, dnsRecordType type, dnsMessage* out,
                   i32 timeoutMs = 0) noexcept {
        if (name == nullptr || name[0] == '\0' || out == nullptr) {
            return dnsError::invalidArgument;
        }
        const i32 timeout = timeoutMs > 0 ? timeoutMs : timeoutMs_;
        const i32 effectiveTimeout = timeout > 0 ? timeout : 2000;
        ensureServers();
        if (serverCount_ == 0u) {
            return dnsError::network;
        }
        dnsError lastError = dnsError::timeout;
        const u32 attempts = retries_ + 1u;
        for (u32 attempt = 0; attempt < attempts; ++attempt) {
            for (usize index = 0; index < serverCount_; ++index) {
                const u16 id = nextId();
                ftl::vector<u8> queryBytes;
                const dnsError buildError =
                    dnsBuildQuery(id, name, type, queryBytes, true);
                if (buildError != dnsError::ok) {
                    return buildError;
                }
                dnsMessage response;
                const dnsError exchangeError = detail::dnsExchangeServer(
                    servers_[index], queryBytes, id, effectiveTimeout,
                    tcpFallback_, &response);
                if (exchangeError != dnsError::ok) {
                    lastError = exchangeError;
                    continue;
                }
                const dnsError checks = dnsCheckResponse(response, id);
                if (checks == dnsError::ok) {
                    *out = ftl::Move(response);
                    return dnsError::ok;
                }
                if (checks == dnsError::nxDomain ||
                    checks == dnsError::formErr ||
                    checks == dnsError::notImpl) {
                    return checks;
                }
                lastError = checks;
            }
        }
        return lastError;
    }

    dnsError resolve(const char* name, ftl::net::Address* out,
                     i32 timeoutMs = 0) noexcept {
        if (name == nullptr || name[0] == '\0' || out == nullptr) {
            return dnsError::invalidArgument;
        }
        ftl::net::Address literal;
        if (ftl::net::ParseIpv4(name, &literal, 0u) ||
            ftl::net::ParseIpv6(name, &literal, 0u)) {
            *out = literal;
            return dnsError::ok;
        }
        dnsError error = resolve(name, dnsRecordType::a, out, timeoutMs);
        if (error == dnsError::ok || error == dnsError::nxDomain ||
            error == dnsError::formErr || error == dnsError::notImpl) {
            return error;
        }
        if (error == dnsError::noData) {
            return resolve(name, dnsRecordType::aaaa, out, timeoutMs);
        }
        return error;
    }

    dnsError resolve(const char* name, dnsRecordType type,
                     ftl::net::Address* out, i32 timeoutMs = 0) noexcept {
        if (name == nullptr || name[0] == '\0' || out == nullptr) {
            return dnsError::invalidArgument;
        }
        if (type != dnsRecordType::a && type != dnsRecordType::aaaa) {
            return dnsError::invalidArgument;
        }
        ftl::net::Address literal;
        if (ftl::net::ParseIpv4(name, &literal, 0u)) {
            if (type != dnsRecordType::a) {
                return dnsError::noData;
            }
            *out = literal;
            return dnsError::ok;
        }
        if (ftl::net::ParseIpv6(name, &literal, 0u)) {
            if (type != dnsRecordType::aaaa) {
                return dnsError::noData;
            }
            *out = literal;
            return dnsError::ok;
        }
        dnsMessage message;
        const dnsError error = query(name, type, &message, timeoutMs);
        if (error != dnsError::ok) {
            return error;
        }
        ftl::vector<ftl::net::Address> addresses;
        const dnsError extractError =
            dnsExtractAddresses(message, name, type, addresses);
        if (extractError != dnsError::ok) {
            return extractError;
        }
        if (addresses.empty()) {
            return dnsError::noData;
        }
        *out = addresses[0];
        return dnsError::ok;
    }

    dnsError resolveAll(const char* name, ftl::vector<ftl::net::Address>& out,
                        i32 timeoutMs = 0) noexcept {
        if (name == nullptr || name[0] == '\0') {
            return dnsError::invalidArgument;
        }
        out.clear();
        ftl::net::Address literal;
        if (ftl::net::ParseIpv4(name, &literal, 0u) ||
            ftl::net::ParseIpv6(name, &literal, 0u)) {
            if (!out.push_back(literal)) {
                return dnsError::noMemory;
            }
            return dnsError::ok;
        }
        ftl::vector<ftl::net::Address> v4;
        dnsError v4Error =
            resolveAll(name, dnsRecordType::a, v4, timeoutMs);
        if (v4Error == dnsError::nxDomain ||
            v4Error == dnsError::formErr ||
            v4Error == dnsError::notImpl) {
            return v4Error;
        }
        ftl::vector<ftl::net::Address> v6;
        dnsError v6Error =
            resolveAll(name, dnsRecordType::aaaa, v6, timeoutMs);
        for (usize i = 0; i < v4.size(); ++i) {
            if (!detail::dnsAppendAddress(out, v4[i])) {
                return dnsError::noMemory;
            }
        }
        for (usize i = 0; i < v6.size(); ++i) {
            if (!detail::dnsAppendAddress(out, v6[i])) {
                return dnsError::noMemory;
            }
        }
        if (out.empty()) {
            if (v4Error != dnsError::ok && v4Error != dnsError::noData) {
                return v4Error;
            }
            if (v6Error != dnsError::ok && v6Error != dnsError::noData) {
                return v6Error;
            }
            return dnsError::noData;
        }
        return dnsError::ok;
    }

    dnsError resolveAll(const char* name, dnsRecordType type,
                        ftl::vector<ftl::net::Address>& out,
                        i32 timeoutMs = 0) noexcept {
        if (name == nullptr || name[0] == '\0') {
            return dnsError::invalidArgument;
        }
        if (type != dnsRecordType::a && type != dnsRecordType::aaaa) {
            return dnsError::invalidArgument;
        }
        out.clear();
        ftl::net::Address literal;
        if (ftl::net::ParseIpv4(name, &literal, 0u)) {
            if (type != dnsRecordType::a) {
                return dnsError::noData;
            }
            if (!out.push_back(literal)) {
                return dnsError::noMemory;
            }
            return dnsError::ok;
        }
        if (ftl::net::ParseIpv6(name, &literal, 0u)) {
            if (type != dnsRecordType::aaaa) {
                return dnsError::noData;
            }
            if (!out.push_back(literal)) {
                return dnsError::noMemory;
            }
            return dnsError::ok;
        }
        dnsMessage message;
        const dnsError error = query(name, type, &message, timeoutMs);
        if (error != dnsError::ok) {
            return error;
        }
        const dnsError extractError =
            dnsExtractAddresses(message, name, type, out);
        if (extractError != dnsError::ok) {
            return extractError;
        }
        if (out.empty()) {
            return dnsError::noData;
        }
        return dnsError::ok;
    }

    i32 timeoutMs() const noexcept { return timeoutMs_; }
    u32 retries() const noexcept { return retries_; }
    bool tcpFallback() const noexcept { return tcpFallback_; }
    usize serverCount() const noexcept { return serverCount_; }
    const ftl::net::Address* server(usize index) const noexcept {
        return index < serverCount_ ? &servers_[index] : nullptr;
    }

private:
    void addServer(const ftl::net::Address& address, bool explicitServer) noexcept {
        if (explicitServer && !userServers_) {
            userServers_ = true;
            serverCount_ = 0u;
        }
        if (serverCount_ >= kDnsMaxServers) {
            return;
        }
        for (usize i = 0; i < serverCount_; ++i) {
            if (servers_[i] == address) {
                return;
            }
        }
        servers_[serverCount_] = address;
        ++serverCount_;
    }

    void ensureServers() noexcept {
        if (userServers_ || serverCount_ != 0u) {
            return;
        }
        loadResolvConf();
        if (serverCount_ == 0u) {
            ftl::net::Address loopback;
            if (ftl::net::ParseIpv4("127.0.0.1", &loopback, kDnsPort)) {
                addServer(loopback, false);
            }
            ftl::net::Address publicDns;
            if (ftl::net::ParseIpv4("8.8.8.8", &publicDns, kDnsPort)) {
                addServer(publicDns, false);
            }
        }
    }

    void loadResolvConf() noexcept {
        char text[4096] = {};
        usize length = 0;
        const ftl::fs::Error readError = ftl::fs::FileSystem::Default().ReadFile(
            "/etc/resolv.conf", text, sizeof(text) - 1u, &length);
        if (readError != ftl::fs::Error::None || length == 0u) {
            return;
        }
        text[length] = '\0';
        usize position = 0;
        while (position < length && serverCount_ < kDnsMaxServers) {
            usize lineEnd = position;
            while (lineEnd < length && text[lineEnd] != '\n') {
                ++lineEnd;
            }
            usize cursor = position;
            while (cursor < lineEnd &&
                   (text[cursor] == ' ' || text[cursor] == '\t' ||
                    text[cursor] == '\r')) {
                ++cursor;
            }
            const char* nameserver = "nameserver";
            bool matches = lineEnd - cursor >= 10u;
            for (usize i = 0; matches && i < 10u; ++i) {
                if (text[cursor + i] != nameserver[i]) {
                    matches = false;
                }
            }
            if (matches &&
                (cursor + 10u >= lineEnd || text[cursor + 10u] == ' ' ||
                 text[cursor + 10u] == '\t')) {
                cursor += 10u;
                while (cursor < lineEnd &&
                       (text[cursor] == ' ' || text[cursor] == '\t')) {
                    ++cursor;
                }
                char addressText[64] = {};
                usize addressLength = 0;
                while (cursor < lineEnd && text[cursor] != ' ' &&
                       text[cursor] != '\t' && text[cursor] != '#' &&
                       text[cursor] != ';' && text[cursor] != '\r' &&
                       addressLength + 1u < sizeof(addressText)) {
                    addressText[addressLength++] = text[cursor++];
                }
                if (addressLength > 0u) {
                    addressText[addressLength] = '\0';
                    ftl::net::Address address;
                    if (ftl::net::ParseIpv4(addressText, &address, kDnsPort) ||
                        ftl::net::ParseIpv6(addressText, &address, kDnsPort)) {
                        addServer(address, false);
                    }
                }
            }
            position = lineEnd < length ? lineEnd + 1u : length;
        }
    }

    u16 nextId() noexcept {
        u16 id = 0;
        const long got = ftl::sys::GetrandomRaw(&id, sizeof(id), 0u);
        if (got == static_cast<long>(sizeof(id))) {
            return id;
        }
        rngState_ ^= rngState_ << 13u;
        rngState_ ^= rngState_ >> 17u;
        rngState_ ^= rngState_ << 5u;
        return static_cast<u16>(rngState_ & 0xFFFFu);
    }

    ftl::net::Address servers_[kDnsMaxServers];
    usize serverCount_ = 0u;
    bool userServers_ = false;
    i32 timeoutMs_ = 2000;
    u32 retries_ = 1u;
    bool tcpFallback_ = true;
    u32 rngState_ = 0u;
};

using dns = dnsResolver;

} // namespace ftl::protocol
