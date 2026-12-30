#pragma once

// Highload OOP facade over the packet network and worker pool primitives.
// The same surface is reused by ftl::hf with low-latency defaults.

#include "core/net_facade.hpp"
#include "mt_facade.hpp"
#include "types.hpp"

namespace ftl::hl {

struct serverOptions {
    unsigned int workers : 9 = 0;
    unsigned int reusePort : 1 = 1;
    unsigned int tcpNoDelay : 1 = 1;
    unsigned int autoStart : 1 = 0;
    unsigned int multiWorker : 1 = 0;
    unsigned int reserved : 19 = 0;
};

struct poolOptions {
    unsigned int autoStart : 1 = 1;
    unsigned int drainOnStop : 1 = 1;
    unsigned int rejectWhenFull : 1 = 1;
    unsigned int batchSubmit : 1 = 1;
    unsigned int spin : 1 = 0;
    unsigned int reserved : 27 = 0;
};

namespace detail {

inline ftl::mt::poolOptions toMtOptions(const poolOptions& value) noexcept {
    ftl::mt::poolOptions result{};
    result.autoStart = value.autoStart;
    result.drainOnStop = value.drainOnStop;
    result.rejectWhenFull = value.rejectWhenFull;
    result.batchSubmit = value.batchSubmit;
    result.spin = value.spin;
    result.reserved = 0u;
    return result;
}

template <bool HighFrequency>
class serverBase {
public:
    struct settings {
        serverBase& owner;

        settings& ip(const char* text) noexcept {
            (void)owner.impl_.set.ip(text);
            return *this;
        }
        settings& port(uint16_t value) noexcept {
            (void)owner.impl_.set.port(value);
            return *this;
        }
        settings& protocol(ftl::net::protocol value) noexcept {
            (void)owner.impl_.set.protocol(value);
            return *this;
        }
        settings& proto(ftl::net::protocol value) noexcept {
            return protocol(value);
        }
        settings& path(const char* text) noexcept {
            (void)owner.impl_.set.path(text);
            return *this;
        }
        settings& workers(uint32_t value) noexcept {
            owner.options_.workers = value > 256u ? 256u : value;
            (void)owner.impl_.set.workers(
                owner.options_.workers == 0u ? 0u : owner.options_.workers);
            return *this;
        }
        settings& backlog(int value) noexcept {
            (void)owner.impl_.set.backlog(value);
            return *this;
        }
        settings& timeout(uint32_t value) noexcept {
            (void)owner.impl_.set.timeout(value);
            return *this;
        }
        settings& maxPacket(uint32_t value) noexcept {
            (void)owner.impl_.set.maxPacket(value);
            return *this;
        }
        settings& flags(serverOptions value) noexcept {
            owner.options_ = value;
            owner.options_.reserved = 0u;
            owner.applyOptions();
            return *this;
        }
        settings& reusePort(bool value) noexcept {
            owner.options_.reusePort = value ? 1u : 0u;
            owner.applyOptions();
            return *this;
        }
        settings& tcpNoDelay(bool value) noexcept {
            owner.options_.tcpNoDelay = value ? 1u : 0u;
            owner.applyOptions();
            return *this;
        }
        settings& autoStart(bool value) noexcept {
            owner.options_.autoStart = value ? 1u : 0u;
            return *this;
        }
        settings& multiWorker(bool value) noexcept {
            owner.options_.multiWorker = value ? 1u : 0u;
            owner.applyOptions();
            return *this;
        }
    };

    serverBase() noexcept : set{*this} {
        if constexpr (HighFrequency) {
            options_.workers = 1u;
            options_.reusePort = 0u;
            options_.tcpNoDelay = 1u;
            options_.autoStart = 0u;
            options_.multiWorker = 0u;
            (void)impl_.set.workers(1u);
            (void)impl_.set.backlog(256);
            (void)impl_.set.timeout(100u);
        } else {
            options_.workers = 0u;
            options_.reusePort = 1u;
            options_.tcpNoDelay = 1u;
            options_.autoStart = 0u;
            options_.multiWorker = 1u;
            (void)impl_.set.backlog(4096);
            (void)impl_.set.timeout(1000u);
        }
        applyOptions();
    }

    ~serverBase() noexcept { (void)impl_.stop(); }

    serverBase(const serverBase&) = delete;
    serverBase& operator=(const serverBase&) = delete;

    settings set;

    ftl::net::status start() noexcept {
        applyOptions();
        return impl_.start();
    }
    ftl::net::status stop() noexcept { return impl_.stop(); }
    bool update() noexcept { return impl_.update(); }
    bool isRunning() const noexcept { return impl_.isRunning(); }
    uint16_t boundPort() const noexcept { return impl_.boundPort(); }
    uint32_t peerCount() const noexcept {
        return static_cast<uint32_t>(impl_.peerCount());
    }
    bool peer(uint32_t index, ftl::net::connect* out) const noexcept {
        return impl_.peer(index, out);
    }
    ftl::net::serverStats stats() const noexcept { return impl_.stats(); }
    serverOptions options() const noexcept { return options_; }
    ftl::net::server& impl() noexcept { return impl_; }
    const ftl::net::server& impl() const noexcept { return impl_; }

    ftl::net::status open(const ftl::net::connect& target) noexcept {
        if (options_.autoStart && !impl_.isRunning()) {
            const ftl::net::status startStatus = start();
            if (startStatus != ftl::net::status::ok &&
                startStatus != ftl::net::status::alreadyRunning) {
                return startStatus;
            }
        }
        return impl_.open(target);
    }

    ftl::net::status close(const ftl::net::connect& target) noexcept {
        return impl_.close(target);
    }

    template <typename T>
    ftl::net::status send(const ftl::net::connect& target,
                          const ftl::net::packet<T>& packet) noexcept {
        if (options_.autoStart) {
            const ftl::net::status startStatus = ensureStarted();
            if (startStatus != ftl::net::status::ok &&
                startStatus != ftl::net::status::alreadyRunning) {
                return startStatus;
            }
        }
        return impl_.send(target, packet);
    }

    template <typename T>
    ftl::net::status wait(const ftl::net::connect& target,
                          ftl::net::packet<T>& packet,
                          uint32_t timeoutMs = 1000u) noexcept {
        if (options_.autoStart && !impl_.isRunning()) {
            const ftl::net::status startStatus = ensureStarted();
            if (startStatus != ftl::net::status::ok &&
                startStatus != ftl::net::status::alreadyRunning) {
                return startStatus;
            }
        }
        return impl_.wait(target, packet, timeoutMs);
    }

    template <typename T>
    bool check(const ftl::net::connect& target,
               ftl::net::packet<T>& packet) noexcept {
        if (options_.autoStart && !impl_.isRunning()) {
            const ftl::net::status startStatus = ensureStarted();
            if (startStatus != ftl::net::status::ok &&
                startStatus != ftl::net::status::alreadyRunning) {
                return false;
            }
        }
        return impl_.check(target, packet);
    }

    template <typename T>
    ftl::net::status wait(ftl::net::packet<T>& packet,
                          uint32_t timeoutMs = 1000u) noexcept {
        return impl_.wait(packet, timeoutMs);
    }

    template <typename T>
    bool check(ftl::net::packet<T>& packet) noexcept {
        return impl_.check(packet);
    }

    template <typename T>
    ftl::net::status wait(ftl::net::packet<T>& packet,
                          ftl::net::connect* from,
                          uint32_t timeoutMs = 1000u) noexcept {
        return impl_.wait(packet, from, timeoutMs);
    }

    template <typename T>
    bool check(ftl::net::packet<T>& packet,
               ftl::net::connect* from) noexcept {
        return impl_.check(packet, from);
    }

private:
    ftl::net::status ensureStarted() noexcept {
        if (impl_.isRunning()) {
            return ftl::net::status::alreadyRunning;
        }
        return start();
    }

    void applyOptions() noexcept {
        options_.reserved = 0u;
        (void)impl_.set.reusePort(options_.reusePort != 0u);
        (void)impl_.set.tcpNoDelay(options_.tcpNoDelay != 0u);
        uint32_t workers = options_.workers;
        if (options_.multiWorker != 0u && workers <= 1u) {
            const uint32_t hardware = ftl::mt::hardwareThreads();
            workers = hardware > 1u ? hardware : 2u;
        }
        if (workers > 256u) {
            workers = 256u;
        }
        if (workers != 0u) {
            (void)impl_.set.workers(workers);
        } else if (!HighFrequency) {
            (void)impl_.set.workers(0u);
        } else {
            (void)impl_.set.workers(1u);
        }
    }

    ftl::net::server impl_;
    serverOptions options_{};
};

template <bool HighFrequency>
class poolBase {
public:
    struct settings {
        poolBase& owner;

        settings& workers(uint32_t value) noexcept {
            (void)owner.impl_.set.workers(value);
            return *this;
        }
        settings& queue(uint32_t value) noexcept {
            (void)owner.impl_.set.queue(value);
            return *this;
        }
        settings& depth(uint32_t value) noexcept {
            return queue(value);
        }
        settings& autoStart(bool value) noexcept {
            owner.options_.autoStart = value ? 1u : 0u;
            owner.applyOptions();
            return *this;
        }
        settings& drain(bool value) noexcept {
            owner.options_.drainOnStop = value ? 1u : 0u;
            owner.applyOptions();
            return *this;
        }
        settings& spin(bool value) noexcept {
            owner.options_.spin = value ? 1u : 0u;
            owner.applyOptions();
            return *this;
        }
        settings& batchSubmit(bool value) noexcept {
            owner.options_.batchSubmit = value ? 1u : 0u;
            owner.applyOptions();
            return *this;
        }
        settings& flags(poolOptions value) noexcept {
            owner.options_ = value;
            owner.options_.reserved = 0u;
            owner.applyOptions();
            return *this;
        }
    };

    poolBase() noexcept : set{*this} {
        if constexpr (HighFrequency) {
            options_ = poolOptions{};
            options_.autoStart = 1u;
            options_.drainOnStop = 0u;
            options_.rejectWhenFull = 1u;
            options_.batchSubmit = 1u;
            options_.spin = 1u;
            options_.reserved = 0u;
            (void)impl_.set.workers(1u);
            (void)impl_.set.queue(64u);
        } else {
            options_ = poolOptions{};
            options_.autoStart = 1u;
            options_.drainOnStop = 1u;
            options_.rejectWhenFull = 1u;
            options_.batchSubmit = 1u;
            options_.spin = 0u;
            options_.reserved = 0u;
            (void)impl_.set.workers(0u);
            (void)impl_.set.queue(0u);
        }
        applyOptions();
    }

    ~poolBase() noexcept { (void)impl_.stop(); }

    poolBase(const poolBase&) = delete;
    poolBase& operator=(const poolBase&) = delete;

    settings set;

    bool start() noexcept { return impl_.start(); }
    bool stop() noexcept { return impl_.stop(); }
    bool stop(bool drain) noexcept { return impl_.stop(drain); }
    bool submit(ftl::mt::task value) noexcept { return impl_.submit(value); }
    bool submit(void (*function)(void*) noexcept, void* context) noexcept {
        return impl_.submit(function, context);
    }
    bool submitBatch(const ftl::mt::task* tasks, size_t count) noexcept {
        return impl_.submitBatch(tasks, count);
    }
    template <typename Fn>
    bool submit(Fn&& fn) noexcept {
        return impl_.submit(ftl::Forward<Fn>(fn));
    }
    bool wait() noexcept { return impl_.wait(); }
    bool waitFor(uint64_t timeoutNs) noexcept { return impl_.waitFor(timeoutNs); }
    bool running() const noexcept { return impl_.running(); }
    uint32_t workers() const noexcept { return impl_.workers(); }
    uint32_t queued() const noexcept { return impl_.queued(); }
    ftl::mt::poolStats stats() const noexcept { return impl_.stats(); }
    ftl::mt::poolStatus lastStatus() const noexcept {
        return impl_.lastStatus();
    }
    poolOptions options() const noexcept { return options_; }
    ftl::mt::workerPool& impl() noexcept { return impl_; }
    const ftl::mt::workerPool& impl() const noexcept { return impl_; }

private:
    void applyOptions() noexcept {
        options_.reserved = 0u;
        (void)impl_.set.flags(toMtOptions(options_));
    }

    ftl::mt::workerPool impl_;
    poolOptions options_{};
};

} // namespace detail

using server = detail::serverBase<false>;
using pool = detail::poolBase<false>;

} // namespace ftl::hl
