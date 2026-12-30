#include <atomic>
#include <cstdio>
#include <cstring>

#include "osdev/osdev.hpp"

namespace {

int gFailures = 0;

void check(bool cond, const char* msg, int line) {
    if (!cond) {
        std::fprintf(stderr, "FAIL line %d: %s\n", line, msg);
        ++gFailures;
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

struct mockTimeState {
    ftl::Uint64 now = 0;
};

ftl::Uint64 mockNowNs(void* ctx) noexcept {
    return static_cast<mockTimeState*>(ctx)->now;
}

void mockSleepNs(void* ctx, ftl::Uint64 ns) noexcept {
    static_cast<mockTimeState*>(ctx)->now += ns;
}

struct mockConsoleState {
    char data[64]{};
    ftl::Size length = 0;
};

void mockConsoleWrite(void* ctx, const char* data, ftl::Size length) noexcept {
    auto* state = static_cast<mockConsoleState*>(ctx);
    const ftl::Size maxCopy = sizeof(state->data);
    const ftl::Size copy = length < maxCopy ? length : maxCopy;
    for (ftl::Size i = 0; i < copy; ++i) {
        state->data[i] = data[i];
    }
    state->length = copy;
}

struct hostThreadState {
    std::atomic<int> counter{0};
    std::atomic<int> ran{0};
};

void hostThreadEntry(void* arg) noexcept {
    auto* state = static_cast<hostThreadState*>(arg);
    state->counter.fetch_add(1, std::memory_order_seq_cst);
    state->ran.store(1, std::memory_order_seq_cst);
}

void testHostBackend() {
    ftl::osdev::backend host = ftl::osdev::makeHostBackend();
    CHECK(host.isValid());
    CHECK(host.alloc.isValid());
    CHECK(host.sync.isValid());
    CHECK(host.thread.isValid());
    CHECK(host.time.isValid());
    CHECK(host.console.isValid());
    CHECK(!host.hasNetwork());

    void* block = host.alloc.alloc(host.alloc.ctx, 64, 16);
    CHECK(block != nullptr);
    CHECK((reinterpret_cast<ftl::UintPtr>(block) % 16u) == 0);
    if (block != nullptr) {
        auto* bytes = static_cast<unsigned char*>(block);
        for (ftl::Size i = 0; i < 64; ++i) {
            bytes[i] = static_cast<unsigned char>(i);
        }
        void* grown = host.alloc.realloc(host.alloc.ctx, block, 64, 256, 16);
        CHECK(grown != nullptr);
        if (grown != nullptr) {
            auto* grownBytes = static_cast<unsigned char*>(grown);
            bool preserved = true;
            for (ftl::Size i = 0; i < 64; ++i) {
                if (grownBytes[i] != static_cast<unsigned char>(i)) {
                    preserved = false;
                    break;
                }
            }
            CHECK(preserved);
            host.alloc.free(host.alloc.ctx, grown);
        }
    }

    void* mutex = host.sync.create(host.sync.ctx);
    CHECK(mutex != nullptr);
    if (mutex != nullptr) {
        host.sync.lock(host.sync.ctx, mutex);
        host.sync.unlock(host.sync.ctx, mutex);
        host.sync.destroy(host.sync.ctx, mutex);
    }

    hostThreadState threadState{};
    void* threadHandle = nullptr;
    CHECK(host.thread.start(host.thread.ctx, &hostThreadEntry, &threadState,
                            &threadHandle));
    CHECK(threadHandle != nullptr);
    if (threadHandle != nullptr) {
        CHECK(host.thread.join(host.thread.ctx, threadHandle));
    }
    CHECK(threadState.ran.load() == 1);
    CHECK(threadState.counter.load() == 1);
    if (host.thread.yield != nullptr) {
        host.thread.yield(host.thread.ctx);
    }

    const ftl::Uint64 startNs = host.time.nowNs(host.time.ctx);
    host.time.sleepNs(host.time.ctx, 2000000ull);
    const ftl::Uint64 endNs = host.time.nowNs(host.time.ctx);
    CHECK(endNs > startNs);
    CHECK(endNs - startNs >= 1000000ull);
}

void testBackendTables() {
    ftl::osdev::backend empty{};
    CHECK(!empty.isValid());
    CHECK(!empty.alloc.isValid());
    CHECK(!empty.sync.isValid());
    CHECK(!empty.thread.isValid());
    CHECK(!empty.time.isValid());
    CHECK(!empty.console.isValid());
    CHECK(!empty.hasNetwork());

    ftl::osdev::backend host = ftl::osdev::makeHostBackend();
    ftl::osdev::backend partial{};
    partial.alloc = host.alloc;
    CHECK(!partial.isValid());
    partial.time = host.time;
    CHECK(partial.isValid());
    CHECK(!partial.hasNetwork());

    mockConsoleState consoleState{};
    ftl::osdev::consoleOps console{};
    console.ctx = &consoleState;
    console.write = &mockConsoleWrite;
    CHECK(console.isValid());
    partial.console = console;
    const char message[] = "hal-console";
    partial.console.write(partial.console.ctx, message, 11);
    CHECK(consoleState.length == 11);
    CHECK(std::memcmp(consoleState.data, message, 11) == 0);

    mockTimeState timeState{};
    ftl::osdev::timeOps mockTime{};
    mockTime.ctx = &timeState;
    mockTime.nowNs = &mockNowNs;
    mockTime.sleepNs = &mockSleepNs;
    CHECK(mockTime.isValid());
    timeState.now = 1234;
    CHECK(mockTime.nowNs(mockTime.ctx) == 1234);
    mockTime.sleepNs(mockTime.ctx, 500);
    CHECK(mockTime.nowNs(mockTime.ctx) == 1734);

    ftl::osdev::netDriverOps incompleteOps{};
    incompleteOps.tx = [](void*, const void*, ftl::Size) noexcept -> ftl::int32_t {
        return 0;
    };
    ftl::osdev::netBackendBinding incomplete{};
    incomplete.ops = incompleteOps;
    CHECK(!incomplete.isValid());
    CHECK(!partial.hasNetwork());
    partial.net = incomplete;
    CHECK(!partial.hasNetwork());
}

void testFreestandingBackend() {
    alignas(64) ftl::Byte arena[4096]{};
    ftl::osdev::backend fs =
        ftl::osdev::makeFreestandingBackend(arena, sizeof(arena));
    CHECK(fs.alloc.isValid());
    CHECK(fs.alloc.alloc != nullptr);
    CHECK(fs.alloc.realloc != nullptr);
    CHECK(fs.alloc.free != nullptr);
    CHECK(fs.sync.isValid());
    CHECK(!fs.thread.isValid());
    CHECK(!fs.console.isValid());
    CHECK(!fs.time.isValid());
    CHECK(!fs.isValid());
    CHECK(!fs.hasNetwork());

    const ftl::UintPtr arenaBegin = reinterpret_cast<ftl::UintPtr>(arena);
    const ftl::UintPtr arenaEnd = arenaBegin + sizeof(arena);

    void* first = fs.alloc.alloc(fs.alloc.ctx, 32, 32);
    CHECK(first != nullptr);
    const ftl::UintPtr firstAddr = reinterpret_cast<ftl::UintPtr>(first);
    CHECK(firstAddr >= arenaBegin && firstAddr < arenaEnd);
    CHECK((firstAddr % 32u) == 0);
    if (first != nullptr) {
        auto* bytes = static_cast<unsigned char*>(first);
        for (ftl::Size i = 0; i < 32; ++i) {
            bytes[i] = static_cast<unsigned char>(0xA0u + i);
        }
        void* moved = fs.alloc.realloc(fs.alloc.ctx, first, 32, 128, 64);
        CHECK(moved != nullptr);
        const ftl::UintPtr movedAddr = reinterpret_cast<ftl::UintPtr>(moved);
        CHECK(movedAddr >= arenaBegin && movedAddr < arenaEnd);
        CHECK((movedAddr % 64u) == 0);
        if (moved != nullptr) {
            auto* movedBytes = static_cast<unsigned char*>(moved);
            bool preserved = true;
            for (ftl::Size i = 0; i < 32; ++i) {
                if (movedBytes[i] != static_cast<unsigned char>(0xA0u + i)) {
                    preserved = false;
                    break;
                }
            }
            CHECK(preserved);
            fs.alloc.free(fs.alloc.ctx, moved);
        }
    }

    void* second = fs.alloc.alloc(fs.alloc.ctx, 24, 16);
    CHECK(second != nullptr);
    CHECK(second != first);
    CHECK(fs.alloc.alloc(fs.alloc.ctx, 9000, 16) == nullptr);
    fs.alloc.free(fs.alloc.ctx, second);

    void* lock1 = fs.sync.create(fs.sync.ctx);
    void* lock2 = fs.sync.create(fs.sync.ctx);
    CHECK(lock1 != nullptr && lock2 != nullptr && lock1 != lock2);
    if (lock1 != nullptr && lock2 != nullptr) {
        fs.sync.lock(fs.sync.ctx, lock1);
        fs.sync.unlock(fs.sync.ctx, lock1);
        fs.sync.lock(fs.sync.ctx, lock2);
        fs.sync.unlock(fs.sync.ctx, lock2);
        fs.sync.destroy(fs.sync.ctx, lock1);
        fs.sync.destroy(fs.sync.ctx, lock2);
    }

    mockTimeState timeState{};
    ftl::osdev::timeOps time{};
    time.ctx = &timeState;
    time.nowNs = &mockNowNs;
    time.sleepNs = &mockSleepNs;

    alignas(64) ftl::Byte timedArena[1024]{};
    ftl::osdev::backend timed =
        ftl::osdev::makeFreestandingBackend(timedArena, sizeof(timedArena), time);
    CHECK(timed.isValid());
    CHECK(timed.time.nowNs(timed.time.ctx) == 0);
    timed.time.sleepNs(timed.time.ctx, 42);
    CHECK(timed.time.nowNs(timed.time.ctx) == 42);

    ftl::osdev::backend nullBackend =
        ftl::osdev::makeFreestandingBackend(nullptr, 0);
    CHECK(!nullBackend.alloc.isValid());
    alignas(16) ftl::Byte tiny[8]{};
    ftl::osdev::backend tinyBackend =
        ftl::osdev::makeFreestandingBackend(tiny, sizeof(tiny));
    CHECK(!tinyBackend.alloc.isValid());
}

struct mockLink {
    unsigned char buffer[8192]{};
    ftl::Size head = 0;
    ftl::Size tail = 0;
    ftl::Size txChunk = 0;
    ftl::Size rxChunk = 0;
    int pollCalls = 0;
    int closeCalls = 0;
    bool closed = false;
    mockLink* peer = nullptr;
};

ftl::int32_t mockTx(void* ctx, const void* data, ftl::usize len) noexcept {
    auto* self = static_cast<mockLink*>(ctx);
    if (self == nullptr || self->peer == nullptr || self->closed ||
        self->peer->closed) {
        return -1;
    }
    if (len == 0) {
        return 0;
    }
    if (data == nullptr) {
        return -1;
    }
    mockLink* peer = self->peer;
    const ftl::Size space = sizeof(peer->buffer) - peer->tail;
    if (space == 0) {
        return -1;
    }
    ftl::Size count = len < space ? len : space;
    if (self->txChunk != 0 && count > self->txChunk) {
        count = self->txChunk;
    }
    const auto* src = static_cast<const unsigned char*>(data);
    for (ftl::Size i = 0; i < count; ++i) {
        peer->buffer[peer->tail + i] = src[i];
    }
    peer->tail += count;
    return static_cast<ftl::int32_t>(count);
}

ftl::int32_t mockRx(void* ctx, void* out, ftl::usize cap) noexcept {
    auto* self = static_cast<mockLink*>(ctx);
    if (self == nullptr || self->closed) {
        return -1;
    }
    if (self->head == self->tail) {
        self->head = 0;
        self->tail = 0;
        return 0;
    }
    if (out == nullptr || cap == 0) {
        return -1;
    }
    const ftl::Size available = self->tail - self->head;
    ftl::Size count = available < cap ? available : cap;
    if (self->rxChunk != 0 && count > self->rxChunk) {
        count = self->rxChunk;
    }
    auto* dst = static_cast<unsigned char*>(out);
    for (ftl::Size i = 0; i < count; ++i) {
        dst[i] = self->buffer[self->head + i];
    }
    self->head += count;
    if (self->head == self->tail) {
        self->head = 0;
        self->tail = 0;
    }
    return static_cast<ftl::int32_t>(count);
}

ftl::int32_t mockPoll(void* ctx, ftl::uint32_t timeoutMs) noexcept {
    auto* self = static_cast<mockLink*>(ctx);
    if (self == nullptr) {
        return -1;
    }
    (void)timeoutMs;
    ++self->pollCalls;
    if (self->closed) {
        return -1;
    }
    return self->tail > self->head ? 1 : 0;
}

void mockClose(void* ctx) noexcept {
    auto* self = static_cast<mockLink*>(ctx);
    if (self == nullptr) {
        return;
    }
    ++self->closeCalls;
    self->closed = true;
}

ftl::osdev::netBackendBinding makeBinding(mockLink* link) {
    ftl::osdev::netBackendBinding binding{};
    binding.driverCtx = link;
    binding.ops.tx = &mockTx;
    binding.ops.rx = &mockRx;
    binding.ops.poll = &mockPoll;
    binding.ops.close = &mockClose;
    binding.mtu = 1500;
    binding.mac[0] = 0x02;
    binding.mac[5] = 0x01;
    return binding;
}

void testNetServer() {
    ftl::osdev::netServer unbound;
    CHECK(!unbound.start());
    ftl::osdev::netDriverOps partialOps{};
    partialOps.tx = &mockTx;
    partialOps.rx = &mockRx;
    ftl::osdev::netBackendBinding partial{};
    partial.ops = partialOps;
    unbound.set.bind(partial);
    CHECK(!unbound.start());

    mockLink link;
    link.peer = &link;
    link.txChunk = 5;
    link.rxChunk = 3;
    ftl::osdev::netBackendBinding binding = makeBinding(&link);
    ftl::osdev::netServer server;
    server.set.bind(binding).port(9000).mtu(1200).maxFrame(512);
    CHECK(server.config.portValue == 9000);
    CHECK(server.config.mtu == 1200);
    CHECK(server.config.maxFrame == 512);
    CHECK(server.binding.mtu == 1200);
    CHECK(server.start());
    CHECK(server.running);

    CHECK(!server.sendPacket(1u, 0u, nullptr, 4));
    unsigned char big[600]{};
    CHECK(!server.sendPacket(1u, 0u, big, sizeof(big)));

    const char payload[] = "hello-net";
    CHECK(!server.receive(nullptr, nullptr, nullptr, 0, nullptr));
    CHECK(server.sendPacket(0x1234u, 5u, payload, 9));
    CHECK(server.stats.packetsSent == 1);
    CHECK(server.stats.bytesSent == ftl::osdev::kNetHeaderSize + 9);
    CHECK(server.pendingCount() == 0);
    CHECK(server.update());
    CHECK(link.pollCalls == 1);
    CHECK(server.pendingCount() == 1);
    CHECK(server.stats.packetsReceived == 1);
    CHECK(server.stats.bytesReceived == ftl::osdev::kNetHeaderSize + 9);

    ftl::uint16_t type = 0;
    ftl::uint8_t flags = 0;
    char out[32]{};
    ftl::usize outLen = 0;
    ftl::osdev::netEndpoint from{};
    CHECK(!server.receive(&type, &flags, out, 4, &outLen, &from));
    CHECK(outLen == 9);
    CHECK(server.pendingCount() == 1);
    CHECK(server.receive(&type, &flags, out, sizeof(out), &outLen, &from));
    CHECK(type == 0x1234u);
    CHECK(flags == 5u);
    CHECK(outLen == 9);
    CHECK(std::memcmp(out, payload, 9) == 0);
    CHECK(from.ipv4Host == 0);
    CHECK(from.port == 9000);
    CHECK(from.proto == 1);
    CHECK(server.pendingCount() == 0);
    CHECK(!server.receive(&type, &flags, out, sizeof(out), &outLen, &from));

    ftl::osdev::netEndpoint ep{};
    ep.ipv4Host = 0x01020304u;
    ep.port = 4321;
    ep.proto = 17;
    CHECK(server.sendPacket(ep, 0x0A0Bu, 0x3Cu, payload, 9));
    CHECK(server.update());
    CHECK(server.receiveFrom(ep, &type, &flags, out, sizeof(out), &outLen,
                             &from));
    CHECK(type == 0x0A0Bu);
    CHECK(flags == 0x3Cu);
    CHECK(from.equals(ep));
    CHECK(server.pendingCount() == 0);

    CHECK(server.sendPacket(0x55u, 0u, nullptr, 0));
    CHECK(server.update());
    outLen = 1;
    CHECK(server.receive(&type, &flags, nullptr, 0, &outLen, &from));
    CHECK(type == 0x55u);
    CHECK(outLen == 0);

    const ftl::Uint64 checksumBefore = server.stats.checksumErrors;
    const ftl::Uint64 receivedBefore = server.stats.packetsReceived;
    CHECK(server.sendPacket(0x66u, 0u, payload, 9));
    CHECK(link.tail > link.head + ftl::osdev::kNetHeaderSize);
    link.buffer[link.head + ftl::osdev::kNetHeaderSize] ^= 0xFFu;
    CHECK(server.update());
    CHECK(server.stats.checksumErrors == checksumBefore + 1);
    CHECK(server.stats.packetsReceived == receivedBefore);
    CHECK(server.pendingCount() == 0);

    const ftl::Uint64 errorsBefore = server.stats.errors;
    CHECK(server.sendPacket(0x77u, 0u, payload, 9));
    CHECK(link.tail > link.head);
    link.buffer[link.head] ^= 0xFFu;
    CHECK(server.update());
    CHECK(server.stats.errors > errorsBefore);
    CHECK(server.pendingCount() == 0);

    CHECK(server.sendPacket(0x88u, 0u, payload, 9));
    CHECK(server.update());
    CHECK(server.pendingCount() == 1);

    CHECK(server.stop());
    CHECK(link.closeCalls == 1);
    CHECK(!server.running);
    CHECK(server.stop());
    CHECK(link.closeCalls == 1);
    CHECK(!server.sendPacket(0x99u, 0u, payload, 9));

    mockLink badFrameLink;
    badFrameLink.peer = &badFrameLink;
    ftl::osdev::netServer badFrameServer;
    badFrameServer.set.bind(makeBinding(&badFrameLink));
    badFrameServer.set.maxFrame(10);
    CHECK(!badFrameServer.start());
    badFrameServer.set.maxFrame(ftl::osdev::kNetBufferCapacity);
    CHECK(badFrameServer.start());
    CHECK(badFrameServer.stop());
    CHECK(badFrameLink.closeCalls == 1);

    mockLink closeLessLink;
    closeLessLink.peer = &closeLessLink;
    ftl::osdev::netBackendBinding closeLess = makeBinding(&closeLessLink);
    closeLess.ops.close = nullptr;
    ftl::osdev::netServer closeLessServer;
    closeLessServer.set.bind(closeLess);
    CHECK(closeLessServer.start());
    CHECK(closeLessServer.stop());
    CHECK(closeLessLink.closeCalls == 0);
}

void testNetFacade() {
    mockLink portA;
    mockLink portB;
    portA.peer = &portB;
    portB.peer = &portA;
    portA.txChunk = 4;
    portB.rxChunk = 4;

    ftl::osdev::netFacade sender;
    ftl::osdev::netFacade receiver;
    CHECK(!sender.start());
    sender.set.bind(makeBinding(&portA)).mtu(1500).maxFrame(1024);
    receiver.set.bind(makeBinding(&portB)).maxFrame(1024);
    CHECK(sender.start());
    CHECK(receiver.start());
    CHECK(sender.isActive());
    CHECK(receiver.isActive());

    ftl::osdev::netEndpoint ep1{};
    ep1.ipv4Host = 0x0A000001u;
    ep1.port = 7001;
    ep1.proto = 6;
    ftl::osdev::netEndpoint ep2{};
    ep2.ipv4Host = 0x0A000002u;
    ep2.port = 7002;
    ep2.proto = 17;

    ftl::uint16_t type = 0;
    ftl::uint8_t flags = 0;
    char out[64]{};
    ftl::usize outLen = 0;
    ftl::osdev::netEndpoint from{};

    CHECK(!receiver.checkPacket(ep1, &type, out, sizeof(out), &outLen));
    CHECK(!receiver.receivePacket(&from, &type, out, sizeof(out), &outLen,
                                  10));

    const char one[] = "one";
    const char two[] = "two";
    CHECK(sender.sendPacket(ep1, 0x1111u, 0x11u, one, 3));
    CHECK(sender.sendPacket(ep2, 0x2222u, 0x22u, two, 3));
    CHECK(sender.stats().packetsSent == 2);

    CHECK(receiver.waitPacket(ep2, &type, out, sizeof(out), &outLen, 500));
    CHECK(type == 0x2222u);
    CHECK(outLen == 3);
    CHECK(std::memcmp(out, two, 3) == 0);

    CHECK(receiver.checkPacket(&from, &type, &flags, out, sizeof(out),
                               &outLen));
    CHECK(type == 0x1111u);
    CHECK(flags == 0x11u);
    CHECK(from.equals(ep1));
    CHECK(outLen == 3);
    CHECK(std::memcmp(out, one, 3) == 0);

    const char longPayload[] = "12345678";
    CHECK(sender.sendPacket(ep1, 0x3333u, longPayload, 8));
    CHECK(!receiver.checkPacket(&from, &type, out, 2, &outLen));
    CHECK(outLen == 8);
    CHECK(receiver.waitPacket(&from, &type, out, sizeof(out), &outLen, 100));
    CHECK(type == 0x3333u);
    CHECK(outLen == 8);
    CHECK(std::memcmp(out, longPayload, 8) == 0);
    CHECK(from.equals(ep1));

    const char direct[] = "direct";
    CHECK(sender.sendPacket(ep1, 0x4444u, 0x44u, direct, 6));
    CHECK(receiver.receivePacket(&from, &type, &flags, out, sizeof(out),
                                 &outLen, 100));
    CHECK(type == 0x4444u);
    CHECK(flags == 0x44u);
    CHECK(outLen == 6);
    CHECK(std::memcmp(out, direct, 6) == 0);
    CHECK(from.equals(ep1));

    CHECK(sender.sendPacket(ep2, 0x5555u, direct, 6));
    CHECK(receiver.update());
    CHECK(receiver.checkPacket(ep2, &from, &type, out, sizeof(out), &outLen));
    CHECK(type == 0x5555u);
    CHECK(from.equals(ep2));

    const ftl::Uint64 checksumBefore = receiver.stats().checksumErrors;
    CHECK(sender.sendPacket(ep1, 0x6666u, direct, 6));
    portB.buffer[portB.head + ftl::osdev::kNetHeaderSize] ^= 0xFFu;
    CHECK(receiver.update());
    CHECK(receiver.stats().checksumErrors == checksumBefore + 1);
    CHECK(!receiver.checkPacket(&from, &type, out, sizeof(out), &outLen));

    CHECK(!receiver.waitPacket(ep1, &type, out, sizeof(out), &outLen, 0));

    CHECK(sender.stop());
    CHECK(receiver.stop());
    CHECK(portA.closeCalls == 1);
    CHECK(portB.closeCalls == 1);
    CHECK(!sender.isActive());
    CHECK(!receiver.isActive());
    CHECK(!sender.sendPacket(ep1, 0x7777u, direct, 6));
}

} // namespace

int main() {
    testHostBackend();
    testBackendTables();
    testFreestandingBackend();
    testNetServer();
    testNetFacade();
    if (gFailures != 0) {
        std::fprintf(stderr, "OsdevBackendTest FAILED (%d errors)\n",
                     gFailures);
        return 1;
    }
    std::printf("OsdevBackendTest PASS\n");
    return 0;
}
