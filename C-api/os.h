#ifndef FTL_C_OS_H
#define FTL_C_OS_H

#include "types.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ftlOsAllocOps {
    void* ctx;
    void* (*alloc)(void* ctx, size_t size, size_t alignment);
    void* (*realloc)(void* ctx, void* pointer, size_t oldSize, size_t newSize,
                     size_t alignment);
    void (*free)(void* ctx, void* pointer);
} ftlOsAllocOps;

typedef struct ftlOsSyncOps {
    void* ctx;
    void* (*create)(void* ctx);
    void (*destroy)(void* ctx, void* handle);
    void (*lock)(void* ctx, void* handle);
    void (*unlock)(void* ctx, void* handle);
} ftlOsSyncOps;

typedef struct ftlOsThreadOps {
    void* ctx;
    bool (*start)(void* ctx, void (*entry)(void*), void* argument,
                  void** outHandle);
    bool (*join)(void* ctx, void* handle);
    void (*detach)(void* ctx, void* handle);
    void (*yield)(void* ctx);
} ftlOsThreadOps;

typedef struct ftlOsTimeOps {
    void* ctx;
    uint64_t (*nowNs)(void* ctx);
    void (*sleepNs)(void* ctx, uint64_t nanoseconds);
} ftlOsTimeOps;

typedef struct ftlOsConsoleOps {
    void* ctx;
    void (*write)(void* ctx, const char* data, size_t size);
} ftlOsConsoleOps;

typedef struct ftlOsNetDriverOps {
    int32_t (*tx)(void* ctx, const void* data, size_t size);
    int32_t (*rx)(void* ctx, void* out, size_t capacity);
    int32_t (*poll)(void* ctx, uint32_t timeoutMs);
    void (*close)(void* ctx);
} ftlOsNetDriverOps;

typedef struct ftlOsNetBinding {
    void* driverCtx;
    ftlOsNetDriverOps ops;
    uint32_t mtu;
    uint8_t mac[6];
} ftlOsNetBinding;

typedef struct ftlOsBackend {
    ftlOsAllocOps alloc;
    ftlOsSyncOps sync;
    ftlOsThreadOps thread;
    ftlOsTimeOps time;
    ftlOsConsoleOps console;
    ftlOsNetBinding net;
} ftlOsBackend;

typedef struct ftlOsPlatform ftlOsPlatform;

typedef void (*ftlOsTaskFn)(void* context);

typedef struct ftlOsNetEndpoint {
    uint32_t ipv4Host;
    uint16_t port;
    uint8_t proto;
} ftlOsNetEndpoint;

typedef struct ftlOsNetServer ftlOsNetServer;

ftlOsPlatform* ftlOsPlatformCreate(void);
void ftlOsPlatformDestroy(ftlOsPlatform* platform);
ftlStatus ftlOsPlatformUseHostBackend(ftlOsPlatform* platform);
ftlStatus ftlOsPlatformUseFreestandingBackend(ftlOsPlatform* platform,
                                              void* arena, size_t arenaSize);
ftlStatus ftlOsPlatformSetBackend(ftlOsPlatform* platform,
                                  const ftlOsBackend* backend);
ftlStatus ftlOsPlatformGetBackend(const ftlOsPlatform* platform,
                                  ftlOsBackend* outBackend);
int ftlOsPlatformIsValid(const ftlOsPlatform* platform);
void* ftlOsPlatformAlloc(ftlOsPlatform* platform, size_t size, size_t alignment);
void* ftlOsPlatformRealloc(ftlOsPlatform* platform, void* pointer,
                           size_t oldSize, size_t newSize, size_t alignment);
void ftlOsPlatformFree(ftlOsPlatform* platform, void* pointer);
void* ftlOsPlatformSyncCreate(ftlOsPlatform* platform);
void ftlOsPlatformSyncDestroy(ftlOsPlatform* platform, void* handle);
void ftlOsPlatformSyncLock(ftlOsPlatform* platform, void* handle);
void ftlOsPlatformSyncUnlock(ftlOsPlatform* platform, void* handle);
ftlStatus ftlOsPlatformThreadStart(ftlOsPlatform* platform, ftlOsTaskFn function,
                                   void* context, void** outHandle);
ftlStatus ftlOsPlatformThreadJoin(ftlOsPlatform* platform, void* handle);
void ftlOsPlatformThreadDetach(ftlOsPlatform* platform, void* handle);
void ftlOsPlatformThreadYield(ftlOsPlatform* platform);
uint64_t ftlOsPlatformNowNs(ftlOsPlatform* platform);
void ftlOsPlatformSleepNs(ftlOsPlatform* platform, uint64_t nanoseconds);
void ftlOsPlatformConsoleWrite(ftlOsPlatform* platform, const char* data,
                               size_t size);

ftlStatus ftlTimeNowNs(uint64_t* outNanoseconds);
ftlStatus ftlTimeSleepNs(uint64_t nanoseconds);
ftlStatus ftlConsoleWrite(const char* data, size_t size);

ftlOsNetServer* ftlOsNetServerCreate(void);
void ftlOsNetServerDestroy(ftlOsNetServer* server);
ftlStatus ftlOsNetServerSetDriver(ftlOsNetServer* server,
                                  const ftlOsNetBinding* binding);
ftlStatus ftlOsNetServerSetPort(ftlOsNetServer* server, uint16_t port);
ftlStatus ftlOsNetServerSetWorkers(ftlOsNetServer* server, uint32_t count);
ftlStatus ftlOsNetServerSetBacklog(ftlOsNetServer* server, uint32_t backlog);
ftlStatus ftlOsNetServerSetMtu(ftlOsNetServer* server, uint16_t mtu);
ftlStatus ftlOsNetServerSetMaxFrame(ftlOsNetServer* server, uint16_t bytes);
ftlStatus ftlOsNetServerStart(ftlOsNetServer* server);
ftlStatus ftlOsNetServerStop(ftlOsNetServer* server);
int ftlOsNetServerIsRunning(const ftlOsNetServer* server);
int ftlOsNetServerUpdate(ftlOsNetServer* server);
ftlStatus ftlOsNetServerSendPacket(ftlOsNetServer* server,
                                   const ftlOsNetEndpoint* target,
                                   uint16_t type, uint8_t flags,
                                   const void* payload, size_t size);
int ftlOsNetServerCheckPacket(ftlOsNetServer* server,
                              const ftlOsNetEndpoint* target,
                              ftlOsNetEndpoint* outFrom, uint16_t* outType,
                              uint8_t* outFlags, void* out, size_t capacity,
                              size_t* outLength);
ftlStatus ftlOsNetServerWaitPacket(ftlOsNetServer* server,
                                   const ftlOsNetEndpoint* target,
                                   ftlOsNetEndpoint* outFrom,
                                   uint16_t* outType, uint8_t* outFlags,
                                   void* out, size_t capacity,
                                   size_t* outLength, uint32_t timeoutMs);
int ftlOsNetServerCheckAny(ftlOsNetServer* server,
                           ftlOsNetEndpoint* outFrom, uint16_t* outType,
                           uint8_t* outFlags, void* out, size_t capacity,
                           size_t* outLength);
ftlStatus ftlOsNetServerWaitAny(ftlOsNetServer* server,
                                ftlOsNetEndpoint* outFrom, uint16_t* outType,
                                uint8_t* outFlags, void* out,
                                size_t capacity, size_t* outLength,
                                uint32_t timeoutMs);

#ifdef __cplusplus
}
#endif

#endif
