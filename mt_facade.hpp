#pragma once

// OOP facade over ftl::mt::ThreadPool: settings, lifecycle, status and stats.
// Фасад над ftl::mt::ThreadPool: настройки, жизненный цикл, статус и счётчики.

#include "types.hpp"
#include "atomic.hpp"
#include "placement.hpp"
#include "core/concurrency.hpp"

namespace ftl::mt {

enum class poolStatus : uint8_t {
    ok = 0,
    invalidArgument,
    notRunning,
    alreadyRunning,
    rejected,
    timeout,
    stopped
};

inline const char* poolStatusName(poolStatus value) noexcept {
    switch (value) {
        case poolStatus::ok: return "ok";
        case poolStatus::invalidArgument: return "invalidArgument";
        case poolStatus::notRunning: return "notRunning";
        case poolStatus::alreadyRunning: return "alreadyRunning";
        case poolStatus::rejected: return "rejected";
        case poolStatus::timeout: return "timeout";
        case poolStatus::stopped: return "stopped";
    }
    return "unknown";
}

struct poolOptions {
    unsigned int autoStart : 1 = 1;
    unsigned int drainOnStop : 1 = 1;
    unsigned int rejectWhenFull : 1 = 1;
    unsigned int batchSubmit : 1 = 1;
    unsigned int spin : 1 = 0;
    unsigned int reserved : 27 = 0;
};

struct task {
    void (*function)(void*) noexcept = nullptr;
    void* context = nullptr;
};

struct poolStats {
    uint64_t submitted = 0;
    uint64_t executed = 0;
    uint64_t rejected = 0;
    uint64_t active = 0;
    uint64_t queued = 0;
    uint32_t workers = 0;
};

class workerPool {
public:
    struct settings {
        workerPool& owner;

        settings& workers(uint32_t count) noexcept;
        settings& queue(uint32_t depth) noexcept;
        settings& depth(uint32_t depth) noexcept;
        settings& autoStart(bool value) noexcept;
        settings& drain(bool value) noexcept;
        settings& flags(poolOptions value) noexcept;
        settings& flag(poolOptions value) noexcept;
    };

    settings set;

    workerPool() noexcept : set{*this} {
        (void)ensureBackend();
    }

    ~workerPool() noexcept {
        destroyBackend();
    }

    workerPool(const workerPool&) = delete;
    workerPool& operator=(const workerPool&) = delete;

    workerPool(workerPool&& other) noexcept
        : set{*this},
          backend(other.backend),
          configuredWorkers(other.configuredWorkers),
          configuredQueue(other.configuredQueue),
          configuredFlags(other.configuredFlags),
          lastStatusAtomic(other.lastStatusAtomic.load(ftl::MemoryOrder::Acquire)) {
        other.resetMovedFrom();
    }

    workerPool& operator=(workerPool&& other) noexcept {
        if (this != &other) {
            destroyBackend();
            backend = other.backend;
            configuredWorkers = other.configuredWorkers;
            configuredQueue = other.configuredQueue;
            configuredFlags = other.configuredFlags;
            lastStatusAtomic.store(
                other.lastStatusAtomic.load(ftl::MemoryOrder::Acquire),
                ftl::MemoryOrder::Release);
            other.resetMovedFrom();
        }
        return *this;
    }

    bool start() noexcept {
        if (backend != nullptr && backend->running()) {
            setStatus(poolStatus::alreadyRunning);
            return true;
        }
        if (!validConfiguration()) {
            setStatus(poolStatus::invalidArgument);
            return false;
        }
        if (!ensureBackend()) {
            return false;
        }
        if (!backend->start()) {
            setStatus(poolStatus::rejected);
            return false;
        }
        setStatus(poolStatus::ok);
        return true;
    }

    bool stop() noexcept {
        return stop(configuredFlags.drainOnStop != 0u);
    }

    bool stop(bool drain) noexcept {
        if (backend == nullptr || !backend->running()) {
            setStatus(poolStatus::notRunning);
            return false;
        }
        if (!backend->stop(drain)) {
            setStatus(poolStatus::stopped);
            return false;
        }
        setStatus(poolStatus::ok);
        return true;
    }

    bool submit(task value) noexcept {
        if (value.function == nullptr) {
            setStatus(poolStatus::invalidArgument);
            return false;
        }
        return submit(value.function, value.context);
    }

    bool submit(void (*function)(void*) noexcept, void* context) noexcept {
        if (function == nullptr) {
            setStatus(poolStatus::invalidArgument);
            return false;
        }
        if (!ensureRunning()) {
            return false;
        }
        const bool accepted = backend->submit(function, context);
        setStatus(accepted ? poolStatus::ok : poolStatus::rejected);
        return accepted;
    }

    template <typename Fn>
        requires ftl::IsInvocableV<ftl::RemoveReferenceT<Fn>&>
    bool submit(Fn&& fn) noexcept {
        if (!ensureRunning()) {
            return false;
        }
        const bool accepted = backend->submit(ftl::Forward<Fn>(fn));
        setStatus(accepted ? poolStatus::ok : poolStatus::rejected);
        return accepted;
    }

    // Rejects the whole batch on invalid entries or disabled batching. If the
    // queue fills mid-batch, already accepted tasks stay queued and false is
    // returned with poolStatus::rejected.
    bool submitBatch(const task* tasks, size_t count) noexcept {
        if (count == 0u) {
            setStatus(poolStatus::ok);
            return true;
        }
        if (tasks == nullptr) {
            setStatus(poolStatus::invalidArgument);
            return false;
        }
        for (size_t index = 0u; index < count; ++index) {
            if (tasks[index].function == nullptr) {
                setStatus(poolStatus::invalidArgument);
                return false;
            }
        }
        if (configuredFlags.batchSubmit == 0u) {
            setStatus(poolStatus::rejected);
            return false;
        }
        if (!ensureRunning()) {
            return false;
        }
        for (size_t index = 0u; index < count; ++index) {
            if (!backend->submit(tasks[index].function, tasks[index].context)) {
                setStatus(poolStatus::rejected);
                return false;
            }
        }
        setStatus(poolStatus::ok);
        return true;
    }

    bool wait() noexcept {
        if (backend == nullptr) {
            setStatus(poolStatus::ok);
            return true;
        }
        const bool idle = backend->waitIdle();
        setStatus(idle ? poolStatus::ok : poolStatus::rejected);
        return idle;
    }

    bool waitFor(uint64_t timeoutNs) noexcept {
        if (backend == nullptr) {
            setStatus(poolStatus::ok);
            return true;
        }
        if (isIdle()) {
            setStatus(poolStatus::ok);
            return true;
        }
        if (timeoutNs == 0u) {
            setStatus(poolStatus::timeout);
            return false;
        }
        if (configuredFlags.spin != 0u) {
            for (uint32_t spin = 0u; spin < 64u; ++spin) {
                if (isIdle()) {
                    setStatus(poolStatus::ok);
                    return true;
                }
                detail::CpuRelax();
            }
        }
        const bool idle = backend->waitIdleFor(timeoutNs);
        setStatus(idle ? poolStatus::ok : poolStatus::timeout);
        return idle;
    }

    bool running() const noexcept {
        return backend != nullptr && backend->running();
    }

    uint32_t workers() const noexcept {
        if (backend == nullptr) {
            return resolveWorkers();
        }
        return backend->workers();
    }

    uint32_t queued() const noexcept {
        if (backend == nullptr) {
            return 0u;
        }
        return backend->queued();
    }

    poolStats stats() const noexcept {
        poolStats result;
        if (backend == nullptr) {
            result.workers = resolveWorkers();
            return result;
        }
        const ThreadPool::Stats source = backend->stats();
        result.submitted = static_cast<uint64_t>(source.submitted);
        result.executed = static_cast<uint64_t>(source.executed);
        result.rejected = static_cast<uint64_t>(source.rejected);
        result.active = static_cast<uint64_t>(source.active);
        result.queued = static_cast<uint64_t>(source.queued);
        result.workers = static_cast<uint32_t>(source.workers);
        return result;
    }

    poolOptions options() const noexcept {
        return configuredFlags;
    }

    poolStatus lastStatus() const noexcept {
        return static_cast<poolStatus>(
            lastStatusAtomic.load(ftl::MemoryOrder::Acquire));
    }

    // Returns true when work was dispatched to workers; small counts may run
    // inline and return false while lastStatus() stays ok.
    bool parallelFor(size_t count,
                     void (*function)(size_t index, void* context) noexcept,
                     void* context) noexcept {
        if (count == 0u) {
            setStatus(poolStatus::ok);
            return true;
        }
        if (function == nullptr) {
            setStatus(poolStatus::invalidArgument);
            return false;
        }
        if (!ensureRunning()) {
            return false;
        }
        auto runner = [function, context](size_t index) noexcept {
            function(index, context);
        };
        const bool dispatched = backend->parallelFor(count, runner);
        setStatus(poolStatus::ok);
        return dispatched;
    }

private:
    bool ensureBackend() noexcept {
        if (backend != nullptr) {
            return true;
        }
        void* raw = mt::alloc(sizeof(ThreadPool), alignof(ThreadPool));
        if (raw == nullptr) {
            setStatus(poolStatus::rejected);
            return false;
        }
        backend = ::new (ftl::Place, raw) ThreadPool();
        applyConfiguration();
        return true;
    }

    void destroyBackend() noexcept {
        if (backend == nullptr) {
            return;
        }
        if (backend->running()) {
            (void)backend->stop(configuredFlags.drainOnStop != 0u);
        }
        backend->~ThreadPool();
        mt::dealloc(backend);
        backend = nullptr;
    }

    void resetMovedFrom() noexcept {
        backend = nullptr;
        configuredWorkers = 4u;
        configuredQueue = 256u;
        configuredFlags = poolOptions{};
        lastStatusAtomic.store(
            static_cast<uint32_t>(poolStatus::ok), ftl::MemoryOrder::Release);
    }

    void applyConfiguration() noexcept {
        if (backend == nullptr) {
            return;
        }
        (void)backend->set.workers(configuredWorkers);
        (void)backend->set.queue(configuredQueue);
        backend->set.autoStart.value = false;
    }

    bool validConfiguration() const noexcept {
        if (configuredWorkers > 256u) {
            return false;
        }
        if (configuredQueue > (1u << 20)) {
            return false;
        }
        if (configuredFlags.rejectWhenFull == 0u) {
            return false;
        }
        return true;
    }

    bool ensureRunning() noexcept {
        if (backend != nullptr && backend->running()) {
            return true;
        }
        if (configuredFlags.autoStart == 0u) {
            setStatus(poolStatus::notRunning);
            return false;
        }
        return start();
    }

    bool isIdle() const noexcept {
        if (backend == nullptr) {
            return true;
        }
        const ThreadPool::Stats snapshot = backend->stats();
        return snapshot.queued == 0u && snapshot.active == 0u;
    }

    uint32_t resolveWorkers() const noexcept {
        if (configuredWorkers == 0u) {
            const uint32_t available = hardwareThreads();
            return available > 256u ? 256u : available;
        }
        return configuredWorkers > 256u ? 256u : configuredWorkers;
    }

    void setStatus(poolStatus value) noexcept {
        lastStatusAtomic.store(
            static_cast<uint32_t>(value), ftl::MemoryOrder::Release);
    }

    static poolOptions normalizeOptions(poolOptions value) noexcept {
        value.reserved = 0u;
        return value;
    }

    ThreadPool* backend = nullptr;
    uint32_t configuredWorkers = 4u;
    uint32_t configuredQueue = 256u;
    poolOptions configuredFlags{};
    ftl::Atomic<uint32_t> lastStatusAtomic{
        static_cast<uint32_t>(poolStatus::ok)};
};

inline workerPool::settings& workerPool::settings::workers(
    uint32_t count) noexcept {
    owner.configuredWorkers = count;
    owner.applyConfiguration();
    return *this;
}

inline workerPool::settings& workerPool::settings::queue(
    uint32_t depth) noexcept {
    owner.configuredQueue = depth;
    owner.applyConfiguration();
    return *this;
}

inline workerPool::settings& workerPool::settings::depth(
    uint32_t depth) noexcept {
    return queue(depth);
}

inline workerPool::settings& workerPool::settings::autoStart(
    bool value) noexcept {
    owner.configuredFlags.autoStart = value ? 1u : 0u;
    return *this;
}

inline workerPool::settings& workerPool::settings::drain(
    bool value) noexcept {
    owner.configuredFlags.drainOnStop = value ? 1u : 0u;
    return *this;
}

inline workerPool::settings& workerPool::settings::flags(
    poolOptions value) noexcept {
    owner.configuredFlags = workerPool::normalizeOptions(value);
    return *this;
}

inline workerPool::settings& workerPool::settings::flag(
    poolOptions value) noexcept {
    poolOptions merged = owner.configuredFlags;
    merged.autoStart =
        static_cast<unsigned int>(merged.autoStart | value.autoStart);
    merged.drainOnStop =
        static_cast<unsigned int>(merged.drainOnStop | value.drainOnStop);
    merged.rejectWhenFull = static_cast<unsigned int>(
        merged.rejectWhenFull | value.rejectWhenFull);
    merged.batchSubmit =
        static_cast<unsigned int>(merged.batchSubmit | value.batchSubmit);
    merged.spin = static_cast<unsigned int>(merged.spin | value.spin);
    owner.configuredFlags = workerPool::normalizeOptions(merged);
    return *this;
}

} // namespace ftl::mt
