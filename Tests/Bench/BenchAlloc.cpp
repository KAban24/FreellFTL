// Allocator churn comparison: FTL mt allocator vs libc malloc vs mimalloc.
// Select exactly one variant:
//   -DALLOC_VARIANT_FTL      (link ftl_core: allocator.cpp + mt.cpp)
//   -DALLOC_VARIANT_MALLOC
//   -DALLOC_VARIANT_MIMALLOC (link libmimalloc)

#if defined(ALLOC_VARIANT_FTL)
#  include "mt.hpp"
#elif defined(ALLOC_VARIANT_MIMALLOC)
#  include <mimalloc.h>
#else
#  include <cstdlib>
#endif

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#ifndef ALLOC_LABEL
#  define ALLOC_LABEL "unlabeled"
#endif

namespace {

volatile std::uint64_t gSink = 0;

inline std::uint64_t Mix(std::uint64_t hash, std::uint64_t value) {
    hash ^= value + 0x9E3779B97F4A7C15ULL + (hash << 6) + (hash >> 2);
    return hash;
}

inline void* AllocBytes(std::size_t size) noexcept {
#if defined(ALLOC_VARIANT_FTL)
    return ftl::mt::alloc(size, 16);
#elif defined(ALLOC_VARIANT_MIMALLOC)
    return mi_malloc(size);
#else
    return std::malloc(size);
#endif
}

inline void FreeBytes(void* pointer) noexcept {
#if defined(ALLOC_VARIANT_FTL)
    ftl::mt::dealloc(pointer);
#elif defined(ALLOC_VARIANT_MIMALLOC)
    mi_free(pointer);
#else
    std::free(pointer);
#endif
}

constexpr std::size_t kSlots = 1024;
constexpr std::size_t kRounds = 768;
constexpr std::size_t kSingleOps = 1048576;

std::uint64_t RunBatchChurn() {
    std::vector<void*> pointers(kSlots, nullptr);
    std::uint64_t checksum = 0xCBF29CE484222325ULL;
    for (std::size_t round = 0; round < kRounds; ++round) {
        for (std::size_t i = 0; i < kSlots; ++i) {
            const std::size_t size =
                16u + ((i * 29u + round * 13u) % 240u & ~std::size_t{7});
            unsigned char* bytes =
                static_cast<unsigned char*>(AllocBytes(size));
            if (bytes == nullptr) {
                std::fprintf(stderr, "allocation failed\n");
                std::exit(2);
            }
            bytes[0] = static_cast<unsigned char>((i + round) & 255u);
            bytes[size - 1] =
                static_cast<unsigned char>((i * 7u + round * 3u) & 255u);
            pointers[i] = bytes;
        }
        for (std::size_t i = 0; i < kSlots; ++i) {
            unsigned char* bytes = static_cast<unsigned char*>(pointers[i]);
            const std::size_t size =
                16u + ((i * 29u + round * 13u) % 240u & ~std::size_t{7});
            checksum = Mix(checksum, bytes[0]);
            checksum = Mix(checksum, bytes[size - 1]);
            FreeBytes(bytes);
            pointers[i] = nullptr;
        }
    }
    gSink = checksum;
    return checksum;
}

std::uint64_t RunSingleChurn() {
    std::uint64_t checksum = 0xCBF29CE484222325ULL;
    for (std::size_t i = 0; i < kSingleOps; ++i) {
        const std::size_t size = 8u + ((i * 37u) % 1016u & ~std::size_t{7});
        unsigned char* bytes = static_cast<unsigned char*>(AllocBytes(size));
        if (bytes == nullptr) {
            std::fprintf(stderr, "allocation failed\n");
            std::exit(2);
        }
        bytes[0] = static_cast<unsigned char>(i & 255u);
        bytes[size - 1] = static_cast<unsigned char>((i >> 8u) & 255u);
        checksum = Mix(checksum, bytes[0]);
        checksum = Mix(checksum, bytes[size - 1]);
        FreeBytes(bytes);
    }
    gSink = checksum;
    return checksum;
}

void Bench(const char* name, std::uint64_t ops, int trials,
           std::uint64_t (*workload)()) {
    (void)workload();
    std::vector<double> samples;
    samples.reserve(static_cast<std::size_t>(trials));
    std::uint64_t checksum = 0;
    for (int trial = 0; trial < trials; ++trial) {
        const auto start = std::chrono::steady_clock::now();
        const std::uint64_t result = workload();
        const auto end = std::chrono::steady_clock::now();
        if (trial == 0) {
            checksum = result;
        } else if (result != checksum) {
            std::fprintf(stderr, "checksum mismatch\n");
            std::exit(3);
        }
        const double ns =
            std::chrono::duration<double, std::nano>(end - start).count();
        samples.push_back(ns / static_cast<double>(ops));
    }
    std::sort(samples.begin(), samples.end());
    const double best = samples.front();
    const double median = samples[samples.size() / 2];
    std::printf(
        "LIB_ALLOC label=%s workload=%s ops=%llu trials=%d best_ns_op=%.4f "
        "median_ns_op=%.4f median_mops=%.3f checksum=0x%016llx\n",
        ALLOC_LABEL, name, static_cast<unsigned long long>(ops), trials,
        best, median, 1000.0 / median,
        static_cast<unsigned long long>(checksum));
}

} // namespace

int main(int argc, char** argv) {
    int trials = 7;
    if (argc > 1) {
        trials = std::atoi(argv[1]);
        if (trials < 1) {
            trials = 7;
        }
    }
    const std::uint64_t batchOps =
        static_cast<std::uint64_t>(kSlots * kRounds);
    Bench("batch_churn", batchOps, trials, RunBatchChurn);
    Bench("single_churn", static_cast<std::uint64_t>(kSingleOps), trials,
          RunSingleChurn);
    return 0;
}
