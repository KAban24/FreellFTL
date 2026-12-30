#pragma once

// Freestanding packet framing and netServer over a driver callback binding.
// No std/CRT/POSIX, no heap allocations; fixed internal stream/queue buffers.

#include "../types.hpp"
#include "backend.hpp"

namespace ftl::osdev {

inline constexpr Size kNetHeaderSize = 21u;
inline constexpr Size kNetBufferCapacity = 2048u;
inline constexpr Size kNetMaxPayload = kNetBufferCapacity - kNetHeaderSize;
inline constexpr Size kNetQueueDepth = 4u;
inline constexpr uint32_t kNetFrameMagic = 0x46544C4Eu;
inline constexpr uint8_t kNetFrameVersion = 1u;

struct netEndpoint {
    uint32_t ipv4Host = 0;
    uint16_t port = 0;
    uint8_t proto = 1;

    bool equals(const netEndpoint& other) const noexcept {
        return ipv4Host == other.ipv4Host && port == other.port &&
               proto == other.proto;
    }
};

struct netOptions {
    unsigned int checksum : 1;
    unsigned int fragmented : 1;
    unsigned int broadcast : 1;
    unsigned int reuse : 1;
    unsigned int reserved : 4;

    constexpr netOptions() noexcept
        : checksum(1u), fragmented(0u), broadcast(0u), reuse(0u),
          reserved(0u) {}
};

enum class netReceiveStatus : uint8_t {
    ok = 0,
    empty,
    bufferTooSmall,
    invalid
};

struct netConfig {
    uint16_t portValue = 8080;
    uint16_t maxFrame = static_cast<uint16_t>(kNetBufferCapacity);
    uint16_t mtu = 1500;
    netOptions options{};
};

struct netStats {
    Uint64 packetsSent = 0;
    Uint64 packetsReceived = 0;
    Uint64 bytesSent = 0;
    Uint64 bytesReceived = 0;
    Uint64 errors = 0;
    Uint64 checksumErrors = 0;
    Uint64 dropped = 0;
};

namespace netDetail {

inline constexpr Size kOffMagic = 0u;
inline constexpr Size kOffVersion = 4u;
inline constexpr Size kOffFlags = 5u;
inline constexpr Size kOffType = 6u;
inline constexpr Size kOffIp = 8u;
inline constexpr Size kOffPort = 12u;
inline constexpr Size kOffProto = 14u;
inline constexpr Size kOffLength = 15u;
inline constexpr Size kOffChecksum = 17u;

inline void writeLe16(Byte* dst, uint16_t value) noexcept {
    dst[0] = static_cast<Byte>(value & 0xFFu);
    dst[1] = static_cast<Byte>((value >> 8u) & 0xFFu);
}

inline void writeLe32(Byte* dst, uint32_t value) noexcept {
    dst[0] = static_cast<Byte>(value & 0xFFu);
    dst[1] = static_cast<Byte>((value >> 8u) & 0xFFu);
    dst[2] = static_cast<Byte>((value >> 16u) & 0xFFu);
    dst[3] = static_cast<Byte>((value >> 24u) & 0xFFu);
}

inline uint16_t readLe16(const Byte* src) noexcept {
    return static_cast<uint16_t>(
        static_cast<uint16_t>(src[0]) |
        static_cast<uint16_t>(static_cast<uint16_t>(src[1]) << 8u));
}

inline uint32_t readLe32(const Byte* src) noexcept {
    return static_cast<uint32_t>(src[0]) |
           (static_cast<uint32_t>(src[1]) << 8u) |
           (static_cast<uint32_t>(src[2]) << 16u) |
           (static_cast<uint32_t>(src[3]) << 24u);
}

inline uint32_t crcUpdate(uint32_t crc, const Byte* data, Size len) noexcept {
    for (Size i = 0; i < len; ++i) {
        crc ^= static_cast<uint32_t>(data[i]);
        for (unsigned int bit = 0; bit < 8u; ++bit) {
            crc = (crc >> 1u) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return crc;
}

inline uint32_t frameChecksum(const Byte* frame, Size totalLen) noexcept {
    uint32_t crc = 0xFFFFFFFFu;
    crc = crcUpdate(crc, frame, kOffChecksum);
    const Byte zero[4] = {0, 0, 0, 0};
    crc = crcUpdate(crc, zero, 4u);
    if (totalLen > kNetHeaderSize) {
        crc = crcUpdate(crc, frame + kNetHeaderSize,
                        totalLen - kNetHeaderSize);
    }
    return ~crc;
}

inline bool encodeFrame(Byte* out, Size cap, const netEndpoint& target,
                        uint16_t type, uint8_t flags, const void* payload,
                        Size len, bool useChecksum, Size& frameLength) noexcept {
    if (out == nullptr || len > kNetMaxPayload ||
        cap < kNetHeaderSize + len || (len > 0 && payload == nullptr)) {
        return false;
    }
    const Size total = kNetHeaderSize + len;
    writeLe32(out + kOffMagic, kNetFrameMagic);
    out[kOffVersion] = kNetFrameVersion;
    out[kOffFlags] = flags;
    writeLe16(out + kOffType, type);
    writeLe32(out + kOffIp, target.ipv4Host);
    writeLe16(out + kOffPort, target.port);
    out[kOffProto] = target.proto;
    writeLe16(out + kOffLength, static_cast<uint16_t>(len));
    writeLe32(out + kOffChecksum, 0u);
    const Byte* src = static_cast<const Byte*>(payload);
    for (Size i = 0; i < len; ++i) {
        out[kNetHeaderSize + i] = src[i];
    }
    if (useChecksum) {
        const uint32_t crc = frameChecksum(out, total);
        writeLe32(out + kOffChecksum, crc);
    } else {
        writeLe32(out + kOffChecksum, 0u);
    }
    frameLength = total;
    return true;
}

} // namespace netDetail

class netServer {
public:
    struct settings {
        netServer& owner;

        settings& bind(const netBackendBinding& value) noexcept {
            owner.binding = value;
            return *this;
        }
        settings& port(uint16_t value) noexcept {
            owner.config.portValue = value;
            return *this;
        }
        settings& mtu(uint16_t value) noexcept {
            owner.config.mtu = value;
            owner.binding.mtu = value;
            return *this;
        }
        settings& maxFrame(uint16_t value) noexcept {
            owner.config.maxFrame = value;
            return *this;
        }
        settings& options(const netOptions& value) noexcept {
            owner.config.options = value;
            return *this;
        }
        settings& checksum(bool enabled) noexcept {
            owner.config.options.checksum = enabled ? 1u : 0u;
            return *this;
        }
    };

    netConfig config{};
    netBackendBinding binding{};
    bool running = false;
    netStats stats{};
    netReceiveStatus lastReceiveStatus = netReceiveStatus::ok;
    settings set{*this};

    netServer() noexcept
        : config{}, binding{}, running(false), stats{}, set{*this} {}

    bool start() noexcept {
        resetState();
        stats = {};
        if (!binding.isValid()) {
            running = false;
            return false;
        }
        const Size maxFrame = static_cast<Size>(config.maxFrame);
        if (maxFrame < kNetHeaderSize || maxFrame > kNetBufferCapacity) {
            running = false;
            return false;
        }
        if (config.mtu == 0) {
            config.mtu = binding.mtu == 0 ? static_cast<uint16_t>(1500)
                                          : static_cast<uint16_t>(binding.mtu);
        }
        running = true;
        return true;
    }

    bool update() noexcept {
        if (!running || !binding.isValid()) {
            return false;
        }
        return pump(0) >= 0;
    }

    bool stop() noexcept {
        if (!running) {
            return true;
        }
        if (binding.ops.close != nullptr) {
            binding.ops.close(binding.driverCtx);
        }
        running = false;
        resetState();
        return true;
    }

    bool send(const void* data, usize len) noexcept {
        return sendRaw(data, len);
    }

    bool sendPacket(uint16_t type, uint8_t flags, const void* payload,
                    usize len) noexcept {
        netEndpoint target{};
        target.ipv4Host = 0;
        target.port = config.portValue;
        target.proto = 1;
        return sendPacket(target, type, flags, payload, len);
    }

    bool sendPacket(const netEndpoint& target, uint16_t type, uint8_t flags,
                    const void* payload, usize len) noexcept {
        if (!running || !binding.isValid()) {
            return false;
        }
        if (len > 0 && payload == nullptr) {
            ++stats.errors;
            return false;
        }
        if (len > maxPayloadSize()) {
            ++stats.errors;
            return false;
        }
        if (len > static_cast<Size>(config.mtu)) {
            ++stats.errors;
            return false;
        }
        Size frameLength = 0;
        if (!netDetail::encodeFrame(txBuffer_, kNetBufferCapacity, target, type,
                                    flags, payload, len,
                                    config.options.checksum != 0u,
                                    frameLength)) {
            ++stats.errors;
            return false;
        }
        if (!sendRaw(txBuffer_, frameLength)) {
            return false;
        }
        ++stats.packetsSent;
        return true;
    }

    bool receive(uint16_t* type, uint8_t* flags, void* out, usize cap,
                 usize* outLen, netEndpoint* from = nullptr) noexcept {
        lastReceiveStatus = netReceiveStatus::empty;
        Size slot = 0;
        if (!findSlot(nullptr, slot)) {
            return false;
        }
        return takeSlot(slot, type, flags, out, cap, outLen, from);
    }

    bool receiveFrom(const netEndpoint& target, uint16_t* type, uint8_t* flags,
                     void* out, usize cap, usize* outLen,
                     netEndpoint* from = nullptr) noexcept {
        lastReceiveStatus = netReceiveStatus::empty;
        Size slot = 0;
        if (!findSlot(&target, slot)) {
            return false;
        }
        return takeSlot(slot, type, flags, out, cap, outLen, from);
    }

    int32_t pump(uint32_t timeoutMs) noexcept {
        if (!running || !binding.isValid()) {
            return -1;
        }
        const int32_t ready = binding.ops.poll(binding.driverCtx, timeoutMs);
        if (ready < 0) {
            ++stats.errors;
            return -1;
        }
        if (ready == 0) {
            return 0;
        }
        int32_t enqueued = 0;
        for (uint32_t step = 0; step < 1024u; ++step) {
            Size space = kNetBufferCapacity - rxLength_;
            if (space == 0) {
                const Size parsed = processStream();
                enqueued += static_cast<int32_t>(parsed);
                if (rxLength_ == kNetBufferCapacity) {
                    ++stats.errors;
                    rxLength_ = 0;
                }
                space = kNetBufferCapacity - rxLength_;
            }
            const int32_t got = binding.ops.rx(binding.driverCtx,
                                               rxStream_ + rxLength_, space);
            if (got < 0) {
                ++stats.errors;
                return -1;
            }
            if (got == 0) {
                break;
            }
            const Size received = static_cast<Size>(got);
            if (received > space) {
                ++stats.errors;
                return -1;
            }
            rxLength_ += received;
            stats.bytesReceived += static_cast<Uint64>(received);
            const Size parsed = processStream();
            enqueued += static_cast<int32_t>(parsed);
        }
        return enqueued;
    }

    Size pendingCount() const noexcept {
        Size count = 0;
        for (Size i = 0; i < kNetQueueDepth; ++i) {
            if (rxMeta_[i].used) {
                ++count;
            }
        }
        return count;
    }

    bool hasPacket() const noexcept {
        return pendingCount() != 0;
    }

    bool hasPacketFrom(const netEndpoint& target) const noexcept {
        for (Size i = 0; i < kNetQueueDepth; ++i) {
            if (rxMeta_[i].used && rxMeta_[i].from.equals(target)) {
                return true;
            }
        }
        return false;
    }

    Size maxPayloadSize() const noexcept {
        Size maxFrame = static_cast<Size>(config.maxFrame);
        if (maxFrame > kNetBufferCapacity) {
            maxFrame = kNetBufferCapacity;
        }
        if (maxFrame <= kNetHeaderSize) {
            return 0;
        }
        return maxFrame - kNetHeaderSize;
    }

private:
    struct frameMeta {
        uint32_t sequence = 0;
        uint16_t type = 0;
        uint8_t flags = 0;
        netEndpoint from{};
        uint16_t length = 0;
        bool used = false;
    };

    void resetState() noexcept {
        rxLength_ = 0;
        lastReceiveStatus = netReceiveStatus::ok;
        rxSequence_ = 0;
        for (Size i = 0; i < kNetQueueDepth; ++i) {
            rxMeta_[i].used = false;
            rxMeta_[i].sequence = 0;
            rxMeta_[i].length = 0;
        }
    }

    void dropFront(Size count) noexcept {
        if (count >= rxLength_) {
            rxLength_ = 0;
            return;
        }
        const Size remaining = rxLength_ - count;
        for (Size i = 0; i < remaining; ++i) {
            rxStream_[i] = rxStream_[i + count];
        }
        rxLength_ = remaining;
    }

    Size processStream() noexcept {
        Size enqueued = 0;
        const Size maxFrameLimit =
            static_cast<Size>(config.maxFrame) <= kNetBufferCapacity
                ? static_cast<Size>(config.maxFrame)
                : kNetBufferCapacity;
        while (rxLength_ >= 4u) {
            if (netDetail::readLe32(rxStream_) != kNetFrameMagic) {
                ++stats.errors;
                dropFront(1u);
                continue;
            }
            if (rxLength_ < kNetHeaderSize) {
                break;
            }
            if (rxStream_[netDetail::kOffVersion] != kNetFrameVersion) {
                ++stats.errors;
                dropFront(1u);
                continue;
            }
            const uint16_t payloadLength =
                netDetail::readLe16(rxStream_ + netDetail::kOffLength);
            const Size total =
                kNetHeaderSize + static_cast<Size>(payloadLength);
            if (total > maxFrameLimit || payloadLength > kNetMaxPayload) {
                ++stats.errors;
                dropFront(1u);
                continue;
            }
            if (rxLength_ < total) {
                break;
            }
            if (config.options.checksum != 0u) {
                const uint32_t stored = netDetail::readLe32(
                    rxStream_ + netDetail::kOffChecksum);
                const uint32_t computed =
                    netDetail::frameChecksum(rxStream_, total);
                if (stored != computed) {
                    ++stats.checksumErrors;
                    ++stats.errors;
                    dropFront(total);
                    continue;
                }
            }
            Size freeSlot = kNetQueueDepth;
            for (Size i = 0; i < kNetQueueDepth; ++i) {
                if (!rxMeta_[i].used) {
                    freeSlot = i;
                    break;
                }
            }
            if (freeSlot == kNetQueueDepth) {
                ++stats.dropped;
                ++stats.errors;
                dropFront(total);
                continue;
            }
            frameMeta& meta = rxMeta_[freeSlot];
            meta.type = netDetail::readLe16(rxStream_ + netDetail::kOffType);
            meta.flags = rxStream_[netDetail::kOffFlags];
            meta.from.ipv4Host =
                netDetail::readLe32(rxStream_ + netDetail::kOffIp);
            meta.from.port =
                netDetail::readLe16(rxStream_ + netDetail::kOffPort);
            meta.from.proto = rxStream_[netDetail::kOffProto];
            meta.length = payloadLength;
            Byte* dst = rxPayload_[freeSlot];
            const Byte* src = rxStream_ + kNetHeaderSize;
            for (Size i = 0; i < static_cast<Size>(payloadLength); ++i) {
                dst[i] = src[i];
            }
            ++rxSequence_;
            meta.sequence = rxSequence_;
            meta.used = true;
            ++stats.packetsReceived;
            ++enqueued;
            dropFront(total);
        }
        return enqueued;
    }

    bool findSlot(const netEndpoint* filter, Size& outSlot) const noexcept {
        bool found = false;
        uint32_t bestSequence = 0;
        Size bestSlot = 0;
        for (Size i = 0; i < kNetQueueDepth; ++i) {
            const frameMeta& meta = rxMeta_[i];
            if (!meta.used) {
                continue;
            }
            if (filter != nullptr && !meta.from.equals(*filter)) {
                continue;
            }
            if (!found ||
                static_cast<int32_t>(meta.sequence - bestSequence) < 0) {
                found = true;
                bestSequence = meta.sequence;
                bestSlot = i;
            }
        }
        if (!found) {
            return false;
        }
        outSlot = bestSlot;
        return true;
    }

    bool takeSlot(Size slot, uint16_t* type, uint8_t* flags, void* out,
                  usize cap, usize* outLen, netEndpoint* from) noexcept {
        frameMeta& meta = rxMeta_[slot];
        const Size payloadLength = static_cast<Size>(meta.length);
        lastReceiveStatus = netReceiveStatus::ok;
        if (outLen != nullptr) {
            *outLen = payloadLength;
        }
        if (payloadLength > cap) {
            lastReceiveStatus = netReceiveStatus::bufferTooSmall;
            return false;
        }
        if (payloadLength > 0 && out == nullptr) {
            lastReceiveStatus = netReceiveStatus::invalid;
            return false;
        }
        if (type != nullptr) {
            *type = meta.type;
        }
        if (flags != nullptr) {
            *flags = meta.flags;
        }
        if (from != nullptr) {
            *from = meta.from;
        }
        Byte* dst = static_cast<Byte*>(out);
        const Byte* src = rxPayload_[slot];
        for (Size i = 0; i < payloadLength; ++i) {
            dst[i] = src[i];
        }
        meta.used = false;
        return true;
    }

    bool sendRaw(const void* data, usize len) noexcept {
        if (!running || !binding.isValid()) {
            return false;
        }
        if (len == 0) {
            return true;
        }
        if (data == nullptr) {
            return false;
        }
        const Byte* bytes = static_cast<const Byte*>(data);
        Size offset = 0;
        while (offset < len) {
            const int32_t result = binding.ops.tx(
                binding.driverCtx, bytes + offset, len - offset);
            if (result <= 0) {
                ++stats.errors;
                return false;
            }
            const Size written = static_cast<Size>(result);
            if (written > len - offset) {
                ++stats.errors;
                return false;
            }
            offset += written;
            stats.bytesSent += static_cast<Uint64>(written);
        }
        return true;
    }

    Byte rxStream_[kNetBufferCapacity];
    Size rxLength_ = 0;
    frameMeta rxMeta_[kNetQueueDepth];
    Byte rxPayload_[kNetQueueDepth][kNetMaxPayload];
    uint32_t rxSequence_ = 0;
    Byte txBuffer_[kNetBufferCapacity];
};

} // namespace ftl::osdev
