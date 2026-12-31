#pragma once

// QUIC v1 (RFC 9000/9001) transport: frames, ACK/loss recovery, streams,
// flow control, TLS 1.3 handshake in CRYPTO frames, single UDP server.
// Freestanding-safe, no std/CRT, no exceptions/RTTI/virtual.

#include "quic_tls.hpp"
#include "../core/network.hpp"
#include "../core/ptr.hpp"
#include "../mt.hpp"
#include "../atomic.hpp"

namespace ftl::protocol::quic {

inline constexpr usize quicMaxDatagram = 1200;
inline constexpr usize quicMaxConnections = 16;
inline constexpr usize quicMaxStreams = 256;
inline constexpr usize quicSentSlotCount = 24;
inline constexpr usize quicSentSlotSize = 1280;
inline constexpr usize quicStreamLimit = 8u * 1024u * 1024u;
inline constexpr usize quicHandshakeLimit = 32768;
inline constexpr u64 quicDefaultIdleTimeoutMs = 30000;
inline constexpr u64 quicMaxDataCap = 32u * 1024u * 1024u;
inline constexpr u64 quicMaxStreamDataCap = 16u * 1024u * 1024u;

inline constexpr u64 quicFramePadding = 0x00;
inline constexpr u64 quicFramePing = 0x01;
inline constexpr u64 quicFrameAck = 0x02;
inline constexpr u64 quicFrameAckEcn = 0x03;
inline constexpr u64 quicFrameResetStream = 0x04;
inline constexpr u64 quicFrameStopSending = 0x05;
inline constexpr u64 quicFrameCrypto = 0x06;
inline constexpr u64 quicFrameNewToken = 0x07;
inline constexpr u64 quicFrameMaxData = 0x10;
inline constexpr u64 quicFrameMaxStreamData = 0x11;
inline constexpr u64 quicFrameMaxStreamsBidi = 0x12;
inline constexpr u64 quicFrameMaxStreamsUni = 0x13;
inline constexpr u64 quicFrameDataBlocked = 0x14;
inline constexpr u64 quicFrameStreamDataBlocked = 0x15;
inline constexpr u64 quicFrameStreamsBlockedBidi = 0x16;
inline constexpr u64 quicFrameStreamsBlockedUni = 0x17;
inline constexpr u64 quicFrameNewConnectionId = 0x18;
inline constexpr u64 quicFrameRetireConnectionId = 0x19;
inline constexpr u64 quicFramePathChallenge = 0x1a;
inline constexpr u64 quicFramePathResponse = 0x1b;
inline constexpr u64 quicFrameConnectionCloseTransport = 0x1c;
inline constexpr u64 quicFrameConnectionCloseApplication = 0x1d;
inline constexpr u64 quicFrameHandshakeDone = 0x1e;

inline constexpr u8 quicLevelInitial = 0;
inline constexpr u8 quicLevelHandshake = 1;
inline constexpr u8 quicLevelApplication = 2;

inline constexpr u64 quicTransportErrorFlowControl = 0x03;
inline constexpr u64 quicTransportErrorStreamLimit = 0x04;
inline constexpr u64 quicTransportErrorStreamState = 0x05;
inline constexpr u64 quicTransportErrorFinalSize = 0x06;
inline constexpr u64 quicTransportErrorFrameEncoding = 0x07;
inline constexpr u64 quicTransportErrorProtocolViolation = 0x0a;

inline u64 quicNowNs() noexcept {
    return static_cast<u64>(ftl::sys::MonotonicNs());
}

struct quicAckRange {
    u64 smallest = 0;
    u64 largest = 0;
};

struct quicFrame {
    u64 type = 0;
    u64 streamId = 0;
    u64 offset = 0;
    u64 length = 0;
    u64 value = 0;
    u64 errorCode = 0;
    u64 finalSize = 0;
    u64 frameTypeValue = 0;
    u64 largestAcked = 0;
    u64 ackDelay = 0;
    u64 ackRangeCount = 0;
    quicAckRange ackRanges[64];
    const u8* data = nullptr;
    usize dataLength = 0;
    bool fin = false;
};

namespace detail {

inline bool frameReadVar(const u8* data, usize length, usize* position,
                         u64* value) noexcept {
    if (*position >= length) {
        return false;
    }
    usize consumed = 0;
    if (!readVarInt(data + *position, length - *position, value, &consumed)) {
        return false;
    }
    *position += consumed;
    return true;
}

} // namespace detail

inline bool decodeFrame(const u8* data, usize length, usize* position,
                        quicFrame* frame) noexcept {
    if (data == nullptr || position == nullptr || frame == nullptr ||
        *position >= length) {
        return false;
    }
    *frame = quicFrame();
    u64 type = 0;
    if (!detail::frameReadVar(data, length, position, &type)) {
        return false;
    }
    frame->type = type;
    const usize posAfterType = *position;
    (void)posAfterType;
    if (type == quicFramePadding) {
        return true;
    }
    if (type == quicFramePing) {
        return true;
    }
    if (type == quicFrameAck || type == quicFrameAckEcn) {
        u64 largest = 0;
        u64 delay = 0;
        u64 extraRanges = 0;
        u64 firstRange = 0;
        if (!detail::frameReadVar(data, length, position, &largest) ||
            !detail::frameReadVar(data, length, position, &delay) ||
            !detail::frameReadVar(data, length, position, &extraRanges) ||
            !detail::frameReadVar(data, length, position, &firstRange)) {
            return false;
        }
        if (extraRanges > 8000 || firstRange > largest) {
            return false;
        }
        frame->largestAcked = largest;
        frame->ackDelay = delay;
        u64 smallest = largest - firstRange;
        usize stored = 0;
        frame->ackRanges[stored++] = quicAckRange{smallest, largest};
        u64 previousSmallest = smallest;
        for (u64 i = 0; i < extraRanges; ++i) {
            u64 gap = 0;
            u64 rangeLength = 0;
            if (!detail::frameReadVar(data, length, position, &gap) ||
                !detail::frameReadVar(data, length, position, &rangeLength)) {
                return false;
            }
            if (previousSmallest < 2u || gap > previousSmallest - 2u) {
                return false;
            }
            const u64 nextLargest = previousSmallest - gap - 2u;
            if (rangeLength > nextLargest) {
                return false;
            }
            const u64 nextSmallest = nextLargest - rangeLength;
            if (stored < 64) {
                frame->ackRanges[stored++] =
                    quicAckRange{nextSmallest, nextLargest};
            }
            previousSmallest = nextSmallest;
        }
        if (type == quicFrameAckEcn) {
            u64 ecn = 0;
            for (int i = 0; i < 3; ++i) {
                if (!detail::frameReadVar(data, length, position, &ecn)) {
                    return false;
                }
            }
        }
        frame->ackRangeCount = stored;
        return true;
    }
    if (type == quicFrameResetStream) {
        return detail::frameReadVar(data, length, position, &frame->streamId) &&
               detail::frameReadVar(data, length, position,
                                    &frame->errorCode) &&
               detail::frameReadVar(data, length, position, &frame->finalSize);
    }
    if (type == quicFrameStopSending) {
        return detail::frameReadVar(data, length, position, &frame->streamId) &&
               detail::frameReadVar(data, length, position, &frame->errorCode);
    }
    if (type == quicFrameCrypto) {
        u64 offset = 0;
        u64 frameLength = 0;
        if (!detail::frameReadVar(data, length, position, &offset) ||
            !detail::frameReadVar(data, length, position, &frameLength) ||
            frameLength > static_cast<u64>(length - *position)) {
            return false;
        }
        frame->offset = offset;
        frame->length = frameLength;
        frame->dataLength = static_cast<usize>(frameLength);
        frame->data = data + *position;
        *position += frame->dataLength;
        return true;
    }
    if (type == quicFrameNewToken) {
        u64 tokenLength = 0;
        if (!detail::frameReadVar(data, length, position, &tokenLength) ||
            tokenLength > static_cast<u64>(length - *position)) {
            return false;
        }
        *position += static_cast<usize>(tokenLength);
        return true;
    }
    if ((type & 0xF8u) == 0x08u) {
        if (!detail::frameReadVar(data, length, position, &frame->streamId)) {
            return false;
        }
        if (type & 0x04u) {
            if (!detail::frameReadVar(data, length, position,
                                      &frame->offset)) {
                return false;
            }
        }
        u64 frameLength = 0;
        if (type & 0x02u) {
            if (!detail::frameReadVar(data, length, position, &frameLength)) {
                return false;
            }
        } else {
            frameLength = static_cast<u64>(length - *position);
        }
        if (frameLength > static_cast<u64>(length - *position)) {
            return false;
        }
        frame->length = frameLength;
        frame->dataLength = static_cast<usize>(frameLength);
        frame->data = data + *position;
        frame->fin = (type & 0x01u) != 0u;
        *position += frame->dataLength;
        return true;
    }
    if (type == quicFrameMaxData || type == quicFrameMaxStreamsBidi ||
        type == quicFrameMaxStreamsUni || type == quicFrameDataBlocked ||
        type == quicFrameStreamsBlockedBidi ||
        type == quicFrameStreamsBlockedUni) {
        return detail::frameReadVar(data, length, position, &frame->value);
    }
    if (type == quicFrameMaxStreamData ||
        type == quicFrameStreamDataBlocked) {
        return detail::frameReadVar(data, length, position, &frame->streamId) &&
               detail::frameReadVar(data, length, position, &frame->value);
    }
    if (type == quicFrameNewConnectionId) {
        u64 sequence = 0;
        u64 retirePriorTo = 0;
        if (!detail::frameReadVar(data, length, position, &sequence) ||
            !detail::frameReadVar(data, length, position, &retirePriorTo) ||
            *position >= length) {
            return false;
        }
        frame->streamId = sequence;
        frame->offset = retirePriorTo;
        const usize cidLength = data[*position];
        ++(*position);
        if (cidLength == 0 || cidLength > quicMaxCidSize ||
            length - *position < cidLength + 16) {
            return false;
        }
        *position += cidLength + 16;
        return true;
    }
    if (type == quicFrameRetireConnectionId) {
        return detail::frameReadVar(data, length, position, &frame->value);
    }
    if (type == quicFramePathChallenge || type == quicFramePathResponse) {
        if (length - *position < 8) {
            return false;
        }
        frame->data = data + *position;
        frame->dataLength = 8;
        *position += 8;
        return true;
    }
    if (type == quicFrameConnectionCloseTransport ||
        type == quicFrameConnectionCloseApplication) {
        if (!detail::frameReadVar(data, length, position, &frame->errorCode)) {
            return false;
        }
        if (type == quicFrameConnectionCloseTransport) {
            if (!detail::frameReadVar(data, length, position,
                                      &frame->frameTypeValue)) {
                return false;
            }
        }
        u64 reasonLength = 0;
        if (!detail::frameReadVar(data, length, position, &reasonLength) ||
            reasonLength > static_cast<u64>(length - *position)) {
            return false;
        }
        frame->data = data + *position;
        frame->dataLength = static_cast<usize>(reasonLength);
        *position += frame->dataLength;
        return true;
    }
    if (type == quicFrameHandshakeDone) {
        return true;
    }
    return false;
}

struct quicReorderBuffer {
    ftl::vector<u8> data;
    ftl::vector<u8> present;
    usize contiguous = 0;
    usize consumed = 0;
    usize limit = 0;
    usize uniqueBytes = 0;
    u64 highestOffset = 0;

    void reset(usize maxBytes) noexcept {
        data.clear();
        present.clear();
        contiguous = 0;
        consumed = 0;
        limit = maxBytes;
        uniqueBytes = 0;
        highestOffset = 0;
    }

    bool insertTracked(u64 offset, const u8* bytes, usize length,
                       usize* newBytesOut = nullptr,
                       bool* conflictOut = nullptr) noexcept {
        if (newBytesOut != nullptr) {
            *newBytesOut = 0;
        }
        if (conflictOut != nullptr) {
            *conflictOut = false;
        }
        if (length == 0) {
            return true;
        }
        if (bytes == nullptr || offset > static_cast<u64>(limit) ||
            static_cast<u64>(length) >
                static_cast<u64>(limit) - offset) {
            return false;
        }
        const u64 end64 = offset + static_cast<u64>(length);
        const usize end = static_cast<usize>(end64);
        if (data.size() < end) {
            if (!data.resize(end)) {
                return false;
            }
        }
        if (present.size() < end) {
            if (!present.resize(end, 0)) {
                return false;
            }
        }
        const usize start = static_cast<usize>(offset);
        usize newBytes = 0;
        for (usize i = 0; i < length; ++i) {
            const usize index = start + i;
            if (present[index] == 0) {
                data[index] = bytes[i];
                present[index] = 1;
                ++newBytes;
            } else if (data[index] != bytes[i]) {
                if (conflictOut != nullptr) {
                    *conflictOut = true;
                }
                return false;
            }
        }
        uniqueBytes += newBytes;
        if (end64 > highestOffset) {
            highestOffset = end64;
        }
        if (newBytesOut != nullptr) {
            *newBytesOut = newBytes;
        }
        while (contiguous < data.size() && contiguous < present.size() &&
               present[contiguous] != 0) {
            ++contiguous;
        }
        return true;
    }

    bool insert(u64 offset, const u8* bytes, usize length) noexcept {
        return insertTracked(offset, bytes, length);
    }

    [[nodiscard]] usize available() const noexcept {
        return contiguous > consumed ? contiguous - consumed : 0;
    }

    [[nodiscard]] const u8* availableData() const noexcept {
        return data.data() + consumed;
    }

    void markConsumed() noexcept { consumed = contiguous; }
};

struct quicAckTracker {
    quicAckRange ranges[64];
    usize rangeCount = 0;
    u64 largestReceived = 0;
    bool hasReceived = false;
    bool ackPending = false;

    void reset() noexcept {
        rangeCount = 0;
        largestReceived = 0;
        hasReceived = false;
        ackPending = false;
    }

    [[nodiscard]] bool contains(u64 pn) const noexcept {
        for (usize i = 0; i < rangeCount; ++i) {
            if (pn >= ranges[i].smallest && pn <= ranges[i].largest) {
                return true;
            }
        }
        return false;
    }

    bool insert(u64 pn) noexcept {
        if (contains(pn)) {
            return false;
        }
        u64 mergedSmallest = pn;
        u64 mergedLargest = pn;
        quicAckRange temp[64];
        usize count = 0;
        for (usize i = 0; i < rangeCount; ++i) {
            const quicAckRange range = ranges[i];
            const bool adjacentLow =
                range.smallest <= mergedLargest + 1u;
            const bool adjacentHigh =
                range.largest + 1u >= mergedSmallest;
            if (adjacentLow && adjacentHigh) {
                if (range.smallest < mergedSmallest) {
                    mergedSmallest = range.smallest;
                }
                if (range.largest > mergedLargest) {
                    mergedLargest = range.largest;
                }
            } else if (count < 64) {
                temp[count++] = range;
            }
        }
        if (count >= 64) {
            count = 63;
        }
        usize insertAt = count;
        while (insertAt > 0 && temp[insertAt - 1].largest < mergedLargest) {
            if (insertAt < 64) {
                temp[insertAt] = temp[insertAt - 1];
            }
            --insertAt;
        }
        if (insertAt < 64) {
            temp[insertAt] = quicAckRange{mergedSmallest, mergedLargest};
            if (count < 64) {
                ++count;
            }
        }
        rangeCount = count;
        for (usize i = 0; i < count; ++i) {
            ranges[i] = temp[i];
        }
        if (!hasReceived || pn > largestReceived) {
            largestReceived = pn;
        }
        hasReceived = true;
        return true;
    }

    bool writeAckFrame(quicWriter& writer) const noexcept {
        if (rangeCount == 0) {
            return false;
        }
        if (!writer.writeVarInt(quicFrameAck) ||
            !writer.writeVarInt(ranges[0].largest) ||
            !writer.writeVarInt(0) ||
            !writer.writeVarInt(static_cast<u64>(rangeCount - 1u)) ||
            !writer.writeVarInt(ranges[0].largest - ranges[0].smallest)) {
            return false;
        }
        for (usize i = 1; i < rangeCount; ++i) {
            const u64 gap =
                ranges[i - 1].smallest - ranges[i].largest - 2u;
            const u64 rangeLength = ranges[i].largest - ranges[i].smallest;
            if (!writer.writeVarInt(gap) ||
                !writer.writeVarInt(rangeLength)) {
                return false;
            }
        }
        return writer.ok;
    }
};

struct quicStream {
    bool used = false;
    bool serverInitiated = false;
    bool unidirectional = false;
    u64 streamId = 0;
    quicReorderBuffer receive;
    bool finReceived = false;
    u64 finOffset = 0;
    u64 highestReceived = 0;
    bool finDelivered = false;
    bool resetByPeer = false;
    ftl::vector<u8> sendData;
    u64 sendNextOffset = 0;
    bool sendFin = false;
    bool sendFinSent = false;
    u64 peerMaxStreamData = 0;
    u64 peerDataSent = 0;
    u64 localMaxStreamData = 0;
    bool maxStreamDataPending = false;

    void resetState() noexcept {
        used = false;
        serverInitiated = false;
        unidirectional = false;
        streamId = 0;
        receive.reset(0);
        finReceived = false;
        finOffset = 0;
        highestReceived = 0;
        finDelivered = false;
        resetByPeer = false;
        sendData.clear();
        sendNextOffset = 0;
        sendFin = false;
        sendFinSent = false;
        peerMaxStreamData = 0;
        peerDataSent = 0;
        localMaxStreamData = 0;
        maxStreamDataPending = false;
    }
};

struct quicSentPacket {
    bool used = false;
    u8 level = 0;
    u8 transmissions = 0;
    u64 pn = 0;
    u64 sentNs = 0;
    usize length = 0;
    u8 data[quicSentSlotSize] = {};
};

struct quicConnection;

using quicConnectionCallback = void (*)(void*, quicConnection&) noexcept;
using quicStreamDataCallback = u32 (*)(void*, quicConnection&, u64,
                                       const u8*, usize, bool) noexcept;
using quicStreamResetCallback = void (*)(void*, quicConnection&, u64,
                                         u64) noexcept;

struct quicCallbacks {
    void* context = nullptr;
    quicConnectionCallback onConnected = nullptr;
    quicConnectionCallback onClose = nullptr;
    quicStreamDataCallback onStreamData = nullptr;
    quicStreamResetCallback onStreamReset = nullptr;
};

struct quicServerSettings {
    ftl::string bindAddress;
    u16 port = 0;
    ftl::string certPem;
    ftl::string keyPem;
    ftl::string alpn;
    u32 workers = 1;
    u64 maxIdleTimeoutMs = quicDefaultIdleTimeoutMs;
    u64 initialMaxData = 4u * 1024u * 1024u;
    u64 initialMaxStreamData = 1u * 1024u * 1024u;
    u64 initialMaxStreamsBidi = 100;
    u64 initialMaxStreamsUni = 100;

    quicServerSettings() noexcept : bindAddress("127.0.0.1"), alpn("h3") {}
};

using quicSendDatagramFn = bool (*)(void*, const ftl::net::Address&,
                                    const u8*, usize) noexcept;

struct quicTransportContext {
    void* sendContext = nullptr;
    quicSendDatagramFn sendDatagram = nullptr;
    const quicCredentials* credentials = nullptr;
    const quicServerSettings* settings = nullptr;
    const quicCallbacks* callbacks = nullptr;
};

struct quicConnection {
    bool active = false;
    bool closeNotified = false;
    bool handshakeComplete = false;
    bool appReady = false;
    bool helloProcessed = false;
    bool clientFinishedVerified = false;
    bool handshakeDoneNeeded = false;
    bool handshakeDoneSent = false;
    bool handshakeKeysDiscardPending = false;
    bool pathResponsePending = false;
    bool maxDataUpdatePending = false;
    bool addressValidated = false;
    bool onConnectedNotified = false;
    bool applicationError = false;
    u64 localMaxData = 0;
    u64 bytesReceivedTotal = 0;
    u64 bytesSentTotal = 0;
    u64 lastErrorCode = 0;

    ftl::net::Address peerAddress{};
    u8 originalDcid[quicMaxCidSize] = {};
    u8 originalDcidLength = 0;
    u8 serverCid[quicMaxCidSize] = {};
    u8 serverCidLength = 0;
    u8 clientCid[quicMaxCidSize] = {};
    u8 clientCidLength = 0;
    u8 pathChallenge[8] = {};
    u64 creationTimeNs = 0;
    u64 lastActivityNs = 0;

    quicKeySet clientInitialKeys;
    quicKeySet serverInitialKeys;
    quicKeySet clientHandshakeKeys;
    quicKeySet serverHandshakeKeys;
    quicKeySet clientAppKeys;
    quicKeySet serverAppKeys;
    quicTlsSecrets tlsSecrets;
    u8 serverX25519Secret[32] = {};
    u8 serverX25519Public[32] = {};
    u8 serverRandom[32] = {};
    u16 selectedCipher = 0;
    quicAead aeadAlgorithm = quicAead::aes128Gcm;

    quicTransportParameters localTp;
    quicTransportParameters peerTp;
    ftl::vector<u8> transcript;
    ftl::vector<u8> initialCryptoOut;
    usize initialCryptoOutSent = 0;
    ftl::vector<u8> handshakeCryptoOut;
    usize handshakeCryptoOutSent = 0;

    quicReorderBuffer cryptoRecv[3];
    usize cryptoParsed[3] = {};
    quicAckTracker ack[3];
    u64 nextPn[3] = {};
    u64 largestAcked[3] = {};
    bool hasLargestAcked[3] = {};
    quicSentPacket sentPackets[quicSentSlotCount];

    quicStream streams[quicMaxStreams];
    u64 peerMaxData = 0;
    u64 peerDataSent = 0;
    u64 localDataReceived = 0;
    u64 peerMaxStreamsBidi = 0;
    u64 peerMaxStreamsUni = 0;
    u32 cwndPackets = 10;
    u32 ssthreshPackets = 32;
    u32 ackedInRound = 0;

    u64 statPacketsReceived = 0;
    u64 statPacketsSent = 0;
    u64 statPacketsAcked = 0;
    u64 statPacketsRetransmitted = 0;
    u64 statBytesReceived = 0;
    u64 statBytesSent = 0;
    u32 statDecryptFailures = 0;
    u32 statFrameErrors = 0;
    u32 statTlsStage = 0;

    void reset() noexcept {
        active = false;
        closeNotified = false;
        handshakeComplete = false;
        appReady = false;
        helloProcessed = false;
        clientFinishedVerified = false;
        handshakeDoneNeeded = false;
        handshakeDoneSent = false;
        handshakeKeysDiscardPending = false;
        pathResponsePending = false;
        maxDataUpdatePending = false;
        addressValidated = false;
        onConnectedNotified = false;
        applicationError = false;
        localMaxData = 0;
        bytesReceivedTotal = 0;
        bytesSentTotal = 0;
        lastErrorCode = 0;
        peerAddress = ftl::net::Address();
        originalDcidLength = 0;
        serverCidLength = 0;
        clientCidLength = 0;
        creationTimeNs = 0;
        lastActivityNs = 0;
        clientInitialKeys.clear();
        serverInitialKeys.clear();
        clientHandshakeKeys.clear();
        serverHandshakeKeys.clear();
        clientAppKeys.clear();
        serverAppKeys.clear();
        tlsSecrets.clear();
        detail::zeroBytes(serverX25519Secret, sizeof(serverX25519Secret));
        detail::zeroBytes(serverX25519Public, sizeof(serverX25519Public));
        detail::zeroBytes(serverRandom, sizeof(serverRandom));
        selectedCipher = 0;
        aeadAlgorithm = quicAead::aes128Gcm;
        localTp.reset();
        peerTp.reset();
        transcript.clear();
        initialCryptoOut.clear();
        initialCryptoOutSent = 0;
        handshakeCryptoOut.clear();
        handshakeCryptoOutSent = 0;
        for (usize i = 0; i < 3; ++i) {
            cryptoRecv[i].reset(0);
            cryptoParsed[i] = 0;
            ack[i].reset();
            nextPn[i] = 0;
            largestAcked[i] = 0;
            hasLargestAcked[i] = false;
        }
        for (usize i = 0; i < quicSentSlotCount; ++i) {
            sentPackets[i].used = false;
            sentPackets[i].length = 0;
            sentPackets[i].transmissions = 0;
        }
        for (usize i = 0; i < quicMaxStreams; ++i) {
            streams[i].resetState();
        }
        peerMaxData = 0;
        peerDataSent = 0;
        localDataReceived = 0;
        peerMaxStreamsBidi = 0;
        peerMaxStreamsUni = 0;
        cwndPackets = 10;
        ssthreshPackets = 32;
        ackedInRound = 0;
        statPacketsReceived = 0;
        statPacketsSent = 0;
        statPacketsAcked = 0;
        statPacketsRetransmitted = 0;
        statBytesReceived = 0;
        statBytesSent = 0;
        statDecryptFailures = 0;
        statFrameErrors = 0;
        statTlsStage = 0;
    }

    bool init(const ftl::net::Address& peer, const u8* odcid, usize odcidLen,
              const u8* ccid, usize ccidLen,
              quicTransportContext* transport) noexcept {
        reset();
        if (transport == nullptr || transport->settings == nullptr ||
            transport->credentials == nullptr || odcid == nullptr ||
            odcidLen == 0 || odcidLen > quicMaxCidSize) {
            return false;
        }
        active = true;
        peerAddress = peer;
        originalDcidLength = static_cast<u8>(odcidLen);
        detail::copyBytes(originalDcid, odcid, odcidLen);
        if (ccid != nullptr && ccidLen != 0 && ccidLen <= quicMaxCidSize) {
            clientCidLength = static_cast<u8>(ccidLen);
            detail::copyBytes(clientCid, ccid, ccidLen);
        }
        serverCidLength = 8;
        if (!ftl::crypto::SecureRandom::Fill(serverCid, 8)) {
            return false;
        }
        if (!deriveInitialKeySets(originalDcid, originalDcidLength,
                                  &clientInitialKeys, &serverInitialKeys,
                                  quicAead::aes128Gcm)) {
            return false;
        }
        if (!x25519::generate(serverX25519Secret, serverX25519Public)) {
            return false;
        }
        const quicServerSettings& cfg = *transport->settings;
        localTp.reset();
        localTp.hasOriginalDcid = true;
        localTp.originalDcidLength = originalDcidLength;
        detail::copyBytes(localTp.originalDcid, originalDcid,
                          originalDcidLength);
        localTp.hasInitialSourceCid = true;
        localTp.initialSourceCidLength = serverCidLength;
        detail::copyBytes(localTp.initialSourceCid, serverCid, serverCidLength);
        localTp.hasMaxIdleTimeout = true;
        localTp.maxIdleTimeout = cfg.maxIdleTimeoutMs;
        localTp.hasMaxUdpPayloadSize = true;
        localTp.maxUdpPayloadSize = quicMaxDatagram;
        localTp.hasInitialMaxData = true;
        localTp.initialMaxData = cfg.initialMaxData;
        localTp.hasInitialMaxStreamDataBidiLocal = true;
        localTp.initialMaxStreamDataBidiLocal = cfg.initialMaxStreamData;
        localTp.hasInitialMaxStreamDataBidiRemote = true;
        localTp.initialMaxStreamDataBidiRemote = cfg.initialMaxStreamData;
        localTp.hasInitialMaxStreamDataUni = true;
        localTp.initialMaxStreamDataUni = cfg.initialMaxStreamData;
        localTp.hasInitialMaxStreamsBidi = true;
        localTp.initialMaxStreamsBidi = cfg.initialMaxStreamsBidi;
        localTp.hasInitialMaxStreamsUni = true;
        localTp.initialMaxStreamsUni = cfg.initialMaxStreamsUni;
        localTp.hasAckDelayExponent = true;
        localTp.ackDelayExponent = 3;
        localTp.hasMaxAckDelay = true;
        localTp.maxAckDelay = 25;
        localTp.hasActiveConnectionIdLimit = true;
        localTp.activeConnectionIdLimit = 4;
        localMaxData = cfg.initialMaxData;
        for (usize i = 0; i < 3; ++i) {
            cryptoRecv[i].reset(i == quicLevelApplication
                                    ? quicHandshakeLimit
                                    : quicHandshakeLimit);
        }
        const u64 now = quicNowNs();
        creationTimeNs = now;
        lastActivityNs = now;
        return true;
    }

    int findFreeSentSlot() const noexcept {
        for (usize i = 0; i < quicSentSlotCount; ++i) {
            if (!sentPackets[i].used) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    u32 inFlightCount() const noexcept {
        u32 count = 0;
        for (usize i = 0; i < quicSentSlotCount; ++i) {
            if (sentPackets[i].used) {
                ++count;
            }
        }
        return count;
    }

    void freeSentLevel(u8 level) noexcept {
        for (usize i = 0; i < quicSentSlotCount; ++i) {
            if (sentPackets[i].used && sentPackets[i].level == level) {
                sentPackets[i].used = false;
            }
        }
    }

    void notifyClose() noexcept {
        active = false;
    }

    quicStream* findStream(u64 streamId) noexcept {
        for (usize i = 0; i < quicMaxStreams; ++i) {
            if (streams[i].used && streams[i].streamId == streamId) {
                return &streams[i];
            }
        }
        return nullptr;
    }

    quicStream* findOrCreateStream(u64 streamId, bool serverInitiated,
                                   const quicServerSettings* cfg) noexcept {
        quicStream* existing = findStream(streamId);
        if (existing != nullptr) {
            return existing;
        }
        for (usize i = 0; i < quicMaxStreams; ++i) {
            if (streams[i].used) {
                continue;
            }
            quicStream& stream = streams[i];
            stream.resetState();
            stream.used = true;
            stream.streamId = streamId;
            stream.serverInitiated = serverInitiated;
            stream.unidirectional = (streamId & 3u) >= 2u;
            stream.receive.reset(static_cast<usize>(cfg->initialMaxStreamData <
                                                    quicStreamLimit
                                                        ? cfg->initialMaxStreamData
                                                        : quicStreamLimit));
            stream.localMaxStreamData = cfg->initialMaxStreamData;
            const u64 kind = streamId & 3u;
            if (kind == 0u) {
                stream.peerMaxStreamData = peerTp.initialMaxStreamDataBidiLocal;
            } else if (kind == 1u) {
                stream.peerMaxStreamData =
                    peerTp.initialMaxStreamDataBidiRemote;
            } else {
                stream.peerMaxStreamData = peerTp.initialMaxStreamDataUni;
            }
            return &stream;
        }
        return nullptr;
    }

    bool streamOrdinalAllowed(const quicStream& stream) const noexcept {
        if (!stream.serverInitiated) {
            return true;
        }
        const u64 ordinal = (stream.streamId >> 2u) + 1u;
        if (stream.unidirectional) {
            return ordinal <= peerMaxStreamsUni;
        }
        return ordinal <= peerMaxStreamsBidi;
    }

    bool queueStreamData(u64 streamId, const u8* data, usize length,
                         bool fin, const quicServerSettings* cfg) noexcept {
        if (!active || cfg == nullptr) {
            return false;
        }
        if (data == nullptr && length != 0) {
            return false;
        }
        const u64 kind = streamId & 3u;
        const bool serverInitiated = kind == 1u || kind == 3u;
        if (kind == 2u) {
            return false;
        }
        quicStream* stream =
            findOrCreateStream(streamId, serverInitiated, cfg);
        if (stream == nullptr || stream->resetByPeer) {
            return false;
        }
        if (length != 0) {
            if (stream->sendData.size() > quicStreamLimit ||
                length > quicStreamLimit - stream->sendData.size()) {
                return false;
            }
            const usize oldSize = stream->sendData.size();
            if (!stream->sendData.resize(oldSize + length)) {
                return false;
            }
            detail::copyBytes(stream->sendData.data() + oldSize, data, length);
        }
        if (fin) {
            stream->sendFin = true;
        }
        return true;
    }

    bool handleClientHello(const u8* message, usize messageLength,
                           quicTransportContext* transport) noexcept {
        if (helloProcessed) {
            return true;
        }
        tlsClientHelloInfo info;
        const char* alpn = transport->settings->alpn.c_str();
        usize alpnLength = transport->settings->alpn.size();
        if (!parseClientHello(message, messageLength, alpn, alpnLength,
                              &info)) {
            statTlsStage = 1;
            return false;
        }
        statTlsStage = 2;
        peerTp = info.transportParameters;
        peerMaxData = peerTp.initialMaxData;
        peerMaxStreamsBidi = peerTp.initialMaxStreamsBidi;
        peerMaxStreamsUni = peerTp.initialMaxStreamsUni;
        selectedCipher = info.selectedCipher;
        aeadAlgorithm = selectedCipher == 0x1303u
                            ? quicAead::chacha20Poly1305
                            : quicAead::aes128Gcm;
        u8 sharedSecret[32];
        if (!x25519::sharedSecret(serverX25519Secret, info.keyShareX25519,
                                  sharedSecret)) {
            statTlsStage = 3;
            return false;
        }
        detail::zeroBytes(serverX25519Secret, sizeof(serverX25519Secret));
        transcript.clear();
        if (appendTlsBytes(transcript, message, messageLength) !=
            messageLength) {
            detail::zeroBytes(sharedSecret, sizeof(sharedSecret));
            return false;
        }
        if (!ftl::crypto::SecureRandom::Fill(serverRandom, sizeof(serverRandom))) {
            detail::zeroBytes(sharedSecret, sizeof(sharedSecret));
            return false;
        }
        ftl::vector<u8> serverHello;
        if (!buildServerHello(info, serverX25519Public, serverRandom,
                              serverHello)) {
            detail::zeroBytes(sharedSecret, sizeof(sharedSecret));
            statTlsStage = 4;
            return false;
        }
        if (appendTlsBytes(transcript, serverHello.data(),
                           serverHello.size()) != serverHello.size()) {
            detail::zeroBytes(sharedSecret, sizeof(sharedSecret));
            return false;
        }
        u8 transcriptHash[32];
        if (!sha256Transcript(transcript, transcriptHash) ||
            !deriveTlsHandshakeSecrets(sharedSecret, 32, transcriptHash, 32,
                                       &tlsSecrets)) {
            detail::zeroBytes(sharedSecret, sizeof(sharedSecret));
            statTlsStage = 5;
            return false;
        }
        detail::zeroBytes(sharedSecret, sizeof(sharedSecret));
        if (!clientHandshakeKeys.derive(tlsSecrets.clientHandshakeSecret, 32,
                                        aeadAlgorithm) ||
            !serverHandshakeKeys.derive(tlsSecrets.serverHandshakeSecret, 32,
                                        aeadAlgorithm)) {
            statTlsStage = 6;
            return false;
        }
        ftl::vector<u8> encryptedExtensions;
        if (!buildEncryptedExtensions(localTp, encryptedExtensions) ||
            appendTlsBytes(transcript, encryptedExtensions.data(),
                           encryptedExtensions.size()) !=
                encryptedExtensions.size()) {
            statTlsStage = 7;
            return false;
        }
        ftl::vector<u8> certificate;
        if (!buildCertificateMessage(transport->credentials->certDer,
                                     transport->credentials->certDerLength,
                                     certificate) ||
            appendTlsBytes(transcript, certificate.data(), certificate.size()) !=
                certificate.size()) {
            statTlsStage = 8;
            return false;
        }
        ftl::vector<u8> certificateVerify;
        if (!buildCertificateVerify(transport->credentials->keySeed,
                                    transcript, certificateVerify) ||
            appendTlsBytes(transcript, certificateVerify.data(),
                           certificateVerify.size()) !=
                certificateVerify.size()) {
            statTlsStage = 9;
            return false;
        }
        ftl::vector<u8> serverFinished;
        if (!buildFinishedMessage(tlsSecrets.serverHandshakeSecret, transcript,
                                  serverFinished) ||
            appendTlsBytes(transcript, serverFinished.data(),
                           serverFinished.size()) != serverFinished.size()) {
            statTlsStage = 10;
            return false;
        }
        if (!sha256Transcript(transcript, transcriptHash) ||
            !deriveTlsApplicationSecrets(transcriptHash, 32, &tlsSecrets)) {
            statTlsStage = 11;
            return false;
        }
        if (!clientAppKeys.derive(tlsSecrets.clientAppSecret, 32,
                                  aeadAlgorithm) ||
            !serverAppKeys.derive(tlsSecrets.serverAppSecret, 32,
                                  aeadAlgorithm)) {
            statTlsStage = 12;
            return false;
        }
        initialCryptoOut = static_cast<ftl::vector<u8>&&>(serverHello);
        initialCryptoOutSent = 0;
        handshakeCryptoOut.clear();
        if (appendTlsBytes(handshakeCryptoOut, encryptedExtensions.data(),
                           encryptedExtensions.size()) !=
                encryptedExtensions.size() ||
            appendTlsBytes(handshakeCryptoOut, certificate.data(),
                           certificate.size()) != certificate.size() ||
            appendTlsBytes(handshakeCryptoOut, certificateVerify.data(),
                           certificateVerify.size()) !=
                certificateVerify.size() ||
            appendTlsBytes(handshakeCryptoOut, serverFinished.data(),
                           serverFinished.size()) != serverFinished.size()) {
            statTlsStage = 13;
            return false;
        }
        handshakeCryptoOutSent = 0;
        helloProcessed = true;
        statTlsStage = 14;
        return true;
    }

    bool handleClientFinished(const u8* message, usize messageLength,
                              quicTransportContext* transport) noexcept {
        (void)transport;
        if (!helloProcessed || clientFinishedVerified) {
            return true;
        }
        if (!verifyClientFinished(tlsSecrets.clientHandshakeSecret, transcript,
                                  message, messageLength)) {
            statTlsStage = 20;
            return false;
        }
        if (appendTlsBytes(transcript, message, messageLength) !=
            messageLength) {
            return false;
        }
        clientFinishedVerified = true;
        handshakeComplete = true;
        appReady = true;
        addressValidated = true;
        handshakeDoneNeeded = true;
        handshakeKeysDiscardPending = true;
        initialCryptoOut.clear();
        initialCryptoOutSent = 0;
        handshakeCryptoOut.clear();
        handshakeCryptoOutSent = 0;
        freeSentLevel(quicLevelInitial);
        freeSentLevel(quicLevelHandshake);
        statTlsStage = 21;
        if (!onConnectedNotified && transport != nullptr &&
            transport->callbacks != nullptr &&
            transport->callbacks->onConnected != nullptr) {
            onConnectedNotified = true;
            transport->callbacks->onConnected(transport->callbacks->context,
                                              *this);
        }
        return true;
    }

    bool processCrypto(u8 level, quicTransportContext* transport) noexcept {
        if (level > quicLevelHandshake) {
            return true;
        }
        quicReorderBuffer& buffer = cryptoRecv[level];
        usize& parsed = cryptoParsed[level];
        while (buffer.contiguous >= parsed + 4) {
            const u8* message = buffer.data.data() + parsed;
            const usize bodyLength =
                (static_cast<usize>(message[1]) << 16) |
                (static_cast<usize>(message[2]) << 8) |
                static_cast<usize>(message[3]);
            if (bodyLength > quicHandshakeLimit) {
                statFrameErrors++;
                return false;
            }
            const usize total = 4 + bodyLength;
            if (buffer.contiguous - parsed < total) {
                break;
            }
            bool ok = true;
            if (level == quicLevelInitial) {
                if (message[0] == 1 && !helloProcessed) {
                    ok = handleClientHello(message, total, transport);
                }
            } else if (level == quicLevelHandshake) {
                if (message[0] == 20 && !clientFinishedVerified) {
                    ok = handleClientFinished(message, total, transport);
                }
            }
            parsed += total;
            if (!ok) {
                return false;
            }
            if (buffer.contiguous < 4) {
                break;
            }
        }
        return true;
    }

    bool handleAck(const quicFrame& frame, u8 level) noexcept {
        if (frame.ackRangeCount == 0) {
            return true;
        }
        if (!hasLargestAcked[level] ||
            frame.largestAcked > largestAcked[level]) {
            largestAcked[level] = frame.largestAcked;
            hasLargestAcked[level] = true;
        }
        for (usize i = 0; i < quicSentSlotCount; ++i) {
            quicSentPacket& slot = sentPackets[i];
            if (!slot.used || slot.level != level) {
                continue;
            }
            bool acked = false;
            for (usize r = 0; r < frame.ackRangeCount; ++r) {
                if (slot.pn >= frame.ackRanges[r].smallest &&
                    slot.pn <= frame.ackRanges[r].largest) {
                    acked = true;
                    break;
                }
            }
            if (!acked) {
                continue;
            }
            slot.used = false;
            statPacketsAcked++;
            if (cwndPackets < ssthreshPackets) {
                cwndPackets++;
            } else {
                ackedInRound++;
                if (ackedInRound >= cwndPackets) {
                    ackedInRound = 0;
                    cwndPackets++;
                }
            }
            if (cwndPackets > quicSentSlotCount) {
                cwndPackets = quicSentSlotCount;
            }
        }
        if (handshakeKeysDiscardPending && level == quicLevelHandshake &&
            !ack[quicLevelHandshake].ackPending) {
            clientHandshakeKeys.clear();
            serverHandshakeKeys.clear();
            handshakeKeysDiscardPending = false;
        }
        return true;
    }

    bool handleStreamFrame(const quicFrame& frame,
                           quicTransportContext* transport) noexcept {
        const u64 streamId = frame.streamId;
        const u64 kind = streamId & 3u;
        if (kind == 3u) {
            lastErrorCode = quicTransportErrorStreamState;
            return false;
        }
        if (kind == 1u) {
            quicStream* existing = findStream(streamId);
            if (existing == nullptr || existing->unidirectional) {
                lastErrorCode = quicTransportErrorStreamState;
                return false;
            }
        }
        if (kind == 0u || kind == 2u) {
            const u64 ordinal = (streamId >> 2u) + 1u;
            if (kind == 0u &&
                ordinal > localTp.initialMaxStreamsBidi) {
                lastErrorCode = quicTransportErrorStreamLimit;
                return false;
            }
            if (kind == 2u &&
                ordinal > localTp.initialMaxStreamsUni) {
                lastErrorCode = quicTransportErrorStreamLimit;
                return false;
            }
        }
        const quicServerSettings& cfg = *transport->settings;
        quicStream* stream = findOrCreateStream(streamId, false, &cfg);
        if (stream == nullptr) {
            lastErrorCode = quicTransportErrorStreamLimit;
            return false;
        }
        if (stream->resetByPeer) {
            return true;
        }
        const u64 endOffset = frame.offset + frame.length;
        if (endOffset < frame.offset ||
            frame.offset > stream->localMaxStreamData ||
            frame.length > stream->localMaxStreamData - frame.offset) {
            lastErrorCode = quicTransportErrorFlowControl;
            return false;
        }
        if (stream->finReceived && endOffset > stream->finOffset) {
            lastErrorCode = quicTransportErrorFinalSize;
            return false;
        }
        if (frame.fin) {
            if (stream->finReceived && stream->finOffset != endOffset) {
                lastErrorCode = quicTransportErrorFinalSize;
                return false;
            }
            if (stream->receive.highestOffset > endOffset) {
                lastErrorCode = quicTransportErrorFinalSize;
                return false;
            }
        }
        if (frame.length > 0) {
            usize newBytes = 0;
            bool conflict = false;
            if (!stream->receive.insertTracked(frame.offset, frame.data,
                                               frame.dataLength, &newBytes,
                                               &conflict)) {
                lastErrorCode = conflict
                                    ? quicTransportErrorProtocolViolation
                                    : quicTransportErrorFlowControl;
                return false;
            }
            (void)newBytes;
        }
        const u64 highestDelta =
            endOffset > stream->highestReceived
                ? endOffset - stream->highestReceived
                : 0u;
        if (localDataReceived > localMaxData ||
            highestDelta > localMaxData - localDataReceived) {
            lastErrorCode = quicTransportErrorFlowControl;
            return false;
        }
        localDataReceived += highestDelta;
        if (endOffset > stream->highestReceived) {
            stream->highestReceived = endOffset;
        }
        if (frame.fin) {
            stream->finReceived = true;
            stream->finOffset = endOffset;
        }
        const usize available = stream->receive.available();
        const bool finReady =
            stream->finReceived && !stream->finDelivered &&
            stream->receive.contiguous >= stream->finOffset;
        if (available > 0 || finReady) {
            const u8* pointer = stream->receive.availableData();
            if (transport->callbacks != nullptr &&
                transport->callbacks->onStreamData != nullptr) {
                const u32 callbackError = transport->callbacks->onStreamData(
                    transport->callbacks->context, *this, streamId, pointer,
                    available, finReady);
                if (callbackError != 0u) {
                    lastErrorCode = static_cast<u64>(callbackError);
                    applicationError = true;
                    return false;
                }
            }
            stream->receive.markConsumed();
            if (finReady) {
                stream->finDelivered = true;
            }
        }
        if (stream->localMaxStreamData < quicMaxStreamDataCap &&
            stream->receive.contiguous >
                static_cast<usize>(stream->localMaxStreamData / 2u)) {
            const u64 nextLimit = stream->localMaxStreamData +
                                  cfg.initialMaxStreamData;
            stream->localMaxStreamData =
                nextLimit > quicMaxStreamDataCap ? quicMaxStreamDataCap
                                                 : nextLimit;
            stream->receive.limit = static_cast<usize>(
                stream->localMaxStreamData < quicStreamLimit
                    ? stream->localMaxStreamData
                    : quicStreamLimit);
            stream->maxStreamDataPending = true;
        }
        if (localMaxData < quicMaxDataCap &&
            localDataReceived > localMaxData / 2u) {
            const u64 nextLimit = localMaxData + cfg.initialMaxData;
            localMaxData =
                nextLimit > quicMaxDataCap ? quicMaxDataCap : nextLimit;
            maxDataUpdatePending = true;
        }
        return true;
    }

    bool processFrames(u8 level, const u8* plain, usize plainLength,
                       quicTransportContext* transport,
                       bool* ackElicitingOut) noexcept {
        usize position = 0;
        bool ackEliciting = false;
        while (position < plainLength) {
            while (position < plainLength && plain[position] == 0) {
                ++position;
            }
            if (position >= plainLength) {
                break;
            }
            quicFrame frame;
            if (!decodeFrame(plain, plainLength, &position, &frame)) {
                statFrameErrors++;
                lastErrorCode = quicTransportErrorFrameEncoding;
                return false;
            }
            const u64 type = frame.type;
            const bool isAckEliciting =
                type != quicFramePadding && type != quicFrameAck &&
                type != quicFrameAckEcn &&
                type != quicFrameConnectionCloseTransport &&
                type != quicFrameConnectionCloseApplication;
            if (isAckEliciting) {
                ackEliciting = true;
            }
            if (type == quicFrameAck || type == quicFrameAckEcn) {
                if (!handleAck(frame, level)) {
                    lastErrorCode = quicTransportErrorProtocolViolation;
                    return false;
                }
            } else if (type == quicFrameCrypto) {
                if (level > quicLevelHandshake) {
                    lastErrorCode = quicTransportErrorProtocolViolation;
                    return false;
                }
                if (!cryptoRecv[level].insert(frame.offset, frame.data,
                                              frame.dataLength)) {
                    lastErrorCode = quicTransportErrorFlowControl;
                    return false;
                }
                if (!processCrypto(level, transport)) {
                    if (lastErrorCode == 0) {
                        lastErrorCode = quicTransportErrorProtocolViolation;
                    }
                    return false;
                }
            } else if ((type & 0xF8u) == 0x08u) {
                if (level != quicLevelApplication || !handshakeComplete ||
                    !clientFinishedVerified) {
                    lastErrorCode = quicTransportErrorProtocolViolation;
                    return false;
                }
                if (!handleStreamFrame(frame, transport)) {
                    if (lastErrorCode == 0) {
                        lastErrorCode = quicTransportErrorProtocolViolation;
                    }
                    return false;
                }
            } else if (type == quicFrameResetStream) {
                quicStream* stream = findStream(frame.streamId);
                if (stream != nullptr) {
                    stream->resetByPeer = true;
                    if (transport->callbacks != nullptr &&
                        transport->callbacks->onStreamReset != nullptr) {
                        transport->callbacks->onStreamReset(
                            transport->callbacks->context, *this,
                            frame.streamId, frame.errorCode);
                    }
                }
            } else if (type == quicFrameMaxData) {
                if (frame.value > peerMaxData) {
                    peerMaxData = frame.value;
                }
            } else if (type == quicFrameMaxStreamData) {
                quicStream* stream = findStream(frame.streamId);
                if (stream != nullptr &&
                    frame.value > stream->peerMaxStreamData) {
                    stream->peerMaxStreamData = frame.value;
                }
            } else if (type == quicFrameMaxStreamsBidi) {
                if (frame.value > peerMaxStreamsBidi) {
                    peerMaxStreamsBidi = frame.value;
                }
            } else if (type == quicFrameMaxStreamsUni) {
                if (frame.value > peerMaxStreamsUni) {
                    peerMaxStreamsUni = frame.value;
                }
            } else if (type == quicFramePathChallenge) {
                if (frame.dataLength == 8) {
                    detail::copyBytes(pathChallenge, frame.data, 8);
                    pathResponsePending = true;
                }
            } else if (type == quicFrameConnectionCloseTransport ||
                       type == quicFrameConnectionCloseApplication) {
                notifyClose();
                return true;
            } else if (type == quicFrameStopSending ||
                       type == quicFrameDataBlocked ||
                       type == quicFrameStreamDataBlocked ||
                       type == quicFrameStreamsBlockedBidi ||
                       type == quicFrameStreamsBlockedUni ||
                       type == quicFrameNewConnectionId ||
                       type == quicFrameRetireConnectionId ||
                       type == quicFramePathResponse ||
                       type == quicFrameHandshakeDone ||
                       type == quicFramePing ||
                       type == quicFramePadding ||
                       type == quicFrameNewToken) {
                (void)0;
            }
        }
        *ackElicitingOut = ackEliciting;
        return true;
    }

    [[nodiscard]] bool canSendBytes(usize length) const noexcept {
        if (addressValidated) {
            return true;
        }
        const u64 allowed =
            bytesReceivedTotal > (static_cast<u64>(-1) / 3u)
                ? static_cast<u64>(-1)
                : bytesReceivedTotal * 3u;
        if (bytesSentTotal > allowed) {
            return false;
        }
        return static_cast<u64>(length) <= allowed - bytesSentTotal;
    }

    void sendCloseFrame(u64 errorCode,
                        quicTransportContext* transport) noexcept {
        if (transport == nullptr || transport->sendDatagram == nullptr) {
            return;
        }
        u8 frames[32];
        quicWriter writer(frames, sizeof(frames));
        if (applicationError) {
            if (!writer.writeVarInt(quicFrameConnectionCloseApplication) ||
                !writer.writeVarInt(errorCode) || !writer.writeVarInt(0)) {
                return;
            }
        } else if (!writer.writeVarInt(quicFrameConnectionCloseTransport) ||
                   !writer.writeVarInt(errorCode) ||
                   !writer.writeVarInt(0) || !writer.writeVarInt(0)) {
            return;
        }
        if (appReady && serverAppKeys.ready) {
            (void)transmitShortRaw(frames, writer.pos, false, -1,
                                   quicNowNs(), transport);
        } else if (serverHandshakeKeys.ready) {
            (void)transmitLongRaw(quicLevelHandshake, frames, writer.pos,
                                  false, -1, quicNowNs(), transport);
        }
    }

    bool transmitLongRaw(u8 level, const u8* frames, usize framesLength,
                         bool ackEliciting, int slotIndex, u64 now,
                         quicTransportContext* transport) noexcept {
        quicKeySet* keys = level == quicLevelInitial ? &serverInitialKeys
                                                     : &serverHandshakeKeys;
        if (!keys->ready || transport->sendDatagram == nullptr) {
            return false;
        }
        const u64 pn = nextPn[level];
        u8 out[quicMaxDatagram];
        quicWriter writer(out, sizeof(out));
        const u8 typeBits = level == quicLevelInitial ? 0x00u : 0x20u;
        if (!writer.writeU8(static_cast<u8>(0xC0u | typeBits | 0x03u)) ||
            !writer.writeU32(quicVersion1) ||
            !writer.writeU8(clientCidLength) ||
            !writer.writeBytes(clientCid, clientCidLength) ||
            !writer.writeU8(serverCidLength) ||
            !writer.writeBytes(serverCid, serverCidLength)) {
            return false;
        }
        if (level == quicLevelInitial) {
            if (!writer.writeVarInt(0)) {
                return false;
            }
        }
        const u64 lengthField = static_cast<u64>(4 + framesLength + 16);
        if (!writer.writeVarInt(lengthField)) {
            return false;
        }
        const usize pnOffset = writer.pos;
        if (!writer.writeU32(static_cast<u32>(pn & 0xFFFFFFFFu)) ||
            !writer.writeBytes(frames, framesLength) || !writer.ok) {
            return false;
        }
        const usize aadLength = pnOffset + 4;
        const usize headerWithPlain = aadLength + framesLength;
        if (headerWithPlain + 16 > sizeof(out)) {
            return false;
        }
        const usize total = headerWithPlain + 16;
        if (!canSendBytes(total)) {
            return false;
        }
        u8 nonce[12];
        makeNonce(keys->iv, pn, nonce);
        if (!aeadSeal(*keys, nonce, out, aadLength, frames, framesLength,
                      out + aadLength, out + headerWithPlain)) {
            return false;
        }
        if (!applyHeaderProtection(*keys, out, total, pnOffset, 4, true)) {
            return false;
        }
        const bool sent = transport->sendDatagram(
            transport->sendContext, peerAddress, out, total);
        if (sent) {
            statPacketsSent++;
            statBytesSent += total;
            bytesSentTotal += total;
        } else {
            return false;
        }
        nextPn[level] = pn + 1u;
        if (ackEliciting && slotIndex >= 0 &&
            slotIndex < static_cast<int>(quicSentSlotCount) &&
            total <= quicSentSlotSize) {
            quicSentPacket& slot = sentPackets[slotIndex];
            slot.used = true;
            slot.level = level;
            slot.transmissions = 0;
            slot.pn = pn;
            slot.sentNs = now;
            slot.length = total;
            detail::copyBytes(slot.data, out, total);
        }
        return true;
    }

    bool transmitShortRaw(const u8* frames, usize framesLength,
                          bool ackEliciting, int slotIndex, u64 now,
                          quicTransportContext* transport) noexcept {
        if (!serverAppKeys.ready || transport->sendDatagram == nullptr) {
            return false;
        }
        const u64 pn = nextPn[quicLevelApplication];
        const usize headerLen = 1 + static_cast<usize>(clientCidLength) + 4;
        if (headerLen + framesLength + 16 > quicMaxDatagram) {
            return false;
        }
        const usize total = headerLen + framesLength + 16;
        if (!canSendBytes(total)) {
            return false;
        }
        u8 out[quicMaxDatagram];
        out[0] = static_cast<u8>(0x40u | 0x03u);
        detail::copyBytes(out + 1, clientCid, clientCidLength);
        const usize pnOffset = 1 + static_cast<usize>(clientCidLength);
        detail::storeBe32(out + pnOffset,
                          static_cast<u32>(pn & 0xFFFFFFFFu));
        const usize aadLength = pnOffset + 4;
        const usize headerWithPlain = aadLength + framesLength;
        u8 nonce[12];
        makeNonce(serverAppKeys.iv, pn, nonce);
        if (!aeadSeal(serverAppKeys, nonce, out, aadLength, frames,
                      framesLength, out + aadLength,
                      out + headerWithPlain)) {
            return false;
        }
        if (!applyHeaderProtection(serverAppKeys, out, total, pnOffset, 4,
                                   false)) {
            return false;
        }
        const bool sent = transport->sendDatagram(
            transport->sendContext, peerAddress, out, total);
        if (sent) {
            statPacketsSent++;
            statBytesSent += total;
            bytesSentTotal += total;
        } else {
            return false;
        }
        nextPn[quicLevelApplication] = pn + 1u;
        if (ackEliciting && slotIndex >= 0 &&
            slotIndex < static_cast<int>(quicSentSlotCount) &&
            total <= quicSentSlotSize) {
            quicSentPacket& slot = sentPackets[slotIndex];
            slot.used = true;
            slot.level = quicLevelApplication;
            slot.transmissions = 0;
            slot.pn = pn;
            slot.sentNs = now;
            slot.length = total;
            detail::copyBytes(slot.data, out, total);
        }
        return true;
    }

    void flushLongLevel(u8 level, u64 now,
                        quicTransportContext* transport) noexcept {
        if (!active) {
            return;
        }
        if (level == quicLevelHandshake && handshakeKeysDiscardPending &&
            !ack[level].ackPending) {
            clientHandshakeKeys.clear();
            serverHandshakeKeys.clear();
            handshakeKeysDiscardPending = false;
        }
        quicKeySet* keys = level == quicLevelInitial ? &serverInitialKeys
                                                     : &serverHandshakeKeys;
        if (!keys->ready) {
            return;
        }
        ftl::vector<u8>& cryptoOut = level == quicLevelInitial
                                         ? initialCryptoOut
                                         : handshakeCryptoOut;
        usize& cryptoSent = level == quicLevelInitial ? initialCryptoOutSent
                                                      : handshakeCryptoOutSent;
        bool wantAck = ack[level].ackPending && ack[level].rangeCount > 0;
        bool hasCrypto = cryptoSent < cryptoOut.size();
        if (!wantAck && !hasCrypto) {
            return;
        }
        const usize baseLen =
            1 + 4 + 1 + static_cast<usize>(clientCidLength) + 1 +
            static_cast<usize>(serverCidLength) +
            (level == quicLevelInitial ? 1u : 0u);
        const usize lengthFieldSize = 2;
        const usize pnOffset = baseLen + lengthFieldSize;
        const usize overhead = pnOffset + 4 + 16;
        const usize maxPlain = level == quicLevelInitial
                                   ? (quicMaxDatagram - overhead)
                                   : (quicMaxDatagram - overhead);
        const int slot = hasCrypto ? findFreeSentSlot() : -1;
        if (hasCrypto && slot < 0) {
            if (!wantAck) {
                return;
            }
            hasCrypto = false;
        }
        const usize oldCryptoSent = cryptoSent;
        u8 frames[quicMaxDatagram];
        quicWriter writer(frames, maxPlain);
        bool ackEliciting = false;
        if (wantAck) {
            if (!ack[level].writeAckFrame(writer)) {
                writer.ok = false;
            }
        }
        if (hasCrypto) {
            if (writer.pos > maxPlain) {
                return;
            }
            while (cryptoSent < cryptoOut.size() &&
                   writer.remaining() > 16 &&
                   writer.pos < maxPlain) {
                const usize space = maxPlain - writer.pos;
                if (space <= 14) {
                    break;
                }
                const usize available = cryptoOut.size() - cryptoSent;
                const usize chunk =
                    available < space - 14 ? available : space - 14;
                const u64 offset = static_cast<u64>(cryptoSent);
                if (!writer.writeVarInt(quicFrameCrypto) ||
                    !writer.writeVarInt(offset) ||
                    !writer.writeVarInt(static_cast<u64>(chunk)) ||
                    !writer.writeBytes(cryptoOut.data() + cryptoSent, chunk)) {
                    return;
                }
                cryptoSent += chunk;
                ackEliciting = true;
                if (chunk == 0) {
                    break;
                }
            }
        }
        if (writer.pos == 0 || !writer.ok) {
            return;
        }
        usize plainLength = writer.pos;
        if (level == quicLevelInitial) {
            if (plainLength > maxPlain) {
                return;
            }
            if (!writer.writePadding(maxPlain - plainLength)) {
                return;
            }
            plainLength = maxPlain;
        }
        const bool sent = transmitLongRaw(level, frames, plainLength,
                                          ackEliciting,
                                          ackEliciting ? slot : -1, now,
                                          transport);
        if (!sent) {
            cryptoSent = oldCryptoSent;
            return;
        }
        if (wantAck) {
            ack[level].ackPending = false;
        }
        if (handshakeKeysDiscardPending && level == quicLevelHandshake &&
            !ack[level].ackPending) {
            clientHandshakeKeys.clear();
            serverHandshakeKeys.clear();
            handshakeKeysDiscardPending = false;
        }
    }

    bool hasSendableStreamData(const quicStream& stream) const noexcept {
        if (!stream.used || stream.resetByPeer || !streamOrdinalAllowed(stream)) {
            return false;
        }
        if (stream.sendNextOffset < stream.sendData.size()) {
            if (stream.sendNextOffset >= stream.peerMaxStreamData ||
                peerDataSent >= peerMaxData) {
                return false;
            }
            return true;
        }
        if (stream.sendFin && !stream.sendFinSent &&
            stream.sendNextOffset <= stream.peerMaxStreamData) {
            return true;
        }
        return false;
    }

    void flushApplication(u64 now, quicTransportContext* transport) noexcept {
        if (!active || !appReady || !serverAppKeys.ready) {
            return;
        }
        const usize headerLen = 1 + static_cast<usize>(clientCidLength) + 4;
        const usize maxPlain = quicMaxDatagram - headerLen - 16;
        u32 packetsSentNow = 0;
        while (packetsSentNow < 16 && active) {
            const bool wantAck =
                ack[quicLevelApplication].ackPending &&
                ack[quicLevelApplication].rangeCount > 0;
            bool controlUpdate = handshakeDoneNeeded || pathResponsePending ||
                                 maxDataUpdatePending;
            for (usize i = 0; i < quicMaxStreams; ++i) {
                if (streams[i].used && streams[i].maxStreamDataPending) {
                    controlUpdate = true;
                }
            }
            bool streamData = false;
            for (usize i = 0; i < quicMaxStreams; ++i) {
                if (hasSendableStreamData(streams[i])) {
                    streamData = true;
                    break;
                }
            }
            const bool needEliciting = controlUpdate || streamData;
            int slot = -1;
            bool canSendEliciting = false;
            if (needEliciting) {
                slot = findFreeSentSlot();
                const u32 flight = inFlightCount();
                if (slot >= 0 &&
                    flight < static_cast<u32>(cwndPackets)) {
                    canSendEliciting = true;
                }
            }
            if (!wantAck && !canSendEliciting) {
                break;
            }
            u8 frames[quicMaxDatagram];
            quicWriter writer(frames, maxPlain);
            if (wantAck) {
                if (!ack[quicLevelApplication].writeAckFrame(writer)) {
                    return;
                }
            }
            bool ackEliciting = false;
            bool wroteHandshakeDone = false;
            bool wrotePathResponse = false;
            bool wroteMaxData = false;
            if (canSendEliciting && writer.pos < maxPlain) {
                if (handshakeDoneNeeded && !handshakeDoneSent &&
                    writer.remaining() > 1) {
                    if (writer.writeVarInt(quicFrameHandshakeDone)) {
                        wroteHandshakeDone = true;
                        ackEliciting = true;
                    }
                }
                if (pathResponsePending && writer.remaining() >= 9) {
                    if (writer.writeVarInt(quicFramePathResponse) &&
                        writer.writeBytes(pathChallenge, 8)) {
                        wrotePathResponse = true;
                        ackEliciting = true;
                    }
                }
                if (maxDataUpdatePending && writer.remaining() > 2) {
                    if (writer.writeVarInt(quicFrameMaxData) &&
                        writer.writeVarInt(localMaxData)) {
                        wroteMaxData = true;
                        ackEliciting = true;
                    }
                }
                for (usize i = 0; i < quicMaxStreams; ++i) {
                    quicStream& stream = streams[i];
                    if (!stream.used || !stream.maxStreamDataPending) {
                        continue;
                    }
                    if (writer.remaining() < 14) {
                        break;
                    }
                    if (writer.writeVarInt(quicFrameMaxStreamData) &&
                        writer.writeVarInt(stream.streamId) &&
                        writer.writeVarInt(stream.localMaxStreamData)) {
                        stream.maxStreamDataPending = false;
                        ackEliciting = true;
                    } else {
                        return;
                    }
                }
                for (usize i = 0; i < quicMaxStreams; ++i) {
                    quicStream& stream = streams[i];
                    if (!stream.used || stream.resetByPeer ||
                        !streamOrdinalAllowed(stream)) {
                        continue;
                    }
                    const u64 kind = stream.streamId & 3u;
                    const bool canFlow =
                        kind != 2u &&
                        (kind == 3u || kind == 1u || kind == 0u);
                    if (!canFlow) {
                        continue;
                    }
                    if (stream.sendNextOffset > stream.sendData.size()) {
                        continue;
                    }
                    const usize unsent = static_cast<usize>(
                        stream.sendData.size() - stream.sendNextOffset);
                    u64 connAvail =
                        peerMaxData > peerDataSent ? peerMaxData - peerDataSent
                                                   : 0;
                    u64 streamAvail =
                        stream.peerMaxStreamData > stream.sendNextOffset
                            ? stream.peerMaxStreamData - stream.sendNextOffset
                            : 0;
                    if (unsent > 0 && writer.remaining() > 24 &&
                        connAvail > 0 && streamAvail > 0) {
                        usize chunk = unsent;
                        if (static_cast<u64>(chunk) > connAvail) {
                            chunk = static_cast<usize>(connAvail);
                        }
                        if (static_cast<u64>(chunk) > streamAvail) {
                            chunk = static_cast<usize>(streamAvail);
                        }
                        const usize room = writer.remaining() - 24;
                        if (chunk > room) {
                            chunk = room;
                        }
                        if (chunk > 0) {
                            const bool finish =
                                stream.sendFin && !stream.sendFinSent &&
                                chunk == unsent;
                            const u8 frameType = static_cast<u8>(
                                0x08u | 0x04u | 0x02u |
                                (finish ? 0x01u : 0x00u));
                            if (!writer.writeVarInt(frameType) ||
                                !writer.writeVarInt(stream.streamId) ||
                                !writer.writeVarInt(
                                    stream.sendNextOffset) ||
                                !writer.writeVarInt(
                                    static_cast<u64>(chunk)) ||
                                !writer.writeBytes(
                                    stream.sendData.data() +
                                        stream.sendNextOffset,
                                    chunk)) {
                                return;
                            }
                            stream.sendNextOffset += chunk;
                            stream.peerDataSent += chunk;
                            peerDataSent += chunk;
                            if (finish) {
                                stream.sendFinSent = true;
                            }
                            ackEliciting = true;
                        }
                    } else if (unsent == 0 && stream.sendFin &&
                               !stream.sendFinSent &&
                               writer.remaining() > 12) {
                        if (!writer.writeVarInt(0x0bu) ||
                            !writer.writeVarInt(stream.streamId) ||
                            !writer.writeVarInt(stream.sendNextOffset) ||
                            !writer.writeVarInt(0)) {
                            return;
                        }
                        stream.sendFinSent = true;
                        ackEliciting = true;
                    }
                }
            }
            if (writer.pos == 0 || !writer.ok) {
                break;
            }
            if (ack[quicLevelApplication].ackPending && wantAck) {
                ack[quicLevelApplication].ackPending = false;
            }
            if (wroteHandshakeDone) {
                handshakeDoneNeeded = false;
                handshakeDoneSent = true;
            }
            if (wrotePathResponse) {
                pathResponsePending = false;
            }
            if (wroteMaxData) {
                maxDataUpdatePending = false;
            }
            if (!transmitShortRaw(frames, writer.pos, ackEliciting,
                                  ackEliciting ? slot : -1, now,
                                  transport)) {
                break;
            }
            ++packetsSentNow;
            if (!ackEliciting) {
                break;
            }
        }
    }

    void flush(u64 now, quicTransportContext* transport) noexcept {
        if (!active) {
            return;
        }
        flushLongLevel(quicLevelInitial, now, transport);
        flushLongLevel(quicLevelHandshake, now, transport);
        flushApplication(now, transport);
    }

    void checkTimers(u64 now, quicTransportContext* transport) noexcept {
        if (!active || transport == nullptr || transport->settings == nullptr) {
            return;
        }
        const u64 idleMs = transport->settings->maxIdleTimeoutMs;
        if (idleMs != 0 && now > lastActivityNs &&
            now - lastActivityNs > idleMs * 1000000ull) {
            notifyClose();
            return;
        }
        for (usize i = 0; i < quicSentSlotCount; ++i) {
            quicSentPacket& slot = sentPackets[i];
            if (!slot.used) {
                continue;
            }
            u64 ptoMs = slot.level == quicLevelInitial
                            ? 150u
                            : (slot.level == quicLevelHandshake ? 200u : 250u);
            for (u8 t = 0; t < slot.transmissions && t < 5; ++t) {
                ptoMs *= 2u;
            }
            if (ptoMs > 2000u) {
                ptoMs = 2000u;
            }
            if (now < slot.sentNs ||
                now - slot.sentNs < ptoMs * 1000000ull) {
                continue;
            }
            if (slot.transmissions >= 6) {
                notifyClose();
                return;
            }
            if (!canSendBytes(slot.length)) {
                continue;
            }
            bool resent = false;
            if (transport->sendDatagram != nullptr &&
                transport->sendContext != nullptr) {
                resent = transport->sendDatagram(transport->sendContext,
                                                 peerAddress, slot.data,
                                                 slot.length);
            }
            if (!resent) {
                continue;
            }
            bytesSentTotal += slot.length;
            statPacketsSent++;
            statBytesSent += slot.length;
            slot.transmissions++;
            slot.sentNs = now;
            statPacketsRetransmitted++;
            ssthreshPackets = cwndPackets / 2u;
            if (ssthreshPackets < 2u) {
                ssthreshPackets = 2u;
            }
            cwndPackets = ssthreshPackets;
        }
    }

    bool processLongPacket(u8 level, u8* packet, usize packetLength,
                           usize pnOffset, const u8* scid, usize scidLength,
                           quicTransportContext* transport,
                           u8* plain, usize plainCapacity) noexcept {
        quicKeySet* keys = level == quicLevelInitial ? &clientInitialKeys
                                                     : &clientHandshakeKeys;
        if (!keys->ready) {
            return true;
        }
        usize pnLength = 0;
        if (!removeHeaderProtection(*keys, packet, packetLength, pnOffset,
                                    true, &pnLength)) {
            statDecryptFailures++;
            return true;
        }
        if (pnOffset + pnLength + 16 > packetLength) {
            statDecryptFailures++;
            return true;
        }
        u64 truncated = 0;
        for (usize i = 0; i < pnLength; ++i) {
            truncated = (truncated << 8) | static_cast<u64>(packet[pnOffset + i]);
        }
        u64 pn = 0;
        if (!decodePacketNumber(ack[level].largestReceived, truncated,
                                static_cast<u8>(pnLength), &pn)) {
            return true;
        }
        if (ack[level].contains(pn)) {
            return true;
        }
        const usize cipherLength = packetLength - (pnOffset + pnLength) - 16;
        if (cipherLength > plainCapacity) {
            return true;
        }
        u8 nonce[12];
        makeNonce(keys->iv, pn, nonce);
        const u8* tag = packet + packetLength - 16;
        if (!aeadOpen(*keys, nonce, packet, pnOffset + pnLength,
                      packet + pnOffset + pnLength, cipherLength, tag, plain)) {
            statDecryptFailures++;
            return true;
        }
        if (level != quicLevelInitial && scid != nullptr &&
            scidLength != 0 && scidLength <= quicMaxCidSize) {
            clientCidLength = static_cast<u8>(scidLength);
            detail::copyBytes(clientCid, scid, scidLength);
        }
        if (level == quicLevelHandshake) {
            addressValidated = true;
        }
        bool ackEliciting = false;
        if (!processFrames(level, plain, cipherLength, transport,
                           &ackEliciting)) {
            statFrameErrors++;
            if (lastErrorCode == 0) {
                lastErrorCode = quicTransportErrorProtocolViolation;
            }
            sendCloseFrame(lastErrorCode, transport);
            notifyClose();
            return false;
        }
        if (!active) {
            return true;
        }
        ack[level].insert(pn);
        if (ackEliciting) {
            ack[level].ackPending = true;
        }
        statPacketsReceived++;
        statBytesReceived += packetLength;
        lastActivityNs = quicNowNs();
        return true;
    }

    bool processShortPacket(u8* packet, usize packetLength,
                            quicTransportContext* transport, u8* plain,
                            usize plainCapacity) noexcept {
        if (!appReady || !handshakeComplete || !clientFinishedVerified ||
            !clientAppKeys.ready) {
            return true;
        }
        const usize pnOffset = 1 + static_cast<usize>(serverCidLength);
        if (packetLength < pnOffset + 1 + 16) {
            return true;
        }
        usize pnLength = 0;
        if (!removeHeaderProtection(clientAppKeys, packet, packetLength,
                                    pnOffset, false, &pnLength)) {
            statDecryptFailures++;
            return true;
        }
        if (pnOffset + pnLength + 16 > packetLength) {
            statDecryptFailures++;
            return true;
        }
        u64 truncated = 0;
        for (usize i = 0; i < pnLength; ++i) {
            truncated = (truncated << 8) | static_cast<u64>(packet[pnOffset + i]);
        }
        u64 pn = 0;
        if (!decodePacketNumber(ack[quicLevelApplication].largestReceived,
                                truncated, static_cast<u8>(pnLength), &pn)) {
            return true;
        }
        if (ack[quicLevelApplication].contains(pn)) {
            return true;
        }
        const usize cipherLength = packetLength - (pnOffset + pnLength) - 16;
        if (cipherLength > plainCapacity) {
            return true;
        }
        u8 nonce[12];
        makeNonce(clientAppKeys.iv, pn, nonce);
        const u8* tag = packet + packetLength - 16;
        if (!aeadOpen(clientAppKeys, nonce, packet, pnOffset + pnLength,
                      packet + pnOffset + pnLength, cipherLength, tag, plain)) {
            statDecryptFailures++;
            return true;
        }
        bool ackEliciting = false;
        if (!processFrames(quicLevelApplication, plain, cipherLength,
                           transport, &ackEliciting)) {
            statFrameErrors++;
            if (lastErrorCode == 0) {
                lastErrorCode = quicTransportErrorProtocolViolation;
            }
            sendCloseFrame(lastErrorCode, transport);
            notifyClose();
            return false;
        }
        if (!active) {
            return true;
        }
        ack[quicLevelApplication].insert(pn);
        if (ackEliciting) {
            ack[quicLevelApplication].ackPending = true;
        }
        statPacketsReceived++;
        statBytesReceived += packetLength;
        lastActivityNs = quicNowNs();
        return true;
    }

    void processDatagram(u8* data, usize length, quicTransportContext* transport,
                         u8* plain, usize plainCapacity) noexcept {
        if (!active || data == nullptr || length == 0) {
            return;
        }
        if ((data[0] & 0x80u) != 0u && length >= 5 &&
            detail::loadBe32(data + 1) == quicVersion1 &&
            ((data[0] >> 4) & 0x03u) == 0u && length < quicMaxDatagram) {
            return;
        }
        if (bytesReceivedTotal >
            static_cast<u64>(-1) - static_cast<u64>(length)) {
            bytesReceivedTotal = static_cast<u64>(-1);
        } else {
            bytesReceivedTotal += static_cast<u64>(length);
        }
        usize position = 0;
        while (position < length && active) {
            const u8 first = data[position];
            if ((first & 0x80u) != 0u) {
                if (length - position < 7) {
                    return;
                }
                const u32 version = detail::loadBe32(data + position + 1);
                if (version != quicVersion1) {
                    return;
                }
                const u8 type = static_cast<u8>((first >> 4) & 0x03u);
                usize cursor = position + 5;
                if (cursor >= length) {
                    return;
                }
                const usize dcidLength = data[cursor++];
                if (dcidLength > quicMaxCidSize ||
                    cursor + dcidLength > length) {
                    return;
                }
                cursor += dcidLength;
                if (cursor >= length) {
                    return;
                }
                const usize scidLength = data[cursor++];
                if (scidLength > quicMaxCidSize ||
                    cursor + scidLength > length) {
                    return;
                }
                const u8* scid = data + cursor;
                cursor += scidLength;
                if (type == 0u) {
                    u64 tokenLength = 0;
                    usize consumed = 0;
                    if (!readVarInt(data + cursor, length - cursor,
                                    &tokenLength, &consumed)) {
                        return;
                    }
                    cursor += consumed;
                    if (tokenLength > static_cast<u64>(length - cursor)) {
                        return;
                    }
                    cursor += static_cast<usize>(tokenLength);
                } else if (type == 1u || type == 3u) {
                    return;
                }
                if (cursor >= length) {
                    return;
                }
                u64 payloadLength = 0;
                usize consumed = 0;
                if (!readVarInt(data + cursor, length - cursor, &payloadLength,
                                &consumed)) {
                    return;
                }
                cursor += consumed;
                const usize pnOffsetInPacket = cursor - position;
                if (payloadLength > static_cast<u64>(length - cursor)) {
                    return;
                }
                const usize packetEnd =
                    cursor + static_cast<usize>(payloadLength);
                if (type == 0u) {
                    if (!processLongPacket(quicLevelInitial, data + position,
                                           packetEnd - position,
                                           pnOffsetInPacket, scid, scidLength,
                                           transport, plain, plainCapacity)) {
                        return;
                    }
                } else if (type == 2u) {
                    if (!processLongPacket(quicLevelHandshake, data + position,
                                           packetEnd - position,
                                           pnOffsetInPacket, scid, scidLength,
                                           transport, plain, plainCapacity)) {
                        return;
                    }
                }
                position = packetEnd;
            } else {
                (void)processShortPacket(data + position, length - position,
                                         transport, plain, plainCapacity);
                break;
            }
        }
    }
};

struct quicConnectionSnapshot {
    bool exists = false;
    bool active = false;
    bool handshakeComplete = false;
    bool appReady = false;
    bool addressValidated = false;
    u64 packetsReceived = 0;
    u64 packetsSent = 0;
    u64 packetsAcked = 0;
    u64 packetsRetransmitted = 0;
    u64 bytesReceived = 0;
    u64 bytesSent = 0;
    u32 decryptFailures = 0;
    u32 frameErrors = 0;
    u64 lastErrorCode = 0;
    u64 peerMaxData = 0;
    u64 peerDataSent = 0;
};

// Single-threaded event loop server. workers must be 1; workers > 1 makes
// start() fail. Public statistics and connection snapshots are synchronized.
class quicServer {
public:
    struct setter {
        quicServer* owner = nullptr;
        setter& bind(const char* ip) noexcept;
        setter& port(u16 value) noexcept;
        setter& cert(const char* pem) noexcept;
        setter& cert(const ftl::string& pem) noexcept;
        setter& key(const char* pem) noexcept;
        setter& key(const ftl::string& pem) noexcept;
        setter& alpn(const char* value) noexcept;
        setter& workers(u32 value) noexcept;
        setter& context(void* value) noexcept;
        setter& maxIdleTimeout(u64 milliseconds) noexcept;
        setter& initialMaxData(u64 bytes) noexcept;
        setter& initialMaxStreamData(u64 bytes) noexcept;
    };

    quicServer() noexcept
        : settings_(), set(), callbacks_(), credentials_(), transport_(),
          socket_(), connections_(), recvBuffer_(), plainBuffer_(),
          running_(0), worker_(), boundPort_(0), packetsReceived_(0),
          packetsSent_(0), connectionsCreated_(0) {
        set.owner = this;
        transport_.sendContext = this;
        transport_.sendDatagram = &quicServer::sendDatagramCallback;
        transport_.credentials = &credentials_;
        transport_.settings = &settings_;
        transport_.callbacks = &callbacks_;
    }

    ~quicServer() noexcept { stop(); }

    quicServer(const quicServer&) = delete;
    quicServer& operator=(const quicServer&) = delete;

    const quicServerSettings& settings() const noexcept { return settings_; }
    quicServerSettings& mutableSettings() noexcept { return settings_; }

    void setCallbacks(const quicCallbacks& callbacks) noexcept {
        callbacks_ = callbacks;
        transport_.callbacks = &callbacks_;
    }

    bool start() noexcept {
        if (running_.Load(ftl::MemoryOrder::Acquire) != 0) {
            return false;
        }
        if (settings_.workers > 1u) {
            return false;
        }
        if (!credentials_.loadPem(settings_.certPem.c_str(),
                                  settings_.certPem.size(),
                                  settings_.keyPem.c_str(),
                                  settings_.keyPem.size())) {
            return false;
        }
        ftl::net::Address local;
        const char* bindText = settings_.bindAddress.c_str();
        const usize bindLength = settings_.bindAddress.size();
        if (bindLength == 0 || (bindLength == 7 && bindText[0] == '0' &&
                                bindText[1] == '.' && bindText[2] == '0' &&
                                bindText[3] == '.' && bindText[4] == '0' &&
                                bindText[5] == '.' && bindText[6] == '0')) {
            local = ftl::net::Address::AnyIpv4(settings_.port);
        } else if (bindLength == 9 && bindText[0] == 'l' &&
                   bindText[1] == 'o' && bindText[2] == 'c' &&
                   bindText[3] == 'a' && bindText[4] == 'l' &&
                   bindText[5] == 'h' && bindText[6] == 'o' &&
                   bindText[7] == 's' && bindText[8] == 't') {
            local = ftl::net::Address::LoopbackIpv4(settings_.port);
        } else {
            if (!ftl::net::ParseAddress(bindText, &local, settings_.port)) {
                if (!ftl::net::ParseIpv4(bindText, &local, settings_.port) &&
                    !ftl::net::ParseIpv6(bindText, &local, settings_.port)) {
                    return false;
                }
            }
            if (!local.SetPort(settings_.port)) {
                return false;
            }
        }
        const ftl::net::SocketResult opened = socket_.Open(local.Family());
        if (!opened.Ok()) {
            return false;
        }
        const ftl::net::SocketResult bound = socket_.Bind(local, true);
        if (!bound.Ok()) {
            (void)socket_.Close();
            return false;
        }
        ftl::net::Address actual;
        if (socket_.LocalAddress(&actual).Ok()) {
            boundPort_ = actual.Port();
        } else {
            boundPort_ = settings_.port;
        }
        running_.Store(1, ftl::MemoryOrder::Release);
        worker_ = ftl::mt::thread([this]() noexcept { this->runLoop(); });
        if (!worker_.joinable()) {
            running_.Store(0, ftl::MemoryOrder::Release);
            (void)socket_.Close();
            return false;
        }
        return true;
    }

    void stop() noexcept {
        if (running_.Load(ftl::MemoryOrder::Acquire) != 0) {
            running_.Store(0, ftl::MemoryOrder::Release);
        }
        if (worker_.joinable()) {
            worker_.join();
        }
        (void)socket_.Close();
        for (usize i = 0; i < quicMaxConnections; ++i) {
            if (connections_[i]) {
                connections_[i].reset();
            }
        }
        snapshotMutex_.lock();
        for (usize i = 0; i < quicMaxConnections; ++i) {
            snapshots_[i] = quicConnectionSnapshot();
        }
        snapshotMutex_.unlock();
        boundPort_ = 0;
    }

    [[nodiscard]] bool running() const noexcept {
        return running_.Load(ftl::MemoryOrder::Acquire) != 0;
    }

    [[nodiscard]] u16 boundPort() const noexcept { return boundPort_; }

    bool connectionSnapshot(usize index,
                            quicConnectionSnapshot* out) const noexcept {
        if (out == nullptr || index >= quicMaxConnections) {
            return false;
        }
        snapshotMutex_.lock();
        *out = snapshots_[index];
        snapshotMutex_.unlock();
        return true;
    }

    [[nodiscard]] usize connectionCount() const noexcept {
        return quicMaxConnections;
    }

    [[nodiscard]] u64 packetsReceived() const noexcept {
        return packetsReceived_.Load(ftl::MemoryOrder::Acquire);
    }
    [[nodiscard]] u64 packetsSent() const noexcept {
        return packetsSent_.Load(ftl::MemoryOrder::Acquire);
    }
    [[nodiscard]] u64 connectionsCreated() const noexcept {
        return connectionsCreated_.Load(ftl::MemoryOrder::Acquire);
    }

    bool sendRaw(const ftl::net::Address& peer, const u8* data,
                 usize length) noexcept {
        if (!socket_.IsOpen()) {
            return false;
        }
        const ftl::net::SocketIoResult result =
            socket_.SendTo(data, length, peer, 50);
        return result.Ok();
    }

private:
    static bool sendDatagramCallback(void* context, const ftl::net::Address& peer,
                                     const u8* data, usize length) noexcept {
        quicServer* server = static_cast<quicServer*>(context);
        if (server == nullptr) {
            return false;
        }
        const bool sent = server->sendRaw(peer, data, length);
        if (sent) {
            server->packetsSent_.fetch_add(1, ftl::MemoryOrder::Relaxed);
        }
        return sent;
    }

    quicConnection* findConnectionByPeer(const ftl::net::Address& peer) noexcept {
        for (usize i = 0; i < quicMaxConnections; ++i) {
            quicConnection* conn = connections_[i].get();
            if (conn != nullptr && conn->active &&
                conn->peerAddress == peer) {
                return conn;
            }
        }
        return nullptr;
    }

    quicConnection* findConnectionByDcid(const u8* dcid,
                                         usize dcidLength) noexcept {
        for (usize i = 0; i < quicMaxConnections; ++i) {
            quicConnection* conn = connections_[i].get();
            if (conn == nullptr || !conn->active) {
                continue;
            }
            if (dcidLength == conn->originalDcidLength &&
                detail::constantTimeEqual(dcid, conn->originalDcid,
                                          dcidLength)) {
                return conn;
            }
            if (dcidLength == conn->serverCidLength &&
                detail::constantTimeEqual(dcid, conn->serverCid,
                                          dcidLength)) {
                return conn;
            }
        }
        return nullptr;
    }

    quicConnection* findConnectionByServerCid(const u8* dcid,
                                              usize dcidLength) noexcept {
        if (dcidLength == 0) {
            return nullptr;
        }
        for (usize i = 0; i < quicMaxConnections; ++i) {
            quicConnection* conn = connections_[i].get();
            if (conn == nullptr || !conn->active) {
                continue;
            }
            if (dcidLength == conn->serverCidLength &&
                detail::constantTimeEqual(dcid, conn->serverCid,
                                          dcidLength)) {
                return conn;
            }
        }
        return nullptr;
    }

    quicConnection* allocateConnection() noexcept {
        for (usize i = 0; i < quicMaxConnections; ++i) {
            if (!connections_[i]) {
                connections_[i] = ftl::make_unique<quicConnection>();
                if (!connections_[i]) {
                    return nullptr;
                }
            }
            if (!connections_[i]->active) {
                return connections_[i].get();
            }
        }
        return nullptr;
    }

    void sendVersionNegotiation(const u8* dcid, usize dcidLength,
                                const u8* scid, usize scidLength,
                                const ftl::net::Address& peer,
                                usize receivedLength) noexcept {
        if (dcidLength > quicMaxCidSize || scidLength > quicMaxCidSize) {
            return;
        }
        const usize maxResponse =
            receivedLength > (static_cast<usize>(-1) / 3u)
                ? static_cast<usize>(-1)
                : receivedLength * 3u;
        u8 packet[128];
        usize position = 0;
        u8 randomByte = 0;
        (void)ftl::crypto::SecureRandom::Fill(&randomByte, 1);
        packet[position++] = static_cast<u8>(0x80u | (randomByte & 0x7Fu));
        detail::storeBe32(packet + position, 0);
        position += 4;
        packet[position++] = static_cast<u8>(scidLength);
        detail::copyBytes(packet + position, scid, scidLength);
        position += scidLength;
        packet[position++] = static_cast<u8>(dcidLength);
        detail::copyBytes(packet + position, dcid, dcidLength);
        position += dcidLength;
        detail::storeBe32(packet + position, quicVersion1);
        position += 4;
        if (position > maxResponse) {
            return;
        }
        (void)sendRaw(peer, packet, position);
    }

    void handleDatagram(u8* data, usize length,
                        const ftl::net::Address& peer) noexcept {
        if (data == nullptr || length == 0) {
            return;
        }
        ++datagramCounter_;
        const u8 first = data[0];
        if ((first & 0x80u) != 0u) {
            if (length < 7) {
                return;
            }
            const u32 version = detail::loadBe32(data + 1);
            const u8 initialType = static_cast<u8>((first >> 4) & 0x03u);
            if (version == quicVersion1 && initialType == 0u &&
                length < quicMaxDatagram) {
                return;
            }
            usize cursor = 5;
            const usize dcidLength = data[cursor++];
            if (dcidLength > quicMaxCidSize ||
                cursor + dcidLength > length) {
                return;
            }
            const u8* dcid = data + cursor;
            cursor += dcidLength;
            if (cursor >= length) {
                return;
            }
            const usize scidLength = data[cursor++];
            if (scidLength > quicMaxCidSize ||
                cursor + scidLength > length) {
                return;
            }
            const u8* scid = data + cursor;
            if (version != quicVersion1) {
                if (version != 0) {
                    sendVersionNegotiation(dcid, dcidLength, scid, scidLength,
                                           peer, length);
                }
                return;
            }
            packetsReceived_.fetch_add(1, ftl::MemoryOrder::Relaxed);
            const u8 type = static_cast<u8>((first >> 4) & 0x03u);
            quicConnection* conn = nullptr;
            if (type == 0u) {
                conn = findConnectionByDcid(dcid, dcidLength);
                if (conn == nullptr) {
                    conn = findConnectionByPeer(peer);
                    if (conn == nullptr) {
                        conn = allocateConnection();
                        if (conn == nullptr) {
                            return;
                        }
                        if (!conn->init(peer, dcid, dcidLength, scid,
                                        scidLength, &transport_)) {
                            conn->active = false;
                            return;
                        }
                        connectionsCreated_.fetch_add(1, ftl::MemoryOrder::Relaxed);
                    }
                }
                conn->processDatagram(data, length, &transport_, plainBuffer_,
                                      sizeof(plainBuffer_));
            } else if (type == 2u) {
                conn = findConnectionByDcid(dcid, dcidLength);
                if (conn == nullptr) {
                    conn = findConnectionByPeer(peer);
                }
                if (conn != nullptr) {
                    conn->processDatagram(data, length, &transport_,
                                          plainBuffer_,
                                          sizeof(plainBuffer_));
                }
            }
        } else {
            packetsReceived_.fetch_add(1, ftl::MemoryOrder::Relaxed);
            quicConnection* conn = findConnectionByPeer(peer);
            if (conn == nullptr) {
                for (usize i = 0; i < quicMaxConnections && conn == nullptr;
                     ++i) {
                    quicConnection* candidate = connections_[i].get();
                    if (candidate == nullptr || !candidate->active ||
                        candidate->serverCidLength == 0) {
                        continue;
                    }
                    const usize cidLength =
                        static_cast<usize>(candidate->serverCidLength);
                    if (length >= 1 + cidLength &&
                        detail::constantTimeEqual(data + 1,
                                                  candidate->serverCid,
                                                  cidLength)) {
                        conn = candidate;
                    }
                }
            }
            if (conn != nullptr) {
                conn->processDatagram(data, length, &transport_, plainBuffer_,
                                      sizeof(plainBuffer_));
            }
        }
    }

    void runLoop() noexcept {
        while (running_.Load(ftl::MemoryOrder::Acquire) != 0) {
            ftl::net::PollFd pollFd;
            pollFd.Handle = socket_.Native();
            pollFd.Events = ftl::net::PollEvent::Readable;
            pollFd.Revents = ftl::net::PollEvent::None;
            i32 ready = 0;
            (void)ftl::net::Poll(&pollFd, 1, 2, &ready);
            if (ready > 0 &&
                ftl::net::HasEvent(pollFd.Revents,
                                   ftl::net::PollEvent::Readable)) {
                for (int i = 0; i < 32; ++i) {
                    ftl::net::Address sender;
                    const ftl::net::SocketIoResult received =
                        socket_.RecvFrom(recvBuffer_, sizeof(recvBuffer_),
                                         &sender, 0);
                    if (!received.Ok() || received.Bytes == 0) {
                        break;
                    }
                    handleDatagram(recvBuffer_, received.Bytes, sender);
                }
            }
            const u64 now = quicNowNs();
            for (usize i = 0; i < quicMaxConnections; ++i) {
                quicConnection* conn = connections_[i].get();
                if (conn == nullptr) {
                    continue;
                }
                if (conn->active) {
                    conn->flush(now, &transport_);
                    conn->checkTimers(now, &transport_);
                }
                if (!conn->active && !conn->closeNotified) {
                    conn->closeNotified = true;
                    if (callbacks_.onClose != nullptr) {
                        callbacks_.onClose(callbacks_.context, *conn);
                    }
                }
            }
            snapshotMutex_.lock();
            for (usize i = 0; i < quicMaxConnections; ++i) {
                quicConnection* conn = connections_[i].get();
                quicConnectionSnapshot& snap = snapshots_[i];
                if (conn == nullptr) {
                    snap = quicConnectionSnapshot();
                } else {
                    snap.exists = true;
                    snap.active = conn->active;
                    snap.handshakeComplete = conn->handshakeComplete;
                    snap.appReady = conn->appReady;
                    snap.addressValidated = conn->addressValidated;
                    snap.packetsReceived = conn->statPacketsReceived;
                    snap.packetsSent = conn->statPacketsSent;
                    snap.packetsAcked = conn->statPacketsAcked;
                    snap.packetsRetransmitted =
                        conn->statPacketsRetransmitted;
                    snap.bytesReceived = conn->statBytesReceived;
                    snap.bytesSent = conn->statBytesSent;
                    snap.decryptFailures = conn->statDecryptFailures;
                    snap.frameErrors = conn->statFrameErrors;
                    snap.lastErrorCode = conn->lastErrorCode;
                    snap.peerMaxData = conn->peerMaxData;
                    snap.peerDataSent = conn->peerDataSent;
                }
            }
            snapshotMutex_.unlock();
            idleTicks_++;
        }
    }

    quicServerSettings settings_;
public:
    setter set;
private:
    quicCallbacks callbacks_;
    quicCredentials credentials_;
    quicTransportContext transport_;
    ftl::net::UdpSocket socket_;
    ftl::uniquePtr<quicConnection> connections_[quicMaxConnections];
    u8 recvBuffer_[65536];
    u8 plainBuffer_[65536];
    ftl::atomic<u32> running_;
    ftl::mt::thread worker_;
    u16 boundPort_;
    ftl::atomic<u64> packetsReceived_;
    ftl::atomic<u64> packetsSent_;
    ftl::atomic<u64> connectionsCreated_;
    u64 datagramCounter_ = 0;
    u64 idleTicks_ = 0;
    mutable ftl::mt::mutex snapshotMutex_;
    quicConnectionSnapshot snapshots_[quicMaxConnections];
};

inline quicServer::setter& quicServer::setter::bind(const char* ip) noexcept {
    if (owner != nullptr && ip != nullptr) {
        owner->settings_.bindAddress = ip;
    }
    return *this;
}

inline quicServer::setter& quicServer::setter::port(u16 value) noexcept {
    if (owner != nullptr) {
        owner->settings_.port = value;
    }
    return *this;
}

inline quicServer::setter& quicServer::setter::cert(const char* pem) noexcept {
    if (owner != nullptr && pem != nullptr) {
        owner->settings_.certPem = pem;
    }
    return *this;
}

inline quicServer::setter& quicServer::setter::cert(
    const ftl::string& pem) noexcept {
    if (owner != nullptr) {
        owner->settings_.certPem = pem;
    }
    return *this;
}

inline quicServer::setter& quicServer::setter::key(const char* pem) noexcept {
    if (owner != nullptr && pem != nullptr) {
        owner->settings_.keyPem = pem;
    }
    return *this;
}

inline quicServer::setter& quicServer::setter::key(
    const ftl::string& pem) noexcept {
    if (owner != nullptr) {
        owner->settings_.keyPem = pem;
    }
    return *this;
}

inline quicServer::setter& quicServer::setter::alpn(const char* value) noexcept {
    if (owner != nullptr && value != nullptr) {
        owner->settings_.alpn = value;
    }
    return *this;
}

inline quicServer::setter& quicServer::setter::workers(u32 value) noexcept {
    if (owner != nullptr) {
        owner->settings_.workers = value == 0 ? 1u : value;
    }
    return *this;
}

inline quicServer::setter& quicServer::setter::context(void* value) noexcept {
    if (owner != nullptr) {
        owner->callbacks_.context = value;
    }
    return *this;
}

inline quicServer::setter& quicServer::setter::maxIdleTimeout(
    u64 milliseconds) noexcept {
    if (owner != nullptr) {
        owner->settings_.maxIdleTimeoutMs = milliseconds;
    }
    return *this;
}

inline quicServer::setter& quicServer::setter::initialMaxData(
    u64 bytes) noexcept {
    if (owner != nullptr) {
        owner->settings_.initialMaxData = bytes;
    }
    return *this;
}

inline quicServer::setter& quicServer::setter::initialMaxStreamData(
    u64 bytes) noexcept {
    if (owner != nullptr) {
        owner->settings_.initialMaxStreamData = bytes;
    }
    return *this;
}

} // namespace ftl::protocol::quic
