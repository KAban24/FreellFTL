#include "os.h"
#include "internal.hpp"

#include "../osdev/backend.hpp"
#include "../osdev/host_backend.hpp"
#include "../osdev/net_facade.hpp"
#include "../sys.hpp"
#include "../time.hpp"

struct ftlOsPlatform {
    ftl::osdev::backend backend;
};

struct ftlOsNetServer {
    ftl::osdev::netFacade facade;
};

namespace {

template <typename To, typename From>
To castCallback(From function) noexcept {
    return reinterpret_cast<To>(function);
}

ftl::osdev::backend toBackend(const ftlOsBackend& source) noexcept {
    ftl::osdev::backend result{};
    result.alloc.ctx = source.alloc.ctx;
    result.alloc.alloc =
        castCallback<decltype(result.alloc.alloc)>(source.alloc.alloc);
    result.alloc.realloc =
        castCallback<decltype(result.alloc.realloc)>(source.alloc.realloc);
    result.alloc.free =
        castCallback<decltype(result.alloc.free)>(source.alloc.free);
    result.sync.ctx = source.sync.ctx;
    result.sync.create =
        castCallback<decltype(result.sync.create)>(source.sync.create);
    result.sync.destroy =
        castCallback<decltype(result.sync.destroy)>(source.sync.destroy);
    result.sync.lock =
        castCallback<decltype(result.sync.lock)>(source.sync.lock);
    result.sync.unlock =
        castCallback<decltype(result.sync.unlock)>(source.sync.unlock);
    result.thread.ctx = source.thread.ctx;
    result.thread.start =
        castCallback<decltype(result.thread.start)>(source.thread.start);
    result.thread.join =
        castCallback<decltype(result.thread.join)>(source.thread.join);
    result.thread.detach =
        castCallback<decltype(result.thread.detach)>(source.thread.detach);
    result.thread.yield =
        castCallback<decltype(result.thread.yield)>(source.thread.yield);
    result.time.ctx = source.time.ctx;
    result.time.nowNs =
        castCallback<decltype(result.time.nowNs)>(source.time.nowNs);
    result.time.sleepNs =
        castCallback<decltype(result.time.sleepNs)>(source.time.sleepNs);
    result.console.ctx = source.console.ctx;
    result.console.write =
        castCallback<decltype(result.console.write)>(source.console.write);
    result.net.driverCtx = source.net.driverCtx;
    result.net.ops.tx =
        castCallback<decltype(result.net.ops.tx)>(source.net.ops.tx);
    result.net.ops.rx =
        castCallback<decltype(result.net.ops.rx)>(source.net.ops.rx);
    result.net.ops.poll =
        castCallback<decltype(result.net.ops.poll)>(source.net.ops.poll);
    result.net.ops.close =
        castCallback<decltype(result.net.ops.close)>(source.net.ops.close);
    result.net.mtu = source.net.mtu;
    for (ftl::Size i = 0u; i < 6u; ++i) {
        result.net.mac[i] = source.net.mac[i];
    }
    return result;
}

ftlOsBackend toCBackend(const ftl::osdev::backend& source) noexcept {
    ftlOsBackend result{};
    result.alloc.ctx = source.alloc.ctx;
    result.alloc.alloc =
        castCallback<decltype(result.alloc.alloc)>(source.alloc.alloc);
    result.alloc.realloc =
        castCallback<decltype(result.alloc.realloc)>(source.alloc.realloc);
    result.alloc.free =
        castCallback<decltype(result.alloc.free)>(source.alloc.free);
    result.sync.ctx = source.sync.ctx;
    result.sync.create =
        castCallback<decltype(result.sync.create)>(source.sync.create);
    result.sync.destroy =
        castCallback<decltype(result.sync.destroy)>(source.sync.destroy);
    result.sync.lock =
        castCallback<decltype(result.sync.lock)>(source.sync.lock);
    result.sync.unlock =
        castCallback<decltype(result.sync.unlock)>(source.sync.unlock);
    result.thread.ctx = source.thread.ctx;
    result.thread.start =
        castCallback<decltype(result.thread.start)>(source.thread.start);
    result.thread.join =
        castCallback<decltype(result.thread.join)>(source.thread.join);
    result.thread.detach =
        castCallback<decltype(result.thread.detach)>(source.thread.detach);
    result.thread.yield =
        castCallback<decltype(result.thread.yield)>(source.thread.yield);
    result.time.ctx = source.time.ctx;
    result.time.nowNs =
        castCallback<decltype(result.time.nowNs)>(source.time.nowNs);
    result.time.sleepNs =
        castCallback<decltype(result.time.sleepNs)>(source.time.sleepNs);
    result.console.ctx = source.console.ctx;
    result.console.write =
        castCallback<decltype(result.console.write)>(source.console.write);
    result.net.driverCtx = source.net.driverCtx;
    result.net.ops.tx =
        castCallback<decltype(result.net.ops.tx)>(source.net.ops.tx);
    result.net.ops.rx =
        castCallback<decltype(result.net.ops.rx)>(source.net.ops.rx);
    result.net.ops.poll =
        castCallback<decltype(result.net.ops.poll)>(source.net.ops.poll);
    result.net.ops.close =
        castCallback<decltype(result.net.ops.close)>(source.net.ops.close);
    result.net.mtu = source.net.mtu;
    for (ftl::Size i = 0u; i < 6u; ++i) {
        result.net.mac[i] = source.net.mac[i];
    }
    return result;
}

ftl::osdev::netEndpoint toEndpoint(const ftlOsNetEndpoint& source) noexcept {
    ftl::osdev::netEndpoint result{};
    result.ipv4Host = source.ipv4Host;
    result.port = source.port;
    result.proto = source.proto;
    return result;
}

void fillEndpoint(ftlOsNetEndpoint* destination,
                  const ftl::osdev::netEndpoint& source) noexcept {
    if (destination == nullptr) {
        return;
    }
    destination->ipv4Host = source.ipv4Host;
    destination->port = source.port;
    destination->proto = source.proto;
}

} // namespace

extern "C" {

ftlOsPlatform* ftlOsPlatformCreate(void) {
    ftlOsPlatform* platform = ftlCapi::createObject<ftlOsPlatform>();
    if (platform == nullptr) {
        return nullptr;
    }
    platform->backend = ftl::osdev::makeHostBackend();
    return platform;
}

void ftlOsPlatformDestroy(ftlOsPlatform* platform) {
    ftlCapi::destroyObject(platform);
}

ftlStatus ftlOsPlatformUseHostBackend(ftlOsPlatform* platform) {
    if (platform == nullptr) {
        return ftlStatusInvalidArgument;
    }
    platform->backend = ftl::osdev::makeHostBackend();
    return platform->backend.isValid() ? ftlStatusOk : ftlStatusNotSupported;
}

ftlStatus ftlOsPlatformUseFreestandingBackend(ftlOsPlatform* platform,
                                              void* arena, size_t arenaSize) {
    if (platform == nullptr || arena == nullptr || arenaSize == 0u) {
        return ftlStatusInvalidArgument;
    }
    platform->backend = ftl::osdev::makeFreestandingBackend(
        static_cast<ftl::Byte*>(arena),
        static_cast<ftl::Size>(arenaSize));
    return platform->backend.alloc.isValid() ? ftlStatusOk
                                             : ftlStatusOutOfMemory;
}

ftlStatus ftlOsPlatformSetBackend(ftlOsPlatform* platform,
                                  const ftlOsBackend* backend) {
    if (platform == nullptr || backend == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::osdev::backend converted = toBackend(*backend);
    if (!converted.alloc.isValid()) {
        return ftlStatusInvalidArgument;
    }
    platform->backend = converted;
    return ftlStatusOk;
}

ftlStatus ftlOsPlatformGetBackend(const ftlOsPlatform* platform,
                                  ftlOsBackend* outBackend) {
    if (platform == nullptr || outBackend == nullptr) {
        return ftlStatusInvalidArgument;
    }
    *outBackend = toCBackend(platform->backend);
    return ftlStatusOk;
}

int ftlOsPlatformIsValid(const ftlOsPlatform* platform) {
    return platform != nullptr && platform->backend.alloc.isValid() ? 1 : 0;
}

void* ftlOsPlatformAlloc(ftlOsPlatform* platform, size_t size,
                         size_t alignment) {
    if (platform == nullptr || !platform->backend.alloc.isValid()) {
        return nullptr;
    }
    return platform->backend.alloc.alloc(
        platform->backend.alloc.ctx, static_cast<ftl::Size>(size),
        static_cast<ftl::Size>(alignment));
}

void* ftlOsPlatformRealloc(ftlOsPlatform* platform, void* pointer,
                           size_t oldSize, size_t newSize, size_t alignment) {
    if (platform == nullptr || !platform->backend.alloc.isValid()) {
        return nullptr;
    }
    if (platform->backend.alloc.realloc != nullptr) {
        return platform->backend.alloc.realloc(
            platform->backend.alloc.ctx, pointer,
            static_cast<ftl::Size>(oldSize), static_cast<ftl::Size>(newSize),
            static_cast<ftl::Size>(alignment));
    }
    if (newSize == 0u) {
        platform->backend.alloc.free(platform->backend.alloc.ctx, pointer);
        return nullptr;
    }
    void* fresh = platform->backend.alloc.alloc(
        platform->backend.alloc.ctx, static_cast<ftl::Size>(newSize),
        static_cast<ftl::Size>(alignment));
    if (fresh == nullptr) {
        return nullptr;
    }
    if (pointer != nullptr && oldSize != 0u) {
        const size_t copySize = oldSize < newSize ? oldSize : newSize;
        ftl::mem::Copy(fresh, pointer, copySize);
    }
    if (pointer != nullptr) {
        platform->backend.alloc.free(platform->backend.alloc.ctx, pointer);
    }
    return fresh;
}

void ftlOsPlatformFree(ftlOsPlatform* platform, void* pointer) {
    if (platform == nullptr || pointer == nullptr ||
        !platform->backend.alloc.isValid()) {
        return;
    }
    platform->backend.alloc.free(platform->backend.alloc.ctx, pointer);
}

void* ftlOsPlatformSyncCreate(ftlOsPlatform* platform) {
    if (platform == nullptr || !platform->backend.sync.isValid()) {
        return nullptr;
    }
    return platform->backend.sync.create(platform->backend.sync.ctx);
}

void ftlOsPlatformSyncDestroy(ftlOsPlatform* platform, void* handle) {
    if (platform == nullptr || handle == nullptr ||
        !platform->backend.sync.isValid()) {
        return;
    }
    platform->backend.sync.destroy(platform->backend.sync.ctx, handle);
}

void ftlOsPlatformSyncLock(ftlOsPlatform* platform, void* handle) {
    if (platform == nullptr || handle == nullptr ||
        !platform->backend.sync.isValid()) {
        return;
    }
    platform->backend.sync.lock(platform->backend.sync.ctx, handle);
}

void ftlOsPlatformSyncUnlock(ftlOsPlatform* platform, void* handle) {
    if (platform == nullptr || handle == nullptr ||
        !platform->backend.sync.isValid()) {
        return;
    }
    platform->backend.sync.unlock(platform->backend.sync.ctx, handle);
}

ftlStatus ftlOsPlatformThreadStart(ftlOsPlatform* platform,
                                   ftlOsTaskFn function, void* context,
                                   void** outHandle) {
    if (platform == nullptr || function == nullptr || outHandle == nullptr) {
        return ftlStatusInvalidArgument;
    }
    if (!platform->backend.thread.isValid()) {
        return ftlStatusNotSupported;
    }
    *outHandle = nullptr;
    const bool started = platform->backend.thread.start(
        platform->backend.thread.ctx,
        castCallback<void (*)(void*) noexcept>(function), context,
        outHandle);
    return started ? ftlStatusOk : ftlStatusOutOfMemory;
}

ftlStatus ftlOsPlatformThreadJoin(ftlOsPlatform* platform, void* handle) {
    if (platform == nullptr || handle == nullptr) {
        return ftlStatusInvalidArgument;
    }
    if (platform->backend.thread.join == nullptr) {
        return ftlStatusNotSupported;
    }
    return platform->backend.thread.join(platform->backend.thread.ctx, handle)
               ? ftlStatusOk
               : ftlStatusIoError;
}

void ftlOsPlatformThreadDetach(ftlOsPlatform* platform, void* handle) {
    if (platform == nullptr || handle == nullptr ||
        platform->backend.thread.detach == nullptr) {
        return;
    }
    platform->backend.thread.detach(platform->backend.thread.ctx, handle);
}

void ftlOsPlatformThreadYield(ftlOsPlatform* platform) {
    if (platform == nullptr || platform->backend.thread.yield == nullptr) {
        return;
    }
    platform->backend.thread.yield(platform->backend.thread.ctx);
}

uint64_t ftlOsPlatformNowNs(ftlOsPlatform* platform) {
    if (platform == nullptr || platform->backend.time.nowNs == nullptr) {
        return 0u;
    }
    return platform->backend.time.nowNs(platform->backend.time.ctx);
}

void ftlOsPlatformSleepNs(ftlOsPlatform* platform, uint64_t nanoseconds) {
    if (platform == nullptr || platform->backend.time.sleepNs == nullptr) {
        return;
    }
    platform->backend.time.sleepNs(platform->backend.time.ctx, nanoseconds);
}

void ftlOsPlatformConsoleWrite(ftlOsPlatform* platform, const char* data,
                               size_t size) {
    if (platform == nullptr || data == nullptr || size == 0u ||
        platform->backend.console.write == nullptr) {
        return;
    }
    platform->backend.console.write(platform->backend.console.ctx, data,
                                    static_cast<ftl::Size>(size));
}

ftlStatus ftlTimeNowNs(uint64_t* outNanoseconds) {
    if (outNanoseconds == nullptr) {
        return ftlStatusInvalidArgument;
    }
    *outNanoseconds =
        static_cast<uint64_t>(ftl::time::MonotonicNowNs());
    return ftlStatusOk;
}

ftlStatus ftlTimeSleepNs(uint64_t nanoseconds) {
    if (nanoseconds != 0u) {
        ftl::time::sleep::pure(static_cast<ftl::Uint64>(nanoseconds));
    }
    return ftlStatusOk;
}

ftlStatus ftlConsoleWrite(const char* data, size_t size) {
    if (data == nullptr && size != 0u) {
        return ftlStatusInvalidArgument;
    }
    if (size == 0u) {
        return ftlStatusOk;
    }
    ftl::Size offset = 0u;
    while (offset < static_cast<ftl::Size>(size)) {
        const long written = ftl::sys::WriteFd(
            1, data + offset, static_cast<ftl::Size>(size) - offset);
        if (written <= 0) {
            return ftlStatusIoError;
        }
        const ftl::Size step = static_cast<ftl::Size>(written);
        if (step > static_cast<ftl::Size>(size) - offset) {
            return ftlStatusIoError;
        }
        offset += step;
    }
    return ftlStatusOk;
}

ftlOsNetServer* ftlOsNetServerCreate(void) {
    return ftlCapi::createObject<ftlOsNetServer>();
}

void ftlOsNetServerDestroy(ftlOsNetServer* server) {
    if (server != nullptr) {
        (void)server->facade.stop();
    }
    ftlCapi::destroyObject(server);
}

ftlStatus ftlOsNetServerSetDriver(ftlOsNetServer* server,
                                  const ftlOsNetBinding* binding) {
    if (server == nullptr || binding == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::osdev::netBackendBinding converted{};
    converted.driverCtx = binding->driverCtx;
    converted.ops.tx =
        castCallback<decltype(converted.ops.tx)>(binding->ops.tx);
    converted.ops.rx =
        castCallback<decltype(converted.ops.rx)>(binding->ops.rx);
    converted.ops.poll =
        castCallback<decltype(converted.ops.poll)>(binding->ops.poll);
    converted.ops.close =
        castCallback<decltype(converted.ops.close)>(binding->ops.close);
    converted.mtu = binding->mtu == 0u ? 1500u : binding->mtu;
    for (ftl::Size i = 0u; i < 6u; ++i) {
        converted.mac[i] = binding->mac[i];
    }
    if (!converted.isValid()) {
        return ftlStatusInvalidArgument;
    }
    server->facade.set.bind(converted);
    return ftlStatusOk;
}

ftlStatus ftlOsNetServerSetPort(ftlOsNetServer* server, uint16_t port) {
    if (server == nullptr) {
        return ftlStatusInvalidArgument;
    }
    server->facade.set.port(port);
    return ftlStatusOk;
}

ftlStatus ftlOsNetServerSetWorkers(ftlOsNetServer* server, uint32_t count) {
    if (server == nullptr || count == 0u) {
        return ftlStatusInvalidArgument;
    }
    return ftlStatusNotSupported;
}

ftlStatus ftlOsNetServerSetBacklog(ftlOsNetServer* server, uint32_t backlog) {
    if (server == nullptr || backlog == 0u) {
        return ftlStatusInvalidArgument;
    }
    return ftlStatusNotSupported;
}

ftlStatus ftlOsNetServerSetMtu(ftlOsNetServer* server, uint16_t mtu) {
    if (server == nullptr || mtu == 0u) {
        return ftlStatusInvalidArgument;
    }
    server->facade.set.mtu(mtu);
    return ftlStatusOk;
}

ftlStatus ftlOsNetServerSetMaxFrame(ftlOsNetServer* server, uint16_t bytes) {
    if (server == nullptr ||
        bytes < static_cast<uint16_t>(ftl::osdev::kNetHeaderSize) ||
        bytes > static_cast<uint16_t>(ftl::osdev::kNetBufferCapacity)) {
        return ftlStatusInvalidArgument;
    }
    server->facade.set.maxFrame(bytes);
    return ftlStatusOk;
}

ftlStatus ftlOsNetServerStart(ftlOsNetServer* server) {
    if (server == nullptr) {
        return ftlStatusInvalidArgument;
    }
    if (!server->facade.start()) {
        return ftlStatusInvalidArgument;
    }
    return ftlStatusOk;
}

ftlStatus ftlOsNetServerStop(ftlOsNetServer* server) {
    if (server == nullptr) {
        return ftlStatusInvalidArgument;
    }
    (void)server->facade.stop();
    return ftlStatusOk;
}

int ftlOsNetServerIsRunning(const ftlOsNetServer* server) {
    return server != nullptr && server->facade.isActive() ? 1 : 0;
}

int ftlOsNetServerUpdate(ftlOsNetServer* server) {
    return server != nullptr && server->facade.update() ? 1 : 0;
}

ftlStatus ftlOsNetServerSendPacket(ftlOsNetServer* server,
                                   const ftlOsNetEndpoint* target,
                                   uint16_t type, uint8_t flags,
                                   const void* payload, size_t size) {
    if (server == nullptr || target == nullptr ||
        (payload == nullptr && size != 0u)) {
        return ftlStatusInvalidArgument;
    }
    const ftl::osdev::netEndpoint endpoint = toEndpoint(*target);
    if (!server->facade.sendPacket(endpoint, type, flags, payload,
                                   static_cast<ftl::usize>(size))) {
        return ftlStatusIoError;
    }
    return ftlStatusOk;
}

int ftlOsNetServerCheckPacket(ftlOsNetServer* server,
                              const ftlOsNetEndpoint* target,
                              ftlOsNetEndpoint* outFrom, uint16_t* outType,
                              uint8_t* outFlags, void* out, size_t capacity,
                              size_t* outLength) {
    if (server == nullptr || target == nullptr) {
        return 0;
    }
    ftl::osdev::netEndpoint from{};
    ftl::osdev::netEndpoint source = toEndpoint(*target);
    uint16_t type = 0u;
    uint8_t flags = 0u;
    ftl::usize length = 0u;
    const bool ok = server->facade.checkPacket(
        source, &from, outType != nullptr ? &type : nullptr,
        outFlags != nullptr ? &flags : nullptr, out,
        static_cast<ftl::usize>(capacity),
        outLength != nullptr ? &length : nullptr);
    if (!ok) {
        if (outLength != nullptr) {
            const ftl::osdev::netReceiveStatus last =
                server->facade.lastReceiveStatus();
            *outLength =
                (last == ftl::osdev::netReceiveStatus::bufferTooSmall ||
                 last == ftl::osdev::netReceiveStatus::invalid)
                    ? static_cast<size_t>(length)
                    : 0u;
        }
        return 0;
    }
    if (outFrom != nullptr) {
        fillEndpoint(outFrom, from);
    }
    if (outType != nullptr) {
        *outType = type;
    }
    if (outFlags != nullptr) {
        *outFlags = flags;
    }
    if (outLength != nullptr) {
        *outLength = static_cast<size_t>(length);
    }
    return 1;
}

ftlStatus ftlOsNetServerWaitPacket(ftlOsNetServer* server,
                                   const ftlOsNetEndpoint* target,
                                   ftlOsNetEndpoint* outFrom,
                                   uint16_t* outType, uint8_t* outFlags,
                                   void* out, size_t capacity,
                                   size_t* outLength, uint32_t timeoutMs) {
    if (server == nullptr || target == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::osdev::netEndpoint from{};
    ftl::osdev::netEndpoint source = toEndpoint(*target);
    uint16_t type = 0u;
    uint8_t flags = 0u;
    ftl::usize length = 0u;
    const bool ok = server->facade.waitPacket(
        source, &from, outType != nullptr ? &type : nullptr,
        outFlags != nullptr ? &flags : nullptr, out,
        static_cast<ftl::usize>(capacity),
        outLength != nullptr ? &length : nullptr, timeoutMs);
    if (!ok) {
        const ftl::osdev::netReceiveStatus last =
            server->facade.lastReceiveStatus();
        if (last == ftl::osdev::netReceiveStatus::bufferTooSmall) {
            if (outLength != nullptr) {
                *outLength = static_cast<size_t>(length);
            }
            return ftlStatusBufferTooSmall;
        }
        if (last == ftl::osdev::netReceiveStatus::invalid) {
            if (outLength != nullptr) {
                *outLength = static_cast<size_t>(length);
            }
            return ftlStatusInvalidArgument;
        }
        if (outLength != nullptr) {
            *outLength = 0u;
        }
        return timeoutMs == 0u ? ftlStatusWouldBlock : ftlStatusTimeout;
    }
    if (outFrom != nullptr) {
        fillEndpoint(outFrom, from);
    }
    if (outType != nullptr) {
        *outType = type;
    }
    if (outFlags != nullptr) {
        *outFlags = flags;
    }
    if (outLength != nullptr) {
        *outLength = static_cast<size_t>(length);
    }
    return ftlStatusOk;
}

int ftlOsNetServerCheckAny(ftlOsNetServer* server,
                           ftlOsNetEndpoint* outFrom, uint16_t* outType,
                           uint8_t* outFlags, void* out, size_t capacity,
                           size_t* outLength) {
    if (server == nullptr) {
        return 0;
    }
    ftl::osdev::netEndpoint from{};
    uint16_t type = 0u;
    uint8_t flags = 0u;
    ftl::usize length = 0u;
    const bool ok = server->facade.checkPacket(
        &from, outType != nullptr ? &type : nullptr,
        outFlags != nullptr ? &flags : nullptr, out,
        static_cast<ftl::usize>(capacity),
        outLength != nullptr ? &length : nullptr);
    if (!ok) {
        if (outLength != nullptr) {
            const ftl::osdev::netReceiveStatus last =
                server->facade.lastReceiveStatus();
            *outLength =
                (last == ftl::osdev::netReceiveStatus::bufferTooSmall ||
                 last == ftl::osdev::netReceiveStatus::invalid)
                    ? static_cast<size_t>(length)
                    : 0u;
        }
        return 0;
    }
    if (outFrom != nullptr) {
        fillEndpoint(outFrom, from);
    }
    if (outType != nullptr) {
        *outType = type;
    }
    if (outFlags != nullptr) {
        *outFlags = flags;
    }
    if (outLength != nullptr) {
        *outLength = static_cast<size_t>(length);
    }
    return 1;
}

ftlStatus ftlOsNetServerWaitAny(ftlOsNetServer* server,
                                ftlOsNetEndpoint* outFrom, uint16_t* outType,
                                uint8_t* outFlags, void* out,
                                size_t capacity, size_t* outLength,
                                uint32_t timeoutMs) {
    if (server == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::osdev::netEndpoint from{};
    uint16_t type = 0u;
    uint8_t flags = 0u;
    ftl::usize length = 0u;
    const bool ok = server->facade.waitPacket(
        &from, outType != nullptr ? &type : nullptr,
        outFlags != nullptr ? &flags : nullptr, out,
        static_cast<ftl::usize>(capacity),
        outLength != nullptr ? &length : nullptr, timeoutMs);
    if (!ok) {
        const ftl::osdev::netReceiveStatus last =
            server->facade.lastReceiveStatus();
        if (last == ftl::osdev::netReceiveStatus::bufferTooSmall) {
            if (outLength != nullptr) {
                *outLength = static_cast<size_t>(length);
            }
            return ftlStatusBufferTooSmall;
        }
        if (last == ftl::osdev::netReceiveStatus::invalid) {
            if (outLength != nullptr) {
                *outLength = static_cast<size_t>(length);
            }
            return ftlStatusInvalidArgument;
        }
        if (outLength != nullptr) {
            *outLength = 0u;
        }
        return timeoutMs == 0u ? ftlStatusWouldBlock : ftlStatusTimeout;
    }
    if (outFrom != nullptr) {
        fillEndpoint(outFrom, from);
    }
    if (outType != nullptr) {
        *outType = type;
    }
    if (outFlags != nullptr) {
        *outFlags = flags;
    }
    if (outLength != nullptr) {
        *outLength = static_cast<size_t>(length);
    }
    return ftlStatusOk;
}

} // extern "C"
