#pragma once

// Freestanding HAL backend tables: allocator, sync, threads, time, console,
// and network driver binding. Pure function-pointer dispatch; no std/CRT.

#include "../types.hpp"
#include "../placement.hpp"
#include "config.hpp"
#include "allocator.hpp"
#include "sync.hpp"

namespace ftl::osdev {

struct allocOps {
    void* ctx = nullptr;
    void* (*alloc)(void* ctx, Size bytes, Size alignment) noexcept = nullptr;
    void* (*realloc)(void* ctx, void* ptr, Size oldSize, Size newSize,
                     Size alignment) noexcept = nullptr;
    void (*free)(void* ctx, void* ptr) noexcept = nullptr;

    bool isValid() const noexcept {
        return alloc != nullptr && free != nullptr;
    }
};

struct syncOps {
    void* ctx = nullptr;
    void* (*create)(void* ctx) noexcept = nullptr;
    void (*destroy)(void* ctx, void* handle) noexcept = nullptr;
    void (*lock)(void* ctx, void* handle) noexcept = nullptr;
    void (*unlock)(void* ctx, void* handle) noexcept = nullptr;

    bool isValid() const noexcept {
        return create != nullptr && destroy != nullptr &&
               lock != nullptr && unlock != nullptr;
    }
};

struct threadOps {
    void* ctx = nullptr;
    bool (*start)(void* ctx, void (*entry)(void*), void* arg,
                  void** outHandle) noexcept = nullptr;
    bool (*join)(void* ctx, void* handle) noexcept = nullptr;
    void (*detach)(void* ctx, void* handle) noexcept = nullptr;
    void (*yield)(void* ctx) noexcept = nullptr;

    bool isValid() const noexcept {
        return start != nullptr && join != nullptr;
    }
};

struct timeOps {
    void* ctx = nullptr;
    Uint64 (*nowNs)(void* ctx) noexcept = nullptr;
    void (*sleepNs)(void* ctx, Uint64 ns) noexcept = nullptr;

    bool isValid() const noexcept {
        return nowNs != nullptr;
    }
};

struct consoleOps {
    void* ctx = nullptr;
    void (*write)(void* ctx, const char* data, Size length) noexcept = nullptr;

    bool isValid() const noexcept {
        return write != nullptr;
    }
};

struct netDriverOps {
    int32_t (*tx)(void* ctx, const void* data, usize len) noexcept = nullptr;
    int32_t (*rx)(void* ctx, void* out, usize cap) noexcept = nullptr;
    int32_t (*poll)(void* ctx, uint32_t timeoutMs) noexcept = nullptr;
    void (*close)(void* ctx) noexcept = nullptr;
};

struct netBackendBinding {
    void* driverCtx = nullptr;
    netDriverOps ops{};
    uint32_t mtu = 1500;
    uint8_t mac[6]{};

    bool isValid() const noexcept {
        return ops.tx != nullptr && ops.rx != nullptr && ops.poll != nullptr;
    }
};

struct backend {
    allocOps alloc{};
    syncOps sync{};
    threadOps thread{};
    timeOps time{};
    consoleOps console{};
    netBackendBinding net{};

    // Allocator and time source are the minimum required by the HAL contract.
    bool isValid() const noexcept {
        return alloc.isValid() && time.isValid();
    }

    bool hasNetwork() const noexcept {
        return net.isValid();
    }
};

namespace backendDetail {

struct freestandingState {
    bumpAllocator arena{};
    spinlock guard{};
};

inline void* freestandingAlloc(void* ctx, Size bytes, Size alignment) noexcept {
    auto* state = static_cast<freestandingState*>(ctx);
    if (state == nullptr) {
        return nullptr;
    }
    const Size effectiveAlignment = alignment == 0 ? 16u : alignment;
    lockGuard guard(state->guard);
    return state->arena.alloc(bytes, effectiveAlignment);
}

inline void* freestandingRealloc(void* ctx, void* ptr, Size oldSize,
                                 Size newSize, Size alignment) noexcept {
    if (newSize == 0) {
        (void)ptr;
        return nullptr;
    }
    void* next = freestandingAlloc(ctx, newSize, alignment);
    if (next == nullptr || ptr == nullptr) {
        return next;
    }
    const Size copyBytes = oldSize < newSize ? oldSize : newSize;
    const Byte* src = static_cast<const Byte*>(ptr);
    Byte* dst = static_cast<Byte*>(next);
    for (Size i = 0; i < copyBytes; ++i) {
        dst[i] = src[i];
    }
    return next;
}

inline void freestandingFree(void* ctx, void* ptr) noexcept {
    (void)ctx;
    (void)ptr;
}

inline void* freestandingSyncCreate(void* ctx) noexcept {
    auto* state = static_cast<freestandingState*>(ctx);
    if (state == nullptr) {
        return nullptr;
    }
    lockGuard guard(state->guard);
    void* raw = state->arena.alloc(sizeof(spinlock), alignof(spinlock));
    if (raw == nullptr) {
        return nullptr;
    }
    return ftl::ConstructAt<spinlock>(raw);
}

inline void freestandingSyncDestroy(void* ctx, void* handle) noexcept {
    (void)ctx;
    (void)handle;
}

inline void freestandingSyncLock(void*, void* handle) noexcept {
    if (handle != nullptr) {
        static_cast<spinlock*>(handle)->lock();
    }
}

inline void freestandingSyncUnlock(void*, void* handle) noexcept {
    if (handle != nullptr) {
        static_cast<spinlock*>(handle)->unlock();
    }
}

} // namespace backendDetail

// Builds a bare-metal backend over a caller-owned arena:
//   alloc  -> bump allocator (free is a no-op; realloc copies into new bump space)
//   sync   -> spinlocks allocated from the same arena
//   time   -> optional caller-supplied timeOps (left invalid when omitted)
//   thread -> unsupported (empty)
//   console/net -> empty, caller fills them if needed
inline backend makeFreestandingBackend(Byte* arena, Size arenaBytes,
                                       timeOps time = {}) noexcept {
    backend result{};
    if (arena == nullptr || arenaBytes == 0) {
        return result;
    }
    const UintPtr base = reinterpret_cast<UintPtr>(arena);
    const UintPtr alignMask =
        static_cast<UintPtr>(alignof(backendDetail::freestandingState) - 1u);
    const UintPtr aligned = (base + alignMask) & ~alignMask;
    if (aligned < base) {
        return result;
    }
    const Size lost = static_cast<Size>(aligned - base);
    if (lost >= arenaBytes) {
        return result;
    }
    const Size stateBytes =
        alignUp(sizeof(backendDetail::freestandingState), 16u);
    if (arenaBytes - lost <= stateBytes) {
        return result;
    }
    Byte* stateAddress = reinterpret_cast<Byte*>(aligned);
    auto* state =
        ftl::ConstructAt<backendDetail::freestandingState>(stateAddress);
    state->arena.init(stateAddress + stateBytes,
                      arenaBytes - lost - stateBytes);

    result.alloc.ctx = state;
    result.alloc.alloc = &backendDetail::freestandingAlloc;
    result.alloc.realloc = &backendDetail::freestandingRealloc;
    result.alloc.free = &backendDetail::freestandingFree;

    result.sync.ctx = state;
    result.sync.create = &backendDetail::freestandingSyncCreate;
    result.sync.destroy = &backendDetail::freestandingSyncDestroy;
    result.sync.lock = &backendDetail::freestandingSyncLock;
    result.sync.unlock = &backendDetail::freestandingSyncUnlock;

    result.time = time;
    return result;
}

} // namespace ftl::osdev
