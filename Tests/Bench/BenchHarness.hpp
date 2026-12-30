#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>
#if defined(__linux__)
#include <sched.h>
#endif

namespace ftlbench {

// Reportable minimum. Multithreaded cases show transient 2-6x spikes in
// early trials (frequency ramp, first-touch faults, scheduler); below this
// count the median is spike-dominated and the variant ranking flips.
constexpr std::size_t kMinTrials = 15;

struct RunResult {
    std::uint64_t checksum = 0;
    std::uint64_t ops = 0;
    std::uint64_t tailCount = 0;
    double tailP50Ns = 0.0;
    double tailP99Ns = 0.0;
    double tailP999Ns = 0.0;
    double tailMaxNs = 0.0;
};

using RunFn = void (*)(RunResult&);

struct BenchCase {
    const char* suite;
    const char* name;
    const char* unit;
    RunFn ftl;
    RunFn stl;
};

struct Options {
    int trials = static_cast<int>(kMinTrials);
    bool allowFewTrials = false;
    bool list = false;
    bool quiet = false;
    bool verbose = false;
    const char* filterSuite = nullptr;
    const char* filterCase = nullptr;
    const char* jsonPath = nullptr;
    const char* mode = "CORE";
    double requireMin = 0.0;
    double requireMean = 0.0;
};

struct Distribution {
    double median = 0.0;
    double p50 = 0.0;
    double p99 = 0.0;
    double p999 = 0.0;
    double max = 0.0;
    // Minimum sample: spike-robust steady-state estimate for the multithreaded
    // cases where transient scheduler/fault spikes dominate the median.
    double min = 0.0;
};

inline double PercentileSorted(const std::vector<double>& sorted, double p) {
    if (sorted.empty()) {
        return 0.0;
    }
    if (p <= 0.0) {
        return sorted.front();
    }
    if (p >= 1.0) {
        return sorted.back();
    }
    const double rank = p * static_cast<double>(sorted.size());
    std::size_t index = static_cast<std::size_t>(std::ceil(rank));
    if (index == 0) {
        index = 1;
    }
    if (index > sorted.size()) {
        index = sorted.size();
    }
    return sorted[index - 1];
}

inline Distribution Summarize(std::vector<double> samples) {
    Distribution out;
    if (samples.empty()) {
        return out;
    }
    std::sort(samples.begin(), samples.end());
    const std::size_t n = samples.size();
    out.median = (n & 1u) != 0u
                     ? samples[n / 2]
                     : (samples[n / 2 - 1] + samples[n / 2]) * 0.5;
    out.p50 = PercentileSorted(samples, 0.50);
    out.p99 = PercentileSorted(samples, 0.99);
    out.p999 = PercentileSorted(samples, 0.999);
    out.max = samples.back();
    out.min = samples.front();
    return out;
}

inline void SummarizeTail(std::vector<std::uint64_t>& samples, RunResult& out) {
    out.tailCount = static_cast<std::uint64_t>(samples.size());
    if (samples.empty()) {
        out.tailP50Ns = 0.0;
        out.tailP99Ns = 0.0;
        out.tailP999Ns = 0.0;
        out.tailMaxNs = 0.0;
        return;
    }
    std::sort(samples.begin(), samples.end());
    const auto pick = [&samples](double p) -> double {
        std::size_t index = static_cast<std::size_t>(
            std::ceil(p * static_cast<double>(samples.size())));
        if (index == 0) {
            index = 1;
        }
        if (index > samples.size()) {
            index = samples.size();
        }
        return static_cast<double>(samples[index - 1]);
    };
    out.tailP50Ns = pick(0.50);
    out.tailP99Ns = pick(0.99);
    out.tailP999Ns = pick(0.999);
    out.tailMaxNs = static_cast<double>(samples.back());
}

struct Rng64 {
    std::uint64_t state;

    explicit Rng64(std::uint64_t seed) noexcept : state(seed) {}

    std::uint64_t next() noexcept {
        std::uint64_t x = state;
        x ^= x >> 12u;
        x ^= x << 25u;
        x ^= x >> 27u;
        state = x;
        return x * 2685821657736338717ULL;
    }

    std::uint64_t range(std::uint64_t low, std::uint64_t high) noexcept {
        if (high <= low) {
            return low;
        }
        return low + (next() % (high - low + 1ULL));
    }
};

inline constexpr std::uint64_t kChecksumSeed = 0xCBF29CE484222325ULL;

inline std::uint64_t MixHash(std::uint64_t hash, std::uint64_t value) noexcept {
    hash ^= value + 0x9E3779B97F4A7C15ULL + (hash << 6u) + (hash >> 2u);
    return hash;
}

inline std::uint64_t HashBytes(const void* data, std::size_t length,
                               std::uint64_t seed = kChecksumSeed) noexcept {
    const auto* bytes = static_cast<const unsigned char*>(data);
    std::uint64_t hash = seed;
    for (std::size_t i = 0; i < length; ++i) {
        hash ^= static_cast<std::uint64_t>(bytes[i]);
        hash *= 1099511628211ULL;
    }
    return hash;
}

inline double MedianOf(std::vector<double> samples) {
    if (samples.empty()) {
        return 0.0;
    }
    std::sort(samples.begin(), samples.end());
    const std::size_t n = samples.size();
    return (n & 1u) != 0u ? samples[n / 2]
                          : (samples[n / 2 - 1] + samples[n / 2]) * 0.5;
}

using Clock = std::chrono::steady_clock;

inline double ElapsedNs(const Clock::time_point& start,
                        const Clock::time_point& end) {
    return std::chrono::duration<double, std::nano>(end - start).count();
}

#if defined(__linux__)
namespace bench_detail {

// Online status of a CPU from sysfs. Missing file is treated as online so
// hosts without the attribute keep their topology.
inline bool CpuIsOnline(std::uint32_t cpu) {
    char name[64];
    std::snprintf(name, sizeof(name),
                  "/sys/devices/system/cpu/cpu%u/online", cpu);
    std::FILE* file = std::fopen(name, "rb");
    if (file == nullptr) {
        return true;
    }
    const int value = std::fgetc(file);
    std::fclose(file);
    return value != '0';
}

// Physical cores as (first sibling, second sibling) pairs, ascending by the
// first sibling. Parsed from sysfs thread_siblings_list; empty on hosts
// without readable topology. Sibling numbering is host-dependent: adjacent
// pairs (0,1) on some hosts, offset pairs (0,12) on others, so every placement
// helper below reads the topology instead of assuming an arithmetic stride.
// Offline and out-of-range siblings are dropped: a pair must consist of two
// runnable CPUs, otherwise both threads serialize on the single online sibling.
inline const std::vector<std::pair<std::uint32_t, std::uint32_t>>& CorePairs() {
    static const std::vector<std::pair<std::uint32_t, std::uint32_t>> kCores =
        [] {
            std::vector<std::pair<std::uint32_t, std::uint32_t>> cores;
            for (std::uint32_t cpu = 0; cpu < CPU_SETSIZE; ++cpu) {
                char name[64];
                std::snprintf(name, sizeof(name),
                              "/sys/devices/system/cpu/cpu%u/topology/"
                              "thread_siblings_list",
                              cpu);
                std::FILE* file = std::fopen(name, "rb");
                if (file == nullptr) {
                    continue;
                }
                char line[128];
                const bool readOk =
                    std::fgets(line, sizeof(line), file) != nullptr;
                std::fclose(file);
                if (!readOk) {
                    continue;
                }
                // Format is a comma-separated list of CPUs and inclusive
                // ranges ("0-11" or "0,12"); parse both into a set.
                std::vector<std::uint32_t> siblings;
                std::uint32_t rangeStart = 0;
                bool haveRangeStart = false;
                std::uint32_t pending = 0;
                bool inNumber = false;
                for (const char* p = line; *p != '\0'; ++p) {
                    const char c = *p;
                    if (c >= '0' && c <= '9') {
                        pending = pending * 10u +
                                static_cast<std::uint32_t>(c - '0');
                        inNumber = true;
                        continue;
                    }
                    if (!inNumber) {
                        continue;
                    }
                    if (c == '-') {
                        rangeStart = pending;
                        haveRangeStart = true;
                    } else if (haveRangeStart) {
                        for (std::uint32_t v = rangeStart; v <= pending; ++v) {
                            siblings.push_back(v);
                        }
                        haveRangeStart = false;
                    } else {
                        siblings.push_back(pending);
                    }
                    pending = 0;
                    inNumber = false;
                }
                if (inNumber) {
                    if (haveRangeStart) {
                        for (std::uint32_t v = rangeStart; v <= pending; ++v) {
                            siblings.push_back(v);
                        }
                    } else {
                        siblings.push_back(pending);
                    }
                }
                std::sort(siblings.begin(), siblings.end());
                siblings.erase(std::unique(siblings.begin(), siblings.end()),
                               siblings.end());
                siblings.erase(
                    std::remove_if(siblings.begin(), siblings.end(),
                                   [](std::uint32_t value) {
                                       return value >= CPU_SETSIZE ||
                                              !CpuIsOnline(value);
                                   }),
                    siblings.end());
                if (siblings.size() < 2u) {
                    continue;
                }
                const bool isSelf =
                    std::find(siblings.begin(), siblings.end(), cpu) !=
                    siblings.end();
                if (!isSelf) {
                    continue;
                }
                const std::pair<std::uint32_t, std::uint32_t> pair(
                    siblings[0], siblings[1]);
                bool seen = false;
                for (const auto& existing : cores) {
                    if (existing == pair) {
                        seen = true;
                        break;
                    }
                }
                if (!seen) {
                    cores.push_back(pair);
                }
            }
            std::sort(cores.begin(), cores.end());
            return cores;
        }();
    return kCores;
}

} // namespace bench_detail
#endif

// Pin the calling thread to a shared pool of distinct physical cores (one CPU
// per core, first allowed sibling of each). Multithreaded cases measured
// without pinning swing 0.67x-1.27x between runs: worker threads migrate
// across the CPU pool and the resulting coherence/placement luck dominates the
// library signal. Calling this from every thread of a case (main thread
// included) confines the case to one deterministic pool. The topology is read
// from sysfs, so hosts that number hardware threads adjacently (0,1 are
// siblings) still get one CPU per physical core. Hosts without readable
// topology fall back to the first allowed CPUs. No-op outside Linux.
inline void PinToCorePool([[maybe_unused]] std::size_t poolSize = 4) noexcept {
#if defined(__linux__)
    cpu_set_t allowed;
    CPU_ZERO(&allowed);
    if (sched_getaffinity(0, sizeof(allowed), &allowed) != 0) {
        return;
    }
    cpu_set_t pool;
    CPU_ZERO(&pool);
    std::size_t placed = 0;
    for (const auto& core : bench_detail::CorePairs()) {
        if (placed >= poolSize) {
            break;
        }
        if (CPU_ISSET(static_cast<std::size_t>(core.first), &allowed)) {
            CPU_SET(static_cast<std::size_t>(core.first), &pool);
            ++placed;
        } else if (CPU_ISSET(static_cast<std::size_t>(core.second), &allowed)) {
            CPU_SET(static_cast<std::size_t>(core.second), &pool);
            ++placed;
        }
    }
    if (placed == 0) {
        for (std::size_t cpu = 0;
             cpu < CPU_SETSIZE && placed < poolSize;
             ++cpu) {
            if (CPU_ISSET(cpu, &allowed)) {
                CPU_SET(cpu, &pool);
                ++placed;
            }
        }
    }
    if (placed == 0) {
        return;
    }
    (void)sched_setaffinity(0, sizeof(pool), &pool);
#endif
}

// Pin the calling thread so that two consecutive calls form one pair on the
// two hardware threads of a single physical core. A shared-word ping-pong is
// fastest when both threads share a core's private L1/L2: measured 13-14 ns
// pinned to a sibling pair versus 20-51 ns unpinned, where scheduler placement
// is a lottery that flips variant rankings between runs. The slot alternates
// per call (slot = call counter & 1), so the two threads of one case run always
// receive the two siblings of the same core regardless of thread start order.
// The pair is chosen from the full online topology, not the inherited mask:
// sched_setaffinity may widen beyond an inherited taskset/pool mask, which
// keeps the pair available even after an earlier case pinned the process to a
// pool without sibling pairs. Falls back to the first allowed CPUs when no
// topology or no setaffinity succeeds. No-op outside Linux.
inline void PinPingPongPair() noexcept {
#if defined(__linux__)
    static std::atomic<std::uint32_t> sCallCount{0};
    const std::uint32_t slot =
        sCallCount.fetch_add(1u, std::memory_order_relaxed) & 1u;
    const auto& cores = bench_detail::CorePairs();
    for (const auto& core : cores) {
        cpu_set_t pair;
        CPU_ZERO(&pair);
        CPU_SET(static_cast<std::size_t>(core.first), &pair);
        CPU_SET(static_cast<std::size_t>(core.second), &pair);
        if (sched_setaffinity(0, sizeof(pair), &pair) == 0) {
            return;
        }
    }
    cpu_set_t allowed;
    CPU_ZERO(&allowed);
    if (sched_getaffinity(0, sizeof(allowed), &allowed) == 0) {
        std::size_t placed = 0;
        for (std::size_t cpu = 0;
             cpu < CPU_SETSIZE && placed <= slot;
             ++cpu) {
            if (CPU_ISSET(cpu, &allowed)) {
                if (placed == slot) {
                    cpu_set_t one;
                    CPU_ZERO(&one);
                    CPU_SET(cpu, &one);
                    (void)sched_setaffinity(0, sizeof(one), &one);
                    return;
                }
                ++placed;
            }
        }
    }
#endif
}

void RegisterHftCases(std::vector<BenchCase>& cases);
void RegisterHighloadCases(std::vector<BenchCase>& cases);
void RegisterGfxCases(std::vector<BenchCase>& cases);
void RegisterGuiCases(std::vector<BenchCase>& cases);
void RegisterDriverCases(std::vector<BenchCase>& cases);
void RegisterTortureCases(std::vector<BenchCase>& cases);
void RegisterSfCases(std::vector<BenchCase>& cases);

} // namespace ftlbench
