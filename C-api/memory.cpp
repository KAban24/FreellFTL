#include "memory.h"

#include "../allocator.hpp"
#include "../mt.hpp"

namespace {

bool validAlignment(size_t alignment) noexcept {
    return alignment != 0u && (alignment & (alignment - 1u)) == 0u;
}

} // namespace

extern "C" {

void* ftlAlloc(size_t size, size_t alignment) {
    if (size == 0u || !validAlignment(alignment)) {
        return nullptr;
    }
    return ftl::mt::alloc(static_cast<ftl::Size>(size),
                          static_cast<ftl::Size>(alignment));
}

void* ftlAllocZeroed(size_t size, size_t alignment) {
    if (size == 0u || !validAlignment(alignment)) {
        return nullptr;
    }
    return ftl::mt::alloc_zeroed(static_cast<ftl::Size>(size),
                                 static_cast<ftl::Size>(alignment));
}

void* ftlRealloc(void* pointer, size_t oldSize, size_t newSize,
                 size_t alignment) {
    if (!validAlignment(alignment)) {
        return nullptr;
    }
    if (pointer == nullptr) {
        return ftlAlloc(newSize, alignment);
    }
    if (newSize == 0u) {
        ftl::mt::dealloc(pointer);
        return nullptr;
    }
    if (alignment <= ftl::kAllocAlignment) {
        return ftl::mt::realloc(pointer, static_cast<ftl::Size>(oldSize),
                                static_cast<ftl::Size>(newSize));
    }
    void* fresh = ftlAlloc(newSize, alignment);
    if (fresh == nullptr) {
        return nullptr;
    }
    const size_t copySize = oldSize < newSize ? oldSize : newSize;
    if (copySize != 0u) {
        ftl::mem::Copy(fresh, pointer, copySize);
    }
    ftl::mt::dealloc(pointer);
    return fresh;
}

void ftlFree(void* pointer) {
    ftl::mt::dealloc(pointer);
}

ftlStatus ftlAllocStatsGet(ftlAllocStats* outStats) {
    if (outStats == nullptr) {
        return ftlStatusInvalidArgument;
    }
    const ftl::AllocStats stats = ftl::mt::alloc_stats();
    outStats->liveBlocks = static_cast<size_t>(stats.LiveBlocks);
    outStats->liveBytes = static_cast<size_t>(stats.LiveBytes);
    outStats->peakLiveBytes = static_cast<size_t>(stats.PeakLiveBytes);
    outStats->totalAllocCalls = static_cast<size_t>(stats.TotalAllocCalls);
    outStats->totalFreeCalls = static_cast<size_t>(stats.TotalFreeCalls);
    outStats->smallSegments = static_cast<size_t>(stats.SmallSegments);
    outStats->arenas = static_cast<size_t>(stats.Arenas);
    outStats->largeBlocks = static_cast<size_t>(stats.LargeBlocks);
    outStats->largeReservedBytes =
        static_cast<size_t>(stats.LargeReservedBytes);
    return ftlStatusOk;
}

int ftlAllocValidate(void) {
    return ftl::mt::validate() ? 1 : 0;
}

void ftlAllocReportLeaks(void) {
    ftl::mt::report_leaks();
}

} // extern "C"
