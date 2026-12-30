#ifndef FTL_C_MEMORY_H
#define FTL_C_MEMORY_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ftlAllocStats {
    size_t liveBlocks;
    size_t liveBytes;
    size_t peakLiveBytes;
    size_t totalAllocCalls;
    size_t totalFreeCalls;
    size_t smallSegments;
    size_t arenas;
    size_t largeBlocks;
    size_t largeReservedBytes;
} ftlAllocStats;

void* ftlAlloc(size_t size, size_t alignment);
void* ftlAllocZeroed(size_t size, size_t alignment);
void* ftlRealloc(void* pointer, size_t oldSize, size_t newSize, size_t alignment);
void ftlFree(void* pointer);
ftlStatus ftlAllocStatsGet(ftlAllocStats* outStats);
int ftlAllocValidate(void);
void ftlAllocReportLeaks(void);

#ifdef __cplusplus
}
#endif

#endif
