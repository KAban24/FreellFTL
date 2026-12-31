#pragma once

// MQTT 3.1.1 wire codec and blocking TCP client over FTL sockets.
// Кодек MQTT 3.1.1 и блокирующий TCP-клиент поверх сокетов FTL.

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
#include "../cstr.hpp"
#include "dns.hpp"

namespace ftl::protocol {

inline constexpr u16 kMqttDefaultPort = 1883;
inline constexpr u8 kMqttProtocolLevel311 = 4;
inline constexpr u32 kMqttMaxRemainingLength = 268435455u;
inline constexpr usize kMqttMaxUtf8Length = 65535u;
inline constexpr u16 kMqttMaxPacketId = 65535u;

enum class mqttPacketType : u8 {
    connect = 1,
    connack = 2,
    publish = 3,
    puback = 4,
    pubrec = 5,
    pubrel = 6,
    pubcomp = 7,
    subscribe = 8,
    suback = 9,
    unsubscribe = 10,
    unsuback = 11,
    pingreq = 12,
    pingresp = 13,
    disconnect = 14
};

inline const char* mqttPacketTypeName(mqttPacketType value) noexcept {
    switch (value) {
        case mqttPacketType::connect: return "connect";
        case mqttPacketType::connack: return "connack";
        case mqttPacketType::publish: return "publish";
        case mqttPacketType::puback: return "puback";
        case mqttPacketType::pubrec: return "pubrec";
        case mqttPacketType::pubrel: return "pubrel";
        case mqttPacketType::pubcomp: return "pubcomp";
        case mqttPacketType::subscribe: return "subscribe";
        case mqttPacketType::suback: return "suback";
        case mqttPacketType::unsubscribe: return "unsubscribe";
        case mqttPacketType::unsuback: return "unsuback";
        case mqttPacketType::pingreq: return "pingreq";
        case mqttPacketType::pingresp: return "pingresp";
        case mqttPacketType::disconnect: return "disconnect";
    }
    return "unknown";
}

enum class mqttQos : u8 {
    atMostOnce = 0,
    atLeastOnce = 1,
    exactlyOnce = 2
};

enum class mqttConnectReturnCode : u8 {
    accepted = 0,
    unacceptableProtocolVersion = 1,
    identifierRejected = 2,
    serverUnavailable = 3,
    badUsernameOrPassword = 4,
    notAuthorized = 5
};

enum class mqttError : u8 {
    ok = 0,
    incomplete,
    malformed,
    invalidType,
    invalidFlags,
    invalidUtf8,
    invalidTopic,
    invalidTopicFilter,
    invalidQos,
    invalidPacketId,
    invalidReturnCode,
    packetTooLarge,
    remainingLengthOverflow,
    invalidArgument,
    noMemory,
    notConnected,
    dnsFailure,
    connectFailed,
    timeout,
    sendFailed,
    recvFailed,
    closed,
    protocolError,
    connackRefused,
    subscribeFailed
};

inline const char* mqttErrorName(mqttError value) noexcept {
    switch (value) {
        case mqttError::ok: return "ok";
        case mqttError::incomplete: return "incomplete";
        case mqttError::malformed: return "malformed";
        case mqttError::invalidType: return "invalidType";
        case mqttError::invalidFlags: return "invalidFlags";
        case mqttError::invalidUtf8: return "invalidUtf8";
        case mqttError::invalidTopic: return "invalidTopic";
        case mqttError::invalidTopicFilter: return "invalidTopicFilter";
        case mqttError::invalidQos: return "invalidQos";
        case mqttError::invalidPacketId: return "invalidPacketId";
        case mqttError::invalidReturnCode: return "invalidReturnCode";
        case mqttError::packetTooLarge: return "packetTooLarge";
        case mqttError::remainingLengthOverflow:
            return "remainingLengthOverflow";
        case mqttError::invalidArgument: return "invalidArgument";
        case mqttError::noMemory: return "noMemory";
        case mqttError::notConnected: return "notConnected";
        case mqttError::dnsFailure: return "dnsFailure";
        case mqttError::connectFailed: return "connectFailed";
        case mqttError::timeout: return "timeout";
        case mqttError::sendFailed: return "sendFailed";
        case mqttError::recvFailed: return "recvFailed";
        case mqttError::closed: return "closed";
        case mqttError::protocolError: return "protocolError";
        case mqttError::connackRefused: return "connackRefused";
        case mqttError::subscribeFailed: return "subscribeFailed";
    }
    return "unknown";
}

struct mqttLimits {
    u32 maxPacketSize = kMqttMaxRemainingLength;
};

struct mqttTopicSubscription {
    ftl::string filter;
    mqttQos qos = mqttQos::atMostOnce;
};

struct mqttPacket {
    mqttPacketType type = mqttPacketType::connect;
    u8 flags = 0;
    ftl::string protocolName = "MQTT";
    u8 protocolLevel = kMqttProtocolLevel311;
    bool cleanSession = true;
    bool willFlag = false;
    bool willRetain = false;
    mqttQos willQos = mqttQos::atMostOnce;
    bool usernameFlag = false;
    bool passwordFlag = false;
    u16 keepAliveSeconds = 60;
    ftl::string clientId;
    ftl::string willTopic;
    ftl::string willPayload;
    ftl::string username;
    ftl::string password;
    bool sessionPresent = false;
    u8 connectReturnCode = 0;
    bool dup = false;
    bool retain = false;
    mqttQos qos = mqttQos::atMostOnce;
    ftl::string topic;
    u16 packetId = 0;
    ftl::string payload;
    ftl::vector<mqttTopicSubscription> subscriptions;
    ftl::vector<u8> returnCodes;

    void clear() noexcept {
        type = mqttPacketType::connect;
        flags = 0;
        protocolName.clear();
        (void)protocolName.append("MQTT");
        protocolLevel = kMqttProtocolLevel311;
        cleanSession = true;
        willFlag = false;
        willRetain = false;
        willQos = mqttQos::atMostOnce;
        usernameFlag = false;
        passwordFlag = false;
        keepAliveSeconds = 60;
        clientId.clear();
        willTopic.clear();
        willPayload.clear();
        username.clear();
        password.clear();
        sessionPresent = false;
        connectReturnCode = 0;
        dup = false;
        retain = false;
        qos = mqttQos::atMostOnce;
        topic.clear();
        packetId = 0;
        payload.clear();
        subscriptions.clear();
        returnCodes.clear();
    }
};

struct mqttMessage {
    ftl::string topic;
    ftl::string payload;
    mqttQos qos = mqttQos::atMostOnce;
    bool retain = false;
    bool dup = false;
    u16 packetId = 0;

    void clear() noexcept {
        topic.clear();
        payload.clear();
        qos = mqttQos::atMostOnce;
        retain = false;
        dup = false;
        packetId = 0;
    }
};

struct mqttConnectOptions {
    ftl::string clientId;
    ftl::string username;
    ftl::string password;
    ftl::string willTopic;
    ftl::string willPayload;
    mqttQos willQos = mqttQos::atMostOnce;
    bool willRetain = false;
    u16 keepAliveSeconds = 60;
    bool cleanSession = true;

    void clear() noexcept {
        clientId.clear();
        username.clear();
        password.clear();
        willTopic.clear();
        willPayload.clear();
        willQos = mqttQos::atMostOnce;
        willRetain = false;
        keepAliveSeconds = 60;
        cleanSession = true;
    }
};

struct mqttSuback {
    u16 packetId = 0;
    ftl::vector<u8> returnCodes;

    void clear() noexcept {
        packetId = 0;
        returnCodes.clear();
    }

    bool ok() const noexcept {
        if (returnCodes.empty()) {
            return false;
        }
        for (usize i = 0; i < returnCodes.size(); ++i) {
            if (returnCodes[i] > 2u) {
                return false;
            }
        }
        return true;
    }
};

inline bool mqttValidateUtf8(const char* data, usize size) noexcept {
    if (data == nullptr) {
        return size == 0u;
    }
    usize index = 0u;
    while (index < size) {
        const u8 b0 = static_cast<u8>(data[index]);
        if (b0 == 0u) {
            return false;
        }
        if (b0 < 0x80u) {
            ++index;
            continue;
        }
        if (b0 >= 0xC2u && b0 <= 0xDFu) {
            if (size - index < 2u) {
                return false;
            }
            const u8 b1 = static_cast<u8>(data[index + 1u]);
            if ((b1 & 0xC0u) != 0x80u) {
                return false;
            }
            index += 2u;
            continue;
        }
        if (b0 >= 0xE0u && b0 <= 0xEFu) {
            if (size - index < 3u) {
                return false;
            }
            const u8 b1 = static_cast<u8>(data[index + 1u]);
            const u8 b2 = static_cast<u8>(data[index + 2u]);
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u) {
                return false;
            }
            if (b0 == 0xE0u && b1 < 0xA0u) {
                return false;
            }
            if (b0 == 0xEDu && b1 > 0x9Fu) {
                return false;
            }
            index += 3u;
            continue;
        }
        if (b0 >= 0xF0u && b0 <= 0xF4u) {
            if (size - index < 4u) {
                return false;
            }
            const u8 b1 = static_cast<u8>(data[index + 1u]);
            const u8 b2 = static_cast<u8>(data[index + 2u]);
            const u8 b3 = static_cast<u8>(data[index + 3u]);
            if ((b1 & 0xC0u) != 0x80u || (b2 & 0xC0u) != 0x80u ||
                (b3 & 0xC0u) != 0x80u) {
                return false;
            }
            if (b0 == 0xF0u && b1 < 0x90u) {
                return false;
            }
            if (b0 == 0xF4u && b1 > 0x8Fu) {
                return false;
            }
            index += 4u;
            continue;
        }
        return false;
    }
    return true;
}

inline bool mqttValidateTopicName(const char* data, usize size) noexcept {
    if (data == nullptr || size == 0u || size > kMqttMaxUtf8Length) {
        return false;
    }
    if (!mqttValidateUtf8(data, size)) {
        return false;
    }
    for (usize i = 0; i < size; ++i) {
        if (data[i] == '+' || data[i] == '#') {
            return false;
        }
    }
    return true;
}

inline bool mqttValidateTopicFilter(const char* data, usize size) noexcept {
    if (data == nullptr || size == 0u || size > kMqttMaxUtf8Length) {
        return false;
    }
    if (!mqttValidateUtf8(data, size)) {
        return false;
    }
    for (usize i = 0; i < size; ++i) {
        const char c = data[i];
        if (c == '#') {
            if (i + 1u != size) {
                return false;
            }
            if (i != 0u && data[i - 1u] != '/') {
                return false;
            }
        } else if (c == '+') {
            if (i != 0u && data[i - 1u] != '/') {
                return false;
            }
            if (i + 1u != size && data[i + 1u] != '/') {
                return false;
            }
        }
    }
    return true;
}

inline bool mqttTopicMatches(const char* filter, const char* topic) noexcept {
    if (filter == nullptr || topic == nullptr) {
        return false;
    }
    const usize filterLength = ftl::cstr::Len(filter);
    const usize topicLength = ftl::cstr::Len(topic);
    if (filterLength == 0u || topicLength == 0u) {
        return false;
    }
    if (topic[0] == '$' && (filter[0] == '#' || filter[0] == '+')) {
        return false;
    }
    usize fi = 0u;
    usize ti = 0u;
    for (;;) {
        if (fi > filterLength || ti > topicLength) {
            return false;
        }
        usize fe = fi;
        while (fe < filterLength && filter[fe] != '/') {
            ++fe;
        }
        if (fe - fi == 1u && fi < filterLength && filter[fi] == '#') {
            return fe == filterLength;
        }
        usize te = ti;
        while (te < topicLength && topic[te] != '/') {
            ++te;
        }
        const usize filterLevelLength = fe - fi;
        const usize topicLevelLength = te - ti;
        const bool singlePlus =
            filterLevelLength == 1u && fi < filterLength &&
            filter[fi] == '+';
        bool matched = singlePlus ||
            filterLevelLength == topicLevelLength;
        if (matched && !singlePlus) {
            for (usize k = 0; k < filterLevelLength; ++k) {
                if (filter[fi + k] != topic[ti + k]) {
                    matched = false;
                    break;
                }
            }
        }
        if (!matched) {
            return false;
        }
        const bool filterMore = fe < filterLength;
        const bool topicMore = te < topicLength;
        if (!filterMore && !topicMore) {
            return true;
        }
        if (!filterMore && topicMore) {
            return false;
        }
        if (!topicMore) {
            const usize rest = fe + 1u;
            return rest < filterLength && filterLength - rest == 1u &&
                   filter[rest] == '#';
        }
        fi = fe + 1u;
        ti = te + 1u;
    }
}

inline mqttError mqttEncodeRemainingLength(u32 length, u8 out[4],
                                           usize* outSize) noexcept {
    if (out == nullptr || outSize == nullptr) {
        return mqttError::invalidArgument;
    }
    if (length > kMqttMaxRemainingLength) {
        return mqttError::remainingLengthOverflow;
    }
    usize count = 0u;
    u32 value = length;
    do {
        u8 byte = static_cast<u8>(value % 128u);
        value /= 128u;
        if (value > 0u) {
            byte = static_cast<u8>(byte | 0x80u);
        }
        out[count++] = byte;
    } while (value > 0u);
    *outSize = count;
    return mqttError::ok;
}

inline mqttError mqttDecodeRemainingLength(const u8* data, usize size,
                                           u32* length,
                                           usize* consumed) noexcept {
    if (data == nullptr || length == nullptr ||
        (size != 0u && data == nullptr)) {
        return mqttError::invalidArgument;
    }
    u32 value = 0u;
    u32 multiplier = 1u;
    usize index = 0u;
    for (;;) {
        if (index >= size) {
            return mqttError::incomplete;
        }
        if (index >= 4u) {
            return mqttError::remainingLengthOverflow;
        }
        const u8 byte = data[index];
        value += static_cast<u32>(byte & 0x7Fu) * multiplier;
        if (value > kMqttMaxRemainingLength) {
            return mqttError::remainingLengthOverflow;
        }
        ++index;
        if ((byte & 0x80u) == 0u) {
            break;
        }
        if (index >= 4u) {
            return mqttError::remainingLengthOverflow;
        }
        multiplier *= 128u;
    }
    *length = value;
    if (consumed != nullptr) {
        *consumed = index;
    }
    return mqttError::ok;
}

namespace mqttDetail {

inline bool appendByte(ftl::vector<u8>* out, u8 value) noexcept {
    if (out == nullptr) {
        return false;
    }
    return out->push_back(value);
}

inline bool appendU16(ftl::vector<u8>* out, u16 value) noexcept {
    if (out == nullptr) {
        return false;
    }
    return out->push_back(static_cast<u8>((value >> 8u) & 0xFFu)) &&
           out->push_back(static_cast<u8>(value & 0xFFu));
}

inline bool appendBytes(ftl::vector<u8>* out, const void* data,
                        usize size) noexcept {
    if (out == nullptr) {
        return false;
    }
    if (size == 0u) {
        return true;
    }
    if (data == nullptr) {
        return false;
    }
    if (!out->reserve(out->size() + size)) {
        return false;
    }
    const u8* bytes = static_cast<const u8*>(data);
    for (usize i = 0; i < size; ++i) {
        if (!out->push_back(bytes[i])) {
            return false;
        }
    }
    return true;
}

inline bool appendString(ftl::vector<u8>* out, const char* data,
                         usize size) noexcept {
    if (size > kMqttMaxUtf8Length) {
        return false;
    }
    return appendU16(out, static_cast<u16>(size)) &&
           appendBytes(out, data, size);
}

inline bool appendBinary(ftl::vector<u8>* out, const char* data,
                         usize size) noexcept {
    if (size > kMqttMaxUtf8Length) {
        return false;
    }
    return appendU16(out, static_cast<u16>(size)) &&
           appendBytes(out, data, size);
}

struct reader {
    const u8* data = nullptr;
    usize size = 0u;
    usize offset = 0u;

    usize remaining() const noexcept {
        return offset <= size ? size - offset : 0u;
    }

    bool readByte(u8* out) noexcept {
        if (out == nullptr || offset >= size) {
            return false;
        }
        *out = data[offset++];
        return true;
    }

    bool readU16(u16* out) noexcept {
        if (out == nullptr || size - offset < 2u) {
            return false;
        }
        *out = static_cast<u16>(
            (static_cast<u16>(data[offset]) << 8u) |
            static_cast<u16>(data[offset + 1u]));
        offset += 2u;
        return true;
    }

    mqttError readString(ftl::string* out, bool validateUtf8) noexcept {
        if (out == nullptr) {
            return mqttError::invalidArgument;
        }
        u16 length = 0u;
        if (!readU16(&length)) {
            return mqttError::malformed;
        }
        if (remaining() < static_cast<usize>(length)) {
            return mqttError::malformed;
        }
        const char* text = reinterpret_cast<const char*>(data + offset);
        if (validateUtf8 && !mqttValidateUtf8(text, length)) {
            return mqttError::invalidUtf8;
        }
        if (length != 0u && !out->append(text, length)) {
            return mqttError::noMemory;
        }
        offset += static_cast<usize>(length);
        return mqttError::ok;
    }

    mqttError readBinary(ftl::string* out) noexcept {
        if (out == nullptr) {
            return mqttError::invalidArgument;
        }
        u16 length = 0u;
        if (!readU16(&length)) {
            return mqttError::malformed;
        }
        if (remaining() < static_cast<usize>(length)) {
            return mqttError::malformed;
        }
        if (length != 0u &&
            !out->append(reinterpret_cast<const char*>(data + offset),
                         length)) {
            return mqttError::noMemory;
        }
        offset += static_cast<usize>(length);
        return mqttError::ok;
    }

    mqttError readRest(ftl::string* out) noexcept {
        if (out == nullptr) {
            return mqttError::invalidArgument;
        }
        const usize count = remaining();
        if (count != 0u &&
            !out->append(reinterpret_cast<const char*>(data + offset),
                         count)) {
            return mqttError::noMemory;
        }
        offset += count;
        return mqttError::ok;
    }
};

inline bool fixedFlagsValid(mqttPacketType type, u8 flags) noexcept {
    switch (type) {
        case mqttPacketType::publish:
            return true;
        case mqttPacketType::pubrel:
        case mqttPacketType::subscribe:
        case mqttPacketType::unsubscribe:
            return flags == 0x02u;
        default:
            return flags == 0u;
    }
}

} // namespace mqttDetail

inline mqttError mqttEncode(const mqttPacket& packet, ftl::vector<u8>* out,
                            u32 maxPacketSize = kMqttMaxRemainingLength)
    noexcept {
    if (out == nullptr) {
        return mqttError::invalidArgument;
    }
    out->clear();
    ftl::vector<u8> body;
    u8 headerFlags = 0u;
    switch (packet.type) {
        case mqttPacketType::connect: {
            if (packet.protocolName.size() != 4u ||
                packet.protocolName.data()[0] != 'M' ||
                packet.protocolName.data()[1] != 'Q' ||
                packet.protocolName.data()[2] != 'T' ||
                packet.protocolName.data()[3] != 'T' ||
                packet.protocolLevel != kMqttProtocolLevel311) {
                return mqttError::malformed;
            }
            if (packet.clientId.size() > kMqttMaxUtf8Length ||
                packet.willTopic.size() > kMqttMaxUtf8Length ||
                packet.willPayload.size() > kMqttMaxUtf8Length ||
                packet.username.size() > kMqttMaxUtf8Length ||
                packet.password.size() > kMqttMaxUtf8Length) {
                return mqttError::invalidArgument;
            }
            if (!mqttValidateUtf8(packet.clientId.data(),
                                  packet.clientId.size())) {
                return mqttError::invalidUtf8;
            }
            if (!packet.cleanSession && packet.clientId.size() == 0u) {
                return mqttError::invalidArgument;
            }
            const bool hasWill = packet.willFlag ||
                                 packet.willTopic.size() != 0u;
            if (hasWill) {
                if (!mqttValidateTopicName(packet.willTopic.data(),
                                           packet.willTopic.size())) {
                    return mqttError::invalidTopic;
                }
                if (packet.willQos != mqttQos::atMostOnce &&
                    packet.willQos != mqttQos::atLeastOnce &&
                    packet.willQos != mqttQos::exactlyOnce) {
                    return mqttError::invalidQos;
                }
            }
            const bool hasUsername = packet.usernameFlag ||
                                     packet.username.size() != 0u;
            const bool hasPassword = packet.passwordFlag ||
                                     packet.password.size() != 0u;
            if (hasPassword && !hasUsername) {
                return mqttError::invalidFlags;
            }
            if (hasUsername &&
                !mqttValidateUtf8(packet.username.data(),
                                  packet.username.size())) {
                return mqttError::invalidUtf8;
            }
            u8 connectFlags = 0u;
            if (packet.cleanSession) {
                connectFlags = static_cast<u8>(connectFlags | 0x02u);
            }
            if (hasWill) {
                connectFlags = static_cast<u8>(connectFlags | 0x04u);
                connectFlags = static_cast<u8>(
                    connectFlags |
                    (static_cast<u8>(packet.willQos) << 3u));
                if (packet.willRetain) {
                    connectFlags = static_cast<u8>(connectFlags | 0x20u);
                }
            }
            if (hasPassword) {
                connectFlags = static_cast<u8>(connectFlags | 0x40u);
            }
            if (hasUsername) {
                connectFlags = static_cast<u8>(connectFlags | 0x80u);
            }
            if (!mqttDetail::appendString(&body, "MQTT", 4u) ||
                !mqttDetail::appendByte(&body, packet.protocolLevel) ||
                !mqttDetail::appendByte(&body, connectFlags) ||
                !mqttDetail::appendU16(&body, packet.keepAliveSeconds) ||
                !mqttDetail::appendString(&body, packet.clientId.data(),
                                          packet.clientId.size())) {
                return mqttError::noMemory;
            }
            if (hasWill) {
                if (!mqttDetail::appendString(&body,
                                              packet.willTopic.data(),
                                              packet.willTopic.size()) ||
                    !mqttDetail::appendBinary(&body,
                                              packet.willPayload.data(),
                                              packet.willPayload.size())) {
                    return mqttError::noMemory;
                }
            }
            if (hasUsername) {
                if (!mqttDetail::appendString(&body, packet.username.data(),
                                              packet.username.size())) {
                    return mqttError::noMemory;
                }
            }
            if (hasPassword) {
                if (!mqttDetail::appendBinary(&body, packet.password.data(),
                                              packet.password.size())) {
                    return mqttError::noMemory;
                }
            }
            // CONNECT fixed header flags are always zero.
            headerFlags = 0u;
            break;
        }
        case mqttPacketType::connack: {
            if (packet.connectReturnCode > 5u) {
                return mqttError::invalidReturnCode;
            }
            if (packet.connectReturnCode != 0u && packet.sessionPresent) {
                return mqttError::invalidFlags;
            }
            u8 ackFlags = packet.sessionPresent ? 0x01u : 0x00u;
            if (!mqttDetail::appendByte(&body, ackFlags) ||
                !mqttDetail::appendByte(&body, packet.connectReturnCode)) {
                return mqttError::noMemory;
            }
            break;
        }
        case mqttPacketType::publish: {
            if (packet.qos != mqttQos::atMostOnce &&
                packet.qos != mqttQos::atLeastOnce &&
                packet.qos != mqttQos::exactlyOnce) {
                return mqttError::invalidQos;
            }
            if (!mqttValidateTopicName(packet.topic.data(),
                                       packet.topic.size())) {
                return mqttError::invalidTopic;
            }
            if (packet.qos != mqttQos::atMostOnce &&
                packet.packetId == 0u) {
                return mqttError::invalidPacketId;
            }
            if (packet.qos == mqttQos::atMostOnce && packet.dup) {
                return mqttError::invalidFlags;
            }
            headerFlags = static_cast<u8>(
                (packet.dup ? 0x08u : 0u) |
                (static_cast<u32>(packet.qos) << 1u) |
                (packet.retain ? 0x01u : 0u));
            if (!mqttDetail::appendString(&body, packet.topic.data(),
                                          packet.topic.size())) {
                return mqttError::invalidTopic;
            }
            if (packet.qos != mqttQos::atMostOnce) {
                if (!mqttDetail::appendU16(&body, packet.packetId)) {
                    return mqttError::noMemory;
                }
            }
            if (!mqttDetail::appendBytes(&body, packet.payload.data(),
                                         packet.payload.size())) {
                return mqttError::noMemory;
            }
            break;
        }
        case mqttPacketType::puback:
        case mqttPacketType::pubrec:
        case mqttPacketType::pubrel:
        case mqttPacketType::pubcomp:
        case mqttPacketType::unsuback: {
            if (packet.packetId == 0u) {
                return mqttError::invalidPacketId;
            }
            if (!mqttDetail::appendU16(&body, packet.packetId)) {
                return mqttError::noMemory;
            }
            if (packet.type == mqttPacketType::pubrel) {
                headerFlags = 0x02u;
            }
            break;
        }
        case mqttPacketType::subscribe: {
            if (packet.packetId == 0u) {
                return mqttError::invalidPacketId;
            }
            if (packet.subscriptions.size() == 0u) {
                return mqttError::invalidArgument;
            }
            if (!mqttDetail::appendU16(&body, packet.packetId)) {
                return mqttError::noMemory;
            }
            for (usize i = 0; i < packet.subscriptions.size(); ++i) {
                const mqttTopicSubscription& sub =
                    packet.subscriptions[i];
                if (!mqttValidateTopicFilter(sub.filter.data(),
                                             sub.filter.size())) {
                    return mqttError::invalidTopicFilter;
                }
                if (sub.qos != mqttQos::atMostOnce &&
                    sub.qos != mqttQos::atLeastOnce &&
                    sub.qos != mqttQos::exactlyOnce) {
                    return mqttError::invalidQos;
                }
                if (!mqttDetail::appendString(&body, sub.filter.data(),
                                              sub.filter.size()) ||
                    !mqttDetail::appendByte(
                        &body, static_cast<u8>(sub.qos))) {
                    return mqttError::noMemory;
                }
            }
            headerFlags = 0x02u;
            break;
        }
        case mqttPacketType::suback: {
            if (packet.packetId == 0u) {
                return mqttError::invalidPacketId;
            }
            if (packet.returnCodes.size() == 0u) {
                return mqttError::invalidArgument;
            }
            if (!mqttDetail::appendU16(&body, packet.packetId)) {
                return mqttError::noMemory;
            }
            for (usize i = 0; i < packet.returnCodes.size(); ++i) {
                const u8 code = packet.returnCodes[i];
                if (code != 0u && code != 1u && code != 2u &&
                    code != 0x80u) {
                    return mqttError::invalidReturnCode;
                }
                if (!mqttDetail::appendByte(&body, code)) {
                    return mqttError::noMemory;
                }
            }
            break;
        }
        case mqttPacketType::unsubscribe: {
            if (packet.packetId == 0u) {
                return mqttError::invalidPacketId;
            }
            if (packet.subscriptions.size() == 0u) {
                return mqttError::invalidArgument;
            }
            if (!mqttDetail::appendU16(&body, packet.packetId)) {
                return mqttError::noMemory;
            }
            for (usize i = 0; i < packet.subscriptions.size(); ++i) {
                const mqttTopicSubscription& sub =
                    packet.subscriptions[i];
                if (!mqttValidateTopicFilter(sub.filter.data(),
                                             sub.filter.size())) {
                    return mqttError::invalidTopicFilter;
                }
                if (!mqttDetail::appendString(&body, sub.filter.data(),
                                              sub.filter.size())) {
                    return mqttError::noMemory;
                }
            }
            headerFlags = 0x02u;
            break;
        }
        case mqttPacketType::pingreq:
        case mqttPacketType::pingresp:
        case mqttPacketType::disconnect:
            break;
        default:
            return mqttError::invalidType;
    }
    if (static_cast<u64>(body.size()) >
        static_cast<u64>(kMqttMaxRemainingLength)) {
        return mqttError::packetTooLarge;
    }
    if (body.size() > static_cast<usize>(maxPacketSize)) {
        return mqttError::packetTooLarge;
    }
    u8 lengthBytes[4] = {0u, 0u, 0u, 0u};
    usize lengthSize = 0u;
    const mqttError lengthStatus = mqttEncodeRemainingLength(
        static_cast<u32>(body.size()), lengthBytes, &lengthSize);
    if (lengthStatus != mqttError::ok) {
        return lengthStatus;
    }
    if (!mqttDetail::appendByte(
            out, static_cast<u8>(
                     (static_cast<u8>(packet.type) << 4u) | headerFlags))) {
        return mqttError::noMemory;
    }
    if (!mqttDetail::appendBytes(out, lengthBytes, lengthSize) ||
        !mqttDetail::appendBytes(out, body.data(), body.size())) {
        return mqttError::noMemory;
    }
    return mqttError::ok;
}

inline mqttError mqttDecode(const u8* data, usize size, mqttPacket* out,
                            usize* consumed = nullptr,
                            u32 maxPacketSize = kMqttMaxRemainingLength)
    noexcept {
    if (out == nullptr || (data == nullptr && size != 0u)) {
        return mqttError::invalidArgument;
    }
    out->clear();
    if (size == 0u) {
        return mqttError::incomplete;
    }
    const u8 firstByte = data[0];
    const u8 rawType = static_cast<u8>(firstByte >> 4u);
    const u8 flags = static_cast<u8>(firstByte & 0x0Fu);
    if (rawType == 0u || rawType == 15u) {
        return mqttError::invalidType;
    }
    const mqttPacketType type = static_cast<mqttPacketType>(rawType);
    if (!mqttDetail::fixedFlagsValid(type, flags)) {
        return mqttError::invalidFlags;
    }
    u32 remainingLength = 0u;
    usize lengthSize = 0u;
    const mqttError lengthStatus = mqttDecodeRemainingLength(
        data + 1u, size - 1u, &remainingLength, &lengthSize);
    if (lengthStatus != mqttError::ok) {
        return lengthStatus;
    }
    if (remainingLength > maxPacketSize) {
        return mqttError::packetTooLarge;
    }
    const usize headerSize = 1u + lengthSize;
    if (remainingLength > static_cast<u64>(kInvalidIndex - headerSize)) {
        return mqttError::packetTooLarge;
    }
    const usize totalSize = headerSize + static_cast<usize>(remainingLength);
    if (size < totalSize) {
        return mqttError::incomplete;
    }
    mqttPacket packet;
    packet.type = type;
    packet.flags = flags;
    mqttDetail::reader reader;
    reader.data = data + headerSize;
    reader.size = static_cast<usize>(remainingLength);
    mqttError status = mqttError::ok;
    switch (type) {
        case mqttPacketType::connect: {
            ftl::string protocolName;
            status = reader.readString(&protocolName, true);
            if (status != mqttError::ok) {
                return status;
            }
            if (protocolName.size() != 4u ||
                protocolName.data()[0] != 'M' ||
                protocolName.data()[1] != 'Q' ||
                protocolName.data()[2] != 'T' ||
                protocolName.data()[3] != 'T') {
                return mqttError::malformed;
            }
            packet.protocolName = ftl::Move(protocolName);
            u8 protocolLevel = 0u;
            u8 connectFlags = 0u;
            if (!reader.readByte(&protocolLevel) ||
                !reader.readByte(&connectFlags) ||
                !reader.readU16(&packet.keepAliveSeconds)) {
                return mqttError::malformed;
            }
            if (protocolLevel != kMqttProtocolLevel311) {
                return mqttError::malformed;
            }
            if ((connectFlags & 0x01u) != 0u) {
                return mqttError::invalidFlags;
            }
            packet.protocolLevel = protocolLevel;
            packet.cleanSession = (connectFlags & 0x02u) != 0u;
            packet.willFlag = (connectFlags & 0x04u) != 0u;
            const u8 willQosBits = static_cast<u8>(
                (connectFlags >> 3u) & 0x03u);
            if (packet.willFlag) {
                if (willQosBits == 3u) {
                    return mqttError::invalidQos;
                }
                packet.willQos = static_cast<mqttQos>(willQosBits);
            } else if (willQosBits != 0u) {
                return mqttError::invalidQos;
            }
            packet.willRetain = (connectFlags & 0x20u) != 0u;
            if (!packet.willFlag && packet.willRetain) {
                return mqttError::invalidFlags;
            }
            packet.passwordFlag = (connectFlags & 0x40u) != 0u;
            packet.usernameFlag = (connectFlags & 0x80u) != 0u;
            if (packet.passwordFlag && !packet.usernameFlag) {
                return mqttError::invalidFlags;
            }
            status = reader.readString(&packet.clientId, true);
            if (status != mqttError::ok) {
                return status;
            }
            if (!packet.cleanSession && packet.clientId.size() == 0u) {
                return mqttError::malformed;
            }
            if (packet.willFlag) {
                status = reader.readString(&packet.willTopic, true);
                if (status != mqttError::ok) {
                    return status;
                }
                if (!mqttValidateTopicName(packet.willTopic.data(),
                                           packet.willTopic.size())) {
                    return mqttError::invalidTopic;
                }
                status = reader.readBinary(&packet.willPayload);
                if (status != mqttError::ok) {
                    return status;
                }
            }
            if (packet.usernameFlag) {
                status = reader.readString(&packet.username, true);
                if (status != mqttError::ok) {
                    return status;
                }
            }
            if (packet.passwordFlag) {
                status = reader.readBinary(&packet.password);
                if (status != mqttError::ok) {
                    return status;
                }
            }
            if (reader.remaining() != 0u) {
                return mqttError::malformed;
            }
            break;
        }
        case mqttPacketType::connack: {
            u8 ackFlags = 0u;
            u8 returnCode = 0u;
            if (!reader.readByte(&ackFlags) ||
                !reader.readByte(&returnCode)) {
                return mqttError::malformed;
            }
            if ((ackFlags & 0xFEu) != 0u) {
                return mqttError::invalidFlags;
            }
            if (returnCode > 5u) {
                return mqttError::invalidReturnCode;
            }
            if (returnCode != 0u && (ackFlags & 0x01u) != 0u) {
                return mqttError::invalidFlags;
            }
            if (reader.remaining() != 0u) {
                return mqttError::malformed;
            }
            packet.sessionPresent = (ackFlags & 0x01u) != 0u;
            packet.connectReturnCode = returnCode;
            break;
        }
        case mqttPacketType::publish: {
            const u8 qosBits = static_cast<u8>((flags >> 1u) & 0x03u);
            if (qosBits == 3u) {
                return mqttError::invalidQos;
            }
            packet.qos = static_cast<mqttQos>(qosBits);
            packet.dup = (flags & 0x08u) != 0u;
            packet.retain = (flags & 0x01u) != 0u;
            if (packet.qos == mqttQos::atMostOnce && packet.dup) {
                return mqttError::invalidFlags;
            }
            status = reader.readString(&packet.topic, true);
            if (status != mqttError::ok) {
                return status;
            }
            if (!mqttValidateTopicName(packet.topic.data(),
                                       packet.topic.size())) {
                return mqttError::invalidTopic;
            }
            if (packet.qos != mqttQos::atMostOnce) {
                if (!reader.readU16(&packet.packetId)) {
                    return mqttError::malformed;
                }
                if (packet.packetId == 0u) {
                    return mqttError::invalidPacketId;
                }
            }
            status = reader.readRest(&packet.payload);
            if (status != mqttError::ok) {
                return status;
            }
            break;
        }
        case mqttPacketType::puback:
        case mqttPacketType::pubrec:
        case mqttPacketType::pubrel:
        case mqttPacketType::pubcomp:
        case mqttPacketType::unsuback: {
            if (!reader.readU16(&packet.packetId)) {
                return mqttError::malformed;
            }
            if (packet.packetId == 0u) {
                return mqttError::invalidPacketId;
            }
            if (reader.remaining() != 0u) {
                return mqttError::malformed;
            }
            break;
        }
        case mqttPacketType::subscribe: {
            if (!reader.readU16(&packet.packetId)) {
                return mqttError::malformed;
            }
            if (packet.packetId == 0u) {
                return mqttError::invalidPacketId;
            }
            while (reader.remaining() != 0u) {
                mqttTopicSubscription sub;
                status = reader.readString(&sub.filter, true);
                if (status != mqttError::ok) {
                    return status;
                }
                if (!mqttValidateTopicFilter(sub.filter.data(),
                                             sub.filter.size())) {
                    return mqttError::invalidTopicFilter;
                }
                u8 qosByte = 0u;
                if (!reader.readByte(&qosByte)) {
                    return mqttError::malformed;
                }
                if ((qosByte & 0xFCu) != 0u || qosByte > 2u) {
                    return mqttError::invalidQos;
                }
                sub.qos = static_cast<mqttQos>(qosByte);
                if (!packet.subscriptions.push_back(ftl::Move(sub))) {
                    return mqttError::noMemory;
                }
            }
            if (packet.subscriptions.size() == 0u) {
                return mqttError::malformed;
            }
            break;
        }
        case mqttPacketType::suback: {
            if (!reader.readU16(&packet.packetId)) {
                return mqttError::malformed;
            }
            if (packet.packetId == 0u) {
                return mqttError::invalidPacketId;
            }
            while (reader.remaining() != 0u) {
                u8 code = 0u;
                if (!reader.readByte(&code)) {
                    return mqttError::malformed;
                }
                if (code != 0u && code != 1u && code != 2u &&
                    code != 0x80u) {
                    return mqttError::invalidReturnCode;
                }
                if (!packet.returnCodes.push_back(code)) {
                    return mqttError::noMemory;
                }
            }
            if (packet.returnCodes.size() == 0u) {
                return mqttError::malformed;
            }
            break;
        }
        case mqttPacketType::unsubscribe: {
            if (!reader.readU16(&packet.packetId)) {
                return mqttError::malformed;
            }
            if (packet.packetId == 0u) {
                return mqttError::invalidPacketId;
            }
            while (reader.remaining() != 0u) {
                mqttTopicSubscription sub;
                status = reader.readString(&sub.filter, true);
                if (status != mqttError::ok) {
                    return status;
                }
                if (!mqttValidateTopicFilter(sub.filter.data(),
                                             sub.filter.size())) {
                    return mqttError::invalidTopicFilter;
                }
                if (!packet.subscriptions.push_back(ftl::Move(sub))) {
                    return mqttError::noMemory;
                }
            }
            if (packet.subscriptions.size() == 0u) {
                return mqttError::malformed;
            }
            break;
        }
        case mqttPacketType::pingreq:
        case mqttPacketType::pingresp:
        case mqttPacketType::disconnect: {
            if (reader.remaining() != 0u) {
                return mqttError::malformed;
            }
            break;
        }
        default:
            return mqttError::invalidType;
    }
    if (consumed != nullptr) {
        *consumed = totalSize;
    }
    *out = ftl::Move(packet);
    return mqttError::ok;
}

namespace mqttDetail {

inline i64 deadlineNs(i32 timeoutMs) noexcept {
    if (timeoutMs < 0) {
        return -1;
    }
    return ftl::sys::MonotonicNs() +
           static_cast<i64>(timeoutMs) * 1000000LL;
}

inline i32 remainingMs(i64 deadline) noexcept {
    if (deadline < 0) {
        return -1;
    }
    const i64 now = ftl::sys::MonotonicNs();
    if (now >= deadline) {
        return 0;
    }
    const i64 delta = (deadline - now) / 1000000LL;
    if (delta <= 0) {
        return 1;
    }
    if (delta > 0x7FFFFFFFLL) {
        return 0x7FFFFFFF;
    }
    return static_cast<i32>(delta);
}

} // namespace mqttDetail

class mqttClient {
public:
    struct settings {
        mqttClient& owner;
        settings& set;

        explicit settings(mqttClient& value) noexcept
            : owner(value), set(*this) {}
        settings(const settings& other) noexcept
            : owner(other.owner), set(*this) {}

        settings& host(const char* value) noexcept {
            owner.host_.clear();
            if (value != nullptr) {
                (void)owner.host_.append(value);
            }
            return *this;
        }

        settings& host(const ftl::string& value) noexcept {
            owner.host_ = value;
            return *this;
        }

        settings& port(u16 value) noexcept {
            if (value != 0u) {
                owner.port_ = value;
            }
            return *this;
        }

        settings& clientId(const char* value) noexcept {
            owner.clientId_.clear();
            if (value != nullptr) {
                (void)owner.clientId_.append(value);
            }
            return *this;
        }

        settings& clientId(const ftl::string& value) noexcept {
            owner.clientId_ = value;
            return *this;
        }

        settings& username(const char* value) noexcept {
            owner.username_.clear();
            if (value != nullptr) {
                (void)owner.username_.append(value);
            }
            return *this;
        }

        settings& username(const ftl::string& value) noexcept {
            owner.username_ = value;
            return *this;
        }

        settings& password(const char* value) noexcept {
            owner.password_.clear();
            if (value != nullptr) {
                (void)owner.password_.append(value);
            }
            return *this;
        }

        settings& password(const ftl::string& value) noexcept {
            owner.password_ = value;
            return *this;
        }

        settings& keepAliveSeconds(u16 value) noexcept {
            owner.keepAliveSeconds_ = value;
            return *this;
        }

        settings& cleanSession(bool value) noexcept {
            owner.cleanSession_ = value;
            return *this;
        }

        settings& timeout(i32 milliseconds) noexcept {
            if (milliseconds < 1) {
                milliseconds = 1;
            }
            owner.connectTimeout_ = milliseconds;
            owner.readTimeout_ = milliseconds;
            owner.writeTimeout_ = milliseconds;
            return *this;
        }

        settings& connectTimeout(i32 milliseconds) noexcept {
            if (milliseconds < 1) {
                milliseconds = 1;
            }
            owner.connectTimeout_ = milliseconds;
            return *this;
        }

        settings& readTimeout(i32 milliseconds) noexcept {
            if (milliseconds < 1) {
                milliseconds = 1;
            }
            owner.readTimeout_ = milliseconds;
            return *this;
        }

        settings& writeTimeout(i32 milliseconds) noexcept {
            if (milliseconds < 1) {
                milliseconds = 1;
            }
            owner.writeTimeout_ = milliseconds;
            return *this;
        }

        settings& maxPacketSize(u32 bytes) noexcept {
            if (bytes != 0u) {
                owner.maxPacketSize_ = bytes;
            }
            return *this;
        }

        settings& willTopic(const char* value) noexcept {
            owner.willTopic_.clear();
            if (value != nullptr) {
                (void)owner.willTopic_.append(value);
            }
            return *this;
        }

        settings& willTopic(const ftl::string& value) noexcept {
            owner.willTopic_ = value;
            return *this;
        }

        settings& willPayload(const char* value) noexcept {
            owner.willPayload_.clear();
            if (value != nullptr) {
                (void)owner.willPayload_.append(value);
            }
            return *this;
        }

        settings& willPayload(const char* value, usize size) noexcept {
            owner.willPayload_.clear();
            if (value != nullptr && size != 0u) {
                (void)owner.willPayload_.append(value, size);
            }
            return *this;
        }

        settings& willPayload(const ftl::string& value) noexcept {
            owner.willPayload_ = value;
            return *this;
        }

        settings& willQos(mqttQos value) noexcept {
            owner.willQos_ = value;
            return *this;
        }

        settings& willRetain(bool value) noexcept {
            owner.willRetain_ = value;
            return *this;
        }

        settings& context(dnsResolver* resolver) noexcept {
            owner.resolverContext_ = resolver;
            return *this;
        }

        settings& context(dnsResolver& resolver) noexcept {
            owner.resolverContext_ = &resolver;
            return *this;
        }
    };

    mqttClient() noexcept : set(*this) {}
    mqttClient(const mqttClient&) = delete;
    mqttClient& operator=(const mqttClient&) = delete;

    settings set;

    mqttError connect() noexcept {
        if (isConnected()) {
            lastError_ = mqttError::ok;
            return mqttError::ok;
        }
        ftl::net::Address address;
        const mqttError resolveStatus = resolveHost(&address);
        if (resolveStatus != mqttError::ok) {
            lastError_ = resolveStatus;
            return resolveStatus;
        }
        ftl::net::TcpStream fresh;
        const ftl::net::SocketResult result =
            ftl::net::TcpStream::Connect(address, &fresh, connectTimeout_);
        if (!result.Ok()) {
            const mqttError mapped =
                (result.Error == ftl::net::SocketError::Timeout ||
                 result.Error == ftl::net::SocketError::WouldBlock)
                    ? mqttError::timeout
                    : mqttError::connectFailed;
            lastError_ = mapped;
            return mapped;
        }
        (void)fresh.SetNoDelay(true);
        stream_ = ftl::Move(fresh);
        connected_ = true;
        rx_.clear();
        rxOffset_ = 0u;
        inbox_.clear();
        pendingInbound_.clear();
        nextPacketId_ = 1u;
        connackCode_ = 0u;
        sessionPresent_ = false;
        lastSendNs_ = 0;

        mqttPacket connectPacket;
        connectPacket.type = mqttPacketType::connect;
        connectPacket.protocolName.clear();
        (void)connectPacket.protocolName.append("MQTT");
        connectPacket.protocolLevel = kMqttProtocolLevel311;
        connectPacket.cleanSession = cleanSession_;
        connectPacket.keepAliveSeconds = keepAliveSeconds_;
        connectPacket.clientId = clientId_;
        connectPacket.willFlag = willTopic_.size() != 0u;
        connectPacket.willTopic = willTopic_;
        connectPacket.willPayload = willPayload_;
        connectPacket.willQos = willQos_;
        connectPacket.willRetain = willRetain_;
        connectPacket.usernameFlag = username_.size() != 0u;
        connectPacket.username = username_;
        connectPacket.passwordFlag = password_.size() != 0u;
        connectPacket.password = password_;

        mqttError status = sendPacket(connectPacket);
        if (status != mqttError::ok) {
            closeTransport();
            lastError_ = status;
            return status;
        }
        const i64 deadline = mqttDetail::deadlineNs(connectTimeout_);
        for (;;) {
            mqttPacket packet;
            status = readPacket(&packet, deadline);
            if (status != mqttError::ok) {
                closeTransport();
                lastError_ = status;
                return status;
            }
            if (packet.type != mqttPacketType::connack) {
                closeTransport();
                lastError_ = mqttError::protocolError;
                return mqttError::protocolError;
            }
            connackCode_ = packet.connectReturnCode;
            sessionPresent_ = packet.sessionPresent;
            if (packet.connectReturnCode != 0u) {
                closeTransport();
                lastError_ = mqttError::connackRefused;
                return mqttError::connackRefused;
            }
            lastError_ = mqttError::ok;
            return mqttError::ok;
        }
    }

    mqttError disconnect() noexcept {
        if (!isConnected()) {
            lastError_ = mqttError::notConnected;
            return mqttError::notConnected;
        }
        mqttPacket packet;
        packet.type = mqttPacketType::disconnect;
        const mqttError status = sendPacket(packet);
        closeTransport();
        lastError_ = status;
        return status;
    }

    void close() noexcept {
        closeTransport();
    }

    bool isConnected() const noexcept {
        return connected_ && stream_.IsOpen();
    }

    u8 connackReturnCode() const noexcept { return connackCode_; }
    bool sessionPresent() const noexcept { return sessionPresent_; }
    mqttError lastError() const noexcept { return lastError_; }

    mqttError publish(const char* topic, const void* payload,
                      usize payloadSize, mqttQos qos, bool retain = false,
                      u16* packetId = nullptr) noexcept {
        if (packetId != nullptr) {
            *packetId = 0u;
        }
        if (topic == nullptr || (payload == nullptr && payloadSize != 0u)) {
            lastError_ = mqttError::invalidArgument;
            return lastError_;
        }
        if (!isConnected()) {
            lastError_ = mqttError::notConnected;
            return lastError_;
        }
        mqttPacket packet;
        packet.type = mqttPacketType::publish;
        packet.topic.clear();
        (void)packet.topic.append(topic);
        packet.payload.clear();
        if (payloadSize != 0u) {
            (void)packet.payload.append(
                static_cast<const char*>(payload), payloadSize);
        }
        packet.qos = qos;
        packet.retain = retain;
        u16 id = 0u;
        if (qos != mqttQos::atMostOnce) {
            id = allocatePacketId();
            packet.packetId = id;
            if (packetId != nullptr) {
                *packetId = id;
            }
        }
        const mqttError status = sendPacket(packet);
        if (status != mqttError::ok) {
            lastError_ = status;
            return status;
        }
        if (qos == mqttQos::atMostOnce) {
            lastError_ = mqttError::ok;
            return mqttError::ok;
        }
        if (qos == mqttQos::atLeastOnce) {
            const mqttError waitStatus = waitForAck(
                mqttPacketType::puback, id);
            lastError_ = waitStatus;
            return waitStatus;
        }
        mqttError waitStatus = waitForAck(mqttPacketType::pubrec, id);
        if (waitStatus != mqttError::ok) {
            lastError_ = waitStatus;
            return waitStatus;
        }
        mqttPacket pubrel;
        pubrel.type = mqttPacketType::pubrel;
        pubrel.packetId = id;
        waitStatus = sendPacket(pubrel);
        if (waitStatus != mqttError::ok) {
            lastError_ = waitStatus;
            return waitStatus;
        }
        waitStatus = waitForAck(mqttPacketType::pubcomp, id);
        lastError_ = waitStatus;
        return waitStatus;
    }

    mqttError publish(const char* topic, const char* payload,
                      mqttQos qos = mqttQos::atMostOnce,
                      bool retain = false,
                      u16* packetId = nullptr) noexcept {
        const usize size = payload != nullptr ? ftl::cstr::Len(payload) : 0u;
        return publish(topic, payload, size, qos, retain, packetId);
    }

    mqttError publish(const ftl::string& topic,
                      const ftl::string& payload,
                      mqttQos qos = mqttQos::atMostOnce,
                      bool retain = false,
                      u16* packetId = nullptr) noexcept {
        return publish(topic.c_str(), payload.data(), payload.size(), qos,
                       retain, packetId);
    }

    mqttError subscribe(const char* topicFilter, mqttQos qos,
                        mqttSuback* suback = nullptr,
                        u16* packetId = nullptr) noexcept {
        mqttTopicSubscription subscription;
        subscription.filter.clear();
        if (topicFilter != nullptr) {
            (void)subscription.filter.append(topicFilter);
        }
        subscription.qos = qos;
        return subscribe(&subscription, 1u, suback, packetId);
    }

    mqttError subscribe(const ftl::string& topicFilter, mqttQos qos,
                        mqttSuback* suback = nullptr,
                        u16* packetId = nullptr) noexcept {
        return subscribe(topicFilter.c_str(), qos, suback, packetId);
    }

    mqttError subscribe(const mqttTopicSubscription* filters, usize count,
                        mqttSuback* suback = nullptr,
                        u16* packetId = nullptr) noexcept {
        if (suback != nullptr) {
            suback->clear();
        }
        if (packetId != nullptr) {
            *packetId = 0u;
        }
        if (filters == nullptr || count == 0u) {
            lastError_ = mqttError::invalidArgument;
            return lastError_;
        }
        if (!isConnected()) {
            lastError_ = mqttError::notConnected;
            return lastError_;
        }
        mqttPacket packet;
        packet.type = mqttPacketType::subscribe;
        packet.packetId = allocatePacketId();
        if (packetId != nullptr) {
            *packetId = packet.packetId;
        }
        for (usize i = 0; i < count; ++i) {
            if (!packet.subscriptions.push_back(filters[i])) {
                lastError_ = mqttError::noMemory;
                return lastError_;
            }
        }
        const u16 id = packet.packetId;
        mqttError status = sendPacket(packet);
        if (status != mqttError::ok) {
            lastError_ = status;
            return status;
        }
        const i64 deadline = mqttDetail::deadlineNs(readTimeout_);
        for (;;) {
            mqttPacket incoming;
            status = readPacket(&incoming, deadline);
            if (status != mqttError::ok) {
                if (status != mqttError::timeout) {
                    closeTransport();
                }
                lastError_ = status;
                return status;
            }
            if (incoming.type == mqttPacketType::suback &&
                incoming.packetId == id) {
                const bool failed = incoming.returnCodes.size() != count;
                if (suback != nullptr) {
                    suback->packetId = incoming.packetId;
                    suback->returnCodes = incoming.returnCodes;
                } else {
                    (void)incoming.returnCodes;
                }
                if (failed) {
                    lastError_ = mqttError::subscribeFailed;
                    return lastError_;
                }
                for (usize i = 0; i < incoming.returnCodes.size(); ++i) {
                    if (incoming.returnCodes[i] > 2u) {
                        lastError_ = mqttError::subscribeFailed;
                        return lastError_;
                    }
                }
                lastError_ = mqttError::ok;
                return mqttError::ok;
            }
            status = processIncomingDuringWait(incoming);
            if (status != mqttError::ok) {
                lastError_ = status;
                return status;
            }
        }
    }

    mqttError unsubscribe(const char* topicFilter,
                          u16* packetId = nullptr) noexcept {
        if (packetId != nullptr) {
            *packetId = 0u;
        }
        if (topicFilter == nullptr) {
            lastError_ = mqttError::invalidArgument;
            return lastError_;
        }
        if (!isConnected()) {
            lastError_ = mqttError::notConnected;
            return lastError_;
        }
        mqttPacket packet;
        packet.type = mqttPacketType::unsubscribe;
        packet.packetId = allocatePacketId();
        if (packetId != nullptr) {
            *packetId = packet.packetId;
        }
        mqttTopicSubscription subscription;
        subscription.filter.clear();
        (void)subscription.filter.append(topicFilter);
        if (!packet.subscriptions.push_back(ftl::Move(subscription))) {
            lastError_ = mqttError::noMemory;
            return lastError_;
        }
        const u16 id = packet.packetId;
        mqttError status = sendPacket(packet);
        if (status != mqttError::ok) {
            lastError_ = status;
            return status;
        }
        const i64 deadline = mqttDetail::deadlineNs(readTimeout_);
        for (;;) {
            mqttPacket incoming;
            status = readPacket(&incoming, deadline);
            if (status != mqttError::ok) {
                if (status != mqttError::timeout) {
                    closeTransport();
                }
                lastError_ = status;
                return status;
            }
            if (incoming.type == mqttPacketType::unsuback &&
                incoming.packetId == id) {
                lastError_ = mqttError::ok;
                return mqttError::ok;
            }
            status = processIncomingDuringWait(incoming);
            if (status != mqttError::ok) {
                lastError_ = status;
                return status;
            }
        }
    }

    mqttError unsubscribe(const ftl::string& topicFilter,
                          u16* packetId = nullptr) noexcept {
        return unsubscribe(topicFilter.c_str(), packetId);
    }

    mqttError ping() noexcept {
        if (!isConnected()) {
            lastError_ = mqttError::notConnected;
            return lastError_;
        }
        mqttPacket packet;
        packet.type = mqttPacketType::pingreq;
        mqttError status = sendPacket(packet);
        if (status != mqttError::ok) {
            lastError_ = status;
            return status;
        }
        const i64 deadline = mqttDetail::deadlineNs(readTimeout_);
        for (;;) {
            mqttPacket incoming;
            status = readPacket(&incoming, deadline);
            if (status != mqttError::ok) {
                if (status != mqttError::timeout) {
                    closeTransport();
                }
                lastError_ = status;
                return status;
            }
            if (incoming.type == mqttPacketType::pingresp) {
                lastError_ = mqttError::ok;
                return mqttError::ok;
            }
            status = processIncomingDuringWait(incoming);
            if (status != mqttError::ok) {
                lastError_ = status;
                return status;
            }
        }
    }

    mqttError poll(i32 timeoutMs) noexcept {
        if (!isConnected()) {
            lastError_ = mqttError::notConnected;
            return lastError_;
        }
        mqttError status = maybeKeepAlive();
        if (status != mqttError::ok) {
            lastError_ = status;
            return status;
        }
        if (!inbox_.empty()) {
            lastError_ = mqttError::ok;
            return mqttError::ok;
        }
        const i64 deadline = mqttDetail::deadlineNs(timeoutMs);
        mqttPacket packet;
        status = readPacket(&packet, deadline);
        if (status != mqttError::ok) {
            lastError_ = status;
            if (status != mqttError::timeout) {
                closeTransport();
            }
            return status;
        }
        status = dispatchPacket(packet);
        if (status != mqttError::ok) {
            lastError_ = status;
            return status;
        }
        lastError_ = mqttError::ok;
        return mqttError::ok;
    }

    mqttError receive(mqttMessage* out, i32 timeoutMs = -1) noexcept {
        if (out == nullptr) {
            lastError_ = mqttError::invalidArgument;
            return lastError_;
        }
        out->clear();
        if (!isConnected()) {
            lastError_ = mqttError::notConnected;
            return lastError_;
        }
        if (!inbox_.empty()) {
            *out = ftl::Move(inbox_[0]);
            inbox_.erase(0u);
            lastError_ = mqttError::ok;
            return mqttError::ok;
        }
        const i64 deadline = mqttDetail::deadlineNs(timeoutMs);
        for (;;) {
            if (!inbox_.empty()) {
                *out = ftl::Move(inbox_[0]);
                inbox_.erase(0u);
                lastError_ = mqttError::ok;
                return mqttError::ok;
            }
            mqttError status = maybeKeepAlive();
            if (status != mqttError::ok) {
                lastError_ = status;
                return status;
            }
            mqttPacket packet;
            status = readPacket(&packet, deadline);
            if (status != mqttError::ok) {
                if (status != mqttError::timeout) {
                    closeTransport();
                }
                lastError_ = status;
                return status;
            }
            status = dispatchPacket(packet);
            if (status != mqttError::ok) {
                lastError_ = status;
                return status;
            }
        }
    }

private:
    static mqttError mapSocketError(ftl::net::SocketError error,
                                    bool sending) noexcept {
        if (error == ftl::net::SocketError::Timeout ||
            error == ftl::net::SocketError::WouldBlock) {
            return mqttError::timeout;
        }
        if (error == ftl::net::SocketError::Closed ||
            error == ftl::net::SocketError::ConnectionReset ||
            error == ftl::net::SocketError::BrokenPipe) {
            return mqttError::closed;
        }
        if (error == ftl::net::SocketError::NotConnected) {
            return mqttError::notConnected;
        }
        return sending ? mqttError::sendFailed : mqttError::recvFailed;
    }

    mqttError resolveHost(ftl::net::Address* out) noexcept {
        if (out == nullptr || host_.size() == 0u) {
            return mqttError::invalidArgument;
        }
        if (host_.Equals(ftl::string("localhost"))) {
            if (ftl::net::ParseIpv4("127.0.0.1", out, port_)) {
                return mqttError::ok;
            }
            return mqttError::dnsFailure;
        }
        if (ftl::net::ParseIpv4(host_.c_str(), out, port_)) {
            return mqttError::ok;
        }
        if (ftl::net::ParseIpv6(host_.c_str(), out, port_)) {
            return mqttError::ok;
        }
        dnsResolver* resolver =
            resolverContext_ != nullptr ? resolverContext_ : &defaultResolver_;
        ftl::net::Address resolved;
        const dnsError error = resolver->resolve(
            host_.c_str(), &resolved, connectTimeout_);
        if (error != dnsError::ok) {
            return error == dnsError::timeout ? mqttError::timeout
                                              : mqttError::dnsFailure;
        }
        if (!resolved.SetPort(port_)) {
            return mqttError::dnsFailure;
        }
        *out = resolved;
        return mqttError::ok;
    }

    void closeTransport() noexcept {
        if (stream_.IsOpen()) {
            (void)stream_.Close();
        }
        connected_ = false;
        rx_.clear();
        rxOffset_ = 0u;
        inbox_.clear();
        pendingInbound_.clear();
    }

    void compactRx() noexcept {
        if (rxOffset_ == 0u) {
            return;
        }
        if (rxOffset_ >= rx_.size()) {
            rx_.clear();
            rxOffset_ = 0u;
            return;
        }
        const usize remaining = rx_.size() - rxOffset_;
        for (usize i = 0; i < remaining; ++i) {
            rx_[i] = rx_[rxOffset_ + i];
        }
        (void)rx_.resize(remaining);
        rxOffset_ = 0u;
    }

    mqttError fillRx(i32 timeoutMs) noexcept {
        if (!stream_.IsOpen()) {
            return mqttError::closed;
        }
        compactRx();
        u8 chunk[4096];
        const ftl::net::SocketIoResult received =
            stream_.RecvSome(chunk, sizeof(chunk), timeoutMs);
        if (!received.Ok()) {
            const mqttError mapped = mapSocketError(received.Error, false);
            if (mapped != mqttError::timeout) {
                closeTransport();
            }
            return mapped;
        }
        if (received.Bytes == 0u) {
            closeTransport();
            return mqttError::closed;
        }
        if (!rx_.reserve(rx_.size() + received.Bytes)) {
            return mqttError::noMemory;
        }
        for (usize i = 0; i < received.Bytes; ++i) {
            if (!rx_.push_back(chunk[i])) {
                return mqttError::noMemory;
            }
        }
        return mqttError::ok;
    }

    mqttError readPacket(mqttPacket* out, i64 deadline) noexcept {
        if (out == nullptr) {
            return mqttError::invalidArgument;
        }
        for (;;) {
            const usize available = rx_.size() - rxOffset_;
            if (available != 0u) {
                mqttPacket packet;
                usize consumed = 0u;
                const mqttError status = mqttDecode(
                    rx_.data() + rxOffset_, available, &packet, &consumed,
                    maxPacketSize_);
                if (status == mqttError::ok) {
                    rxOffset_ += consumed;
                    if (rxOffset_ >= rx_.size()) {
                        rx_.clear();
                        rxOffset_ = 0u;
                    }
                    *out = ftl::Move(packet);
                    return mqttError::ok;
                }
                if (status != mqttError::incomplete) {
                    return status;
                }
            }
            const i32 waitMs = mqttDetail::remainingMs(deadline);
            const mqttError fillStatus = fillRx(waitMs);
            if (fillStatus != mqttError::ok) {
                return fillStatus;
            }
        }
    }

    mqttError sendPacket(const mqttPacket& packet) noexcept {
        if (!isConnected()) {
            return mqttError::notConnected;
        }
        ftl::vector<u8> wire;
        const mqttError encodeStatus =
            mqttEncode(packet, &wire, maxPacketSize_);
        if (encodeStatus != mqttError::ok) {
            return encodeStatus;
        }
        const ftl::net::SocketResult result = stream_.SendAll(
            wire.data(), wire.size(), writeTimeout_);
        if (!result.Ok()) {
            const mqttError mapped = mapSocketError(result.Error, true);
            if (mapped != mqttError::timeout) {
                closeTransport();
            }
            return mapped;
        }
        lastSendNs_ = ftl::sys::MonotonicNs();
        return mqttError::ok;
    }

    mqttError maybeKeepAlive() noexcept {
        if (!isConnected() || keepAliveSeconds_ == 0u) {
            return mqttError::ok;
        }
        const i64 now = ftl::sys::MonotonicNs();
        if (lastSendNs_ == 0) {
            lastSendNs_ = now;
            return mqttError::ok;
        }
        const i64 intervalNs =
            static_cast<i64>(keepAliveSeconds_) * 500000000LL;
        if (now - lastSendNs_ < intervalNs) {
            return mqttError::ok;
        }
        mqttPacket pingRequest;
        pingRequest.type = mqttPacketType::pingreq;
        return sendPacket(pingRequest);
    }

    u16 allocatePacketId() noexcept {
        u16 id = nextPacketId_;
        if (id == 0u) {
            id = 1u;
        }
        nextPacketId_ = id == kMqttMaxPacketId
                            ? static_cast<u16>(1u)
                            : static_cast<u16>(id + 1u);
        return id;
    }

    mqttError waitForAck(mqttPacketType expectedType, u16 id) noexcept {
        const i64 deadline = mqttDetail::deadlineNs(readTimeout_);
        for (;;) {
            mqttPacket incoming;
            mqttError status = readPacket(&incoming, deadline);
            if (status != mqttError::ok) {
                if (status != mqttError::timeout) {
                    closeTransport();
                }
                return status;
            }
            if (incoming.type == expectedType &&
                incoming.packetId == id) {
                return mqttError::ok;
            }
            status = processIncomingDuringWait(incoming);
            if (status != mqttError::ok) {
                return status;
            }
        }
    }

    mqttError processIncomingDuringWait(const mqttPacket& packet) noexcept {
        if (packet.type == mqttPacketType::publish) {
            return handleIncomingPublish(packet);
        }
        if (packet.type == mqttPacketType::pubrel) {
            return handleIncomingPubrel(packet);
        }
        return mqttError::ok;
    }

    mqttError dispatchPacket(const mqttPacket& packet) noexcept {
        if (packet.type == mqttPacketType::publish) {
            return handleIncomingPublish(packet);
        }
        if (packet.type == mqttPacketType::pubrel) {
            return handleIncomingPubrel(packet);
        }
        return mqttError::ok;
    }

    mqttError handleIncomingPublish(const mqttPacket& packet) noexcept {
        if (packet.qos == mqttQos::atMostOnce) {
            mqttMessage message;
            message.topic = packet.topic;
            message.payload = packet.payload;
            message.qos = packet.qos;
            message.retain = packet.retain;
            message.dup = packet.dup;
            message.packetId = 0u;
            if (!inbox_.push_back(ftl::Move(message))) {
                return mqttError::noMemory;
            }
            return mqttError::ok;
        }
        if (packet.qos == mqttQos::atLeastOnce) {
            mqttPacket ack;
            ack.type = mqttPacketType::puback;
            ack.packetId = packet.packetId;
            const mqttError ackStatus = sendPacket(ack);
            if (ackStatus != mqttError::ok) {
                return ackStatus;
            }
            mqttMessage message;
            message.topic = packet.topic;
            message.payload = packet.payload;
            message.qos = packet.qos;
            message.retain = packet.retain;
            message.dup = packet.dup;
            message.packetId = packet.packetId;
            if (!inbox_.push_back(ftl::Move(message))) {
                return mqttError::noMemory;
            }
            return mqttError::ok;
        }
        mqttPacket pubrec;
        pubrec.type = mqttPacketType::pubrec;
        pubrec.packetId = packet.packetId;
        const mqttError recStatus = sendPacket(pubrec);
        if (recStatus != mqttError::ok) {
            return recStatus;
        }
        usize existing = kInvalidIndex;
        for (usize i = 0; i < pendingInbound_.size(); ++i) {
            if (pendingInbound_[i].packetId == packet.packetId) {
                existing = i;
                break;
            }
        }
        if (existing == kInvalidIndex) {
            mqttMessage message;
            message.topic = packet.topic;
            message.payload = packet.payload;
            message.qos = packet.qos;
            message.retain = packet.retain;
            message.dup = packet.dup;
            message.packetId = packet.packetId;
            if (!pendingInbound_.push_back(ftl::Move(message))) {
                return mqttError::noMemory;
            }
        }
        return mqttError::ok;
    }

    mqttError handleIncomingPubrel(const mqttPacket& packet) noexcept {
        usize found = kInvalidIndex;
        for (usize i = 0; i < pendingInbound_.size(); ++i) {
            if (pendingInbound_[i].packetId == packet.packetId) {
                found = i;
                break;
            }
        }
        mqttPacket pubcomp;
        pubcomp.type = mqttPacketType::pubcomp;
        pubcomp.packetId = packet.packetId;
        const mqttError compStatus = sendPacket(pubcomp);
        if (compStatus != mqttError::ok) {
            return compStatus;
        }
        if (found != kInvalidIndex) {
            if (!inbox_.push_back(ftl::Move(pendingInbound_[found]))) {
                return mqttError::noMemory;
            }
            pendingInbound_.erase(found);
        }
        return mqttError::ok;
    }

    dnsResolver defaultResolver_;
    dnsResolver* resolverContext_ = nullptr;
    ftl::net::TcpStream stream_;
    bool connected_ = false;
    ftl::string host_ = "127.0.0.1";
    u16 port_ = kMqttDefaultPort;
    ftl::string clientId_;
    ftl::string username_;
    ftl::string password_;
    u16 keepAliveSeconds_ = 60u;
    bool cleanSession_ = true;
    i32 connectTimeout_ = 5000;
    i32 readTimeout_ = 5000;
    i32 writeTimeout_ = 5000;
    u32 maxPacketSize_ = kMqttMaxRemainingLength;
    ftl::string willTopic_;
    ftl::string willPayload_;
    mqttQos willQos_ = mqttQos::atMostOnce;
    bool willRetain_ = false;
    ftl::vector<u8> rx_;
    usize rxOffset_ = 0u;
    u16 nextPacketId_ = 1u;
    i64 lastSendNs_ = 0;
    ftl::vector<mqttMessage> inbox_;
    ftl::vector<mqttMessage> pendingInbound_;
    u8 connackCode_ = 0u;
    bool sessionPresent_ = false;
    mqttError lastError_ = mqttError::ok;
};

} // namespace ftl::protocol
