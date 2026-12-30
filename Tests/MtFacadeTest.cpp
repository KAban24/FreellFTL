#include "mt_facade.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <thread>
#include <utility>
#include <vector>

namespace mt = ftl::mt;

namespace {

[[noreturn]] void FailCheck(const char* expression, const char* file, int line) {
    std::fprintf(stderr, "CHECK failed: %s (%s:%d)\n", expression, file, line);
    std::fflush(stderr);
    std::abort();
}

#define CHECK(expression) \
    ((expression) ? static_cast<void>(0) : FailCheck(#expression, __FILE__, __LINE__))

template <typename Predicate>
bool WaitUntil(Predicate predicate, int timeoutMs) {
    const auto deadline = std::chrono::steady_clock::now() +
        std::chrono::milliseconds(timeoutMs);
    while (!predicate()) {
        if (std::chrono::steady_clock::now() >= deadline) {
            return false;
        }
        std::this_thread::yield();
    }
    return true;
}

void IncrementTask(void* context) noexcept {
    static_cast<std::atomic<uint64_t>*>(context)->fetch_add(
        1u, std::memory_order_relaxed);
}

struct Gate {
    std::atomic<bool> open{false};

    void waitOpen() const noexcept {
        while (!open.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
    }

    void release() noexcept {
        open.store(true, std::memory_order_release);
    }
};

void GateTask(void* context) noexcept {
    static_cast<Gate*>(context)->waitOpen();
}

struct ThreadProbe {
    std::atomic<int> arrived{0};
    std::atomic<int> slot{0};
    std::thread::id ids[4];
};

void ProbeTask(void* context) noexcept {
    auto* probe = static_cast<ThreadProbe*>(context);
    const int index = probe->slot.fetch_add(1, std::memory_order_acq_rel);
    probe->arrived.fetch_add(1, std::memory_order_acq_rel);
    const auto start = std::chrono::steady_clock::now();
    while (probe->arrived.load(std::memory_order_acquire) < 4) {
        if (std::chrono::steady_clock::now() - start >
            std::chrono::milliseconds(1000)) {
            break;
        }
        std::this_thread::yield();
    }
    probe->ids[index] = std::this_thread::get_id();
}

void SumTask(size_t index, void* context) noexcept {
    static_cast<std::atomic<uint64_t>*>(context)->fetch_add(
        static_cast<uint64_t>(index), std::memory_order_relaxed);
}

void TestStartStop() {
    mt::workerPool pool;
    CHECK(!pool.running());
    pool.set.workers(4u).queue(64u);
    CHECK(pool.workers() == 4u);
    CHECK(pool.start());
    CHECK(pool.lastStatus() == mt::poolStatus::ok);
    CHECK(pool.running());
    CHECK(pool.workers() == 4u);
    CHECK(pool.start());
    CHECK(pool.lastStatus() == mt::poolStatus::alreadyRunning);
    CHECK(pool.running());
    CHECK(pool.stop());
    CHECK(pool.lastStatus() == mt::poolStatus::ok);
    CHECK(!pool.running());
    CHECK(!pool.stop());
    CHECK(pool.lastStatus() == mt::poolStatus::notRunning);
    CHECK(pool.start());
    CHECK(pool.running());
    CHECK(pool.stop());
    CHECK(!pool.running());
}

void TestThousandTasks() {
    mt::workerPool pool;
    pool.set.workers(4u).queue(2048u);
    CHECK(pool.start());
    std::atomic<uint64_t> counter{0};
    for (int i = 0; i < 1000; ++i) {
        CHECK(pool.submit(IncrementTask, &counter));
    }
    CHECK(pool.wait());
    CHECK(counter.load() == 1000u);
    const mt::poolStats snapshot = pool.stats();
    CHECK(snapshot.submitted >= 1000u);
    CHECK(snapshot.executed >= 1000u);
    CHECK(snapshot.active == 0u);
    CHECK(snapshot.queued == 0u);
    CHECK(snapshot.workers == 4u);
    CHECK(pool.submit([&counter]() noexcept {
        counter.fetch_add(1u, std::memory_order_relaxed);
    }));
    CHECK(pool.wait());
    CHECK(counter.load() == 1001u);
    CHECK(pool.stop());
}

void TestMultipleThreads() {
    mt::workerPool pool;
    pool.set.workers(4u).queue(32u);
    CHECK(pool.start());
    ThreadProbe probe;
    for (int i = 0; i < 4; ++i) {
        CHECK(pool.submit(ProbeTask, &probe));
    }
    CHECK(pool.wait());
    std::set<std::thread::id> unique;
    for (int i = 0; i < 4; ++i) {
        unique.insert(probe.ids[i]);
    }
    CHECK(!unique.empty());
    CHECK(unique.size() > 1u);
    CHECK(probe.slot.load() == 4);
    CHECK(pool.stop());
}

void TestAutoStart() {
    std::atomic<uint64_t> counter{0};
    {
        mt::workerPool pool;
        pool.set.workers(2u).queue(32u).autoStart(false);
        CHECK(!pool.submit(IncrementTask, &counter));
        CHECK(pool.lastStatus() == mt::poolStatus::notRunning);
        CHECK(!pool.running());
        CHECK(counter.load() == 0u);
        CHECK(pool.start());
        CHECK(pool.submit(IncrementTask, &counter));
        CHECK(pool.wait());
        CHECK(counter.load() == 1u);
        CHECK(pool.stop());
    }
    {
        mt::workerPool pool;
        pool.set.workers(2u).queue(32u).autoStart(true);
        CHECK(!pool.running());
        CHECK(pool.submit(IncrementTask, &counter));
        CHECK(pool.running());
        CHECK(pool.wait());
        CHECK(counter.load() == 2u);
        CHECK(pool.stop());
    }
}

void TestDrainAndDiscard() {
    std::atomic<uint64_t> counter{0};
    {
        mt::workerPool pool;
        pool.set.workers(1u).queue(64u).autoStart(false);
        CHECK(pool.start());
        Gate gate;
        CHECK(pool.submit(GateTask, &gate));
        CHECK(WaitUntil([&pool]() { return pool.stats().active == 1u; }, 2000));
        std::vector<mt::task> queued;
        for (int i = 0; i < 20; ++i) {
            queued.push_back(mt::task{IncrementTask, &counter});
        }
        CHECK(pool.submitBatch(queued.data(), queued.size()));
        std::thread releaser([&gate]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
            gate.release();
        });
        CHECK(pool.stop(true));
        releaser.join();
        CHECK(counter.load() == 20u);
        CHECK(!pool.running());
        CHECK(!pool.submit(IncrementTask, &counter));
        CHECK(pool.lastStatus() == mt::poolStatus::notRunning);
    }
    {
        mt::workerPool pool;
        pool.set.workers(1u).queue(32u).autoStart(false);
        CHECK(pool.start());
        Gate gate;
        std::atomic<uint64_t> discarded{0};
        CHECK(pool.submit(GateTask, &gate));
        CHECK(WaitUntil([&pool]() { return pool.stats().active == 1u; }, 2000));
        for (int i = 0; i < 8; ++i) {
            CHECK(pool.submit(IncrementTask, &discarded));
        }
        CHECK(pool.queued() == 8u);
        std::thread releaser([&pool, &gate]() {
            (void)WaitUntil([&pool]() { return pool.queued() == 0u; }, 2000);
            gate.release();
        });
        CHECK(pool.stop(false));
        releaser.join();
        CHECK(discarded.load() == 0u);
        CHECK(!pool.running());
        CHECK(pool.queued() == 0u);
    }
}

void TestQueueOverflow() {
    mt::workerPool pool;
    pool.set.workers(1u).queue(2u).autoStart(false);
    CHECK(pool.start());
    Gate gate;
    std::atomic<uint64_t> counter{0};
    CHECK(pool.submit(GateTask, &gate));
    CHECK(WaitUntil([&pool]() { return pool.stats().active == 1u; }, 2000));
    CHECK(pool.submit(IncrementTask, &counter));
    CHECK(pool.submit(IncrementTask, &counter));
    CHECK(!pool.submit(IncrementTask, &counter));
    CHECK(pool.lastStatus() == mt::poolStatus::rejected);
    CHECK(pool.stats().rejected >= 1u);
    CHECK(!pool.waitFor(10000000ull));
    CHECK(pool.lastStatus() == mt::poolStatus::timeout);
    gate.release();
    CHECK(pool.wait());
    CHECK(counter.load() == 2u);
    CHECK(pool.stop());
}

void TestSubmitBatch() {
    mt::workerPool pool;
    pool.set.workers(4u).queue(128u);
    CHECK(pool.start());
    std::atomic<uint64_t> counter{0};
    std::vector<mt::task> tasks;
    for (int i = 0; i < 50; ++i) {
        tasks.push_back(mt::task{IncrementTask, &counter});
    }
    CHECK(pool.submitBatch(tasks.data(), tasks.size()));
    CHECK(pool.lastStatus() == mt::poolStatus::ok);
    CHECK(pool.wait());
    CHECK(counter.load() == 50u);
    CHECK(pool.submitBatch(nullptr, 0u));
    CHECK(pool.lastStatus() == mt::poolStatus::ok);
    CHECK(!pool.submitBatch(nullptr, 3u));
    CHECK(pool.lastStatus() == mt::poolStatus::invalidArgument);
    mt::task bad[2] = {
        mt::task{nullptr, &counter},
        mt::task{IncrementTask, &counter},
    };
    CHECK(!pool.submitBatch(bad, 2u));
    CHECK(pool.lastStatus() == mt::poolStatus::invalidArgument);
    CHECK(pool.wait());
    CHECK(counter.load() == 50u);
    mt::task single{IncrementTask, &counter};
    CHECK(pool.submit(single));
    CHECK(pool.wait());
    CHECK(counter.load() == 51u);
    CHECK(pool.stop());

    mt::workerPool disabled;
    disabled.set.workers(1u).queue(16u).autoStart(false);
    mt::poolOptions options = disabled.options();
    options.batchSubmit = 0u;
    disabled.set.flags(options);
    CHECK(disabled.start());
    std::atomic<uint64_t> blocked{0};
    mt::task one{IncrementTask, &blocked};
    CHECK(!disabled.submitBatch(&one, 1u));
    CHECK(disabled.lastStatus() == mt::poolStatus::rejected);
    CHECK(disabled.wait());
    CHECK(blocked.load() == 0u);
    options.batchSubmit = 1u;
    disabled.set.flags(options);
    CHECK(disabled.submitBatch(&one, 1u));
    CHECK(disabled.wait());
    CHECK(blocked.load() == 1u);
    CHECK(disabled.stop());
}

void TestWaitFor() {
    {
        mt::workerPool pool;
        pool.set.workers(2u).queue(32u);
        CHECK(pool.start());
        CHECK(pool.wait());
        CHECK(pool.waitFor(0u));
        CHECK(pool.waitFor(1000000ull));
        CHECK(pool.lastStatus() == mt::poolStatus::ok);
        CHECK(pool.stop());
    }
    {
        mt::workerPool pool;
        pool.set.workers(1u).queue(16u).autoStart(false);
        CHECK(pool.start());
        Gate gate;
        CHECK(pool.submit(GateTask, &gate));
        CHECK(WaitUntil([&pool]() { return pool.stats().active == 1u; }, 2000));
        const auto start = std::chrono::steady_clock::now();
        CHECK(!pool.waitFor(20000000ull));
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
        CHECK(elapsed >= 10);
        CHECK(pool.lastStatus() == mt::poolStatus::timeout);
        gate.release();
        CHECK(pool.waitFor(1000000000ull));
        CHECK(pool.lastStatus() == mt::poolStatus::ok);
        CHECK(pool.stop());
    }
    {
        mt::workerPool pool;
        pool.set.workers(1u).queue(16u).autoStart(false);
        mt::poolOptions options = pool.options();
        options.spin = 1u;
        pool.set.flags(options);
        CHECK(pool.start());
        Gate gate;
        CHECK(pool.submit(GateTask, &gate));
        CHECK(WaitUntil([&pool]() { return pool.stats().active == 1u; }, 2000));
        CHECK(!pool.waitFor(10000000ull));
        CHECK(pool.lastStatus() == mt::poolStatus::timeout);
        gate.release();
        CHECK(pool.waitFor(1000000000ull));
        CHECK(pool.stop());
    }
}

void TestValidationAndNames() {
    CHECK(std::strcmp(mt::poolStatusName(mt::poolStatus::ok), "ok") == 0);
    CHECK(std::strcmp(mt::poolStatusName(mt::poolStatus::invalidArgument),
                      "invalidArgument") == 0);
    CHECK(std::strcmp(mt::poolStatusName(mt::poolStatus::notRunning),
                      "notRunning") == 0);
    CHECK(std::strcmp(mt::poolStatusName(mt::poolStatus::alreadyRunning),
                      "alreadyRunning") == 0);
    CHECK(std::strcmp(mt::poolStatusName(mt::poolStatus::rejected),
                      "rejected") == 0);
    CHECK(std::strcmp(mt::poolStatusName(mt::poolStatus::timeout),
                      "timeout") == 0);
    CHECK(std::strcmp(mt::poolStatusName(mt::poolStatus::stopped),
                      "stopped") == 0);
    CHECK(std::strcmp(
              mt::poolStatusName(static_cast<mt::poolStatus>(99u)),
              "unknown") == 0);

    {
        mt::workerPool pool;
        pool.set.workers(300u);
        CHECK(!pool.start());
        CHECK(pool.lastStatus() == mt::poolStatus::invalidArgument);
        CHECK(!pool.running());
    }
    {
        mt::workerPool pool;
        pool.set.workers(2u).queue((1u << 20) + 1u);
        CHECK(!pool.start());
        CHECK(pool.lastStatus() == mt::poolStatus::invalidArgument);
        CHECK(!pool.running());
    }
    {
        mt::workerPool pool;
        mt::poolOptions options = pool.options();
        options.rejectWhenFull = 0u;
        pool.set.flags(options);
        CHECK(!pool.start());
        CHECK(pool.lastStatus() == mt::poolStatus::invalidArgument);
        CHECK(!pool.running());
        options.rejectWhenFull = 1u;
        pool.set.flags(options);
        CHECK(pool.start());
        CHECK(pool.stop());
    }
    {
        mt::workerPool pool;
        pool.set.workers(1u).queue(8u).autoStart(false);
        CHECK(pool.start());
        mt::task empty{};
        CHECK(!pool.submit(empty));
        CHECK(pool.lastStatus() == mt::poolStatus::invalidArgument);
        CHECK(!pool.submit(nullptr, nullptr));
        CHECK(pool.lastStatus() == mt::poolStatus::invalidArgument);
        CHECK(pool.stop());
    }
}

void TestParallelFor() {
    mt::workerPool pool;
    pool.set.workers(4u).queue(128u);
    CHECK(pool.start());
    std::atomic<uint64_t> sum{0};
    constexpr size_t count = 10000u;
    CHECK(pool.parallelFor(count, SumTask, &sum));
    CHECK(pool.lastStatus() == mt::poolStatus::ok);
    const uint64_t expected =
        static_cast<uint64_t>(count) * static_cast<uint64_t>(count - 1u) / 2u;
    CHECK(sum.load() == expected);
    CHECK(pool.parallelFor(0u, SumTask, &sum));
    CHECK(pool.parallelFor(0u, nullptr, &sum));
    CHECK(!pool.parallelFor(10u, nullptr, &sum));
    CHECK(pool.lastStatus() == mt::poolStatus::invalidArgument);
    CHECK(pool.stop());

    mt::workerPool stopped;
    stopped.set.workers(1u).queue(8u).autoStart(false);
    CHECK(!stopped.parallelFor(10u, SumTask, &sum));
    CHECK(stopped.lastStatus() == mt::poolStatus::notRunning);
}

void TestRestartAndMove() {
    std::atomic<uint64_t> counter{0};
    {
        mt::workerPool pool;
        pool.set.workers(2u).queue(64u);
        CHECK(pool.start());
        for (int i = 0; i < 10; ++i) {
            CHECK(pool.submit(IncrementTask, &counter));
        }
        CHECK(pool.wait());
        CHECK(counter.load() == 10u);
        CHECK(pool.stop());
        CHECK(pool.start());
        for (int i = 0; i < 5; ++i) {
            CHECK(pool.submit(IncrementTask, &counter));
        }
        CHECK(pool.wait());
        CHECK(counter.load() == 15u);
        CHECK(pool.stop());
        const mt::poolStats snapshot = pool.stats();
        CHECK(snapshot.submitted >= 15u);
        CHECK(snapshot.executed >= 15u);
        CHECK(snapshot.active == 0u);
        CHECK(snapshot.queued == 0u);
        CHECK(snapshot.workers == 2u);
    }
    {
        std::atomic<uint64_t> moved{0};
        mt::workerPool first;
        first.set.workers(2u).queue(32u);
        CHECK(first.start());
        CHECK(first.submit(IncrementTask, &moved));
        CHECK(first.wait());
        CHECK(moved.load() == 1u);
        mt::workerPool second(std::move(first));
        CHECK(!first.running());
        CHECK(second.running());
        CHECK(second.workers() == 2u);
        CHECK(second.submit(IncrementTask, &moved));
        CHECK(second.wait());
        CHECK(moved.load() == 2u);
        CHECK(second.stats().executed >= 2u);
        CHECK(first.workers() == 4u);
        first.set.workers(1u).queue(8u);
        CHECK(first.start());
        CHECK(first.running());
        CHECK(first.submit(IncrementTask, &moved));
        CHECK(first.wait());
        CHECK(moved.load() == 3u);
        CHECK(first.stop());

        mt::workerPool third;
        third.set.workers(3u).queue(16u);
        CHECK(third.start());
        CHECK(third.submit(IncrementTask, &moved));
        CHECK(third.wait());
        third = std::move(second);
        CHECK(!second.running());
        CHECK(third.running());
        CHECK(third.workers() == 2u);
        CHECK(third.submit(IncrementTask, &moved));
        CHECK(third.wait());
        CHECK(moved.load() == 5u);
        CHECK(third.stop());
    }
}

} // namespace

int main() {
    TestStartStop();
    TestThousandTasks();
    TestMultipleThreads();
    TestAutoStart();
    TestDrainAndDiscard();
    TestQueueOverflow();
    TestSubmitBatch();
    TestWaitFor();
    TestValidationAndNames();
    TestParallelFor();
    TestRestartAndMove();
    std::puts("[ OK ] mt_facade_test");
    return 0;
}
