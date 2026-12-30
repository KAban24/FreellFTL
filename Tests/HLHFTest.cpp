#include "hl.hpp"
#include "hf.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace {

int gFailures = 0;

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            std::fprintf(stderr, "HLHFTest FAIL %s:%d: %s\n", __FILE__,         \
                         __LINE__, #condition);                                 \
            ++gFailures;                                                        \
        }                                                                       \
    } while (false)

void countTask(void* context) noexcept {
    static_cast<std::atomic<int>*>(context)->fetch_add(1,
                                                       std::memory_order_relaxed);
}

template <typename Server>
bool waitPacket(Server& server, ftl::net::connect* from,
                ftl::net::packet<ftl::int16_t>& packet) {
    for (int i = 0; i < 200; ++i) {
        if (server.check(packet, from)) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

void testPools() {
    ftl::hl::pool highload;
    CHECK(highload.options().autoStart == 1u);
    CHECK(highload.options().drainOnStop == 1u);
    CHECK(highload.options().spin == 0u);
    highload.set.workers(2).queue(1024).spin(true);
    CHECK(highload.start());
    std::atomic<int> counter{0};
    for (int i = 0; i < 200; ++i) {
        CHECK(highload.submit(&countTask, &counter));
    }
    CHECK(highload.wait());
    CHECK(counter.load() == 200);
    const ftl::mt::poolStats highStats = highload.stats();
    CHECK(highStats.executed >= 200u);
    CHECK(highload.stop());

    ftl::hf::pool lowLatency;
    CHECK(lowLatency.options().spin == 1u);
    CHECK(lowLatency.options().drainOnStop == 0u);
    CHECK(lowLatency.options().autoStart == 1u);
    CHECK(lowLatency.workers() == 1u);
    std::atomic<int> hfCounter{0};
    for (int i = 0; i < 64; ++i) {
        CHECK(lowLatency.submit(&countTask, &hfCounter));
    }
    CHECK(lowLatency.wait());
    CHECK(hfCounter.load() == 64);
    CHECK(lowLatency.stop());
}

template <typename Server>
void testTcpServer(const char* label) {
    Server listener;
    if constexpr (ftl::IsSameV<Server, ftl::hf::server>) {
        CHECK(listener.options().workers == 1u);
        CHECK(listener.options().reusePort == 0u);
        CHECK(listener.options().tcpNoDelay == 1u);
    } else {
        CHECK(listener.options().multiWorker == 1u);
    }
    listener.set.ip("127.0.0.1")
        .port(0)
        .protocol(ftl::net::protocol::tcp)
        .workers(2)
        .backlog(128)
        .maxPacket(65536u);
    CHECK(listener.start() == ftl::net::status::ok);
    const uint16_t port = listener.boundPort();
    CHECK(port != 0u);

    ftl::net::connect target;
    target.set.ip("127.0.0.1")
        .port(port)
        .protocol(ftl::net::protocol::tcp)
        .timeout(2000u);

    Server client;
    ftl::net::packet<ftl::int16_t> outgoing;
    outgoing = static_cast<ftl::int16_t>(42);
    outgoing.type = 9u;
    CHECK(client.send(target, outgoing) == ftl::net::status::ok);

    ftl::net::packet<ftl::int16_t> incoming;
    ftl::net::connect from;
    CHECK(waitPacket(listener, &from, incoming));
    CHECK(incoming.value == 42);
    CHECK(incoming.type == 9u);

    ftl::net::packet<ftl::int16_t> reply;
    reply = static_cast<ftl::int16_t>(-7);
    CHECK(listener.send(from, reply) == ftl::net::status::ok);
    ftl::net::packet<ftl::int16_t> answer;
    CHECK(client.wait(target, answer, 2000u) == ftl::net::status::ok);
    CHECK(answer.value == -7);

    CHECK(listener.stop() == ftl::net::status::ok);
    CHECK(client.stop() == ftl::net::status::ok);
    (void)label;
}

} // namespace

int main() {
    testPools();
    testTcpServer<ftl::hl::server>("hl");
    testTcpServer<ftl::hf::server>("hf");
    if (gFailures != 0) {
        std::fprintf(stderr, "HLHFTest FAILED: %d\n", gFailures);
        return 1;
    }
    std::printf("HLHFTest PASS\n");
    return 0;
}
