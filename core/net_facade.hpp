#pragma once

// OOP packet-session network facade over the core socket and framing layers.
// Supports real TCP, UDP and POSIX Unix-domain IPC sessions, typed packets,
// per-packet crypto envelopes and background I/O workers.

#include "network.hpp"
#include "packet.hpp"
#include "crypto.hpp"
#include "vector.hpp"
#include "string.hpp"
#include "../cstr.hpp"
#include "../mt.hpp"
#include "../time.hpp"
#include "../placement.hpp"
#include "../traits.hpp"
#include "../utility.hpp"
#include "../memory.hpp"

#if !defined(_WIN32) && !defined(FTL_SOCKET_LWIP) && !defined(__EMSCRIPTEN__)
#  define FTL_NET_FACADE_POSIX_IPC 1
#  include <sys/un.h>
#else
#  define FTL_NET_FACADE_POSIX_IPC 0
#endif

namespace ftl::net {

enum class protocol : uint8_t {
    invalid = 0,
    tcp,
    udp,
    ipc,
    tls,
    https,
    http,
    quic,
    ws,
    wss
};

using protokol = protocol;

inline const char* protocolName(protocol value) noexcept {
    switch (value) {
        case protocol::invalid: return "invalid";
        case protocol::tcp: return "tcp";
        case protocol::udp: return "udp";
        case protocol::ipc: return "ipc";
        case protocol::tls: return "tls";
        case protocol::https: return "https";
        case protocol::http: return "http";
        case protocol::quic: return "quic";
        case protocol::ws: return "ws";
        case protocol::wss: return "wss";
    }
    return "unknown";
}

inline bool isProtocolSupported(protocol value) noexcept {
    if (value == protocol::tcp || value == protocol::udp) {
        return true;
    }
    return value == protocol::ipc && FTL_NET_FACADE_POSIX_IPC != 0;
}

enum class status : uint32_t {
    ok = 0,
    invalidArgument,
    notSupported,
    outOfMemory,
    alreadyRunning,
    notRunning,
    notConnected,
    timeout,
    wouldBlock,
    closed,
    ioError,
    cryptoError,
    protocolError,
    notFound,
    messageTooLarge,
    busy,
    notImplemented
};

inline const char* statusName(status value) noexcept {
    switch (value) {
        case status::ok: return "ok";
        case status::invalidArgument: return "invalidArgument";
        case status::notSupported: return "notSupported";
        case status::outOfMemory: return "outOfMemory";
        case status::alreadyRunning: return "alreadyRunning";
        case status::notRunning: return "notRunning";
        case status::notConnected: return "notConnected";
        case status::timeout: return "timeout";
        case status::wouldBlock: return "wouldBlock";
        case status::closed: return "closed";
        case status::ioError: return "ioError";
        case status::cryptoError: return "cryptoError";
        case status::protocolError: return "protocolError";
        case status::notFound: return "notFound";
        case status::messageTooLarge: return "messageTooLarge";
        case status::busy: return "busy";
        case status::notImplemented: return "notImplemented";
    }
    return "unknown";
}

enum class cryptoAlgorithm : uint8_t {
    none = 0,
    sha256,
    sha512,
    blake3,
    aes256Gcm,
    chacha20Poly1305
};

inline constexpr cryptoAlgorithm sha256 = cryptoAlgorithm::sha256;
inline constexpr cryptoAlgorithm sha512 = cryptoAlgorithm::sha512;
inline constexpr cryptoAlgorithm blake3 = cryptoAlgorithm::blake3;
inline constexpr cryptoAlgorithm aes256Gcm = cryptoAlgorithm::aes256Gcm;
inline constexpr cryptoAlgorithm chacha20Poly1305 =
    cryptoAlgorithm::chacha20Poly1305;

struct cryptoConfig {
    struct keyField {
        const uint8_t* value = nullptr;
        cryptoConfig* owner = nullptr;

        keyField() noexcept = default;
        keyField(const keyField& other) noexcept
            : value(other.value), owner(other.owner) {}
        keyField& operator=(const keyField& other) noexcept {
            value = other.value;
            return *this;
        }
        operator const uint8_t*() const noexcept { return value; }
        template <typename Pointer>
        keyField& operator=(Pointer pointer) noexcept {
            value = static_cast<const uint8_t*>(pointer);
            return *this;
        }
        cryptoConfig& operator()(const void* data, usize bytes) noexcept;
        friend bool operator==(const keyField& field,
                               decltype(nullptr)) noexcept {
            return field.value == nullptr;
        }
        friend bool operator!=(const keyField& field,
                               decltype(nullptr)) noexcept {
            return field.value != nullptr;
        }
        friend bool operator==(decltype(nullptr),
                               const keyField& field) noexcept {
            return field.value == nullptr;
        }
        friend bool operator!=(decltype(nullptr),
                               const keyField& field) noexcept {
            return field.value != nullptr;
        }
    };

    struct nonceField {
        const uint8_t* value = nullptr;
        cryptoConfig* owner = nullptr;

        nonceField() noexcept = default;
        nonceField(const nonceField& other) noexcept
            : value(other.value), owner(other.owner) {}
        nonceField& operator=(const nonceField& other) noexcept {
            value = other.value;
            return *this;
        }
        operator const uint8_t*() const noexcept { return value; }
        template <typename Pointer>
        nonceField& operator=(Pointer pointer) noexcept {
            value = static_cast<const uint8_t*>(pointer);
            return *this;
        }
        cryptoConfig& operator()(const void* data, usize bytes) noexcept;
        friend bool operator==(const nonceField& field,
                               decltype(nullptr)) noexcept {
            return field.value == nullptr;
        }
        friend bool operator!=(const nonceField& field,
                               decltype(nullptr)) noexcept {
            return field.value != nullptr;
        }
        friend bool operator==(decltype(nullptr),
                               const nonceField& field) noexcept {
            return field.value == nullptr;
        }
        friend bool operator!=(decltype(nullptr),
                               const nonceField& field) noexcept {
            return field.value != nullptr;
        }
    };

    cryptoAlgorithm algorithm = cryptoAlgorithm::none;
    keyField key{};
    usize keySize = 0;
    nonceField nonce{};
    usize nonceSize = 0;

    cryptoConfig() noexcept {
        key.owner = this;
        nonce.owner = this;
    }

    cryptoConfig(const cryptoConfig& other) noexcept
        : algorithm(other.algorithm), key(other.key), keySize(other.keySize),
          nonce(other.nonce), nonceSize(other.nonceSize) {
        key.owner = this;
        nonce.owner = this;
    }

    cryptoConfig& operator=(const cryptoConfig& other) noexcept {
        if (this != &other) {
            algorithm = other.algorithm;
            key.value = other.key.value;
            keySize = other.keySize;
            nonce.value = other.nonce.value;
            nonceSize = other.nonceSize;
        }
        return *this;
    }

    cryptoConfig& enc(cryptoAlgorithm value) noexcept {
        algorithm = value;
        return *this;
    }

    cryptoConfig& enc(cryptoAlgorithm value, const void* keyInput,
                      usize keyInputBytes, const void* nonceInput = nullptr,
                      usize nonceInputBytes = 0) noexcept {
        algorithm = value;
        key.value = static_cast<const uint8_t*>(keyInput);
        keySize = keyInputBytes;
        nonce.value = static_cast<const uint8_t*>(nonceInput);
        nonceSize = nonceInputBytes;
        return *this;
    }

    cryptoConfig& clear() noexcept {
        algorithm = cryptoAlgorithm::none;
        key.value = nullptr;
        keySize = 0;
        nonce.value = nullptr;
        nonceSize = 0;
        return *this;
    }
};

inline cryptoConfig& cryptoConfig::keyField::operator()(
    const void* data, usize bytes) noexcept {
    const uint8_t* pointer = static_cast<const uint8_t*>(data);
    value = pointer;
    if (owner != nullptr) {
        owner->keySize = pointer != nullptr ? bytes : 0u;
    }
    return *owner;
}

inline cryptoConfig& cryptoConfig::nonceField::operator()(
    const void* data, usize bytes) noexcept {
    const uint8_t* pointer = static_cast<const uint8_t*>(data);
    value = pointer;
    if (owner != nullptr) {
        owner->nonceSize = pointer != nullptr ? bytes : 0u;
    }
    return *owner;
}

class connect {
public:
    struct settings {
        connect& owner;
        settings& set;

        explicit settings(connect& value) noexcept
            : owner(value), set(*this) {}
        settings(const settings& other) noexcept
            : owner(other.owner), set(*this) {}

        settings& ip(const char* text) noexcept {
            owner.setIp(text);
            return *this;
        }
        settings& port(uint16_t value) noexcept {
            owner.portValue_ = value;
            if (owner.addressValid_) {
                (void)owner.address_.SetPort(value);
            }
            return *this;
        }
        settings& protocol(ftl::net::protocol value) noexcept {
            owner.protocolValue_ = value;
            return *this;
        }
        settings& proto(ftl::net::protocol value) noexcept {
            return protocol(value);
        }
        settings& path(const char* text) noexcept {
            owner.setPath(text);
            return *this;
        }
        settings& timeout(uint32_t ms) noexcept {
            owner.timeoutMsValue_ = ms;
            return *this;
        }
        settings& session(uint64_t value) noexcept {
            owner.sessionIdValue_ = value;
            return *this;
        }
    };

    connect() noexcept : set{*this} {}

    connect(const connect& other) noexcept : set{*this} {
        copyFrom(other);
    }

    connect& operator=(const connect& other) noexcept {
        if (this != &other) {
            copyFrom(other);
        }
        return *this;
    }

    connect(connect&& other) noexcept : set{*this} {
        copyFrom(other);
        other.reset();
    }

    connect& operator=(connect&& other) noexcept {
        if (this != &other) {
            copyFrom(other);
            other.reset();
        }
        return *this;
    }

    bool valid() const noexcept {
        if (!isProtocolSupported(protocolValue_)) {
            return false;
        }
        if (protocolValue_ == protocol::ipc) {
            return (pathSet_ && pathText_[0] != '\0') ||
                   sessionIdValue_ != 0u;
        }
        return (ipSet_ && addressValid_) || sessionIdValue_ != 0u;
    }

    const Address& address() const noexcept { return address_; }
    const char* ipText() const noexcept { return ipText_; }
    uint16_t portValue() const noexcept { return portValue_; }
    protocol protoValue() const noexcept { return protocolValue_; }
    const char* pathText() const noexcept { return pathText_; }
    uint32_t timeoutMs() const noexcept { return timeoutMsValue_; }
    uint64_t sessionId() const noexcept { return sessionIdValue_; }

    settings set;

private:
    void reset() noexcept {
        ipText_[0] = '\0';
        pathText_[0] = '\0';
        address_ = Address{};
        portValue_ = 0u;
        protocolValue_ = protocol::tcp;
        timeoutMsValue_ = 1000u;
        sessionIdValue_ = 0u;
        addressValid_ = false;
        ipSet_ = false;
        pathSet_ = false;
    }

    void copyFrom(const connect& other) noexcept {
        for (usize i = 0; i < sizeof(ipText_); ++i) {
            ipText_[i] = other.ipText_[i];
        }
        for (usize i = 0; i < sizeof(pathText_); ++i) {
            pathText_[i] = other.pathText_[i];
        }
        address_ = other.address_;
        portValue_ = other.portValue_;
        protocolValue_ = other.protocolValue_;
        timeoutMsValue_ = other.timeoutMsValue_;
        sessionIdValue_ = other.sessionIdValue_;
        addressValid_ = other.addressValid_;
        ipSet_ = other.ipSet_;
        pathSet_ = other.pathSet_;
    }

    void setIp(const char* text) noexcept {
        if (text == nullptr) {
            ipText_[0] = '\0';
            address_ = Address{};
            addressValid_ = false;
            ipSet_ = false;
            return;
        }
        usize length = 0u;
        while (text[length] != '\0' && length + 1u < sizeof(ipText_)) {
            ipText_[length] = text[length];
            ++length;
        }
        if (text[length] != '\0') {
            ipText_[0] = '\0';
            address_ = Address{};
            addressValid_ = false;
            ipSet_ = false;
            return;
        }
        ipText_[length] = '\0';
        ipSet_ = true;
        Address parsed;
        bool ok = ParseIpv4(ipText_, &parsed, portValue_) ||
                  ParseIpv6(ipText_, &parsed, portValue_);
        if (!ok) {
            ok = ParseAddress(ipText_, &parsed, portValue_);
        }
        if (!ok && ipText_[0] == 'l' && ipText_[1] == 'o' &&
            ipText_[2] == 'c' && ipText_[3] == 'a' && ipText_[4] == 'l' &&
            ipText_[5] == 'h' && ipText_[6] == 'o' && ipText_[7] == 's' &&
            ipText_[8] == 't' && ipText_[9] == '\0') {
            parsed = Address::LoopbackIpv4(portValue_);
            ok = true;
        }
        if (ok) {
            if (portValue_ != 0u) {
                (void)parsed.SetPort(portValue_);
            }
            address_ = parsed;
            addressValid_ = address_.Valid();
        } else {
            address_ = Address{};
            addressValid_ = false;
        }
    }

    void setPath(const char* text) noexcept {
        if (text == nullptr) {
            pathText_[0] = '\0';
            pathSet_ = false;
            return;
        }
        usize length = 0u;
        while (text[length] != '\0' && length + 1u < sizeof(pathText_)) {
            pathText_[length] = text[length];
            ++length;
        }
        if (text[length] != '\0') {
            pathText_[0] = '\0';
            pathSet_ = false;
            return;
        }
        pathText_[length] = '\0';
        pathSet_ = true;
    }

    char ipText_[64]{};
    char pathText_[256]{};
    Address address_{};
    uint16_t portValue_ = 0u;
    protocol protocolValue_ = protocol::tcp;
    uint32_t timeoutMsValue_ = 1000u;
    uint64_t sessionIdValue_ = 0u;
    bool addressValid_ = false;
    bool ipSet_ = false;
    bool pathSet_ = false;
};

template <typename T>
struct packetCodec {
    static bool encode(PacketBuilder& out, const T& value) noexcept {
        if constexpr (IsIntegralV<T>) {
            if constexpr (IsSameV<T, bool>) {
                return out.u8(value ? 1u : 0u).ok();
            } else if constexpr (IsSignedV<T>) {
                if constexpr (sizeof(T) == 1) {
                    return out.u8(static_cast<Uint8>(value)).ok();
                } else if constexpr (sizeof(T) == 2) {
                    return out.i16(static_cast<Int16>(value)).ok();
                } else if constexpr (sizeof(T) == 4) {
                    return out.i32(static_cast<Int32>(value)).ok();
                } else if constexpr (sizeof(T) == 8) {
                    return out.i64(static_cast<Int64>(value)).ok();
                }
            } else {
                if constexpr (sizeof(T) == 1) {
                    return out.u8(static_cast<Uint8>(value)).ok();
                } else if constexpr (sizeof(T) == 2) {
                    return out.u16(static_cast<Uint16>(value)).ok();
                } else if constexpr (sizeof(T) == 4) {
                    return out.u32(static_cast<Uint32>(value)).ok();
                } else if constexpr (sizeof(T) == 8) {
                    return out.u64(static_cast<Uint64>(value)).ok();
                }
            }
            return false;
        } else {
            static_assert(IsTriviallyCopyableV<T>,
                          "packetCodec<T> requires an integral type, a "
                          "trivially copyable type or a specialization");
            return out.bytes(&value, sizeof(T)).ok();
        }
    }

    static bool decode(ByteReader& in, T& value) noexcept {
        if constexpr (IsIntegralV<T>) {
            if constexpr (IsSameV<T, bool>) {
                Uint8 raw = 0u;
                if (!in.ReadU8(&raw)) {
                    return false;
                }
                value = raw != 0u;
                return true;
            } else if constexpr (IsSignedV<T>) {
                if constexpr (sizeof(T) == 1) {
                    Uint8 raw = 0u;
                    if (!in.ReadU8(&raw)) {
                        return false;
                    }
                    value = static_cast<T>(static_cast<Int8>(raw));
                    return true;
                } else if constexpr (sizeof(T) == 2) {
                    Int16 raw = 0;
                    if (!in.ReadI16(&raw)) {
                        return false;
                    }
                    value = static_cast<T>(raw);
                    return true;
                } else if constexpr (sizeof(T) == 4) {
                    Int32 raw = 0;
                    if (!in.ReadI32(&raw)) {
                        return false;
                    }
                    value = static_cast<T>(raw);
                    return true;
                } else if constexpr (sizeof(T) == 8) {
                    Int64 raw = 0;
                    if (!in.ReadI64(&raw)) {
                        return false;
                    }
                    value = static_cast<T>(raw);
                    return true;
                }
            } else {
                if constexpr (sizeof(T) == 1) {
                    Uint8 raw = 0u;
                    if (!in.ReadU8(&raw)) {
                        return false;
                    }
                    value = static_cast<T>(raw);
                    return true;
                } else if constexpr (sizeof(T) == 2) {
                    Uint16 raw = 0u;
                    if (!in.ReadU16(&raw)) {
                        return false;
                    }
                    value = static_cast<T>(raw);
                    return true;
                } else if constexpr (sizeof(T) == 4) {
                    Uint32 raw = 0u;
                    if (!in.ReadU32(&raw)) {
                        return false;
                    }
                    value = static_cast<T>(raw);
                    return true;
                } else if constexpr (sizeof(T) == 8) {
                    Uint64 raw = 0u;
                    if (!in.ReadU64(&raw)) {
                        return false;
                    }
                    value = static_cast<T>(raw);
                    return true;
                }
            }
            return false;
        } else {
            static_assert(IsTriviallyCopyableV<T>,
                          "packetCodec<T> requires an integral type, a "
                          "trivially copyable type or a specialization");
            if (in.Remaining() < sizeof(T)) {
                return false;
            }
            return in.ReadBytes(&value, sizeof(T));
        }
    }
};

template <>
struct packetCodec<ftl::string> {
    static bool encode(PacketBuilder& out, const ftl::string& value) noexcept {
        if (value.size() > static_cast<usize>(0xFFFFFFFFu)) {
            return false;
        }
        out.add(static_cast<uint32_t>(value.size()));
        if (value.size() != 0u) {
            out.bytes(value.data(), value.size());
        }
        return out.ok();
    }

    static bool decode(ByteReader& in, ftl::string& value) noexcept {
        uint32_t length = 0u;
        if (!in.ReadU32(&length)) {
            return false;
        }
        if (static_cast<usize>(length) > in.Remaining()) {
            return false;
        }
        if (length == 0u) {
            value.clear();
            return true;
        }
        ByteSpan span;
        if (!in.ReadSpan(static_cast<usize>(length), &span)) {
            return false;
        }
        ftl::string fresh(reinterpret_cast<const char*>(span.Data),
                          span.Length);
        if (fresh.size() != span.Length) {
            return false;
        }
        value.swap(fresh);
        return true;
    }
};

template <typename T>
class packet {
public:
    T value{};
    uint16_t type = 0u;
    uint8_t flags = 0u;
    cryptoConfig crypto{};

    packet() noexcept = default;
    explicit packet(const T& initial) noexcept : value(initial) {}

    packet& operator=(const T& initial) noexcept {
        value = initial;
        lastStatus_ = status::ok;
        return *this;
    }

    T& get() noexcept { return value; }
    const T& get() const noexcept { return value; }

    status lastStatus() const noexcept { return lastStatus_; }

    void clear() noexcept {
        value = T{};
        type = 0u;
        flags = 0u;
        crypto.clear();
        lastStatus_ = status::ok;
    }

    void setLastStatus(status valueStatus) const noexcept {
        lastStatus_ = valueStatus;
    }

private:
    mutable status lastStatus_ = status::ok;
};

struct serverStats {
    uint64_t packetsSent = 0;
    uint64_t packetsReceived = 0;
    uint64_t bytesSent = 0;
    uint64_t bytesReceived = 0;
    uint64_t peers = 0;
    uint64_t errors = 0;
};

namespace facadeDetail {

inline void copyBytes(void* destination, const void* source,
                      usize count) noexcept {
    if (count != 0u && destination != nullptr && source != nullptr) {
        ftl::mem::Copy(destination, source, count);
    }
}

inline usize digestSize(cryptoAlgorithm algorithm) noexcept {
    switch (algorithm) {
        case cryptoAlgorithm::sha256: return 32u;
        case cryptoAlgorithm::sha512: return 64u;
        case cryptoAlgorithm::blake3: return 32u;
        default: return 0u;
    }
}

inline bool computeHash(cryptoAlgorithm algorithm, uint8_t algorithmByte,
                        const void* data, usize size,
                        uint8_t* out) noexcept {
    switch (algorithm) {
        case cryptoAlgorithm::sha256: {
            ftl::crypto::Sha256 hash;
            return hash.Update(&algorithmByte, 1u) &&
                   hash.Update(data, size) && hash.Final(out);
        }
        case cryptoAlgorithm::sha512: {
            ftl::crypto::Sha512 hash;
            return hash.Update(&algorithmByte, 1u) &&
                   hash.Update(data, size) && hash.Final(out);
        }
        case cryptoAlgorithm::blake3: {
            ftl::crypto::Blake3 hash;
            return hash.Update(&algorithmByte, 1u) &&
                   hash.Update(data, size) && hash.Final(out, 32u);
        }
        default:
            return false;
    }
}

inline status encodeEnvelope(ByteSpan plain, const cryptoConfig& config,
                             Buffer& out) noexcept {
    out.Clear();
    const uint8_t algorithmByte =
        static_cast<uint8_t>(config.algorithm);
    if (!out.Append(&algorithmByte, 1u)) {
        return status::outOfMemory;
    }
    if (config.algorithm == cryptoAlgorithm::none) {
        return out.Append(plain) ? status::ok : status::outOfMemory;
    }
    const usize hashSize = digestSize(config.algorithm);
    if (hashSize != 0u) {
        if (!out.Append(plain)) {
            return status::outOfMemory;
        }
        uint8_t digest[64];
        if (!computeHash(config.algorithm, algorithmByte, plain.Data,
                         plain.Length, digest)) {
            return status::cryptoError;
        }
        return out.Append(digest, hashSize) ? status::ok
                                            : status::outOfMemory;
    }
    if (config.algorithm != cryptoAlgorithm::aes256Gcm &&
        config.algorithm != cryptoAlgorithm::chacha20Poly1305) {
        return status::notSupported;
    }
    if (config.key.value == nullptr || config.keySize != 32u) {
        return status::cryptoError;
    }
    uint8_t nonceBytes[12];
    if (config.nonce.value != nullptr) {
        if (config.nonceSize != 12u) {
            return status::cryptoError;
        }
        copyBytes(nonceBytes, config.nonce.value, 12u);
    } else {
        if (!ftl::crypto::SecureRandomFill(nonceBytes, 12u)) {
            return status::cryptoError;
        }
    }
    Buffer ciphertext(plain.Length == 0u ? 0u : plain.Length);
    if (plain.Length != 0u && !ciphertext.Resize(plain.Length)) {
        return status::outOfMemory;
    }
    uint8_t tag[16];
    bool sealed = false;
    if (config.algorithm == cryptoAlgorithm::aes256Gcm) {
        ftl::crypto::Aes256Gcm aead;
        if (!aead.Init(config.key.value, 32u)) {
            return status::cryptoError;
        }
        sealed = aead.Seal(nonceBytes, 12u, &algorithmByte, 1u, plain.Data,
                           plain.Length, ciphertext.Data(), tag);
        aead.Zeroize();
    } else {
        sealed = ftl::crypto::ChaCha20Poly1305Seal(
            config.key.value, 32u, nonceBytes, &algorithmByte, 1u,
            plain.Data, plain.Length, ciphertext.Data(), tag);
    }
    if (!sealed) {
        return status::cryptoError;
    }
    const uint8_t nonceLength = 12u;
    if (!out.Append(&nonceLength, 1u) ||
        !out.Append(nonceBytes, 12u) ||
        !out.Append(ciphertext.Data(), ciphertext.Size()) ||
        !out.Append(tag, 16u)) {
        return status::outOfMemory;
    }
    return status::ok;
}

inline status decodeEnvelope(ByteSpan payload, const cryptoConfig& config,
                             Buffer& out) noexcept {
    out.Clear();
    if (payload.Length < 1u || payload.Data == nullptr) {
        return status::protocolError;
    }
    const uint8_t algorithmByte = payload.Data[0];
    const ByteSpan body(payload.Data + 1u, payload.Length - 1u);
    if (algorithmByte == static_cast<uint8_t>(cryptoAlgorithm::none)) {
        if (config.algorithm != cryptoAlgorithm::none ||
            config.key.value != nullptr) {
            return status::cryptoError;
        }
        if (!out.Append(body)) {
            return status::outOfMemory;
        }
        return status::ok;
    }
    const cryptoAlgorithm algorithm =
        static_cast<cryptoAlgorithm>(algorithmByte);
    const usize hashSize = digestSize(algorithm);
    if (hashSize != 0u) {
        if (config.key.value != nullptr) {
            return status::cryptoError;
        }
        if (config.algorithm != cryptoAlgorithm::none &&
            config.algorithm != algorithm) {
            return status::cryptoError;
        }
        if (body.Length < hashSize) {
            return status::protocolError;
        }
        const usize plainLength = body.Length - hashSize;
        uint8_t digest[64];
        if (!computeHash(algorithm, algorithmByte, body.Data, plainLength,
                         digest)) {
            return status::cryptoError;
        }
        if (!ftl::crypto::ConstantTimeEqual(digest, body.Data + plainLength,
                                            hashSize)) {
            return status::cryptoError;
        }
        if (!out.Append(ByteSpan(body.Data, plainLength))) {
            return status::outOfMemory;
        }
        return status::ok;
    }
    if (algorithm != cryptoAlgorithm::aes256Gcm &&
        algorithm != cryptoAlgorithm::chacha20Poly1305) {
        return status::notSupported;
    }
    if (config.algorithm != cryptoAlgorithm::none &&
        config.algorithm != algorithm) {
        return status::cryptoError;
    }
    if (config.key.value == nullptr || config.keySize != 32u) {
        return status::cryptoError;
    }
    if (body.Length < 1u + 12u + 16u) {
        return status::protocolError;
    }
    const uint8_t nonceLength = body.Data[0];
    if (nonceLength != 12u) {
        return status::protocolError;
    }
    const ftl::u8* nonce = body.Data + 1u;
    const usize cipherOffset = 1u + 12u;
    if (body.Length < cipherOffset + 16u) {
        return status::protocolError;
    }
    const usize cipherLength = body.Length - cipherOffset - 16u;
    const ftl::u8* ciphertext = body.Data + cipherOffset;
    const ftl::u8* tag = body.Data + cipherOffset + cipherLength;
    if (cipherLength != 0u && !out.Resize(cipherLength)) {
        return status::outOfMemory;
    }
    bool opened = false;
    if (algorithm == cryptoAlgorithm::aes256Gcm) {
        ftl::crypto::Aes256Gcm aead;
        if (!aead.Init(config.key.value, 32u)) {
            return status::cryptoError;
        }
        opened = aead.Open(nonce, 12u, &algorithmByte, 1u, ciphertext,
                           cipherLength, tag, out.Data());
        aead.Zeroize();
    } else {
        opened = ftl::crypto::ChaCha20Poly1305Open(
            config.key.value, 32u, nonce, &algorithmByte, 1u, ciphertext,
            cipherLength, tag, out.Data());
    }
    return opened ? status::ok : status::cryptoError;
}

struct incomingRaw {
    Buffer payload;
    uint16_t type = 0u;
    uint8_t flags = 0u;
};

struct receivedPacket {
    Buffer payload;
    uint16_t type = 0u;
    uint8_t flags = 0u;

    receivedPacket() noexcept = default;
    receivedPacket(receivedPacket&& other) noexcept
        : payload(ftl::Move(other.payload)),
          type(other.type),
          flags(other.flags) {
        other.type = 0u;
        other.flags = 0u;
    }
    receivedPacket& operator=(receivedPacket&& other) noexcept {
        if (this != &other) {
            payload = ftl::Move(other.payload);
            type = other.type;
            flags = other.flags;
            other.type = 0u;
            other.flags = 0u;
        }
        return *this;
    }
    receivedPacket(const receivedPacket&) = delete;
    receivedPacket& operator=(const receivedPacket&) = delete;
};

enum class peerKind : uint8_t {
    tcp,
    ipc,
    udpClient,
    udpServer
};

struct peer {
    peerKind kind;
    Socket socket;
    int ipcFd = -1;
    Address remote{};
    connect descriptor{};
    uint64_t sessionId = 0u;
    FrameDecoder decoder;
    ftl::vector<receivedPacket> received;
    usize receiveHead = 0u;
    bool closed = false;
    bool resourcesClosed = false;
    ftl::mt::Mutex writeMutex;
    ftl::Atomic<u32> refs{0u};
    ftl::Atomic<u32> closing{0u};

    explicit peer(peerKind kindValue, u32 maxPayload) noexcept
        : kind(kindValue), socket(), decoder(maxPayload) {}

    bool hasSocket() const noexcept {
        if (kind == peerKind::ipc) {
            return ipcFd >= 0;
        }
        if (kind == peerKind::udpServer) {
            return false;
        }
        return socket.IsOpen();
    }

    NativeSocket nativeHandle() const noexcept {
        if (kind == peerKind::ipc) {
            return static_cast<NativeSocket>(ipcFd);
        }
        return socket.Native();
    }

    void closeResources() noexcept {
        if (resourcesClosed) {
            return;
        }
        resourcesClosed = true;
        if (kind == peerKind::ipc && ipcFd >= 0) {
#if FTL_NET_FACADE_POSIX_IPC
            (void)::close(ipcFd);
#endif
            ipcFd = -1;
        } else if (kind != peerKind::udpServer) {
            (void)socket.Close();
        }
    }

    bool hasReceived() const noexcept {
        return receiveHead < received.size();
    }

    void clearReceived() noexcept {
        received.clear();
        receiveHead = 0u;
    }

    bool popReceived(incomingRaw& out) noexcept {
        if (!hasReceived()) {
            return false;
        }
        receivedPacket& front = received[receiveHead];
        out.payload = ftl::Move(front.payload);
        out.type = front.type;
        out.flags = front.flags;
        ++receiveHead;
        if (receiveHead == received.size()) {
            received.clear();
            receiveHead = 0u;
        }
        return true;
    }
};

inline usize textCopy(char* destination, usize capacity,
                      const char* source) noexcept {
    if (destination == nullptr || capacity == 0u) {
        return 0u;
    }
    if (source == nullptr) {
        destination[0] = '\0';
        return 0u;
    }
    usize length = 0u;
    while (source[length] != '\0' && length + 1u < capacity) {
        destination[length] = source[length];
        ++length;
    }
    destination[length] = '\0';
    return length;
}

class serverImpl {
public:
    serverImpl() noexcept
        : mutex_(), lifecycleMutex_(), bindAddress_(), port_(0u),
          protocol_(protocol::tcp), workers_(1u), backlog_(128),
          timeoutMs_(1000u), maxPacket_(detail::kDefaultMaxPayload),
          reusePort_(true), tcpNoDelay_(true), ipSet_(false),
          addressValid_(false), running_(false),
          stopRequested_(false), boundPort_(0u), listener_(),
          udpSocket_(), udpReceiveBuffer_(65536u), ipcListenerFd_(-1),
          threads_(nullptr),
          workerCount_(0u), nextSession_(1u), stats_() {
        ipText_[0] = '\0';
        pathText_[0] = '\0';
        boundPath_[0] = '\0';
    }

    ~serverImpl() noexcept { (void)stop(); }

    serverImpl(const serverImpl&) = delete;
    serverImpl& operator=(const serverImpl&) = delete;

    void setIp(const char* text) noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        if (text == nullptr) {
            ipText_[0] = '\0';
            bindAddress_ = Address{};
            addressValid_ = false;
            ipSet_ = false;
            return;
        }
        const usize length = textCopy(ipText_, sizeof(ipText_), text);
        if (ftl::cstr::Len(text) >= sizeof(ipText_)) {
            ipText_[0] = '\0';
            bindAddress_ = Address{};
            addressValid_ = false;
            ipSet_ = false;
            return;
        }
        (void)length;
        ipSet_ = true;
        Address parsed;
        bool ok = ParseIpv4(ipText_, &parsed, port_) ||
                  ParseIpv6(ipText_, &parsed, port_);
        if (!ok) {
            ok = ParseAddress(ipText_, &parsed, port_);
        }
        if (!ok && ipText_[0] == 'l' && ipText_[1] == 'o' &&
            ipText_[2] == 'c' && ipText_[3] == 'a' && ipText_[4] == 'l' &&
            ipText_[5] == 'h' && ipText_[6] == 'o' && ipText_[7] == 's' &&
            ipText_[8] == 't' && ipText_[9] == '\0') {
            parsed = Address::LoopbackIpv4(port_);
            ok = true;
        }
        if (ok) {
            if (port_ != 0u) {
                (void)parsed.SetPort(port_);
            }
            bindAddress_ = parsed;
            addressValid_ = bindAddress_.Valid();
        } else {
            bindAddress_ = Address{};
            addressValid_ = false;
        }
    }

    void setPort(uint16_t value) noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        port_ = value;
        if (addressValid_) {
            (void)bindAddress_.SetPort(value);
        }
    }

    void setProtocol(protocol value) noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        protocol_ = value;
    }

    void setPath(const char* value) noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        if (value == nullptr) {
            pathText_[0] = '\0';
            return;
        }
        const usize length = ftl::cstr::Len(value);
        if (length >= sizeof(pathText_)) {
            pathText_[0] = '\0';
            return;
        }
        textCopy(pathText_, sizeof(pathText_), value);
    }

    void setWorkers(uint32_t value) noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        workers_ = value > 256u ? 256u : value;
    }

    void setBacklog(int value) noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        backlog_ = value;
    }

    void setTimeout(uint32_t value) noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        timeoutMs_ = value;
    }

    void setMaxPacket(uint32_t value) noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        maxPacket_ = value;
    }

    void setReusePort(bool value) noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        reusePort_ = value;
    }

    void setTcpNoDelay(bool value) noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        tcpNoDelay_ = value;
    }

    status start() noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> lifecycle(lifecycleMutex_);
        u32 workerCount = 1u;
        {
            ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
            if (running_) {
                return status::alreadyRunning;
            }
            if (protocol_ == protocol::invalid) {
                return status::invalidArgument;
            }
            if (!isProtocolSupported(protocol_)) {
                return status::notSupported;
            }
            if (workers_ > 256u || backlog_ <= 0 || maxPacket_ == 0u ||
                maxPacket_ > static_cast<u32>(0x7FFFFFFFu)) {
                return status::invalidArgument;
            }
            if (protocol_ == protocol::ipc) {
#if FTL_NET_FACADE_POSIX_IPC
                if (pathText_[0] == '\0') {
                    return status::invalidArgument;
                }
#else
                return status::notSupported;
#endif
            } else if (ipSet_ && !addressValid_) {
                return status::invalidArgument;
            }
            workerCount = resolveWorkers();
        }
        if (!openListener()) {
            return status::ioError;
        }
        if (!spawnWorkers(workerCount)) {
            closeAllLocked();
            return status::outOfMemory;
        }
        {
            ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
            running_ = true;
            stopRequested_ = false;
            stats_ = serverStats{};
        }
        return status::ok;
    }

    status stop() noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> lifecycle(lifecycleMutex_);
        bool hadState = false;
        {
            ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
            hadState = running_ || threads_ != nullptr ||
                       !peers.empty() || listener_.IsOpen() ||
                       udpSocket_.IsOpen() || ipcListenerFd_ >= 0;
            stopRequested_ = true;
        }
        joinWorkers();
        closeAllLocked();
        {
            ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
            stopRequested_ = false;
            running_ = false;
            (void)hadState;
        }
        return status::ok;
    }

    bool update() noexcept {
        bool isRunningValue = false;
        {
            ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
            isRunningValue = running_;
        }
        if (!isRunningValue) {
            (void)pumpStep(0u);
        }
        return isRunning();
    }

    bool isRunning() const noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        return running_;
    }

    uint16_t boundPort() const noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        return boundPort_;
    }

    uint32_t activeWorkers() const noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        return workerCount_;
    }

    uint32_t peerCount() const noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        uint32_t count = 0u;
        for (usize i = 0u; i < peers.size(); ++i) {
            if (!peers[i]->closed) {
                ++count;
            }
        }
        return count;
    }

    bool getPeer(uint32_t index, connect* out) const noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        uint32_t current = 0u;
        for (usize i = 0u; i < peers.size(); ++i) {
            if (peers[i]->closed) {
                continue;
            }
            if (current == index) {
                if (out != nullptr) {
                    *out = peers[i]->descriptor;
                }
                return true;
            }
            ++current;
        }
        return false;
    }

    serverStats stats() const noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        serverStats copy = stats_;
        copy.peers = 0u;
        for (usize i = 0u; i < peers.size(); ++i) {
            if (!peers[i]->closed) {
                ++copy.peers;
            }
        }
        return copy;
    }

    status protocolStatus() const noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        if (protocol_ == protocol::invalid) {
            return status::invalidArgument;
        }
        if (!isProtocolSupported(protocol_)) {
            return status::notSupported;
        }
        return status::ok;
    }

    status open(const connect& target) noexcept {
        if (target.protoValue() == protocol::invalid) {
            return status::invalidArgument;
        }
        if (!isProtocolSupported(target.protoValue())) {
            return status::notSupported;
        }
        const bool streamProtocol = target.protoValue() == protocol::tcp ||
                                    target.protoValue() == protocol::ipc;
        u32 timeoutSnapshot = 0u;
        bool noDelaySnapshot = true;
        {
            ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
            if (protocol_ == protocol::invalid) {
                return status::invalidArgument;
            }
            if (!isProtocolSupported(protocol_)) {
                return status::notSupported;
            }
            peer* existing = findPeer(target);
            if (existing != nullptr && !existing->closed) {
                return status::ok;
            }
            if (!streamProtocol) {
                return createOutgoingPeer(target) != nullptr
                           ? status::ok
                           : status::notConnected;
            }
            timeoutSnapshot = timeoutMs_;
            noDelaySnapshot = tcpNoDelay_;
        }
        Socket socket;
        int ipcFd = -1;
        if (!openOutgoingTransport(target, timeoutSnapshot, noDelaySnapshot,
                                   socket, ipcFd)) {
            return status::notConnected;
        }
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        if (protocol_ == protocol::invalid) {
            closeTransport(socket, ipcFd);
            return status::invalidArgument;
        }
        if (!isProtocolSupported(protocol_)) {
            closeTransport(socket, ipcFd);
            return status::notSupported;
        }
        peer* existing = findPeer(target);
        if (existing != nullptr && !existing->closed) {
            closeTransport(socket, ipcFd);
            return status::ok;
        }
        const peerKind kind = target.protoValue() == protocol::tcp
                                  ? peerKind::tcp
                                  : peerKind::ipc;
        peer* object = createPeer(kind);
        if (object == nullptr) {
            closeTransport(socket, ipcFd);
            return status::outOfMemory;
        }
        if (kind == peerKind::tcp) {
            object->socket = ftl::Move(socket);
            object->remote = target.address();
        } else {
            object->ipcFd = ipcFd;
        }
        object->descriptor = target;
        assignSession(object);
        return status::ok;
    }

    static void closeTransport(Socket& socket, int ipcFd) noexcept {
        if (ipcFd >= 0) {
#if FTL_NET_FACADE_POSIX_IPC
            (void)::close(ipcFd);
#endif
        } else {
            (void)socket.Close();
        }
    }

    status close(const connect& target) noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        peer* existing = findPeer(target);
        if (existing == nullptr) {
            return status::notFound;
        }
        requestPeerCloseLocked(existing);
        sweepDeadPeersLocked();
        return status::ok;
    }

    status sendEncoded(const connect& target, uint16_t type, uint8_t flags,
                       ByteSpan envelope) noexcept {
        if (target.protoValue() == protocol::invalid) {
            return status::invalidArgument;
        }
        if (!isProtocolSupported(target.protoValue())) {
            return status::notSupported;
        }
        if (!target.valid()) {
            return status::invalidArgument;
        }
        u32 maxPacketSnapshot = 0u;
        u32 timeoutSnapshot = 0u;
        bool noDelaySnapshot = true;
        {
            ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
            if (protocol_ == protocol::invalid) {
                return status::invalidArgument;
            }
            if (!isProtocolSupported(protocol_)) {
                return status::notSupported;
            }
            maxPacketSnapshot = maxPacket_;
            timeoutSnapshot = timeoutMs_;
            noDelaySnapshot = tcpNoDelay_;
            if (envelope.Length > static_cast<usize>(maxPacketSnapshot)) {
                return status::messageTooLarge;
            }
        }
        const usize total = detail::kFrameHeaderSize + envelope.Length;
        Buffer frame(total);
        if (!frame.Resize(total)) {
            return status::outOfMemory;
        }
        usize written = 0u;
        const NetError encoded = EncodeFrame(
            type, flags, envelope,
            MutableByteSpan(frame.Data(), frame.Capacity()), &written,
            maxPacketSnapshot);
        if (encoded != NetError::None) {
            return encoded == NetError::MessageTooLarge
                       ? status::messageTooLarge
                       : status::protocolError;
        }
        peer* destination = nullptr;
        const bool streamProtocol = target.protoValue() == protocol::tcp ||
                                    target.protoValue() == protocol::ipc;
        if (!streamProtocol) {
            ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
            destination = findPeer(target);
            if (destination == nullptr || destination->closed) {
                destination = createOutgoingPeer(target);
                if (destination == nullptr) {
                    ++stats_.errors;
                    return status::notConnected;
                }
            }
            (void)destination->refs.fetch_add(1u,
                                              ftl::MemoryOrder::AcqRel);
        } else {
            {
                ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
                destination = findPeer(target);
                if (destination != nullptr) {
                    (void)destination->refs.fetch_add(
                        1u, ftl::MemoryOrder::AcqRel);
                }
            }
            if (destination == nullptr) {
                Socket socket;
                int ipcFd = -1;
                if (!openOutgoingTransport(target, timeoutSnapshot,
                                           noDelaySnapshot, socket, ipcFd)) {
                    ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
                    ++stats_.errors;
                    return status::notConnected;
                }
                ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
                destination = findPeer(target);
                if (destination != nullptr) {
                    (void)destination->refs.fetch_add(
                        1u, ftl::MemoryOrder::AcqRel);
                    if (ipcFd >= 0) {
#if FTL_NET_FACADE_POSIX_IPC
                        (void)::close(ipcFd);
#endif
                    } else {
                        (void)socket.Close();
                    }
                } else {
                    const peerKind kind =
                        target.protoValue() == protocol::tcp
                            ? peerKind::tcp
                            : peerKind::ipc;
                    destination = createPeer(kind);
                    if (destination == nullptr) {
                        ++stats_.errors;
                        if (ipcFd >= 0) {
#if FTL_NET_FACADE_POSIX_IPC
                            (void)::close(ipcFd);
#endif
                        } else {
                            (void)socket.Close();
                        }
                        return status::outOfMemory;
                    }
                    if (kind == peerKind::tcp) {
                        destination->socket = ftl::Move(socket);
                        destination->remote = target.address();
                    } else {
                        destination->ipcFd = ipcFd;
                    }
                    destination->descriptor = target;
                    assignSession(destination);
                    (void)destination->refs.fetch_add(
                        1u, ftl::MemoryOrder::AcqRel);
                }
            }
        }
        const status result =
            sendPeerRaw(destination, frame.Data(), written, timeoutSnapshot);
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        if (result != status::ok) {
            ++stats_.errors;
            requestPeerCloseLocked(destination);
        } else {
            ++stats_.packetsSent;
            stats_.bytesSent += written;
        }
        releasePeerRefLocked(destination);
        sweepDeadPeersLocked();
        return result;
    }

    status waitRaw(const connect* target, incomingRaw& out, connect* from,
                   uint32_t timeoutMs, bool any) noexcept {
        const uint64_t startNs = ftl::time::MonotonicNowNs();
        const uint64_t timeoutNs =
            static_cast<uint64_t>(timeoutMs) * 1000000ULL;
        const uint64_t deadlineNs = startNs + timeoutNs;
        for (;;) {
            {
                ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
                peer* source = findReceivedPeerLocked(any ? nullptr : target);
                if (source != nullptr && source->popReceived(out)) {
                    if (from != nullptr) {
                        *from = source->descriptor;
                    }
                    ++stats_.packetsReceived;
                    stats_.bytesReceived += out.payload.Size();
                    sweepDeadPeersLocked();
                    return status::ok;
                }
            }
            const uint64_t nowNs = ftl::time::MonotonicNowNs();
            if (timeoutMs == 0u || nowNs >= deadlineNs) {
                return status::timeout;
            }
            bool hasWorkers = false;
            {
                ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
                hasWorkers = workerCount_ != 0u;
            }
            if (hasWorkers) {
                const uint64_t remainingNs = deadlineNs - nowNs;
                const uint64_t sleepNs =
                    remainingNs < 1000000ULL ? remainingNs : 1000000ULL;
                ftl::mt::ThisThread::sleep_for(sleepNs);
            } else {
                const uint64_t remainingMs =
                    (deadlineNs - nowNs + 999999ULL) / 1000000ULL;
                const uint32_t slice =
                    remainingMs > 10ULL ? 10u
                                        : static_cast<uint32_t>(remainingMs);
                (void)pumpStep(slice);
            }
        }
    }

    bool checkRaw(const connect* target, incomingRaw& out, connect* from,
                  bool any) noexcept {
        bool hasWorkers = false;
        {
            ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
            hasWorkers = workerCount_ != 0u;
        }
        if (!hasWorkers) {
            (void)pumpStep(0u);
        }
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        peer* source = findReceivedPeerLocked(any ? nullptr : target);
        if (source == nullptr || !source->popReceived(out)) {
            return false;
        }
        if (from != nullptr) {
            *from = source->descriptor;
        }
        ++stats_.packetsReceived;
        stats_.bytesReceived += out.payload.Size();
        sweepDeadPeersLocked();
        return true;
    }

private:
    u32 resolveWorkers() const noexcept {
        if (workers_ == 0u) {
            return 1u;
        }
        return workers_ > 256u ? 256u : workers_;
    }

    static i32 clampTimeoutMs(u32 timeoutMs) noexcept {
        if (timeoutMs == 0u) {
            return 1000;
        }
        if (timeoutMs > 60000u) {
            return 60000;
        }
        return static_cast<i32>(timeoutMs);
    }

    i32 ioTimeoutMs() const noexcept { return clampTimeoutMs(timeoutMs_); }

#if FTL_NET_FACADE_POSIX_IPC
    static bool ipcPathLive(const char* path) noexcept {
        if (path == nullptr || path[0] == '\0') {
            return false;
        }
        const int probe = ::socket(AF_UNIX, SOCK_STREAM, 0);
        if (probe < 0) {
            return false;
        }
        const int flags = ::fcntl(probe, F_GETFL, 0);
        if (flags >= 0) {
            (void)::fcntl(probe, F_SETFL, flags | O_NONBLOCK);
        }
        sockaddr_un address{};
        address.sun_family = AF_UNIX;
        const usize length = ftl::cstr::Len(path);
        if (length + 1u > sizeof(address.sun_path)) {
            (void)::close(probe);
            return false;
        }
        copyBytes(address.sun_path, path, length + 1u);
        const int result = ::connect(
            probe, reinterpret_cast<const sockaddr*>(&address),
            sizeof(address));
        bool live = result == 0;
        if (!live && (ftl::sys::Errno() == ftl::sys::EAGAIN ||
                      ftl::sys::Errno() == ftl::sys::EINPROGRESS)) {
            live = true;
        }
        (void)::close(probe);
        return live;
    }
#endif

    bool openListener() noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        const Address bindAddress =
            addressValid_ ? bindAddress_
                          : Address::AnyIpv4(port_);
        if (!bindAddress.Valid()) {
            return false;
        }
        if (protocol_ == protocol::tcp) {
            Socket listener;
            SocketResult result =
                listener.Open(bindAddress.Family(), SOCK_STREAM, 0);
            if (!result.Ok()) {
                return false;
            }
            (void)listener.SetReuseAddress(true);
#if defined(SO_REUSEPORT)
            if (reusePort_) {
                const int one = 1;
                (void)::setsockopt(
                    listener.Native(), SOL_SOCKET, SO_REUSEPORT,
                    reinterpret_cast<const char*>(&one),
                    static_cast<SocketLength>(sizeof(one)));
            }
#endif
            result = listener.Bind(bindAddress);
            if (!result.Ok()) {
                return false;
            }
            result = listener.Listen(backlog_);
            if (!result.Ok()) {
                return false;
            }
            result = listener.SetNonBlocking(true);
            if (!result.Ok()) {
                return false;
            }
            Address local;
            if (listener.GetLocalAddress(&local).Ok()) {
                boundPort_ = local.Port();
            } else {
                boundPort_ = bindAddress.Port();
            }
            listener_ = ftl::Move(listener);
            return true;
        }
        if (protocol_ == protocol::udp) {
            Socket udp;
            SocketResult result =
                udp.Open(bindAddress.Family(), SOCK_DGRAM, 0);
            if (!result.Ok()) {
                return false;
            }
            (void)udp.SetReuseAddress(true);
#if defined(SO_REUSEPORT)
            if (reusePort_) {
                const int one = 1;
                (void)::setsockopt(
                    udp.Native(), SOL_SOCKET, SO_REUSEPORT,
                    reinterpret_cast<const char*>(&one),
                    static_cast<SocketLength>(sizeof(one)));
            }
#endif
            result = udp.Bind(bindAddress);
            if (!result.Ok()) {
                return false;
            }
            result = udp.SetNonBlocking(true);
            if (!result.Ok()) {
                return false;
            }
            Address local;
            if (udp.GetLocalAddress(&local).Ok()) {
                boundPort_ = local.Port();
            } else {
                boundPort_ = bindAddress.Port();
            }
            {
                ftl::mt::LockGuard<ftl::mt::Mutex> udpGuard(udpIoMutex_);
                udpSocket_ = ftl::Move(udp);
            }
            return true;
        }
        if (protocol_ == protocol::ipc) {
#if FTL_NET_FACADE_POSIX_IPC
            if (pathText_[0] == '\0') {
                return false;
            }
            const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
            if (fd < 0) {
                return false;
            }
            sockaddr_un address{};
            address.sun_family = AF_UNIX;
            const usize pathLength = ftl::cstr::Len(pathText_);
            if (pathLength + 1u > sizeof(address.sun_path)) {
                (void)::close(fd);
                return false;
            }
            copyBytes(address.sun_path, pathText_, pathLength + 1u);
            int bindResult =
                ::bind(fd, reinterpret_cast<sockaddr*>(&address),
                       sizeof(address));
            if (bindResult != 0 && ftl::sys::Errno() == ftl::sys::EADDRINUSE) {
                if (ipcPathLive(pathText_)) {
                    (void)::close(fd);
                    return false;
                }
                (void)::unlink(pathText_);
                bindResult = ::bind(fd, reinterpret_cast<sockaddr*>(&address),
                                    sizeof(address));
            }
            if (bindResult != 0) {
                (void)::close(fd);
                return false;
            }
            if (::listen(fd, backlog_) != 0) {
                (void)::close(fd);
                (void)::unlink(pathText_);
                return false;
            }
            const int flags = ::fcntl(fd, F_GETFL, 0);
            if (flags >= 0) {
                (void)::fcntl(fd, F_SETFL, flags | O_NONBLOCK);
            }
            ipcListenerFd_ = fd;
            textCopy(boundPath_, sizeof(boundPath_), pathText_);
            boundPort_ = 0u;
            return true;
#else
            return false;
#endif
        }
        return false;
    }

    bool spawnWorkers(u32 count) noexcept {
        if (count == 0u) {
            return false;
        }
        ftl::mt::Thread* threads = static_cast<ftl::mt::Thread*>(
            ftl::mt::alloc(static_cast<usize>(count) * sizeof(ftl::mt::Thread),
                           alignof(ftl::mt::Thread)));
        if (threads == nullptr) {
            return false;
        }
        for (u32 i = 0u; i < count; ++i) {
            ::new (ftl::Place, static_cast<void*>(threads + i))
                ftl::mt::Thread();
        }
        u32 started = 0u;
        for (u32 i = 0u; i < count; ++i) {
            threads[i] = ftl::mt::Thread([this]() noexcept {
                this->ioLoop();
            });
            if (!threads[i].joinable()) {
                break;
            }
            ++started;
        }
        if (started != count) {
            {
                ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
                stopRequested_ = true;
            }
            for (u32 i = 0u; i < started; ++i) {
                threads[i].join();
            }
            for (u32 i = 0u; i < count; ++i) {
                threads[i].~Thread();
            }
            ftl::mt::dealloc(threads);
            {
                ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
                stopRequested_ = false;
            }
            return false;
        }
        {
            ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
            threads_ = threads;
            workerCount_ = count;
            workerTotal_ = count;
        }
        return true;
    }

    void joinWorkers() noexcept {
        ftl::mt::Thread* threads = nullptr;
        u32 count = 0u;
        {
            ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
            threads = threads_;
            count = workerTotal_;
            threads_ = nullptr;
            workerCount_ = 0u;
            workerTotal_ = 0u;
        }
        if (threads != nullptr) {
            for (u32 i = 0u; i < count; ++i) {
                threads[i].join();
            }
            for (u32 i = 0u; i < count; ++i) {
                threads[i].~Thread();
            }
            ftl::mt::dealloc(threads);
        }
    }

    void closeAllLocked() noexcept {
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        if (listener_.IsOpen()) {
            (void)listener_.Close();
        }
#if FTL_NET_FACADE_POSIX_IPC
        if (ipcListenerFd_ >= 0) {
            (void)::close(ipcListenerFd_);
            ipcListenerFd_ = -1;
            if (boundPath_[0] != '\0') {
                (void)::unlink(boundPath_);
                boundPath_[0] = '\0';
            }
        }
#endif
        for (usize i = 0u; i < peers.size(); ++i) {
            requestPeerCloseLocked(peers[i]);
            peers[i]->clearReceived();
        }
        {
            ftl::mt::LockGuard<ftl::mt::Mutex> udpGuard(udpIoMutex_);
            if (udpSocket_.IsOpen()) {
                (void)udpSocket_.Close();
            }
        }
        sweepDeadPeersLocked();
        boundPort_ = 0u;
    }

    peer* findPeer(const connect& target) noexcept {
        const bool idMatch = target.sessionId() != 0u;
        for (usize i = 0u; i < peers.size(); ++i) {
            peer* candidate = peers[i];
            if (candidate->closed) {
                continue;
            }
            if (idMatch) {
                if (candidate->sessionId == target.sessionId()) {
                    return candidate;
                }
                continue;
            }
            if (descriptorMatches(candidate->descriptor, target)) {
                return candidate;
            }
        }
        return nullptr;
    }

    peer* findReceivedPeerLocked(const connect* target) noexcept {
        for (usize i = 0u; i < peers.size(); ++i) {
            peer* candidate = peers[i];
            if (!candidate->hasReceived()) {
                continue;
            }
            if (target == nullptr) {
                return candidate;
            }
            if (target->sessionId() != 0u) {
                if (candidate->sessionId == target->sessionId()) {
                    return candidate;
                }
                continue;
            }
            if (descriptorMatches(candidate->descriptor, *target)) {
                return candidate;
            }
        }
        return nullptr;
    }

    static bool descriptorMatches(const connect& left,
                                  const connect& right) noexcept {
        if (left.protoValue() != right.protoValue()) {
            return false;
        }
        if (right.protoValue() == protocol::ipc) {
            const char* leftPath = left.pathText();
            const char* rightPath = right.pathText();
            if (leftPath == nullptr || rightPath == nullptr) {
                return false;
            }
            usize index = 0u;
            while (leftPath[index] != '\0' && rightPath[index] != '\0') {
                if (leftPath[index] != rightPath[index]) {
                    return false;
                }
                ++index;
            }
            return leftPath[index] == rightPath[index];
        }
        return left.address() == right.address();
    }

    peer* createPeer(peerKind kind) noexcept {
        void* raw = ftl::mt::alloc(sizeof(peer), alignof(peer));
        if (raw == nullptr) {
            ++stats_.errors;
            return nullptr;
        }
        peer* object = ::new (ftl::Place, raw) peer(kind, maxPacket_);
        if (!peers.push_back(object)) {
            object->~peer();
            ftl::mt::dealloc(raw);
            ++stats_.errors;
            return nullptr;
        }
        return object;
    }

    void assignSession(peer* object) noexcept {
        object->sessionId = nextSession_++;
        object->descriptor.set.session(object->sessionId);
    }

    void fillDescriptorFromAddress(connect& descriptor, const Address& address,
                                   protocol proto) noexcept {
        descriptor.set.protocol(proto);
        char text[64];
        text[0] = '\0';
        if (address.FormatIp(text, sizeof(text))) {
            (void)descriptor.set.ip(text);
        }
        (void)descriptor.set.port(address.Port());
    }

    peer* createOutgoingPeer(const connect& target) noexcept {
        if (!target.valid()) {
            return nullptr;
        }
        if (target.protoValue() == protocol::udp) {
            bool serverUdpOpen = false;
            {
                ftl::mt::LockGuard<ftl::mt::Mutex> udpGuard(udpIoMutex_);
                serverUdpOpen = udpSocket_.IsOpen();
            }
            if (running_ && protocol_ == protocol::udp && serverUdpOpen) {
                peer* object = createPeer(peerKind::udpServer);
                if (object == nullptr) {
                    return nullptr;
                }
                object->remote = target.address();
                object->descriptor = target;
                assignSession(object);
                return object;
            }
            Socket socket;
            if (!socket.OpenIpv4(SOCK_DGRAM, 0).Ok()) {
                return nullptr;
            }
            (void)socket.SetNonBlocking(true);
            peer* object = createPeer(peerKind::udpClient);
            if (object == nullptr) {
                (void)socket.Close();
                return nullptr;
            }
            object->socket = ftl::Move(socket);
            object->remote = target.address();
            object->descriptor = target;
            assignSession(object);
            return object;
        }
        Socket socket;
        int ipcFd = -1;
        if (!openOutgoingTransport(target, timeoutMs_, tcpNoDelay_, socket,
                                   ipcFd)) {
            return nullptr;
        }
        const peerKind kind =
            target.protoValue() == protocol::tcp ? peerKind::tcp
                                                 : peerKind::ipc;
        peer* object = createPeer(kind);
        if (object == nullptr) {
            if (ipcFd >= 0) {
#if FTL_NET_FACADE_POSIX_IPC
                (void)::close(ipcFd);
#endif
            } else {
                (void)socket.Close();
            }
            return nullptr;
        }
        if (kind == peerKind::tcp) {
            object->socket = ftl::Move(socket);
            object->remote = target.address();
        } else {
            object->ipcFd = ipcFd;
        }
        object->descriptor = target;
        assignSession(object);
        return object;
    }

    bool openOutgoingTransport(const connect& target, u32 timeoutMs,
                               bool noDelay, Socket& socket,
                               int& ipcFd) noexcept {
        ipcFd = -1;
        if (target.protoValue() == protocol::tcp) {
            if (!socket.OpenIpv4(SOCK_STREAM, 0).Ok()) {
                return false;
            }
            if (!connectTcpWithTimeout(socket, target.address(), timeoutMs)) {
                (void)socket.Close();
                return false;
            }
            (void)socket.SetNoDelay(noDelay);
            (void)socket.SetNonBlocking(true);
            return true;
        }
#if FTL_NET_FACADE_POSIX_IPC
        if (target.protoValue() == protocol::ipc) {
            const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
            if (fd < 0) {
                return false;
            }
            sockaddr_un address{};
            address.sun_family = AF_UNIX;
            const usize pathLength = ftl::cstr::Len(target.pathText());
            if (pathLength + 1u > sizeof(address.sun_path)) {
                (void)::close(fd);
                return false;
            }
            copyBytes(address.sun_path, target.pathText(), pathLength + 1u);
            const int oldFlags = ::fcntl(fd, F_GETFL, 0);
            if (oldFlags >= 0) {
                (void)::fcntl(fd, F_SETFL, oldFlags | O_NONBLOCK);
            }
            int connectResult = -1;
            do {
                connectResult = ::connect(
                    fd, reinterpret_cast<const sockaddr*>(&address),
                    sizeof(address));
            } while (connectResult != 0 &&
                     ftl::sys::Errno() == ftl::sys::EINTR);
            if (connectResult != 0) {
                const int connectError = ftl::sys::Errno();
                if (connectError != ftl::sys::EINPROGRESS &&
                    connectError != ftl::sys::EAGAIN) {
                    (void)::close(fd);
                    return false;
                }
                PollFd entry{};
                entry.Handle = static_cast<NativeSocket>(fd);
                entry.Events = PollEvent::Writable;
                entry.Revents = PollEvent::None;
                const SocketResult polled =
                    Poll(&entry, 1u, clampTimeoutMs(timeoutMs), nullptr);
                if (!polled.Ok() ||
                    (!HasEvent(entry.Revents, PollEvent::Writable) &&
                     !HasEvent(entry.Revents, PollEvent::Error))) {
                    (void)::close(fd);
                    return false;
                }
                int socketError = 0;
                SocketLength errorSize =
                    static_cast<SocketLength>(sizeof(socketError));
                if (::getsockopt(fd, SOL_SOCKET, SO_ERROR, &socketError,
                                 &errorSize) != 0 ||
                    socketError != 0) {
                    (void)::close(fd);
                    return false;
                }
            }
            ipcFd = fd;
            return true;
        }
#else
        (void)timeoutMs;
        (void)noDelay;
        (void)ipcFd;
#endif
        return false;
    }

    static bool isCancelled(const ftl::Atomic<u32>* cancel) noexcept {
        return cancel != nullptr &&
               cancel->load(ftl::MemoryOrder::Acquire) != 0u;
    }

    status sendPeerRaw(peer* destination, const void* data, usize size,
                       u32 timeoutMs) noexcept {
        if (destination == nullptr || isCancelled(&destination->closing)) {
            return status::closed;
        }
        destination->writeMutex.lock();
        status result = status::closed;
        if (!isCancelled(&destination->closing)) {
            if (destination->kind == peerKind::tcp) {
                result = sendStream(destination->socket, data, size,
                                    timeoutMs, &destination->closing);
            } else if (destination->kind == peerKind::udpClient) {
                result = sendDatagramWithTimeout(
                    destination->socket, destination->remote, data, size,
                    timeoutMs, &destination->closing);
            } else if (destination->kind == peerKind::udpServer) {
                ftl::mt::LockGuard<ftl::mt::Mutex> udpGuard(udpIoMutex_);
                result = udpSocket_.IsOpen()
                             ? sendDatagramWithTimeout(
                                   udpSocket_, destination->remote, data,
                                   size, timeoutMs, &destination->closing)
                             : status::closed;
            }
#if FTL_NET_FACADE_POSIX_IPC
            else if (destination->kind == peerKind::ipc) {
                result = sendIpc(destination->ipcFd, data, size, timeoutMs,
                                 &destination->closing);
            }
#endif
            else {
                result = status::ioError;
            }
        }
        destination->writeMutex.unlock();
        return result;
    }

    bool connectTcpWithTimeout(Socket& socket, const Address& address,
                               u32 timeoutMs) noexcept {
        if (!socket.SetNonBlocking(true).Ok()) {
            return false;
        }
        const SocketResult result = socket.Connect(address);
        if (result.Ok()) {
            return true;
        }
        if (result.Error != SocketError::InProgress &&
            result.Error != SocketError::WouldBlock) {
            return false;
        }
        PollFd entry{};
        entry.Handle = socket.Native();
        entry.Events = PollEvent::Writable;
        entry.Revents = PollEvent::None;
        const SocketResult polled =
            Poll(&entry, 1u, clampTimeoutMs(timeoutMs), nullptr);
        if (!polled.Ok()) {
            return false;
        }
        if (!HasEvent(entry.Revents, PollEvent::Writable) &&
            !HasEvent(entry.Revents, PollEvent::Error)) {
            return false;
        }
        return socket.GetSocketError() == SocketError::None;
    }

    status sendDatagramWithTimeout(Socket& socket, const Address& remote,
                                   const void* data, usize size,
                                   u32 timeoutMs,
                                   const ftl::Atomic<u32>* cancel) noexcept {
        const uint64_t startNs = ftl::time::MonotonicNowNs();
        const uint64_t timeoutNs =
            static_cast<uint64_t>(static_cast<u32>(clampTimeoutMs(timeoutMs))) *
            1000000ULL;
        const uint64_t deadlineNs = startNs + timeoutNs;
        for (;;) {
            if (isCancelled(cancel)) {
                return status::closed;
            }
            const SocketIoResult result =
                socket.SendTo(data, size, remote, 0);
            if (result.Error == SocketError::None &&
                result.Bytes == size) {
                return status::ok;
            }
            if (result.Error != SocketError::WouldBlock) {
                return status::ioError;
            }
            const uint64_t nowNs = ftl::time::MonotonicNowNs();
            if (nowNs >= deadlineNs) {
                return status::timeout;
            }
            const uint64_t remainingNs = deadlineNs - nowNs;
            const u64 remainingMs =
                (remainingNs + 999999ULL) / 1000000ULL;
            const u64 sliceMs = remainingMs > 20ULL ? 20ULL : remainingMs;
            PollFd entry{};
            entry.Handle = socket.Native();
            entry.Events = PollEvent::Writable;
            entry.Revents = PollEvent::None;
            const SocketResult polled = Poll(
                &entry, 1u,
                static_cast<i32>(sliceMs == 0ULL ? 1u : sliceMs), nullptr);
            if (!polled.Ok() && polled.Error != SocketError::Timeout) {
                return status::ioError;
            }
        }
    }

    status sendStream(Socket& socket, const void* data, usize size,
                      u32 timeoutMs,
                      const ftl::Atomic<u32>* cancel) noexcept {
        const uint64_t startNs = ftl::time::MonotonicNowNs();
        const uint64_t timeoutNs =
            static_cast<uint64_t>(static_cast<u32>(clampTimeoutMs(timeoutMs))) *
            1000000ULL;
        const uint64_t deadlineNs = startNs + timeoutNs;
        const ftl::u8* bytes = static_cast<const ftl::u8*>(data);
        usize offset = 0u;
        while (offset < size) {
            if (isCancelled(cancel)) {
                return status::closed;
            }
            const SocketIoResult result =
                socket.Send(bytes + offset, size - offset, 0);
            if (result.Error == SocketError::None && result.Bytes != 0u) {
                offset += result.Bytes;
                continue;
            }
            if (result.Error == SocketError::WouldBlock) {
                const uint64_t nowNs = ftl::time::MonotonicNowNs();
                if (nowNs >= deadlineNs) {
                    return status::timeout;
                }
                const uint64_t remainingNs = deadlineNs - nowNs;
                const u64 remainingMs =
                    (remainingNs + 999999ULL) / 1000000ULL;
                const u64 sliceMs = remainingMs > 20ULL ? 20ULL : remainingMs;
                PollFd entry{};
                entry.Handle = socket.Native();
                entry.Events = PollEvent::Writable;
                entry.Revents = PollEvent::None;
                const SocketResult polled = Poll(
                    &entry, 1u,
                    static_cast<i32>(sliceMs == 0ULL ? 1u : sliceMs), nullptr);
                if (!polled.Ok() && polled.Error != SocketError::Timeout) {
                    return status::ioError;
                }
                continue;
            }
            return status::ioError;
        }
        return status::ok;
    }

#if FTL_NET_FACADE_POSIX_IPC
    status sendIpc(int fd, const void* data, usize size, u32 timeoutMs,
                   const ftl::Atomic<u32>* cancel) noexcept {
#if defined(MSG_NOSIGNAL)
        constexpr int kNoSignal = MSG_NOSIGNAL;
#else
        constexpr int kNoSignal = 0;
#endif
        const uint64_t startNs = ftl::time::MonotonicNowNs();
        const uint64_t timeoutNs =
            static_cast<uint64_t>(static_cast<u32>(clampTimeoutMs(timeoutMs))) *
            1000000ULL;
        const uint64_t deadlineNs = startNs + timeoutNs;
        const ftl::u8* bytes = static_cast<const ftl::u8*>(data);
        usize offset = 0u;
        while (offset < size) {
            if (isCancelled(cancel)) {
                return status::closed;
            }
            const long sent = ::send(fd, bytes + offset, size - offset,
                                     kNoSignal);
            if (sent > 0) {
                offset += static_cast<usize>(sent);
                continue;
            }
            if (sent < 0 && ftl::sys::Errno() == ftl::sys::EINTR) {
                continue;
            }
            if (sent < 0 && (ftl::sys::Errno() == ftl::sys::EAGAIN ||
                             ftl::sys::Errno() == ftl::sys::EWOULDBLOCK)) {
                const uint64_t nowNs = ftl::time::MonotonicNowNs();
                if (nowNs >= deadlineNs) {
                    return status::timeout;
                }
                const uint64_t remainingNs = deadlineNs - nowNs;
                const u64 remainingMs =
                    (remainingNs + 999999ULL) / 1000000ULL;
                const u64 sliceMs = remainingMs > 20ULL ? 20ULL : remainingMs;
                PollFd entry{};
                entry.Handle = static_cast<NativeSocket>(fd);
                entry.Events = PollEvent::Writable;
                entry.Revents = PollEvent::None;
                const SocketResult polled = Poll(
                    &entry, 1u,
                    static_cast<i32>(sliceMs == 0ULL ? 1u : sliceMs), nullptr);
                if (!polled.Ok() && polled.Error != SocketError::Timeout) {
                    return status::ioError;
                }
                continue;
            }
            return status::ioError;
        }
        return status::ok;
    }
#endif

    enum class pollKind : uint8_t {
        tcpListener,
        ipcListener,
        udpServer,
        peer
    };

    struct pollMap {
        pollKind kind;
        peer* object;
    };

    struct pollSnapshot {
        static constexpr usize kInlineCount = 64u;
        PollFd inlineFds[kInlineCount];
        pollMap inlineMaps[kInlineCount];
        ftl::vector<PollFd> extraFds;
        ftl::vector<pollMap> extraMaps;
        usize count = 0u;
        bool overflow = false;

        void clear() noexcept {
            count = 0u;
            overflow = false;
            extraFds.clear();
            extraMaps.clear();
        }

        bool add(const PollFd& fd, const pollMap& map) noexcept {
            if (!overflow && count < kInlineCount) {
                inlineFds[count] = fd;
                inlineMaps[count] = map;
                ++count;
                return true;
            }
            if (!overflow) {
                if (!extraFds.reserve(kInlineCount * 2u) ||
                    !extraMaps.reserve(kInlineCount * 2u)) {
                    return false;
                }
                for (usize i = 0u; i < kInlineCount; ++i) {
                    if (!extraFds.push_back(inlineFds[i]) ||
                        !extraMaps.push_back(inlineMaps[i])) {
                        extraFds.clear();
                        extraMaps.clear();
                        return false;
                    }
                }
                overflow = true;
            }
            if (!extraFds.push_back(fd)) {
                return false;
            }
            if (!extraMaps.push_back(map)) {
                extraFds.pop_back();
                return false;
            }
            ++count;
            return true;
        }

        PollFd* fds() noexcept {
            return overflow ? extraFds.data() : inlineFds;
        }
        pollMap* maps() noexcept {
            return overflow ? extraMaps.data() : inlineMaps;
        }
        const pollMap* maps() const noexcept {
            return overflow ? extraMaps.data() : inlineMaps;
        }
    };
    void ioLoop() noexcept {
        while (true) {
            bool stopNow = false;
            {
                ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
                stopNow = stopRequested_;
            }
            if (stopNow) {
                break;
            }
            (void)pumpStep(20u);
        }
    }

    usize buildPollList(pollSnapshot& snapshot) noexcept {
        snapshot.clear();
        PollFd listenerEntry{};
        if (listener_.IsOpen()) {
            listenerEntry.Handle = listener_.Native();
            listenerEntry.Events =
                PollEvent::Readable | PollEvent::Error | PollEvent::HangUp;
            (void)snapshot.add(listenerEntry,
                               pollMap{pollKind::tcpListener, nullptr});
        }
#if FTL_NET_FACADE_POSIX_IPC
        if (ipcListenerFd_ >= 0) {
            PollFd ipcEntry{};
            ipcEntry.Handle = static_cast<NativeSocket>(ipcListenerFd_);
            ipcEntry.Events =
                PollEvent::Readable | PollEvent::Error | PollEvent::HangUp;
            (void)snapshot.add(ipcEntry,
                               pollMap{pollKind::ipcListener, nullptr});
        }
#endif
        if (udpSocket_.IsOpen()) {
            PollFd udpEntry{};
            udpEntry.Handle = udpSocket_.Native();
            udpEntry.Events =
                PollEvent::Readable | PollEvent::Error | PollEvent::HangUp;
            (void)snapshot.add(udpEntry,
                               pollMap{pollKind::udpServer, nullptr});
        }
        for (usize i = 0u; i < peers.size(); ++i) {
            peer* candidate = peers[i];
            if (candidate->closed || !candidate->hasSocket()) {
                continue;
            }
            PollFd entry{};
            entry.Handle = candidate->nativeHandle();
            entry.Events =
                PollEvent::Readable | PollEvent::Error | PollEvent::HangUp;
            if (snapshot.add(entry, pollMap{pollKind::peer, candidate})) {
                (void)candidate->refs.fetch_add(1u,
                                                ftl::MemoryOrder::AcqRel);
            }
        }
        return snapshot.count;
    }
    void requestPeerCloseLocked(peer* candidate) noexcept {
        if (candidate == nullptr) {
            return;
        }
        if (!candidate->closed) {
            candidate->closed = true;
            candidate->closing.store(1u, ftl::MemoryOrder::Release);
        }
        if (candidate->refs.load(ftl::MemoryOrder::Acquire) == 0u) {
            candidate->closeResources();
        }
    }

    void releasePeerRefLocked(peer* candidate) noexcept {
        if (candidate == nullptr) {
            return;
        }
        const u32 previous =
            candidate->refs.fetch_sub(1u, ftl::MemoryOrder::AcqRel);
        if (previous == 1u && candidate->closed) {
            candidate->closeResources();
        }
    }

    void sweepDeadPeersLocked() noexcept {
        usize index = 0u;
        while (index < peers.size()) {
            peer* candidate = peers[index];
            if (candidate->closed && !candidate->hasReceived() &&
                candidate->refs.load(ftl::MemoryOrder::Acquire) == 0u) {
                candidate->closeResources();
                peers[index] = peers.back();
                peers.pop_back();
                candidate->~peer();
                ftl::mt::dealloc(static_cast<void*>(candidate));
                continue;
            }
            ++index;
        }
    }

    void releasePollRefsLocked(const pollMap* maps, usize count) noexcept {
        for (usize i = 0u; i < count; ++i) {
            releasePeerRefLocked(maps[i].object);
        }
        sweepDeadPeersLocked();
    }

    bool pumpStep(uint32_t timeoutMs) noexcept {
        pollSnapshot snapshot;
        {
            ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
            if (stopRequested_ && !running_) {
                return false;
            }
            (void)buildPollList(snapshot);
        }
        const usize fdCount = snapshot.count;
        PollFd* fds = snapshot.fds();
        const pollMap* maps = snapshot.maps();
        if (fdCount == 0u) {
            if (timeoutMs != 0u) {
                const uint32_t delay = timeoutMs > 10u ? 10u : timeoutMs;
                ftl::mt::ThisThread::sleep_for(
                    static_cast<uint64_t>(delay) * 1000000ULL);
            }
            return true;
        }
        i32 ready = 0;
        const SocketResult pollResult = Poll(
            fds, fdCount,
            static_cast<i32>(timeoutMs > 0x7FFFFFFFu
                                 ? 0x7FFFFFFFu
                                 : timeoutMs),
            &ready);
        if (!pollResult.Ok() || ready <= 0) {
            ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
            releasePollRefsLocked(maps, fdCount);
            return !pollResult.Ok()
                       ? pollResult.Error == SocketError::System
                       : true;
        }
        ftl::mt::LockGuard<ftl::mt::Mutex> guard(mutex_);
        for (usize i = 0u; i < fdCount; ++i) {
            const pollMap map = maps[i];
            peer* candidate = map.object;
            if (fds[i].Revents != PollEvent::None) {
                if (map.kind == pollKind::tcpListener) {
                    acceptTcpLocked();
                } else if (map.kind == pollKind::ipcListener) {
                    acceptIpcLocked();
                } else if (map.kind == pollKind::udpServer) {
                    receiveUdpServerLocked();
                } else if (candidate != nullptr && !candidate->closed) {
                    if ((fds[i].Revents &
                         (PollEvent::Error | PollEvent::HangUp)) !=
                            PollEvent::None &&
                        (fds[i].Revents & PollEvent::Readable) ==
                            PollEvent::None) {
                        requestPeerCloseLocked(candidate);
                    } else {
                        receivePeerLocked(candidate);
                    }
                }
            }
            releasePeerRefLocked(candidate);
        }
        sweepDeadPeersLocked();
        return true;
    }

    void acceptTcpLocked() noexcept {
        for (;;) {
            Address peerAddress;
            Socket accepted;
            const SocketResult result =
                listener_.Accept(&peerAddress, &accepted);
            if (!result.Ok()) {
                break;
            }
            (void)accepted.SetNoDelay(tcpNoDelay_);
            (void)accepted.SetNonBlocking(true);
            peer* object = createPeer(peerKind::tcp);
            if (object == nullptr) {
                (void)accepted.Close();
                break;
            }
            object->socket = ftl::Move(accepted);
            object->remote = peerAddress;
            fillDescriptorFromAddress(object->descriptor, peerAddress,
                                      protocol::tcp);
            assignSession(object);
        }
    }

    void acceptIpcLocked() noexcept {
#if FTL_NET_FACADE_POSIX_IPC
        if (ipcListenerFd_ < 0) {
            return;
        }
        for (;;) {
            const int fd = ::accept(ipcListenerFd_, nullptr, nullptr);
            if (fd < 0) {
                if (ftl::sys::Errno() == ftl::sys::EINTR) {
                    continue;
                }
                break;
            }
            const int flags = ::fcntl(fd, F_GETFL, 0);
            if (flags >= 0) {
                (void)::fcntl(fd, F_SETFL, flags | O_NONBLOCK);
            }
            peer* object = createPeer(peerKind::ipc);
            if (object == nullptr) {
                (void)::close(fd);
                break;
            }
            object->ipcFd = fd;
            object->descriptor.set.protocol(protocol::ipc);
            object->descriptor.set.path(pathText_);
            assignSession(object);
        }
#else
        (void)0;
#endif
    }

    void receiveUdpServerLocked() noexcept {
        if (!udpSocket_.IsOpen()) {
            return;
        }
        if (udpReceiveBuffer_.Capacity() < 65536u) {
            return;
        }
        for (;;) {
            Address sender;
            const SocketIoResult result = udpSocket_.RecvFrom(
                udpReceiveBuffer_.Data(), udpReceiveBuffer_.Capacity(),
                &sender, 0);
            if (result.Error == SocketError::WouldBlock) {
                break;
            }
            if (!result.Ok()) {
                ++stats_.errors;
                break;
            }
            if (result.Bytes == 0u) {
                continue;
            }
            peer* object = nullptr;
            for (usize i = 0u; i < peers.size(); ++i) {
                peer* candidate = peers[i];
                if (!candidate->closed &&
                    candidate->kind == peerKind::udpServer &&
                    candidate->remote == sender) {
                    object = candidate;
                    break;
                }
            }
            if (object == nullptr) {
                object = createPeer(peerKind::udpServer);
                if (object == nullptr) {
                    continue;
                }
                object->remote = sender;
                fillDescriptorFromAddress(object->descriptor, sender,
                                          protocol::udp);
                assignSession(object);
            }
            appendDecoded(object, udpReceiveBuffer_.Data(), result.Bytes);
        }
    }

    void receivePeerLocked(peer* object) noexcept {
        if (object->closed) {
            return;
        }
        ftl::u8 buffer[4096];
        if (object->kind == peerKind::tcp ||
            object->kind == peerKind::udpClient) {
            for (;;) {
                Address sender;
                SocketIoResult result;
                const bool udp = object->kind == peerKind::udpClient;
                if (udp && udpReceiveBuffer_.Capacity() < 65536u) {
                    requestPeerCloseLocked(object);
                    break;
                }
                if (udp) {
                    result = object->socket.RecvFrom(
                        udpReceiveBuffer_.Data(), udpReceiveBuffer_.Capacity(),
                        &sender, 0);
                } else {
                    result = object->socket.Recv(buffer, sizeof(buffer), 0);
                }
                if (result.Error == SocketError::WouldBlock) {
                    break;
                }
                if (!result.Ok() || result.Bytes == 0u) {
                    requestPeerCloseLocked(object);
                    break;
                }
                appendDecoded(object,
                              udp ? udpReceiveBuffer_.Data() : buffer,
                              result.Bytes);
                if (object->closed) {
                    break;
                }
                if (object->kind == peerKind::udpClient) {
                    break;
                }
            }
            return;
        }
#if FTL_NET_FACADE_POSIX_IPC
        if (object->kind == peerKind::ipc && object->ipcFd >= 0) {
            for (;;) {
                const long received =
                    ::recv(object->ipcFd, buffer, sizeof(buffer), 0);
                if (received > 0) {
                    appendDecoded(object, buffer,
                                  static_cast<usize>(received));
                    if (object->closed) {
                        break;
                    }
                    continue;
                }
                if (received < 0 && ftl::sys::Errno() == ftl::sys::EINTR) {
                    continue;
                }
                if (received < 0 &&
                    (ftl::sys::Errno() == ftl::sys::EAGAIN || ftl::sys::Errno() == ftl::sys::EWOULDBLOCK)) {
                    break;
                }
                requestPeerCloseLocked(object);
                break;
            }
        }
#else
        (void)buffer;
#endif
    }

    void appendDecoded(peer* object, const void* data, usize size) noexcept {
        if (object == nullptr || object->closed || size == 0u) {
            return;
        }
        const ftl::u8* bytes = static_cast<const ftl::u8*>(data);
        usize offset = 0u;
        const usize maxFrame =
            detail::kFrameHeaderSize +
            static_cast<usize>(object->decoder.MaxPayload());
        while (offset < size && !object->closed) {
            const usize buffered = object->decoder.Buffered();
            if (buffered >= maxFrame) {
                ++stats_.errors;
                requestPeerCloseLocked(object);
                return;
            }
            const usize space = maxFrame - buffered;
            const usize step =
                (size - offset) < space ? (size - offset) : space;
            const NetError appended =
                object->decoder.Append(bytes + offset, step);
            if (appended != NetError::None) {
                ++stats_.errors;
                requestPeerCloseLocked(object);
                return;
            }
            offset += step;
            for (;;) {
                FrameView view{};
                NetError frameError = NetError::None;
                if (!object->decoder.NextFrame(&view, &frameError)) {
                    if (frameError != NetError::NeedMoreData &&
                        frameError != NetError::None) {
                        ++stats_.errors;
                        requestPeerCloseLocked(object);
                    }
                    break;
                }
                receivedPacket packet;
                if (view.Payload.Length != 0u) {
                    if (!packet.payload.Append(view.Payload)) {
                        ++stats_.errors;
                        continue;
                    }
                }
                packet.type = view.Type;
                packet.flags = view.Flags;
                if (!object->received.push_back(ftl::Move(packet))) {
                    ++stats_.errors;
                    requestPeerCloseLocked(object);
                    break;
                }
            }
        }
    }

    mutable ftl::mt::Mutex mutex_;
    mutable ftl::mt::Mutex lifecycleMutex_;
    mutable ftl::mt::Mutex udpIoMutex_;
    char ipText_[64];
    char pathText_[256];
    char boundPath_[256];
    Address bindAddress_;
    uint16_t port_;
    protocol protocol_;
    uint32_t workers_;
    int backlog_;
    uint32_t timeoutMs_;
    u32 maxPacket_;
    bool reusePort_;
    bool tcpNoDelay_;
    bool ipSet_;
    bool addressValid_;
    bool running_;
    bool stopRequested_;
    uint16_t boundPort_;
    Socket listener_;
    Socket udpSocket_;
    Buffer udpReceiveBuffer_;
    int ipcListenerFd_;
    ftl::mt::Thread* threads_;
    u32 workerCount_;
    u32 workerTotal_ = 0u;
    uint64_t nextSession_;
    serverStats stats_;
    ftl::vector<peer*> peers;
};

} // namespace facadeDetail

class server {
public:
    struct settings {
        server& owner;
        settings& set;

        explicit settings(server& value) noexcept
            : owner(value), set(*this) {}
        settings(const settings& other) noexcept
            : owner(other.owner), set(*this) {}

        settings& ip(const char* text) noexcept {
            if (owner.impl_ != nullptr) {
                owner.impl_->setIp(text);
            }
            return *this;
        }
        settings& port(uint16_t value) noexcept {
            if (owner.impl_ != nullptr) {
                owner.impl_->setPort(value);
            }
            return *this;
        }
        settings& protocol(ftl::net::protocol value) noexcept {
            if (owner.impl_ != nullptr) {
                owner.impl_->setProtocol(value);
            }
            return *this;
        }
        settings& proto(ftl::net::protocol value) noexcept {
            return protocol(value);
        }
        settings& path(const char* text) noexcept {
            if (owner.impl_ != nullptr) {
                owner.impl_->setPath(text);
            }
            return *this;
        }
        settings& workers(uint32_t count) noexcept {
            if (owner.impl_ != nullptr) {
                owner.impl_->setWorkers(count);
            }
            return *this;
        }
        settings& backlog(int value) noexcept {
            if (owner.impl_ != nullptr) {
                owner.impl_->setBacklog(value);
            }
            return *this;
        }
        settings& timeout(uint32_t ms) noexcept {
            if (owner.impl_ != nullptr) {
                owner.impl_->setTimeout(ms);
            }
            return *this;
        }
        settings& maxPacket(uint32_t bytes) noexcept {
            if (owner.impl_ != nullptr) {
                owner.impl_->setMaxPacket(bytes);
            }
            return *this;
        }
        settings& reusePort(bool value) noexcept {
            if (owner.impl_ != nullptr) {
                owner.impl_->setReusePort(value);
            }
            return *this;
        }
        settings& tcpNoDelay(bool value) noexcept {
            if (owner.impl_ != nullptr) {
                owner.impl_->setTcpNoDelay(value);
            }
            return *this;
        }
    };

    server() noexcept : set{*this}, impl_(nullptr) {
        void* raw = ftl::mt::alloc(sizeof(facadeDetail::serverImpl),
                                   alignof(facadeDetail::serverImpl));
        if (raw != nullptr) {
            impl_ = ::new (ftl::Place, raw) facadeDetail::serverImpl();
        }
    }

    ~server() noexcept { destroyImpl(); }

    server(const server&) = delete;
    server& operator=(const server&) = delete;

    server(server&& other) noexcept : set{*this}, impl_(other.impl_) {
        other.impl_ = nullptr;
    }

    server& operator=(server&& other) noexcept {
        if (this != &other) {
            destroyImpl();
            impl_ = other.impl_;
            other.impl_ = nullptr;
        }
        return *this;
    }

    settings set;

    status start() noexcept {
        return impl_ != nullptr ? impl_->start() : status::outOfMemory;
    }
    status stop() noexcept {
        return impl_ != nullptr ? impl_->stop() : status::ok;
    }
    bool update() noexcept {
        return impl_ != nullptr && impl_->update();
    }
    bool isRunning() const noexcept {
        return impl_ != nullptr && impl_->isRunning();
    }
    uint16_t boundPort() const noexcept {
        return impl_ != nullptr ? impl_->boundPort() : 0u;
    }
    uint32_t activeWorkers() const noexcept {
        return impl_ != nullptr ? impl_->activeWorkers() : 0u;
    }
    uint32_t peerCount() const noexcept {
        return impl_ != nullptr ? impl_->peerCount() : 0u;
    }
    bool peer(uint32_t index, connect* out) const noexcept {
        return impl_ != nullptr && impl_->getPeer(index, out);
    }
    serverStats stats() const noexcept {
        return impl_ != nullptr ? impl_->stats() : serverStats{};
    }
    status open(const connect& target) noexcept {
        if (target.protoValue() == protocol::invalid) {
            return status::invalidArgument;
        }
        if (!isProtocolSupported(target.protoValue())) {
            return status::notSupported;
        }
        if (!target.valid()) {
            return status::invalidArgument;
        }
        if (impl_ == nullptr) {
            return status::outOfMemory;
        }
        const status serverProtocol = impl_->protocolStatus();
        if (serverProtocol != status::ok) {
            return serverProtocol;
        }
        return impl_->open(target);
    }
    status close(const connect& target) noexcept {
        return impl_ != nullptr ? impl_->close(target) : status::outOfMemory;
    }

    template <typename T>
    status send(const connect& target, const packet<T>& value) noexcept {
        if (impl_ == nullptr) {
            value.setLastStatus(status::outOfMemory);
            return status::outOfMemory;
        }
        if (target.protoValue() == protocol::invalid) {
            value.setLastStatus(status::invalidArgument);
            return status::invalidArgument;
        }
        if (!isProtocolSupported(target.protoValue())) {
            value.setLastStatus(status::notSupported);
            return status::notSupported;
        }
        const status serverProtocol = impl_->protocolStatus();
        if (serverProtocol != status::ok) {
            value.setLastStatus(serverProtocol);
            return serverProtocol;
        }
        if (!target.valid()) {
            value.setLastStatus(status::invalidArgument);
            return status::invalidArgument;
        }
        PacketBuilder builder;
        if (!packetCodec<T>::encode(builder, value.value) || !builder.ok()) {
            const NetError error = builder.error();
            const status result =
                error == NetError::OutOfMemory
                    ? status::outOfMemory
                    : (error == NetError::MessageTooLarge
                           ? status::messageTooLarge
                           : status::invalidArgument);
            value.setLastStatus(result);
            return result;
        }
        Buffer envelope;
        const status envelopeStatus = facadeDetail::encodeEnvelope(
            builder.data(), value.crypto, envelope);
        if (envelopeStatus != status::ok) {
            value.setLastStatus(envelopeStatus);
            return envelopeStatus;
        }
        const status result = impl_->sendEncoded(
            target, value.type, value.flags, envelope.View());
        value.setLastStatus(result);
        return result;
    }

    template <typename T>
    status wait(const connect& target, packet<T>& value,
                uint32_t timeoutMs = 1000u) noexcept {
        if (impl_ == nullptr) {
            value.setLastStatus(status::outOfMemory);
            return status::outOfMemory;
        }
        facadeDetail::incomingRaw raw;
        const status result =
            impl_->waitRaw(&target, raw, nullptr, timeoutMs, false);
        if (result != status::ok) {
            value.setLastStatus(result);
            return result;
        }
        const status decoded = decodeInto(raw, value);
        value.setLastStatus(decoded);
        return decoded;
    }

    template <typename T>
    bool check(const connect& target, packet<T>& value) noexcept {
        if (impl_ == nullptr) {
            value.setLastStatus(status::outOfMemory);
            return false;
        }
        facadeDetail::incomingRaw raw;
        if (!impl_->checkRaw(&target, raw, nullptr, false)) {
            value.setLastStatus(status::wouldBlock);
            return false;
        }
        const status decoded = decodeInto(raw, value);
        value.setLastStatus(decoded);
        return decoded == status::ok;
    }

    template <typename T>
    status wait(packet<T>& value, uint32_t timeoutMs = 1000u) noexcept {
        if (impl_ == nullptr) {
            value.setLastStatus(status::outOfMemory);
            return status::outOfMemory;
        }
        facadeDetail::incomingRaw raw;
        const status result =
            impl_->waitRaw(nullptr, raw, nullptr, timeoutMs, true);
        if (result != status::ok) {
            value.setLastStatus(result);
            return result;
        }
        const status decoded = decodeInto(raw, value);
        value.setLastStatus(decoded);
        return decoded;
    }

    template <typename T>
    bool check(packet<T>& value) noexcept {
        if (impl_ == nullptr) {
            value.setLastStatus(status::outOfMemory);
            return false;
        }
        facadeDetail::incomingRaw raw;
        if (!impl_->checkRaw(nullptr, raw, nullptr, true)) {
            value.setLastStatus(status::wouldBlock);
            return false;
        }
        const status decoded = decodeInto(raw, value);
        value.setLastStatus(decoded);
        return decoded == status::ok;
    }

    template <typename T>
    status wait(packet<T>& value, connect* from,
                uint32_t timeoutMs = 1000u) noexcept {
        if (impl_ == nullptr) {
            value.setLastStatus(status::outOfMemory);
            return status::outOfMemory;
        }
        facadeDetail::incomingRaw raw;
        connect sender;
        const status result = impl_->waitRaw(
            nullptr, raw, from != nullptr ? &sender : nullptr, timeoutMs,
            true);
        if (result != status::ok) {
            value.setLastStatus(result);
            return result;
        }
        if (from != nullptr) {
            *from = sender;
        }
        const status decoded = decodeInto(raw, value);
        value.setLastStatus(decoded);
        return decoded;
    }

    template <typename T>
    bool check(packet<T>& value, connect* from) noexcept {
        if (impl_ == nullptr) {
            value.setLastStatus(status::outOfMemory);
            return false;
        }
        facadeDetail::incomingRaw raw;
        connect sender;
        if (!impl_->checkRaw(nullptr, raw, from != nullptr ? &sender : nullptr,
                             true)) {
            value.setLastStatus(status::wouldBlock);
            return false;
        }
        if (from != nullptr) {
            *from = sender;
        }
        const status decoded = decodeInto(raw, value);
        value.setLastStatus(decoded);
        return decoded == status::ok;
    }

private:
    template <typename T>
    static status decodeInto(const facadeDetail::incomingRaw& raw,
                             packet<T>& value) noexcept {
        Buffer plain;
        const status envelopeStatus = facadeDetail::decodeEnvelope(
            raw.payload.View(), value.crypto, plain);
        if (envelopeStatus != status::ok) {
            return envelopeStatus;
        }
        ByteReader reader(plain.View(), Endian::Big);
        T decoded{};
        if (!packetCodec<T>::decode(reader, decoded)) {
            return status::protocolError;
        }
        if (reader.Remaining() != 0u) {
            return status::protocolError;
        }
        value.value = ftl::Move(decoded);
        value.type = raw.type;
        value.flags = raw.flags;
        return status::ok;
    }

    void destroyImpl() noexcept {
        if (impl_ == nullptr) {
            return;
        }
        impl_->~serverImpl();
        ftl::mt::dealloc(static_cast<void*>(impl_));
        impl_ = nullptr;
    }

    facadeDetail::serverImpl* impl_;
};

} // namespace ftl::net
