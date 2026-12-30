#include "mt.h"
#include "internal.hpp"

#include "../mt_facade.hpp"

struct ftlMutex {
    ftl::mt::Mutex mutex;
};

struct ftlThread {
    ftl::mt::Thread thread;
};

struct ftlWorkerPool {
    ftl::mt::workerPool pool;
};

namespace {

struct threadStartup {
    ftlTaskFn function = nullptr;
    void* context = nullptr;
};

void runThreadStartup(void* raw) noexcept {
    threadStartup* startup = static_cast<threadStartup*>(raw);
    startup->function(startup->context);
}

} // namespace

extern "C" {

ftlMutex* ftlMutexCreate(void) {
    return ftlCapi::createObject<ftlMutex>();
}

void ftlMutexDestroy(ftlMutex* mutex) {
    ftlCapi::destroyObject(mutex);
}

void ftlMutexLock(ftlMutex* mutex) {
    if (mutex != nullptr) {
        mutex->mutex.lock();
    }
}

void ftlMutexUnlock(ftlMutex* mutex) {
    if (mutex != nullptr) {
        mutex->mutex.unlock();
    }
}

int ftlMutexTryLock(ftlMutex* mutex) {
    return mutex != nullptr && mutex->mutex.try_lock() ? 1 : 0;
}

ftlThread* ftlThreadCreate(ftlTaskFn function, void* context) {
    if (function == nullptr) {
        return nullptr;
    }
    ftlThread* wrapper = ftlCapi::createObject<ftlThread>();
    if (wrapper == nullptr) {
        return nullptr;
    }
    threadStartup* startup = ftlCapi::createObject<threadStartup>();
    if (startup == nullptr) {
        ftlCapi::destroyObject(wrapper);
        return nullptr;
    }
    startup->function = function;
    startup->context = context;
    auto* thread = &wrapper->thread;
    *thread = ftl::mt::Thread([startup]() noexcept {
        runThreadStartup(startup);
        ftlCapi::destroyObject(startup);
    });
    if (!thread->joinable()) {
        ftlCapi::destroyObject(startup);
        ftlCapi::destroyObject(wrapper);
        return nullptr;
    }
    return wrapper;
}

ftlStatus ftlThreadJoin(ftlThread* thread) {
    if (thread == nullptr) {
        return ftlStatusInvalidArgument;
    }
    if (thread->thread.joinable()) {
        thread->thread.join();
    }
    return ftlStatusOk;
}

void ftlThreadDetach(ftlThread* thread) {
    if (thread != nullptr && thread->thread.joinable()) {
        thread->thread.detach();
    }
}

void ftlThreadDestroy(ftlThread* thread) {
    if (thread == nullptr) {
        return;
    }
    if (thread->thread.joinable()) {
        thread->thread.join();
    }
    ftlCapi::destroyObject(thread);
}

uint32_t ftlThreadHardwareCount(void) {
    return ftl::mt::hardwareThreads();
}

ftlWorkerPool* ftlWorkerPoolCreate(void) {
    return ftlCapi::createObject<ftlWorkerPool>();
}

void ftlWorkerPoolDestroy(ftlWorkerPool* pool) {
    ftlCapi::destroyObject(pool);
}

ftlStatus ftlWorkerPoolSetWorkers(ftlWorkerPool* pool, uint32_t count) {
    if (pool == nullptr || count > 256u) {
        return ftlStatusInvalidArgument;
    }
    (void)pool->pool.set.workers(count);
    return ftlStatusOk;
}

ftlStatus ftlWorkerPoolSetQueue(ftlWorkerPool* pool, uint32_t depth) {
    if (pool == nullptr) {
        return ftlStatusInvalidArgument;
    }
    (void)pool->pool.set.queue(depth);
    return ftlStatusOk;
}

ftlStatus ftlWorkerPoolSetAutoStart(ftlWorkerPool* pool, int enabled) {
    if (pool == nullptr) {
        return ftlStatusInvalidArgument;
    }
    (void)pool->pool.set.autoStart(enabled != 0);
    return ftlStatusOk;
}

ftlStatus ftlWorkerPoolSetDrain(ftlWorkerPool* pool, int enabled) {
    if (pool == nullptr) {
        return ftlStatusInvalidArgument;
    }
    (void)pool->pool.set.drain(enabled != 0);
    return ftlStatusOk;
}

ftlStatus ftlWorkerPoolSetFlags(ftlWorkerPool* pool, uint32_t flags) {
    if (pool == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::mt::poolOptions options{};
    options.autoStart = (flags & 1u) != 0u ? 1u : 0u;
    options.drainOnStop = (flags & 2u) != 0u ? 1u : 0u;
    options.rejectWhenFull = (flags & 4u) != 0u ? 1u : 0u;
    options.batchSubmit = (flags & 8u) != 0u ? 1u : 0u;
    options.spin = (flags & 16u) != 0u ? 1u : 0u;
    (void)pool->pool.set.flags(options);
    return ftlStatusOk;
}

ftlStatus ftlWorkerPoolStart(ftlWorkerPool* pool) {
    if (pool == nullptr) {
        return ftlStatusInvalidArgument;
    }
    if (pool->pool.running()) {
        return ftlStatusAlreadyRunning;
    }
    return pool->pool.start() ? ftlStatusOk : ftlStatusBusy;
}

ftlStatus ftlWorkerPoolStop(ftlWorkerPool* pool) {
    if (pool == nullptr) {
        return ftlStatusInvalidArgument;
    }
    if (!pool->pool.running()) {
        return ftlStatusNotRunning;
    }
    return pool->pool.stop() ? ftlStatusOk : ftlStatusBusy;
}

ftlStatus ftlWorkerPoolSubmit(ftlWorkerPool* pool, ftlTaskFn function,
                              void* context) {
    if (pool == nullptr || function == nullptr) {
        return ftlStatusInvalidArgument;
    }
    const auto noThrowFunction =
        reinterpret_cast<void (*)(void*) noexcept>(function);
    if (pool->pool.submit(noThrowFunction, context)) {
        return ftlStatusOk;
    }
    return pool->pool.running() ? ftlStatusRejected : ftlStatusNotRunning;
}

ftlStatus ftlWorkerPoolWait(ftlWorkerPool* pool) {
    if (pool == nullptr) {
        return ftlStatusInvalidArgument;
    }
    if (!pool->pool.running()) {
        return ftlStatusNotRunning;
    }
    return pool->pool.wait() ? ftlStatusOk : ftlStatusBusy;
}

ftlStatus ftlWorkerPoolWaitFor(ftlWorkerPool* pool, uint64_t timeoutNs) {
    if (pool == nullptr) {
        return ftlStatusInvalidArgument;
    }
    if (!pool->pool.running()) {
        return ftlStatusNotRunning;
    }
    return pool->pool.waitFor(timeoutNs) ? ftlStatusOk : ftlStatusTimeout;
}

int ftlWorkerPoolIsRunning(const ftlWorkerPool* pool) {
    return pool != nullptr && pool->pool.running() ? 1 : 0;
}

uint32_t ftlWorkerPoolWorkers(const ftlWorkerPool* pool) {
    return pool == nullptr ? 0u : pool->pool.workers();
}

ftlStatus ftlWorkerPoolStats(const ftlWorkerPool* pool, ftlPoolStats* outStats) {
    if (pool == nullptr || outStats == nullptr) {
        return ftlStatusInvalidArgument;
    }
    const ftl::mt::poolStats stats = pool->pool.stats();
    outStats->submitted = stats.submitted;
    outStats->executed = stats.executed;
    outStats->rejected = stats.rejected;
    outStats->active = stats.active;
    outStats->queued = stats.queued;
    outStats->workers = stats.workers;
    return ftlStatusOk;
}

} // extern "C"
