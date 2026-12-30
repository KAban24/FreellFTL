#pragma once

// Hosted userspace backend for the OSDev HAL: ftl::mt allocator/threads,
// ftl::time monotonic clock, and raw fd 1 console output.
// Included by osdev/osdev.hpp only in hosted builds.

#include "backend.hpp"

#if defined(__STDC_HOSTED__) && (__STDC_HOSTED__ == 1)

#include "../mt.hpp"
#include "../time.hpp"

namespace ftl::osdev {
namespace hostDetail {

inline void* hostAlloc(void*, Size bytes, Size alignment) noexcept {
    if (bytes == 0) {
        return nullptr;
    }
    return ftl::mt::alloc(bytes, alignment == 0 ? 16u : alignment);
}

inline void* hostRealloc(void*, void* ptr, Size oldSize, Size newSize,
                         Size alignment) noexcept {
    const Size effectiveAlignment = alignment == 0 ? 16u : alignment;
    if (ptr == nullptr) {
        return newSize == 0
                   ? nullptr
                   : ftl::mt::alloc(newSize, effectiveAlignment);
    }
    if (newSize == 0) {
        ftl::mt::dealloc(ptr);
        return nullptr;
    }
    if (effectiveAlignment > 16u) {
        void* fresh = ftl::mt::alloc(newSize, effectiveAlignment);
        if (fresh == nullptr) {
            return nullptr;
        }
        const Size copyBytes = oldSize < newSize ? oldSize : newSize;
        if (copyBytes != 0u) {
            ftl::mem::Copy(fresh, ptr, copyBytes);
        }
        ftl::mt::dealloc(ptr);
        return fresh;
    }
    return ftl::mt::realloc(ptr, oldSize, newSize);
}

inline void hostFree(void*, void* ptr) noexcept {
    ftl::mt::dealloc(ptr);
}

inline void* hostSyncCreate(void*) noexcept {
    void* raw = ftl::mt::alloc(sizeof(ftl::mt::Mutex), alignof(ftl::mt::Mutex));
    if (raw == nullptr) {
        return nullptr;
    }
    return ftl::ConstructAt<ftl::mt::Mutex>(raw);
}

inline void hostSyncDestroy(void*, void* handle) noexcept {
    if (handle == nullptr) {
        return;
    }
    auto* mutex = static_cast<ftl::mt::Mutex*>(handle);
    mutex->~Mutex();
    ftl::mt::dealloc(handle);
}

inline void hostSyncLock(void*, void* handle) noexcept {
    if (handle != nullptr) {
        static_cast<ftl::mt::Mutex*>(handle)->lock();
    }
}

inline void hostSyncUnlock(void*, void* handle) noexcept {
    if (handle != nullptr) {
        static_cast<ftl::mt::Mutex*>(handle)->unlock();
    }
}

struct hostThreadControl {
    ftl::Atomic<Uint32> state{0u};
};

struct hostThreadHandle {
    ftl::mt::Thread thread;
    hostThreadControl* control = nullptr;
};

inline bool hostThreadStart(void*, void (*entry)(void*), void* arg,
                            void** outHandle) noexcept {
    if (outHandle == nullptr) {
        return false;
    }
    *outHandle = nullptr;
    if (entry == nullptr) {
        return false;
    }
    void* controlRaw = ftl::mt::alloc(sizeof(hostThreadControl),
                                      alignof(hostThreadControl));
    if (controlRaw == nullptr) {
        return false;
    }
    auto* control =
        ftl::ConstructAt<hostThreadControl>(controlRaw);
    void* raw = ftl::mt::alloc(sizeof(hostThreadHandle),
                               alignof(hostThreadHandle));
    if (raw == nullptr) {
        control->~hostThreadControl();
        ftl::mt::dealloc(controlRaw);
        return false;
    }
    auto* handle = ftl::ConstructAt<hostThreadHandle>(raw);
    handle->control = control;
    const auto entryCopy = entry;
    void* const argCopy = arg;
    handle->thread = ftl::mt::Thread(
        [entryCopy, argCopy, control]() noexcept {
            entryCopy(argCopy);
            if (control->state.exchange(2u, ftl::MemoryOrder::AcqRel) == 1u) {
                control->~hostThreadControl();
                ftl::mt::dealloc(static_cast<void*>(control));
            }
        });
    if (!handle->thread.joinable()) {
        handle->~hostThreadHandle();
        ftl::mt::dealloc(raw);
        control->~hostThreadControl();
        ftl::mt::dealloc(controlRaw);
        return false;
    }
    *outHandle = handle;
    return true;
}

inline bool hostThreadJoin(void*, void* handle) noexcept {
    if (handle == nullptr) {
        return false;
    }
    auto* threadHandle = static_cast<hostThreadHandle*>(handle);
    threadHandle->thread.join();
    hostThreadControl* control = threadHandle->control;
    threadHandle->~hostThreadHandle();
    ftl::mt::dealloc(threadHandle);
    if (control != nullptr) {
        control->~hostThreadControl();
        ftl::mt::dealloc(static_cast<void*>(control));
    }
    return true;
}

inline void hostThreadDetach(void*, void* handle) noexcept {
    if (handle == nullptr) {
        return;
    }
    auto* threadHandle = static_cast<hostThreadHandle*>(handle);
    hostThreadControl* control = threadHandle->control;
    threadHandle->thread.detach();
    const Uint32 previous =
        control->state.exchange(1u, ftl::MemoryOrder::AcqRel);
    threadHandle->~hostThreadHandle();
    ftl::mt::dealloc(threadHandle);
    if (previous == 2u) {
        control->~hostThreadControl();
        ftl::mt::dealloc(static_cast<void*>(control));
    }
}

inline void hostThreadYield(void*) noexcept {
    ftl::mt::ThisThread::yield();
}

inline Uint64 hostNowNs(void*) noexcept {
    return ftl::time::MonotonicNowNs();
}

inline void hostSleepNs(void*, Uint64 ns) noexcept {
    if (ns != 0) {
        ftl::time::sleep::pure(ns);
    }
}

inline void hostConsoleWrite(void*, const char* data, Size length) noexcept {
    if (data == nullptr || length == 0) {
        return;
    }
    Size offset = 0;
    while (offset < length) {
        const long written =
            ftl::sys::WriteFd(1, data + offset, length - offset);
        if (written <= 0) {
            return;
        }
        const Size step = static_cast<Size>(written);
        if (step > length - offset) {
            return;
        }
        offset += step;
    }
}

} // namespace hostDetail

inline backend makeHostBackend() noexcept {
    backend result{};
    result.alloc.alloc = &hostDetail::hostAlloc;
    result.alloc.realloc = &hostDetail::hostRealloc;
    result.alloc.free = &hostDetail::hostFree;

    result.sync.create = &hostDetail::hostSyncCreate;
    result.sync.destroy = &hostDetail::hostSyncDestroy;
    result.sync.lock = &hostDetail::hostSyncLock;
    result.sync.unlock = &hostDetail::hostSyncUnlock;

    result.thread.start = &hostDetail::hostThreadStart;
    result.thread.join = &hostDetail::hostThreadJoin;
    result.thread.detach = &hostDetail::hostThreadDetach;
    result.thread.yield = &hostDetail::hostThreadYield;

    result.time.nowNs = &hostDetail::hostNowNs;
    result.time.sleepNs = &hostDetail::hostSleepNs;

    result.console.write = &hostDetail::hostConsoleWrite;
    return result;
}

} // namespace ftl::osdev

#endif
