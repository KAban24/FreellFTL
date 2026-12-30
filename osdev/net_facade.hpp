#pragma once

// Freestanding typed packet facade over netServer/netBackendBinding.
// Endpoint-addressed framing with checksum validation; no std/CRT/POSIX.

#include "../types.hpp"
#include "backend.hpp"
#include "net.hpp"

namespace ftl::osdev {

class netFacade {
public:
    struct settings {
        netFacade& owner;

        settings& bind(const netBackendBinding& value) noexcept {
            owner.server.set.bind(value);
            return *this;
        }
        settings& port(uint16_t value) noexcept {
            owner.server.set.port(value);
            return *this;
        }
        settings& mtu(uint16_t value) noexcept {
            owner.server.set.mtu(value);
            return *this;
        }
        settings& maxFrame(uint16_t value) noexcept {
            owner.server.set.maxFrame(value);
            return *this;
        }
        settings& options(const netOptions& value) noexcept {
            owner.server.set.options(value);
            return *this;
        }
        settings& checksum(bool enabled) noexcept {
            owner.server.set.checksum(enabled);
            return *this;
        }
    };

    netServer server{};
    settings set{*this};

    netFacade() noexcept : server{}, set{*this} {}

    bool start() noexcept { return server.start(); }
    bool update() noexcept { return server.update(); }
    bool stop() noexcept { return server.stop(); }
    bool isActive() const noexcept { return server.running; }
    const netStats& stats() const noexcept { return server.stats; }
    netReceiveStatus lastReceiveStatus() const noexcept {
        return server.lastReceiveStatus;
    }

    bool sendPacket(const netEndpoint& target, uint16_t type,
                    const void* payload, usize len) noexcept {
        return server.sendPacket(target, type, 0u, payload, len);
    }

    bool sendPacket(const netEndpoint& target, uint16_t type, uint8_t flags,
                    const void* payload, usize len) noexcept {
        return server.sendPacket(target, type, flags, payload, len);
    }

    bool receivePacket(netEndpoint* from, uint16_t* type, void* out,
                       usize cap, usize* outLen,
                       uint32_t timeoutMs = 0u) noexcept {
        return receivePacket(from, type, nullptr, out, cap, outLen, timeoutMs);
    }

    bool receivePacket(netEndpoint* from, uint16_t* type, uint8_t* flags,
                       void* out, usize cap, usize* outLen,
                       uint32_t timeoutMs) noexcept {
        server.lastReceiveStatus = netReceiveStatus::empty;
        if (!server.running) {
            return false;
        }
        if (!server.hasPacket()) {
            if (timeoutMs == 0u) {
                if (!server.update()) {
                    return false;
                }
            } else {
                if (server.pump(timeoutMs) < 0) {
                    return false;
                }
                if (!server.hasPacket() && !server.update()) {
                    return false;
                }
            }
        }
        return server.receive(type, flags, out, cap, outLen, from);
    }

    bool checkPacket(netEndpoint* from, uint16_t* type, void* out, usize cap,
                     usize* outLen) noexcept {
        return checkPacket(from, type, nullptr, out, cap, outLen);
    }

    bool checkPacket(netEndpoint* from, uint16_t* type, uint8_t* flags,
                     void* out, usize cap, usize* outLen) noexcept {
        server.lastReceiveStatus = netReceiveStatus::empty;
        if (!server.running) {
            return false;
        }
        if (!server.hasPacket() && !server.update()) {
            return false;
        }
        if (!server.hasPacket()) {
            return false;
        }
        return server.receive(type, flags, out, cap, outLen, from);
    }

    bool checkPacket(const netEndpoint& target, uint16_t* type, void* out,
                     usize cap, usize* outLen) noexcept {
        return checkPacket(target, nullptr, type, nullptr, out, cap, outLen);
    }

    bool checkPacket(const netEndpoint& target, netEndpoint* from,
                     uint16_t* type, void* out, usize cap,
                     usize* outLen) noexcept {
        return checkPacket(target, from, type, nullptr, out, cap, outLen);
    }

    bool checkPacket(const netEndpoint& target, netEndpoint* from,
                     uint16_t* type, uint8_t* flags, void* out, usize cap,
                     usize* outLen) noexcept {
        server.lastReceiveStatus = netReceiveStatus::empty;
        if (!server.running) {
            return false;
        }
        if (!server.hasPacketFrom(target) && !server.update()) {
            return false;
        }
        if (!server.hasPacketFrom(target)) {
            return false;
        }
        return server.receiveFrom(target, type, flags, out, cap, outLen, from);
    }

    bool waitPacket(netEndpoint* from, uint16_t* type, void* out, usize cap,
                    usize* outLen, uint32_t timeoutMs = 1000u) noexcept {
        return waitPacket(from, type, nullptr, out, cap, outLen, timeoutMs);
    }

    bool waitPacket(netEndpoint* from, uint16_t* type, uint8_t* flags,
                    void* out, usize cap, usize* outLen,
                    uint32_t timeoutMs = 1000u) noexcept {
        server.lastReceiveStatus = netReceiveStatus::empty;
        if (!server.running) {
            return false;
        }
        if (!server.hasPacket()) {
            if (timeoutMs == 0u) {
                if (!server.update()) {
                    return false;
                }
            } else {
                if (server.pump(timeoutMs) < 0) {
                    return false;
                }
                if (!server.hasPacket() && !server.update()) {
                    return false;
                }
            }
        }
        if (!server.hasPacket()) {
            return false;
        }
        return server.receive(type, flags, out, cap, outLen, from);
    }

    bool waitPacket(const netEndpoint& target, uint16_t* type, void* out,
                    usize cap, usize* outLen,
                    uint32_t timeoutMs = 1000u) noexcept {
        return waitPacket(target, nullptr, type, nullptr, out, cap, outLen,
                          timeoutMs);
    }

    bool waitPacket(const netEndpoint& target, netEndpoint* from,
                    uint16_t* type, void* out, usize cap, usize* outLen,
                    uint32_t timeoutMs = 1000u) noexcept {
        return waitPacket(target, from, type, nullptr, out, cap, outLen,
                          timeoutMs);
    }

    bool waitPacket(const netEndpoint& target, netEndpoint* from,
                    uint16_t* type, uint8_t* flags, void* out, usize cap,
                    usize* outLen, uint32_t timeoutMs = 1000u) noexcept {
        server.lastReceiveStatus = netReceiveStatus::empty;
        if (!server.running) {
            return false;
        }
        if (!server.hasPacketFrom(target)) {
            if (timeoutMs == 0u) {
                if (!server.update()) {
                    return false;
                }
            } else {
                if (server.pump(timeoutMs) < 0) {
                    return false;
                }
                if (!server.hasPacketFrom(target) && !server.update()) {
                    return false;
                }
            }
        }
        if (!server.hasPacketFrom(target)) {
            return false;
        }
        return server.receiveFrom(target, type, flags, out, cap, outLen, from);
    }
};

} // namespace ftl::osdev
