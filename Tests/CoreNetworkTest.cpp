#if !defined(_WIN32)
#  define FTL_REACTOR_TEST_HOOKS 1
#endif
#include "core/network.hpp"
#include "core/packet.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <type_traits>
#if defined(_WIN32)
#  include <io.h>
#  include <fcntl.h>
#else
#  include <unistd.h>
#endif
#include <utility>
#include <vector>

using namespace ftl::net;

namespace {

int gChecks = 0;

#define CHECK(condition)                                                        \
    do {                                                                        \
        ++gChecks;                                                              \
        if (!(condition)) {                                                     \
            std::fprintf(stderr, "CHECK failed %s:%d: %s\n", __FILE__, __LINE__, \
                         #condition);                                           \
            std::fflush(stderr);                                                \
            std::abort();                                                       \
        }                                                                       \
    } while (false)

using Clock = std::chrono::steady_clock;

#if defined(_WIN32)
inline int PlatformPipe(int fds[2]) { return ::_pipe(fds, 4096, _O_BINARY); }
inline int PlatformWrite(int fd, const void* data, unsigned count) {
    return ::_write(fd, data, count);
}
inline int PlatformRead(int fd, void* data, unsigned count) {
    return ::_read(fd, data, count);
}
inline int PlatformClose(int fd) { return ::_close(fd); }
#else
inline int PlatformPipe(int fds[2]) { return ::pipe(fds); }
inline int PlatformWrite(int fd, const void* data, unsigned count) {
    return static_cast<int>(::write(fd, data, count));
}
inline int PlatformRead(int fd, void* data, unsigned count) {
    return static_cast<int>(::read(fd, data, count));
}
inline int PlatformClose(int fd) { return ::close(fd); }
#endif

i64 ElapsedMs(Clock::time_point start) noexcept {
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                             Clock::now() - start)
                             .count();
    return static_cast<i64>(elapsed);
}

template <typename Predicate>
bool WaitUntil(Predicate predicate, i64 timeoutMs) {
    const Clock::time_point start = Clock::now();
    while (!predicate()) {
        if (ElapsedMs(start) > timeoutMs) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

template <typename T>
inline constexpr bool IsPolymorphicV = std::is_polymorphic_v<T>;

struct DummyHandler {
    usize OnData(WorkerContext&, Connection&, ByteSpan data) noexcept {
        return data.Length;
    }
};

static_assert(!IsPolymorphicV<Event>);
static_assert(!IsPolymorphicV<ReactorToken>);
static_assert(!IsPolymorphicV<EpollBackend>);
static_assert(!IsPolymorphicV<PollBackend<8>>);
static_assert(!IsPolymorphicV<SelectBackend<8>>);
static_assert(!IsPolymorphicV<IoUringBackend<8>>);
static_assert(!IsPolymorphicV<Connection>);
static_assert(!IsPolymorphicV<WorkerContext>);
static_assert(!IsPolymorphicV<HighloadServer<DummyHandler>>);
static_assert(ftl::IsTriviallyCopyableV<ReactorToken>);
static_assert(ftl::IsTriviallyCopyableV<Event>);
static_assert(sizeof(ReactorToken) == 8);
static_assert(sizeof(Event) == 16);
static_assert(ReactorBackend<BestReactorBackend>);
static_assert(ReactorBackend<EpollBackend>);
static_assert(ReactorBackend<PollBackend<1024>>);
static_assert(ReactorBackend<SelectBackend<1024>>);
static_assert(ReactorBackend<IoUringBackend<1024>>);
static_assert(HighloadHandler<DummyHandler>);

template <typename ReactorType>
Result<ReadyEvents> WaitWithRetry(ReactorType& reactor, ftl::span<Event> output,
                                  i32 timeoutMs) {
    const Clock::time_point start = Clock::now();
    for (;;) {
        Result<ReadyEvents> result = reactor.Wait(output, timeoutMs);
        if (result.error != ReactorError::Interrupted) {
            return result;
        }
        if (timeoutMs <= 0) {
            continue;
        }
        const i64 elapsed = ElapsedMs(start);
        if (elapsed >= static_cast<i64>(timeoutMs)) {
            return Result<ReadyEvents>(ReadyEvents(output, 0));
        }
        const i64 remaining = static_cast<i64>(timeoutMs) - elapsed;
        timeoutMs = static_cast<i32>(remaining > 0 ? remaining : 1);
    }
}

template <typename Backend>
void TestReactorBackend(const char* name) {
    Reactor<Backend> reactor;
    if (!reactor.IsValid()) {
        std::printf("[SKIP] reactor backend %s unavailable\n", name);
        return;
    }
    Event events[8];
    const ftl::span<Event> output(events, 8);

    const Result<ReadyEvents> emptyResult =
        reactor.Wait(ftl::span<Event>(), 10);
    CHECK(!emptyResult);
    CHECK(emptyResult.error == ReactorError::InvalidArgument);

    const Clock::time_point start = Clock::now();
    Result<ReadyEvents> result = WaitWithRetry(reactor, output, 20);
    CHECK(result.error == ReactorError::None);
    CHECK(result.value.Count == 0);
    CHECK(ElapsedMs(start) >= 5);

    int pipeFds[2] = {-1, -1};
    CHECK(PlatformPipe(pipeFds) == 0);
    CHECK(reactor.Add(pipeFds[0], Interest::Readable, ReactorToken(100)) ==
          ReactorError::None);
    CHECK(reactor.Add(pipeFds[0], Interest::Readable, ReactorToken(101)) ==
          ReactorError::AlreadyExists);
    CHECK(reactor.Add(-1, Interest::Readable, ReactorToken(102)) !=
          ReactorError::None);

    const char byte = 'x';
    CHECK(PlatformWrite(pipeFds[1], &byte, 1) == 1);
    result = WaitWithRetry(reactor, output, 200);
    CHECK(result.error == ReactorError::None);
    CHECK(result.value.Count == 1);
    CHECK(result.value[0].Token.UserData == 100);
    CHECK(HasEvent(result.value[0].Ready, EventMask::Readable));
    char received = 0;
    CHECK(PlatformRead(pipeFds[0], &received, 1) == 1);
    CHECK(received == byte);

    CHECK(reactor.Modify(pipeFds[0], Interest::Readable, ReactorToken(200)) ==
          ReactorError::None);
    CHECK(PlatformWrite(pipeFds[1], &byte, 1) == 1);
    result = WaitWithRetry(reactor, output, 200);
    CHECK(result.error == ReactorError::None);
    CHECK(result.value.Count == 1);
    CHECK(result.value[0].Token.UserData == 200);
    CHECK(PlatformRead(pipeFds[0], &received, 1) == 1);

    CHECK(reactor.Wake() == ReactorError::None);
    result = WaitWithRetry(reactor, output, 200);
    CHECK(result.error == ReactorError::None);
    CHECK(result.value.Count == 0);
    CHECK(reactor.DrainWake() == ReactorError::None);

    CHECK(reactor.Remove(pipeFds[0]) == ReactorError::None);
    CHECK(reactor.Remove(pipeFds[0]) != ReactorError::None);
    CHECK(reactor.Close() == ReactorError::None);
    CHECK(PlatformClose(pipeFds[0]) == 0);
    CHECK(PlatformClose(pipeFds[1]) == 0);
    std::printf("[ OK ] reactor %s (%s)\n", name, Backend::Name());
}

void TestCoreReactor() {
    CHECK(NativeReactorBackendName() != nullptr);
    CHECK(DetectBestBackend() != ReactorBackendKind::None);
    CHECK(ReactorBackendKindName(DetectBestBackend()) != nullptr);
    TestReactorBackend<EpollBackend>("epoll");
    TestReactorBackend<PollBackend<1024>>("poll");
    TestReactorBackend<SelectBackend<1024>>("select");
    TestReactorBackend<BestReactorBackend>("best");
}

void TestBufferAndCodecs() {
    BufferPool pool(256, 3);
    Buffer first = pool.Acquire();
    Buffer second = pool.Acquire();
    Buffer third = pool.Acquire();
    CHECK(first.Data() != nullptr && second.Data() != nullptr &&
          third.Data() != nullptr);
    CHECK(pool.Acquire().Data() == nullptr);
    BufferPoolCore::Stats stats = pool.GetStats();
    CHECK(stats.Allocated == 3 && stats.InUse == 3 && stats.Exhausted == 1);
    pool.Release(static_cast<Buffer&&>(first));
    stats = pool.GetStats();
    CHECK(stats.InUse == 2 && stats.Cached == 1);
    Buffer reused = pool.Acquire();
    CHECK(reused.Data() != nullptr);
    stats = pool.GetStats();
    CHECK(stats.Hits == 1 && stats.InUse == 3);
    pool.Release(static_cast<Buffer&&>(reused));
    pool.Release(static_cast<Buffer&&>(second));
    pool.Release(static_cast<Buffer&&>(third));
    stats = pool.GetStats();
    CHECK(stats.InUse == 0 && stats.Cached == 3);

    Buffer buffer;
    CHECK(buffer.Append("hello", 5));
    CHECK(buffer.Size() == 5 && buffer.View().Length == 5);
    CHECK(buffer.Consume(2));
    CHECK(buffer.Size() == 3);
    CHECK(std::memcmp(buffer.Data(), "llo", 3) == 0);
    CHECK(buffer.Append(buffer.View()));
    CHECK(buffer.Size() == 6);
    CHECK(std::memcmp(buffer.Data(), "llollo", 6) == 0);

    u8 storage[64] = {};
    ByteWriter writer(MutableByteSpan(storage, sizeof(storage)), Endian::Big);
    CHECK(writer.WriteU16(0x1234));
    CHECK(writer.WriteU32(0x89ABCDEFu));
    CHECK(writer.WriteU64(0x0102030405060708ull));
    CHECK(writer.WriteBytes("ok", 2));
    CHECK(writer.Written() == 16);
    ByteReader reader(ByteSpan(storage, writer.Written()), Endian::Big);
    u16 u16Value = 0;
    u32 u32Value = 0;
    u64 u64Value = 0;
    CHECK(reader.ReadU16(&u16Value) && u16Value == 0x1234);
    CHECK(reader.ReadU32(&u32Value) && u32Value == 0x89ABCDEFu);
    CHECK(reader.ReadU64(&u64Value) && u64Value == 0x0102030405060708ull);
    char text[3] = {};
    CHECK(reader.ReadBytes(text, 2));
    CHECK(text[0] == 'o' && text[1] == 'k');
    CHECK(reader.Empty());
    CHECK(!reader.ReadU16(&u16Value));

    u8 wire[128] = {};
    usize written = 0;
    const u8 payload[5] = {1, 2, 3, 4, 5};
    CHECK(EncodeFrame(42, 7, ByteSpan(payload, sizeof(payload)),
                      MutableByteSpan(wire, sizeof(wire)), &written, 64) ==
          NetError::None);
    CHECK(written == detail::kFrameHeaderSize + sizeof(payload));
    FrameView view{};
    usize consumed = 0;
    CHECK(TryDecodeFrame(ByteSpan(wire, written), &view, &consumed, 64) ==
          NetError::None);
    CHECK(consumed == written);
    CHECK(view.Type == 42 && view.Flags == 7 &&
          view.Payload.Length == sizeof(payload));
    CHECK(view.Payload.Data == wire + detail::kFrameHeaderSize);
    CHECK(std::memcmp(view.Payload.Data, payload, sizeof(payload)) == 0);

    u8 badChecksum[128];
    std::memcpy(badChecksum, wire, written);
    badChecksum[written - 1] = static_cast<u8>(badChecksum[written - 1] ^ 0xFFu);
    CHECK(TryDecodeFrame(ByteSpan(badChecksum, written), &view, &consumed, 64) ==
          NetError::ChecksumMismatch);
    CHECK(TryDecodeFrame(ByteSpan(wire, 4), &view, &consumed, 64) ==
          NetError::NeedMoreData);
    u8 badMagic[128];
    std::memcpy(badMagic, wire, written);
    badMagic[0] = static_cast<u8>(badMagic[0] ^ 0xFFu);
    CHECK(TryDecodeFrame(ByteSpan(badMagic, written), &view, &consumed, 64) ==
          NetError::BadMagic);

    usize secondWritten = 0;
    const u8 payloadTwo[3] = {9, 8, 7};
    CHECK(EncodeFrame(43, 1, ByteSpan(payloadTwo, sizeof(payloadTwo)),
                      MutableByteSpan(wire + written, sizeof(wire) - written),
                      &secondWritten, 64) == NetError::None);
    const usize total = written + secondWritten;
    alignas(16) u8 external[256] = {};
    FrameDecoder decoder(64);
    CHECK(decoder.BindExternal(MutableByteSpan(external, sizeof(external)), 64));
    CHECK(decoder.IsExternal());
    CHECK(decoder.Append(wire, 7) == NetError::None);
    CHECK(decoder.Append(wire + 7, total - 7) == NetError::None);
    NetError error = NetError::None;
    CHECK(decoder.NextFrame(&view, &error));
    CHECK(error == NetError::None);
    CHECK(view.Type == 42 && view.Payload.Data == external + 16);
    CHECK(std::memcmp(view.Payload.Data, payload, sizeof(payload)) == 0);
    CHECK(decoder.NextFrame(&view, &error));
    CHECK(view.Type == 43 && view.Payload.Data == external + 16 + written);
    CHECK(view.Payload.Length == sizeof(payloadTwo));
    CHECK(!decoder.NextFrame(&view, &error));
    CHECK(error == NetError::NeedMoreData);
    CHECK(decoder.Buffered() == 0);
}

void TestSocketsAndAddresses() {
    CHECK(std::strcmp(SocketErrorName(SocketError::None), "None") == 0);
    CHECK(std::strcmp(SocketErrorName(SocketError::Timeout), "Timeout") == 0);
    CHECK(GetBackendKind() != BackendKind::Custom);
    CHECK(GetBackendName() != nullptr);

    Address parsed;
    CHECK(ParseAddress("127.0.0.1:8080", &parsed));
    CHECK(parsed == Address::LoopbackIpv4(8080));
    CHECK(parsed.Port() == 8080);
    char text[64] = {};
    CHECK(parsed.Format(text, sizeof(text)));
    CHECK(std::strcmp(text, "127.0.0.1:8080") == 0);
    Address parsed6;
    CHECK(ParseAddress("[::1]:443", &parsed6));
    CHECK(parsed6 == Address::LoopbackIpv6(443));
    CHECK(parsed6.Format(text, sizeof(text)));

    TcpListener listener;
    CHECK(listener.OpenIpv4().Ok());
#if defined(_WIN32)
    CHECK(listener.SetReuseAddress(true).Error == SocketError::NotSupported);
    CHECK(listener.SetReuseAddress(false).Ok());
    CHECK(listener.SetExclusiveAddressUse(true).Ok());
#else
    CHECK(listener.SetReuseAddress(true).Ok());
#endif
    CHECK(listener.Bind(Address::LoopbackIpv4(0)).Ok());
    CHECK(listener.Listen(16).Ok());
    u16 port = 0;
    CHECK(listener.LocalPort(&port).Ok());
    CHECK(port != 0);

    TcpListener duplicate;
    CHECK(duplicate.OpenIpv4().Ok());
    const SocketResult duplicateBind =
        duplicate.Bind(Address::LoopbackIpv4(port), true);
    CHECK(!duplicateBind.Ok());
    CHECK(duplicateBind.Error == SocketError::AddressInUse ||
          duplicateBind.Error == SocketError::PermissionDenied);
    CHECK(duplicate.Close().Ok());

    TcpStream client;
    CHECK(TcpStream::Connect(Address::LoopbackIpv4(port), &client, 2000).Ok());
    CHECK(client.SetNoDelay(true).Ok());
    Address peer;
    TcpStream accepted;
    CHECK(listener.Accept(&peer, &accepted, 2000).Ok());
    CHECK(peer.Port() != 0);
    CHECK(client.SendAll("socket", 6, 2000).Ok());
    char received[8] = {};
    CHECK(accepted.RecvExact(received, 6, 2000).Ok());
    CHECK(std::strcmp(received, "socket") == 0);
    CHECK(accepted.SendAll("back", 4, 2000).Ok());
    char reply[5] = {};
    CHECK(client.RecvExact(reply, 4, 2000).Ok());
    CHECK(std::memcmp(reply, "back", 4) == 0);
    CHECK(accepted.ShutdownSend().Ok());
    char eof = 0;
    const SocketIoResult afterShutdown = client.RecvSome(&eof, 1, 2000);
    CHECK(afterShutdown.Error != SocketError::None || afterShutdown.Bytes == 0);
    CHECK(accepted.Close().Ok());
    CHECK(client.Close().Ok());
    CHECK(listener.Close().Ok());

    UdpSocket receiver;
    UdpSocket sender;
    CHECK(receiver.OpenIpv4().Ok());
    CHECK(sender.OpenIpv4().Ok());
    CHECK(receiver.Bind(Address::LoopbackIpv4(0)).Ok());
    Address receiverAddress;
    CHECK(receiver.LocalAddress(&receiverAddress).Ok());
#if defined(_WIN32)
    UdpSocket duplicateUdp;
    CHECK(duplicateUdp.OpenIpv4().Ok());
    const SocketResult reuseUdpBind =
        duplicateUdp.Bind(Address::LoopbackIpv4(receiverAddress.Port()), true);
    CHECK(reuseUdpBind.Error == SocketError::NotSupported);
    const SocketResult duplicateUdpBind =
        duplicateUdp.Bind(Address::LoopbackIpv4(receiverAddress.Port()), false);
    CHECK(!duplicateUdpBind.Ok());
    CHECK(duplicateUdpBind.Error == SocketError::AddressInUse ||
          duplicateUdpBind.Error == SocketError::PermissionDenied);
    CHECK(duplicateUdp.Close().Ok());
#endif
    CHECK(sender.SendTo("udp", 3, receiverAddress, 2000).Ok());
    char datagram[8] = {};
    Address senderAddress;
    const SocketIoResult datagramResult =
        receiver.RecvFrom(datagram, sizeof(datagram), &senderAddress, 2000);
    CHECK(datagramResult.Ok() && datagramResult.Bytes == 3);
    CHECK(std::memcmp(datagram, "udp", 3) == 0);
    CHECK(senderAddress.Port() != 0);

    PollFd pollFd;
    pollFd.Handle = receiver.Native();
    pollFd.Events = PollEvent::Readable;
    i32 ready = 0;
    CHECK(Poll(&pollFd, 1, 100, &ready).Ok());
    CHECK(ready == 0);
    CHECK(sender.SendTo("x", 1, receiverAddress, 2000).Ok());
    CHECK(Poll(&pollFd, 1, 1000, &ready).Ok());
    CHECK(ready == 1 && HasEvent(pollFd.Revents, PollEvent::Readable));
    CHECK(sender.Close().Ok());
    CHECK(receiver.Close().Ok());
}

struct EchoCtx {
    std::atomic<u64> workerAccepts[4];
    std::atomic<u64> closes{0};
    std::atomic<int> lastReason{0};

    EchoCtx() {
        for (int i = 0; i < 4; ++i) {
            workerAccepts[i].store(0, std::memory_order_relaxed);
        }
    }
};

struct EchoHandler {
    EchoCtx* ContextOf(WorkerContext& worker) noexcept {
        return static_cast<EchoCtx*>(worker.Config().Context);
    }
    void OnOpen(WorkerContext& worker, Connection&) noexcept {
        ContextOf(worker)->workerAccepts[worker.Id() & 3u].fetch_add(
            1, std::memory_order_relaxed);
    }
    usize OnData(WorkerContext& worker, Connection& conn,
                 ByteSpan data) noexcept {
        (void)worker;
        conn.MarkRequestComplete();
        (void)conn.Send(data);
        return data.Length;
    }
    void OnClose(WorkerContext& worker, Connection&, CloseReason reason) noexcept {
        EchoCtx* context = ContextOf(worker);
        context->closes.fetch_add(1, std::memory_order_relaxed);
        context->lastReason.store(static_cast<int>(reason),
                                  std::memory_order_relaxed);
    }
    void OnReject(WorkerContext& worker, Socket& socket) noexcept {
        (void)worker;
        (void)socket.Close();
    }
};

ServerConfig BaseConfig(u32 workers, usize maxConnections) {
    ServerConfig config;
    config.BindAddress = Address::LoopbackIpv4(0);
    config.Port = 0;
    config.Workers = workers;
    config.Backlog = 128;
    config.MaxConnectionsPerWorker = maxConnections;
    config.BufferBlockSize = 512;
    config.MaxInputBytes = 512;
    config.MaxOutputBytes = 4096;
    config.TcpNoDelay = true;
    config.ReusePort = true;
    return config;
}

bool BestAsyncIoAvailable() {
#if !defined(_WIN32)
    if constexpr (BestReactorBackend::kAsyncIo) {
        IoUringBackend<16> probe;
        if (probe.Init() != ReactorError::None) {
            return false;
        }
        const bool available = probe.AsyncIoAvailable();
        (void)probe.Close();
        return available;
    }
#endif
    return false;
}

class MinimalCustomBackend {
public:
    static constexpr const char* Name() noexcept { return "minimal_select"; }
    ReactorError Init() noexcept { return Inner_.Init(); }
    ReactorError Close() noexcept { return Inner_.Close(); }
    bool IsValid() const noexcept { return Inner_.IsValid(); }
    ReactorError LastError() const noexcept { return Inner_.LastError(); }
    ReactorError Add(ReactorFd fd, Interest interest,
                     ReactorToken token) noexcept {
        return Inner_.Add(fd, interest, token);
    }
    ReactorError Modify(ReactorFd fd, Interest interest,
                        ReactorToken token) noexcept {
        return Inner_.Modify(fd, interest, token);
    }
    ReactorError Remove(ReactorFd fd) noexcept { return Inner_.Remove(fd); }
    Result<ReadyEvents> Wait(ftl::span<Event> out, i32 timeoutMs) noexcept {
        return Inner_.Wait(out, timeoutMs);
    }
    ReactorError Wake() noexcept { return Inner_.Wake(); }
    ReactorError DrainWake() noexcept { return Inner_.DrainWake(); }

private:
    SelectBackend<1024> Inner_;
};

static_assert(ReactorBackend<MinimalCustomBackend>);

struct FaultAsyncState {
    std::atomic<u32> failRecv{0};
    std::atomic<u32> failSend{0};
    std::atomic<u32> cancelBusy{0};
    std::atomic<u32> cancelInterrupted{0};
    std::atomic<u32> cancelCalls{0};
    std::atomic<bool> cancelFatal{false};
    std::atomic<bool> armWaitZeroOnCancel{false};
    std::atomic<bool> waitZeroOnce{false};
};

FaultAsyncState gFaultAsync;

void ResetFaultAsync() {
    gFaultAsync.failRecv.store(0);
    gFaultAsync.failSend.store(0);
    gFaultAsync.cancelBusy.store(0);
    gFaultAsync.cancelInterrupted.store(0);
    gFaultAsync.cancelCalls.store(0);
    gFaultAsync.cancelFatal.store(false);
    gFaultAsync.armWaitZeroOnCancel.store(false);
    gFaultAsync.waitZeroOnce.store(false);
}

class FaultAsyncBackend {
public:
    using Inner = IoUringBackend<1024>;
    using Completion = Inner::Completion;
    static constexpr const char* Name() noexcept { return "fault_io_uring"; }
    static constexpr bool kAsyncIo = Inner::kAsyncIo;

    ReactorError Init() noexcept { return Inner_.Init(); }
    ReactorError Close() noexcept { return Inner_.Close(); }
    bool IsValid() const noexcept { return Inner_.IsValid(); }
    ReactorError LastError() const noexcept { return Inner_.LastError(); }
    const char* ActiveBackendName() const noexcept {
        return Inner_.ActiveBackendName();
    }
    bool UsingFallback() const noexcept { return Inner_.UsingFallback(); }
    bool AsyncIoAvailable() const noexcept {
        return Inner_.AsyncIoAvailable();
    }
    ReactorError Add(ReactorFd fd, Interest interest,
                     ReactorToken token) noexcept {
        return Inner_.Add(fd, interest, token);
    }
    ReactorError Modify(ReactorFd fd, Interest interest,
                        ReactorToken token) noexcept {
        return Inner_.Modify(fd, interest, token);
    }
    ReactorError Remove(ReactorFd fd) noexcept { return Inner_.Remove(fd); }
    Result<ReadyEvents> Wait(ftl::span<Event> out, i32 timeoutMs) noexcept {
        return Inner_.Wait(out, timeoutMs);
    }
    ReactorError Wake() noexcept { return Inner_.Wake(); }
    ReactorError DrainWake() noexcept { return Inner_.DrainWake(); }
    ReactorError SubmitAccept(ReactorFd fd, void* address,
                              void* addressLength, int flags,
                              u64 userData) noexcept {
        return Inner_.SubmitAccept(fd, address, addressLength, flags, userData);
    }
    ReactorError SubmitRecv(ReactorFd fd, void* buffer, u32 length,
                            u64 userData, u32 flags = 0) noexcept {
        if (Consume(gFaultAsync.failRecv)) {
            return ReactorError::Interrupted;
        }
        return Inner_.SubmitRecv(fd, buffer, length, userData, flags);
    }
    ReactorError SubmitSend(ReactorFd fd, const void* buffer, u32 length,
                            u32 flags, u64 userData) noexcept {
        if (Consume(gFaultAsync.failSend)) {
            return ReactorError::Interrupted;
        }
        return Inner_.SubmitSend(fd, buffer, length, flags, userData);
    }
    ReactorError SubmitCancel(u64 userData) noexcept {
        gFaultAsync.cancelCalls.fetch_add(1, std::memory_order_relaxed);
        if (gFaultAsync.armWaitZeroOnCancel.exchange(
                false, std::memory_order_acq_rel)) {
            gFaultAsync.waitZeroOnce.store(true, std::memory_order_release);
        }
        if (gFaultAsync.cancelFatal.load(std::memory_order_relaxed)) {
            return ReactorError::IoError;
        }
        if (Consume(gFaultAsync.cancelBusy)) {
            return ReactorError::Busy;
        }
        if (Consume(gFaultAsync.cancelInterrupted)) {
            return ReactorError::Interrupted;
        }
        return Inner_.SubmitCancel(userData);
    }
    ReactorError Submit() noexcept { return Inner_.Submit(); }
    Result<usize> WaitCompletions(ftl::span<Completion> out,
                                  i32 timeoutMs) noexcept {
        if (gFaultAsync.waitZeroOnce.exchange(false,
                                             std::memory_order_acq_rel)) {
            return Result<usize>(0u);
        }
        return Inner_.WaitCompletions(out, timeoutMs);
    }

private:
    static bool Consume(std::atomic<u32>& counter) noexcept {
        u32 value = counter.load(std::memory_order_relaxed);
        while (value != 0) {
            if (counter.compare_exchange_weak(
                    value, value - 1u, std::memory_order_relaxed)) {
                return true;
            }
        }
        return false;
    }

    Inner Inner_;
};

void TestMultiWorkerEcho() {
    EchoCtx context;
    ServerConfig config = BaseConfig(2, 128);
    config.Context = &context;
    HighloadServer<EchoHandler> server(config);
#if defined(_WIN32)
    constexpr u32 kExpectedWorkers = 1;
#else
    constexpr u32 kExpectedWorkers = 2;
#endif
    CHECK(server.WorkerCount() == kExpectedWorkers);
    CHECK(server.Start() == ReactorError::None);
    CHECK(server.IsRunning());
    CHECK(server.Port() != 0);
    CHECK(server.ActiveBackendName() != nullptr);

    const Address target = Address::LoopbackIpv4(server.Port());
    constexpr int kConnections = 128;
    for (int i = 0; i < kConnections; ++i) {
        TcpStream stream;
        CHECK(TcpStream::Connect(target, &stream, 2000).Ok());
        const u8 sendByte = static_cast<u8>((i * 7 + 1) & 0xFF);
        CHECK(stream.SendAll(&sendByte, 1, 2000).Ok());
        u8 received = 0;
        CHECK(stream.RecvExact(&received, 1, 2000).Ok());
        CHECK(received == sendByte);
        CHECK(stream.Close().Ok());
    }
    CHECK(WaitUntil([&] {
        return server.Stats().Closed >= static_cast<u64>(kConnections) &&
               server.Stats().Active == 0;
    }, 5000));
    const ServerStats stats = server.Stats();
    CHECK(stats.Accepted >= static_cast<u64>(kConnections));
    CHECK(stats.Requests >= static_cast<u64>(kConnections));
    CHECK(stats.BytesRead >= static_cast<u64>(kConnections));
    CHECK(stats.BytesWritten >= static_cast<u64>(kConnections));
    CHECK(stats.Workers == kExpectedWorkers);
    CHECK(context.workerAccepts[0].load() > 0);
#if !defined(_WIN32)
    CHECK(context.workerAccepts[1].load() > 0);
#endif
    CHECK(server.WorkerStatsFor(0).Accepted > 0);
#if !defined(_WIN32)
    CHECK(server.WorkerStatsFor(1).Accepted > 0);
#endif
    CHECK(server.WakeWorker(0) == ReactorError::None);
    CHECK(server.WakeAll() == ReactorError::None);
    CHECK(server.Stop() == ReactorError::None);
    CHECK(!server.IsRunning());
    CHECK(server.Stats().Workers == kExpectedWorkers);
    std::printf("[ OK ] multi-worker echo %llu/%llu workers\n",
                static_cast<unsigned long long>(context.workerAccepts[0].load()),
                static_cast<unsigned long long>(context.workerAccepts[1].load()));
}

template <typename Backend>
void TestExplicitBackend(const char* name) {
    if constexpr (!Backend::kAvailable) {
        std::printf("[SKIP] explicit backend %s unavailable\n", name);
        return;
    }
    EchoCtx context;
    ServerConfig config = BaseConfig(1, 16);
    config.Context = &context;
    HighloadServer<EchoHandler, Backend> server(config);
    CHECK(server.Start() == ReactorError::None);
    const Address target = Address::LoopbackIpv4(server.Port());
    for (int i = 0; i < 8; ++i) {
        TcpStream stream;
        CHECK(TcpStream::Connect(target, &stream, 2000).Ok());
        CHECK(stream.SendAll("ping", 4, 2000).Ok());
        char reply[4] = {};
        CHECK(stream.RecvExact(reply, 4, 2000).Ok());
        CHECK(std::memcmp(reply, "ping", 4) == 0);
        (void)stream.Close();
    }
    CHECK(WaitUntil([&] { return server.Stats().Closed >= 8; }, 3000));
    CHECK(server.Stop() == ReactorError::None);
    std::printf("[ OK ] explicit backend echo %s\n", name);
}

void TestCustomBackendWithoutAsyncTraits() {
    EchoCtx context;
    ServerConfig config = BaseConfig(1, 8);
    config.Context = &context;
    HighloadServer<EchoHandler, MinimalCustomBackend> server(config);
    CHECK(server.Start() == ReactorError::None);
    CHECK(server.IsRunning());
    CHECK(std::strcmp(server.ActiveBackendName(), "minimal_select") == 0);
    const Address target = Address::LoopbackIpv4(server.Port());
    TcpStream stream;
    CHECK(TcpStream::Connect(target, &stream, 2000).Ok());
    CHECK(stream.SendAll("custom", 6, 2000).Ok());
    char reply[6] = {};
    CHECK(stream.RecvExact(reply, 6, 2000).Ok());
    CHECK(std::memcmp(reply, "custom", 6) == 0);
    (void)stream.Close();
    CHECK(WaitUntil([&] { return server.Stats().Closed >= 1; }, 2000));
    CHECK(server.Stop() == ReactorError::None);
    std::printf("[ OK ] custom backend without async traits\n");
}

void TestBackendCapacityClamp() {
    EchoCtx context;
    ServerConfig config = BaseConfig(1, 64);
    config.Context = &context;
    HighloadServer<EchoHandler, SelectBackend<16>> server(config);
    CHECK(server.Start() == ReactorError::None);
    CHECK(server.Config().MaxConnectionsPerWorker == 15);
    CHECK(server.IsRunning());
    const Address target = Address::LoopbackIpv4(server.Port());
    TcpStream stream;
    CHECK(TcpStream::Connect(target, &stream, 2000).Ok());
    CHECK(stream.SendAll("cap", 3, 2000).Ok());
    char reply[3] = {};
    CHECK(stream.RecvExact(reply, 3, 2000).Ok());
    CHECK(std::memcmp(reply, "cap", 3) == 0);
    (void)stream.Close();
    CHECK(WaitUntil([&] { return server.Stats().Closed >= 1; }, 2000));
    CHECK(server.Stop() == ReactorError::None);
    std::printf("[ OK ] backend capacity clamp\n");
}

struct SlowReplyCtx {
    std::atomic<u64> replies{0};
};

struct SlowReplyHandler {
    SlowReplyCtx* ContextOf(WorkerContext& worker) noexcept {
        return static_cast<SlowReplyCtx*>(worker.Config().Context);
    }
    void OnOpen(WorkerContext&, Connection& conn) noexcept {
        conn.SetPhase(ConnectionPhase::Processing);
    }
    usize OnData(WorkerContext& worker, Connection& conn,
                 ByteSpan data) noexcept {
        std::this_thread::sleep_for(std::chrono::milliseconds(90));
        (void)conn.Send(data);
        ContextOf(worker)->replies.fetch_add(1, std::memory_order_relaxed);
        return data.Length;
    }
};

void TestDirectSendPhaseTimer() {
    SlowReplyCtx context;
    ServerConfig config = BaseConfig(1, 16);
    config.Context = &context;
    config.ProcessingTimeoutMs = 100;
    config.IdleTimeoutMs = 0;
    HighloadServer<SlowReplyHandler, SelectBackend<1024>> server(config);
    CHECK(server.Start() == ReactorError::None);
    const Address target = Address::LoopbackIpv4(server.Port());
    TcpStream stream;
    CHECK(TcpStream::Connect(target, &stream, 2000).Ok());
    CHECK(stream.SendAll("a", 1, 2000).Ok());
    char reply = 0;
    CHECK(stream.RecvExact(&reply, 1, 2000).Ok());
    CHECK(reply == 'a');
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    CHECK(stream.SendAll("b", 1, 2000).Ok());
    reply = 0;
    CHECK(stream.RecvExact(&reply, 1, 2000).Ok());
    CHECK(reply == 'b');
    CHECK(WaitUntil([&] { return context.replies.load() >= 2; }, 2000));
    (void)stream.Close();
    CHECK(server.Stop() == ReactorError::None);
    std::printf("[ OK ] direct-send phase timer reset\n");
}

void TestAsyncInterruptedRetry() {
    if (!BestAsyncIoAvailable()) {
        std::printf("[SKIP] async interrupted retry unavailable\n");
        return;
    }
    ResetFaultAsync();
    gFaultAsync.failRecv.store(1);
    gFaultAsync.failSend.store(1);
    EchoCtx context;
    ServerConfig config = BaseConfig(1, 16);
    config.Context = &context;
    HighloadServer<EchoHandler, FaultAsyncBackend> server(config);
    CHECK(server.Start() == ReactorError::None);
    const Address target = Address::LoopbackIpv4(server.Port());
    TcpStream stream;
    CHECK(TcpStream::Connect(target, &stream, 2000).Ok());
    const char* messages[2] = {"alpha", "beta"};
    for (int i = 0; i < 2; ++i) {
        const usize length = std::strlen(messages[i]);
        CHECK(stream.SendAll(messages[i], length, 2000).Ok());
        char reply[8] = {};
        CHECK(stream.RecvExact(reply, length, 2000).Ok());
        CHECK(std::memcmp(reply, messages[i], length) == 0);
    }
    CHECK(server.Stats().Closed == 0);
    (void)stream.Close();
    CHECK(WaitUntil([&] { return server.Stats().Closed >= 1; }, 2000));
    CHECK(server.Stop() == ReactorError::None);
    ResetFaultAsync();
    std::printf("[ OK ] async interrupted retry keeps connection alive\n");
}

void TestAsyncCancelRetryOnStop() {
    if (!BestAsyncIoAvailable()) {
        std::printf("[SKIP] async cancel retry unavailable\n");
        return;
    }
    {
        ResetFaultAsync();
        gFaultAsync.cancelBusy.store(10);
        gFaultAsync.cancelInterrupted.store(10);
        gFaultAsync.armWaitZeroOnCancel.store(true);
        EchoCtx context;
        ServerConfig config = BaseConfig(1, 8);
        config.Context = &context;
        HighloadServer<EchoHandler, FaultAsyncBackend> server(config);
        CHECK(server.Start() == ReactorError::None);
        const Clock::time_point start = Clock::now();
        CHECK(server.Stop() == ReactorError::None);
        CHECK(ElapsedMs(start) < 3000);
        CHECK(gFaultAsync.cancelCalls.load() > 0);
        CHECK(gFaultAsync.cancelBusy.load() == 0);
        CHECK(gFaultAsync.cancelInterrupted.load() == 0);
    }
    {
        ResetFaultAsync();
        gFaultAsync.cancelFatal.store(true);
        EchoCtx context;
        ServerConfig config = BaseConfig(1, 8);
        config.Context = &context;
        HighloadServer<EchoHandler, FaultAsyncBackend> server(config);
        CHECK(server.Start() == ReactorError::None);
        const Clock::time_point start = Clock::now();
        CHECK(server.Stop() == ReactorError::None);
        CHECK(ElapsedMs(start) < 3000);
        CHECK(gFaultAsync.cancelCalls.load() > 0);
    }
    ResetFaultAsync();
    std::printf("[ OK ] async cancel retry/fatal stop returns\n");
}

struct AsyncBatchCtx {
    std::atomic<int> nextId{0};
    std::atomic<bool> firstSleepStarted{false};
    std::atomic<u64> echoes{0};
    std::atomic<u64> closes{0};
    std::atomic<int> timeoutCloses{0};
};

struct AsyncBatchHandler {
    AsyncBatchCtx* ContextOf(WorkerContext& worker) noexcept {
        return static_cast<AsyncBatchCtx*>(worker.Config().Context);
    }
    void OnOpen(WorkerContext& worker, Connection& conn) noexcept {
        AsyncBatchCtx* context = ContextOf(worker);
        const int id = context->nextId.fetch_add(1, std::memory_order_relaxed);
        conn.SetPhase(ConnectionPhase::Processing);
        if (id == 0) {
            context->firstSleepStarted.store(true, std::memory_order_release);
            std::this_thread::sleep_for(std::chrono::milliseconds(180));
        } else if (id == 1) {
            std::this_thread::sleep_for(std::chrono::milliseconds(180));
        }
    }
    usize OnData(WorkerContext& worker, Connection& conn,
                 ByteSpan data) noexcept {
        AsyncBatchCtx* context = ContextOf(worker);
        conn.SetPhase(ConnectionPhase::Idle);
        conn.MarkRequestComplete();
        (void)conn.Send(data);
        context->echoes.fetch_add(1, std::memory_order_relaxed);
        return data.Length;
    }
    void OnClose(WorkerContext& worker, Connection&, CloseReason reason) noexcept {
        AsyncBatchCtx* context = ContextOf(worker);
        context->closes.fetch_add(1, std::memory_order_relaxed);
        if (reason == CloseReason::ProcessingTimeout) {
            context->timeoutCloses.fetch_add(1, std::memory_order_relaxed);
        }
    }
};

void TestAsyncBatchCacheInvalidation() {
    if (!BestAsyncIoAvailable()) {
        std::printf("[SKIP] async batch cache invalidation unavailable\n");
        return;
    }
    AsyncBatchCtx context;
    ServerConfig config = BaseConfig(1, 16);
    config.Context = &context;
    config.ProcessingTimeoutMs = 100;
    config.IdleTimeoutMs = 0;
    HighloadServer<AsyncBatchHandler> server(config);
    CHECK(server.Start() == ReactorError::None);
    const Address target = Address::LoopbackIpv4(server.Port());
    TcpStream first;
    CHECK(TcpStream::Connect(target, &first, 2000).Ok());
    CHECK(WaitUntil([&] {
        return context.firstSleepStarted.load(std::memory_order_acquire);
    }, 2000));
    TcpStream second;
    TcpStream third;
    CHECK(TcpStream::Connect(target, &second, 2000).Ok());
    CHECK(TcpStream::Connect(target, &third, 2000).Ok());
    CHECK(third.SendAll("C", 1, 2000).Ok());
    char reply = 0;
    CHECK(third.RecvExact(&reply, 1, 3000).Ok());
    CHECK(reply == 'C');
    CHECK(context.echoes.load() >= 1);
    CHECK(context.timeoutCloses.load() >= 1);
    (void)first.Close();
    (void)second.Close();
    (void)third.Close();
    CHECK(server.Stop() == ReactorError::None);
    std::printf("[ OK ] async batch cache invalidation\n");
}

#if !defined(_WIN32)
struct EnterCountCtx {
    std::atomic<u32> submitCalls{0};
};

long HookEnterCount(void* raw, long fd, u32 toSubmit, u32 minComplete,
                    u32 flags, long arg, long argSize) noexcept {
    if (toSubmit > 0) {
        static_cast<EnterCountCtx*>(raw)->submitCalls.fetch_add(
            1, std::memory_order_relaxed);
    }
    return ftl::sys::RawSyscall(
        reactor_detail::kSysIoUringEnter, fd, static_cast<long>(toSubmit),
        static_cast<long>(minComplete), static_cast<long>(flags), arg,
        argSize);
}

struct EnterEintrCtx {
    std::atomic<bool> armed{true};
};

long HookEnterEintrOnce(void* raw, long fd, u32 toSubmit, u32 minComplete,
                        u32 flags, long arg, long argSize) noexcept {
    EnterEintrCtx* context = static_cast<EnterEintrCtx*>(raw);
    if (toSubmit > 0 &&
        context->armed.exchange(false, std::memory_order_acq_rel)) {
        return -4;
    }
    return ftl::sys::RawSyscall(
        reactor_detail::kSysIoUringEnter, fd, static_cast<long>(toSubmit),
        static_cast<long>(minComplete), static_cast<long>(flags), arg,
        argSize);
}

void TestAsyncWaitCompletionsFlush() {
    if (!BestAsyncIoAvailable()) {
        std::printf("[SKIP] async wait completions flush unavailable\n");
        return;
    }
    int fds[2] = {-1, -1};
    CHECK(::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, fds) == 0);
    IoUringBackend<16> ring;
    CHECK(ring.Init() == ReactorError::None);
    CHECK(ring.AsyncIoAvailable());
    using Completion = IoUringBackend<16>::Completion;
    char buffers[8][1] = {};
    for (u32 i = 0; i < 8; ++i) {
        CHECK(ring.SubmitRecv(static_cast<ReactorFd>(fds[0]), &buffers[i][0],
                              1, 0x100u + i, 0) == ReactorError::None);
    }
    CHECK(ring.Submit() == ReactorError::None);
    const char bytes[8] = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h'};
    CHECK(::write(fds[1], bytes, sizeof(bytes)) == 8);
    Completion out[1];
    Result<usize> ready =
        ring.WaitCompletions(ftl::span<Completion>(out, 1), 1000);
    CHECK(ready.error == ReactorError::None);
    CHECK(ready.value == 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    const char sentByte = 'z';
    CHECK(ring.SubmitSend(static_cast<ReactorFd>(fds[1]), &sentByte, 1, 0,
                          0x999u) == ReactorError::None);
    EnterCountCtx counter;
    reactor_detail::IoUringTestHooks hooks{};
    hooks.Context = &counter;
    hooks.Enter = &HookEnterCount;
    reactor_detail::gIoUringTestHooks = &hooks;
    ready = ring.WaitCompletions(ftl::span<Completion>(out, 1), 0);
    reactor_detail::gIoUringTestHooks = nullptr;
    CHECK(ready.error == ReactorError::None);
    CHECK(ready.value == 1);
    CHECK(counter.submitCalls.load() >= 1);
    u32 seen = 2;
    for (int attempt = 0; attempt < 100 && seen < 9; ++attempt) {
        Completion batch[16];
        ready = ring.WaitCompletions(ftl::span<Completion>(batch, 16), 200);
        if (!ready) {
            break;
        }
        seen += static_cast<u32>(ready.value);
        if (ready.value == 0) {
            break;
        }
    }
    CHECK(seen == 9);
    CHECK(ring.Close() == ReactorError::None);
    (void)::close(fds[0]);
    (void)::close(fds[1]);
    std::printf("[ OK ] async WaitCompletions flushes SQ\n");
}

void TestAsyncSubmitEintrOnFullSq() {
    if (!BestAsyncIoAvailable()) {
        std::printf("[SKIP] async SQ full EINTR unavailable\n");
        return;
    }
    int fds[2] = {-1, -1};
    CHECK(::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, fds) == 0);
    IoUringBackend<16> ring;
    CHECK(ring.Init() == ReactorError::None);
    CHECK(ring.AsyncIoAvailable());
    char buffer[1] = {};
    EnterEintrCtx context;
    reactor_detail::IoUringTestHooks hooks{};
    hooks.Context = &context;
    hooks.Enter = &HookEnterEintrOnce;
    reactor_detail::gIoUringTestHooks = &hooks;
    bool sawInterrupted = false;
    for (u32 i = 0; i < 4096; ++i) {
        const ReactorError error = ring.SubmitRecv(
            static_cast<ReactorFd>(fds[0]), buffer, 1, 0x2000u + i, 0);
        if (error == ReactorError::Interrupted) {
            sawInterrupted = true;
            const ReactorError retry = ring.SubmitRecv(
                static_cast<ReactorFd>(fds[0]), buffer, 1, 0x4000u + i, 0);
            CHECK(retry == ReactorError::None);
            break;
        }
        CHECK(error == ReactorError::None);
    }
    reactor_detail::gIoUringTestHooks = nullptr;
    CHECK(sawInterrupted);
    CHECK(!context.armed.load());
    CHECK(ring.Close() == ReactorError::None);
    (void)::close(fds[0]);
    (void)::close(fds[1]);
    std::printf("[ OK ] async SQ full EINTR retry\n");
}

struct WakeRearmFailCtx {
    bool FailNext = false;
};

bool HookFailQueuePollAdd(void* raw) noexcept {
    WakeRearmFailCtx* context = static_cast<WakeRearmFailCtx*>(raw);
    if (context->FailNext) {
        context->FailNext = false;
        return true;
    }
    return false;
}

void TestAsyncWakeRearmFailureKeepsCompletions() {
    if (!BestAsyncIoAvailable()) {
        std::printf("[SKIP] async wake rearm fault unavailable\n");
        return;
    }
    int fds[2] = {-1, -1};
    CHECK(::socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, fds) == 0);
    IoUringBackend<16> ring;
    CHECK(ring.Init() == ReactorError::None);
    CHECK(ring.AsyncIoAvailable());
    using Completion = IoUringBackend<16>::Completion;
    char buffer[4] = {};
    const u64 token = 0x1234u;
    CHECK(ring.SubmitRecv(static_cast<ReactorFd>(fds[0]), &buffer[0], 1,
                          token, 0) == ReactorError::None);
    CHECK(ring.Submit() == ReactorError::None);
    CHECK(::write(fds[1], "x", 1) == 1);
    CHECK(ring.Wake() == ReactorError::None);
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    WakeRearmFailCtx failCtx;
    failCtx.FailNext = true;
    reactor_detail::IoUringTestHooks hooks{};
    hooks.Context = &failCtx;
    hooks.FailQueuePollAdd = &HookFailQueuePollAdd;
    reactor_detail::gIoUringTestHooks = &hooks;
    Completion out[4];
    Result<usize> ready =
        ring.WaitCompletions(ftl::span<Completion>(out, 4), 100);
    CHECK(ready.error == ReactorError::None);
    CHECK(ready.value == 1);
    CHECK(out[0].UserData == token);
    CHECK(out[0].Result == 1);
    CHECK(!failCtx.FailNext);
    reactor_detail::gIoUringTestHooks = nullptr;
    ready = ring.WaitCompletions(ftl::span<Completion>(out, 4), 0);
    CHECK(ready.error == ReactorError::None);
    CHECK(ready.value == 0);
    CHECK(ring.Wake() == ReactorError::None);
    const Clock::time_point wakeStart = Clock::now();
    ready = ring.WaitCompletions(ftl::span<Completion>(out, 4), 1000);
    CHECK(ready.error == ReactorError::None);
    CHECK(ready.value == 0);
    CHECK(ElapsedMs(wakeStart) < 200);

    const u64 token2 = 0x2002u;
    const u64 token3 = 0x3003u;
    CHECK(ring.SubmitRecv(static_cast<ReactorFd>(fds[0]), &buffer[1], 1,
                          token2, 0) == ReactorError::None);
    CHECK(::write(fds[1], "y", 1) == 1);
    CHECK(ring.Submit() == ReactorError::None);
    CHECK(ring.SubmitRecv(static_cast<ReactorFd>(fds[0]), &buffer[2], 1,
                          token3, 0) == ReactorError::None);
    EnterEintrCtx eintrCtx;
    hooks.Context = &eintrCtx;
    hooks.Enter = &HookEnterEintrOnce;
    hooks.FailQueuePollAdd = nullptr;
    reactor_detail::gIoUringTestHooks = &hooks;
    ready = ring.WaitCompletions(ftl::span<Completion>(out, 4), 0);
    CHECK(ready.error == ReactorError::None);
    CHECK(ready.value == 1);
    CHECK(out[0].UserData == token2);
    reactor_detail::gIoUringTestHooks = nullptr;
    CHECK(!eintrCtx.armed.load());
    CHECK(::write(fds[1], "z", 1) == 1);
    ready = ring.WaitCompletions(ftl::span<Completion>(out, 4), 500);
    CHECK(ready.error == ReactorError::None);
    CHECK(ready.value == 1);
    CHECK(out[0].UserData == token3);
    CHECK(ring.Close() == ReactorError::None);
    (void)::close(fds[0]);
    (void)::close(fds[1]);
    std::printf("[ OK ] async wake rearm/flush fault keeps completions\n");
}

void TestWaitCompletionWakeRearmFault() {
    if (!BestAsyncIoAvailable()) {
        std::printf("[SKIP] WaitCompletion wake fault unavailable\n");
        return;
    }
    int fds[2] = {-1, -1};
    CHECK(::pipe(fds) == 0);
    IoUringBackend<16> ring;
    CHECK(ring.Init() == ReactorError::None);
    CHECK(ring.IsValid());
    CHECK(!ring.UsingFallback());
    using Completion = IoUringBackend<16>::Completion;
    WakeRearmFailCtx failCtx;
    failCtx.FailNext = true;
    reactor_detail::IoUringTestHooks hooks{};
    hooks.Context = &failCtx;
    hooks.FailQueuePollAdd = &HookFailQueuePollAdd;
    reactor_detail::gIoUringTestHooks = &hooks;
    CHECK(ring.Wake() == ReactorError::None);
    Result<Completion> result = ring.WaitCompletion(100);
    CHECK(result.error == ReactorError::Interrupted);
    CHECK(!failCtx.FailNext);
    reactor_detail::gIoUringTestHooks = nullptr;

    std::thread waker([&ring]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        (void)ring.Wake();
    });
    const Clock::time_point wakeStart = Clock::now();
    const Result<Completion> waited = ring.WaitCompletion(-1);
    waker.join();
    CHECK(waited.error == ReactorError::Interrupted);
    CHECK(ElapsedMs(wakeStart) < 500);

    char byte = 0;
    CHECK(::write(fds[1], "q", 1) == 1);
    CHECK(ring.SubmitRead(static_cast<ReactorFd>(fds[0]), &byte, 1,
                          0x777u) == ReactorError::None);
    CHECK(ring.Submit() == ReactorError::None);
    CHECK(ring.SubmitCancel(0xDEADu) == ReactorError::None);
    EnterEintrCtx eintrCtx;
    hooks.Context = &eintrCtx;
    hooks.Enter = &HookEnterEintrOnce;
    hooks.FailQueuePollAdd = nullptr;
    reactor_detail::gIoUringTestHooks = &hooks;
    result = ring.WaitCompletion(100);
    reactor_detail::gIoUringTestHooks = nullptr;
    CHECK(result.error == ReactorError::None);
    CHECK(result.value.UserData == 0x777u);
    CHECK(result.value.Result == 1);
    CHECK(byte == 'q');
    CHECK(!eintrCtx.armed.load());
    CHECK(ring.Close() == ReactorError::None);
    (void)::close(fds[0]);
    (void)::close(fds[1]);
    std::printf("[ OK ] WaitCompletion wake rearm/flush fault\n");
}

void TestReadinessWakeRearmFault() {
    if (!BestAsyncIoAvailable()) {
        std::printf("[SKIP] readiness wake fault unavailable\n");
        return;
    }
    int fds[2] = {-1, -1};
    CHECK(::pipe(fds) == 0);
    IoUringBackend<16> ring;
    CHECK(ring.Init() == ReactorError::None);
    CHECK(ring.IsValid());
    CHECK(!ring.UsingFallback());
    Event events[4];
    CHECK(ring.Add(static_cast<ReactorFd>(fds[0]), Interest::Readable,
                   ReactorToken(0x42u)) == ReactorError::None);
    CHECK(::write(fds[1], "r", 1) == 1);
    CHECK(ring.Wake() == ReactorError::None);
    WakeRearmFailCtx failCtx;
    failCtx.FailNext = true;
    reactor_detail::IoUringTestHooks hooks{};
    hooks.Context = &failCtx;
    hooks.FailQueuePollAdd = &HookFailQueuePollAdd;
    reactor_detail::gIoUringTestHooks = &hooks;
    Result<ReadyEvents> ready =
        ring.Wait(ftl::span<Event>(events, 4), 200);
    reactor_detail::gIoUringTestHooks = nullptr;
    CHECK(ready.error == ReactorError::None);
    CHECK(ready.value.Count == 1);
    CHECK(ready.value[0].Token.UserData == 0x42u);
    CHECK(HasEvent(ready.value[0].Ready, EventMask::Readable));
    CHECK(!failCtx.FailNext);
    char drain = 0;
    CHECK(::read(fds[0], &drain, 1) == 1);

    std::thread waker([&ring]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        (void)ring.Wake();
    });
    Event wakeEvents[4];
    const Clock::time_point wakeStart = Clock::now();
    Result<ReadyEvents> wokeReady =
        ring.Wait(ftl::span<Event>(wakeEvents, 4), -1);
    waker.join();
    CHECK(wokeReady.error == ReactorError::None);
    CHECK(wokeReady.value.Count == 0);
    CHECK(ElapsedMs(wakeStart) < 500);

    int fds2[2] = {-1, -1};
    CHECK(::pipe(fds2) == 0);
    CHECK(::write(fds2[1], "s", 1) == 1);
    CHECK(ring.Add(static_cast<ReactorFd>(fds2[0]), Interest::Readable,
                   ReactorToken(0x55u)) == ReactorError::None);
    CHECK(ring.SubmitCancel(0xDEADu) == ReactorError::None);
    EnterEintrCtx eintrCtx;
    hooks.Context = &eintrCtx;
    hooks.Enter = &HookEnterEintrOnce;
    hooks.FailQueuePollAdd = nullptr;
    reactor_detail::gIoUringTestHooks = &hooks;
    ready = ring.Wait(ftl::span<Event>(events, 4), 200);
    reactor_detail::gIoUringTestHooks = nullptr;
    CHECK(ready.error == ReactorError::None);
    CHECK(ready.value.Count == 1);
    CHECK(ready.value[0].Token.UserData == 0x55u);
    CHECK(!eintrCtx.armed.load());
    CHECK(ring.Close() == ReactorError::None);
    (void)::close(fds[0]);
    (void)::close(fds[1]);
    (void)::close(fds2[0]);
    (void)::close(fds2[1]);
    std::printf("[ OK ] readiness Wait wake rearm/flush fault\n");
}
#endif

struct LineCtx {
    std::atomic<u64> lines{0};
    std::atomic<u64> closes{0};
    std::atomic<int> lastReason{0};
};

struct LineHandler {
    LineCtx* ContextOf(WorkerContext& worker) noexcept {
        return static_cast<LineCtx*>(worker.Config().Context);
    }
    usize OnData(WorkerContext& worker, Connection& conn,
                 ByteSpan data) noexcept {
        usize end = 0;
        while (end < data.Length && data.Data[end] != '\n') {
            ++end;
        }
        if (end >= data.Length) {
            return 0;
        }
        const usize consumed = end + 1;
        ContextOf(worker)->lines.fetch_add(1, std::memory_order_relaxed);
        conn.MarkRequestComplete();
        (void)conn.Send(ByteSpan(data.Data, consumed));
        return consumed;
    }
    void OnClose(WorkerContext& worker, Connection&, CloseReason reason) noexcept {
        LineCtx* context = ContextOf(worker);
        context->closes.fetch_add(1, std::memory_order_relaxed);
        context->lastReason.store(static_cast<int>(reason),
                                  std::memory_order_relaxed);
    }
};

void TestKeepAliveHalfCloseAndPartialConsume() {
    {
        LineCtx context;
        ServerConfig config = BaseConfig(1, 16);
        config.Context = &context;
        config.KeepAliveMaxRequests = 3;
        HighloadServer<LineHandler> server(config);
        CHECK(server.Start() == ReactorError::None);
        const Address target = Address::LoopbackIpv4(server.Port());
        TcpStream stream;
        CHECK(TcpStream::Connect(target, &stream, 2000).Ok());
        for (int i = 0; i < 3; ++i) {
            CHECK(stream.SendAll("q\n", 2, 2000).Ok());
            char reply[2] = {};
            CHECK(stream.RecvExact(reply, 2, 2000).Ok());
            CHECK(reply[0] == 'q' && reply[1] == '\n');
        }
        char extra = 0;
        const SocketIoResult closed = stream.RecvSome(&extra, 1, 1000);
        CHECK(closed.Error != SocketError::None || closed.Bytes == 0);
        CHECK(WaitUntil([&] { return context.closes.load() >= 1; }, 2000));
        CHECK(context.lastReason.load() ==
              static_cast<int>(CloseReason::LocalClose));
        CHECK(server.Stats().Requests == 3);
        CHECK(server.Stop() == ReactorError::None);
    }
    {
        LineCtx context;
        ServerConfig config = BaseConfig(1, 16);
        config.Context = &context;
        HighloadServer<LineHandler> server(config);
        CHECK(server.Start() == ReactorError::None);
        const Address target = Address::LoopbackIpv4(server.Port());
        TcpStream stream;
        CHECK(TcpStream::Connect(target, &stream, 2000).Ok());
        CHECK(stream.SetNoDelay(true).Ok());
        CHECK(stream.SendAll("part", 4, 2000).Ok());
        CHECK(WaitUntil([&] { return server.Stats().BytesRead >= 4; }, 2000));
        CHECK(stream.SendAll("ial\n", 4, 2000).Ok());
        char reply[8] = {};
        CHECK(stream.RecvExact(reply, 8, 2000).Ok());
        CHECK(std::memcmp(reply, "partial\n", 8) == 0);
        CHECK(context.lines.load() == 1);
        CHECK(stream.ShutdownSend().Ok());
        char extra = 0;
        const SocketIoResult after = stream.RecvSome(&extra, 1, 2000);
        CHECK(after.Error != SocketError::None || after.Bytes == 0);
        CHECK(WaitUntil([&] { return context.closes.load() >= 1; }, 2000));
        CHECK(context.lastReason.load() ==
              static_cast<int>(CloseReason::PeerClosed));
        CHECK(server.Stop() == ReactorError::None);
    }
    std::printf("[ OK ] keepalive max-requests, partial consume, half-close\n");
}

struct PhaseCtx {
    std::atomic<u64> closes{0};
    std::atomic<int> lastReason{0};
};

struct PhaseHandler {
    PhaseCtx* ContextOf(WorkerContext& worker) noexcept {
        return static_cast<PhaseCtx*>(worker.Config().Context);
    }
    void OnOpen(WorkerContext& worker, Connection& conn) noexcept {
        if (worker.Config().HeaderTimeoutMs == 0) {
            conn.SetPhase(ConnectionPhase::Idle);
        }
    }
    usize OnData(WorkerContext& worker, Connection& conn,
                 ByteSpan data) noexcept {
        (void)worker;
        if (data.Length > 0 && data.Data[0] == 'H') {
            conn.SetPhase(ConnectionPhase::Body);
            return 1;
        }
        return data.Length;
    }
    void OnClose(WorkerContext& worker, Connection&, CloseReason reason) noexcept {
        PhaseCtx* context = ContextOf(worker);
        context->closes.fetch_add(1, std::memory_order_relaxed);
        context->lastReason.store(static_cast<int>(reason),
                                  std::memory_order_relaxed);
    }
};

void TestTimeouts() {
    {
        LineCtx context;
        ServerConfig config = BaseConfig(1, 16);
        config.Context = &context;
        config.HeaderTimeoutMs = 160;
        HighloadServer<LineHandler> server(config);
        CHECK(server.Start() == ReactorError::None);
        TcpStream stream;
        CHECK(TcpStream::Connect(Address::LoopbackIpv4(server.Port()), &stream,
                                 2000).Ok());
        const Clock::time_point start = Clock::now();
        CHECK(stream.SendAll("slow", 4, 2000).Ok());
        char byte = 0;
        const SocketIoResult closed = stream.RecvSome(&byte, 1, 2000);
        const i64 elapsed = ElapsedMs(start);
        CHECK(closed.Error != SocketError::None || closed.Bytes == 0);
        CHECK(elapsed >= 80 && elapsed < 1500);
        CHECK(WaitUntil([&] { return context.closes.load() >= 1; }, 2000));
        CHECK(context.lastReason.load() ==
              static_cast<int>(CloseReason::HeaderTimeout));
        CHECK(server.Stats().Timeouts >= 1);
        CHECK(server.Stop() == ReactorError::None);
    }
    {
        PhaseCtx context;
        ServerConfig config = BaseConfig(1, 16);
        config.Context = &context;
        config.HeaderTimeoutMs = 0;
        config.BodyTimeoutMs = 120;
        HighloadServer<PhaseHandler> server(config);
        CHECK(server.Start() == ReactorError::None);
        TcpStream stream;
        CHECK(TcpStream::Connect(Address::LoopbackIpv4(server.Port()), &stream,
                                 2000).Ok());
        const Clock::time_point start = Clock::now();
        CHECK(stream.SendAll("H", 1, 2000).Ok());
        char byte = 0;
        const SocketIoResult closed = stream.RecvSome(&byte, 1, 2000);
        const i64 elapsed = ElapsedMs(start);
        CHECK(closed.Error != SocketError::None || closed.Bytes == 0);
        CHECK(elapsed >= 60 && elapsed < 1500);
        CHECK(WaitUntil([&] { return context.closes.load() >= 1; }, 2000));
        CHECK(context.lastReason.load() ==
              static_cast<int>(CloseReason::BodyTimeout));
        CHECK(server.Stats().Timeouts >= 1);
        CHECK(server.Stop() == ReactorError::None);
    }
    {
        PhaseCtx context;
        ServerConfig config = BaseConfig(1, 16);
        config.Context = &context;
        config.HeaderTimeoutMs = 0;
        config.IdleTimeoutMs = 100;
        HighloadServer<PhaseHandler> server(config);
        CHECK(server.Start() == ReactorError::None);
        TcpStream stream;
        CHECK(TcpStream::Connect(Address::LoopbackIpv4(server.Port()), &stream,
                                 2000).Ok());
        char byte = 0;
        const SocketIoResult closed = stream.RecvSome(&byte, 1, 2000);
        CHECK(closed.Error != SocketError::None || closed.Bytes == 0);
        CHECK(WaitUntil([&] { return context.closes.load() >= 1; }, 2000));
        CHECK(context.lastReason.load() ==
              static_cast<int>(CloseReason::IdleTimeout));
        CHECK(server.Stop() == ReactorError::None);
    }
    std::printf("[ OK ] header/body/idle timeouts\n");
}

struct FloodCtx {
    std::atomic<u64> closes{0};
    std::atomic<int> lastReason{0};
};

struct FloodHandler {
    FloodCtx* ContextOf(WorkerContext& worker) noexcept {
        return static_cast<FloodCtx*>(worker.Config().Context);
    }
    usize OnData(WorkerContext& worker, Connection& conn,
                 ByteSpan data) noexcept {
        (void)worker;
        u8 payload[256];
        for (usize i = 0; i < sizeof(payload); ++i) {
            payload[i] = static_cast<u8>(i);
        }
        (void)conn.Send(ByteSpan(payload, sizeof(payload)));
        return data.Length;
    }
    void OnClose(WorkerContext& worker, Connection&, CloseReason reason) noexcept {
        FloodCtx* context = ContextOf(worker);
        context->closes.fetch_add(1, std::memory_order_relaxed);
        context->lastReason.store(static_cast<int>(reason),
                                  std::memory_order_relaxed);
    }
};

void TestBackpressure() {
    FloodCtx context;
    ServerConfig config = BaseConfig(1, 16);
    config.Context = &context;
    config.MaxOutputBytes = 64;
    HighloadServer<FloodHandler> server(config);
    CHECK(server.Start() == ReactorError::None);
    TcpStream stream;
    CHECK(TcpStream::Connect(Address::LoopbackIpv4(server.Port()), &stream,
                             2000).Ok());
    CHECK(stream.SendAll("go", 2, 2000).Ok());
    char buffer[64] = {};
    const SocketIoResult result = stream.RecvSome(buffer, sizeof(buffer), 1000);
    CHECK(result.Error != SocketError::None || result.Bytes == 0);
    CHECK(WaitUntil([&] { return context.closes.load() >= 1; }, 2000));
    CHECK(context.lastReason.load() ==
          static_cast<int>(CloseReason::OutputBackpressure));
    CHECK(server.Stats().BackpressureHits >= 1);
    CHECK(server.Stop() == ReactorError::None);
    std::printf("[ OK ] output backpressure close\n");
}

struct FrameCtx {
    std::atomic<u64> frames{0};
    std::atomic<u64> closes{0};
    std::atomic<int> lastReason{0};
};

struct FrameHandler {
    FrameCtx* ContextOf(WorkerContext& worker) noexcept {
        return static_cast<FrameCtx*>(worker.Config().Context);
    }
    void OnFrame(WorkerContext& worker, Connection& conn,
                 const FrameView& frame) noexcept {
        ContextOf(worker)->frames.fetch_add(1, std::memory_order_relaxed);
        (void)conn.SendFrame(frame.Type, frame.Flags, frame.Payload);
    }
    void OnClose(WorkerContext& worker, Connection&, CloseReason reason) noexcept {
        FrameCtx* context = ContextOf(worker);
        context->closes.fetch_add(1, std::memory_order_relaxed);
        context->lastReason.store(static_cast<int>(reason),
                                  std::memory_order_relaxed);
    }
};

void TestFrameServer() {
    FrameCtx context;
    ServerConfig config = BaseConfig(2, 32);
    config.Context = &context;
    config.BufferBlockSize = 1024;
    config.MaxInputBytes = 1024;
    config.MaxOutputBytes = 8192;
    config.EnableFrameCodec = true;
    config.MaxFramePayload = 512;
    HighloadServer<FrameHandler> server(config);
    CHECK(server.Start() == ReactorError::None);
    const Address target = Address::LoopbackIpv4(server.Port());
    for (int c = 0; c < 16; ++c) {
        TcpStream stream;
        CHECK(TcpStream::Connect(target, &stream, 2000).Ok());
        const u16 type = static_cast<u16>(20 + c);
        u8 payload[32];
        for (usize i = 0; i < sizeof(payload); ++i) {
            payload[i] = static_cast<u8>((i + type) & 0xFF);
        }
        u8 wire[128] = {};
        usize written = 0;
        CHECK(EncodeFrame(type, static_cast<u8>(c & 0x7F),
                          ByteSpan(payload, sizeof(payload)),
                          MutableByteSpan(wire, sizeof(wire)), &written, 512) ==
              NetError::None);
        CHECK(stream.SendAll(wire, 5, 2000).Ok());
        CHECK(stream.SendAll(wire + 5, written - 5, 2000).Ok());
        u8 echoed[128] = {};
        CHECK(stream.RecvExact(echoed, written, 2000).Ok());
        FrameView view{};
        usize consumed = 0;
        CHECK(TryDecodeFrame(ByteSpan(echoed, written), &view, &consumed, 512) ==
              NetError::None);
        CHECK(view.Type == type);
        CHECK(view.Flags == static_cast<u8>(c & 0x7F));
        CHECK(view.Payload.Length == sizeof(payload));
        CHECK(std::memcmp(view.Payload.Data, payload, sizeof(payload)) == 0);
        (void)stream.Close();
    }
    CHECK(WaitUntil([&] { return context.frames.load() == 16; }, 3000));
    CHECK(WaitUntil([&] { return server.Stats().Closed >= 16; }, 3000));
    CHECK(server.Stats().Requests >= 16);

    TcpStream badClient;
    CHECK(TcpStream::Connect(target, &badClient, 2000).Ok());
    u8 payload[2] = {1, 2};
    u8 wire[64] = {};
    usize written = 0;
    CHECK(EncodeFrame(5, 0, ByteSpan(payload, sizeof(payload)),
                      MutableByteSpan(wire, sizeof(wire)), &written, 512) ==
          NetError::None);
    wire[written - 1] = static_cast<u8>(wire[written - 1] ^ 0xFFu);
    CHECK(badClient.SendAll(wire, written, 2000).Ok());
    char byte = 0;
    const SocketIoResult closed = badClient.RecvSome(&byte, 1, 1000);
    CHECK(closed.Error != SocketError::None || closed.Bytes == 0);
    CHECK(WaitUntil([&] { return context.lastReason.load() ==
                                 static_cast<int>(CloseReason::FrameError); },
                    2000));
    CHECK(server.Stop() == ReactorError::None);
    std::printf("[ OK ] frame codec server + malformed frame close\n");
}

void TestThousandConnections() {
    EchoCtx context;
    ServerConfig config = BaseConfig(2, 1024);
    config.Context = &context;
    config.BufferBlockSize = 256;
    config.MaxInputBytes = 256;
    config.MaxOutputBytes = 1024;
    config.BufferPoolBlocks = 2200;
    HighloadServer<EchoHandler> server(config);
    CHECK(server.Start() == ReactorError::None);
    const Address target = Address::LoopbackIpv4(server.Port());
    std::vector<TcpStream> clients;
    clients.reserve(1000);
    constexpr int kConnections = 1000;
    for (int i = 0; i < kConnections; ++i) {
        TcpStream stream;
        CHECK(TcpStream::Connect(target, &stream, 2000).Ok());
        const u8 value = static_cast<u8>((i * 13 + 3) & 0x7F);
        CHECK(stream.SendAll(&value, 1, 2000).Ok());
        u8 echo = 0;
        CHECK(stream.RecvExact(&echo, 1, 2000).Ok());
        CHECK(echo == value);
        clients.push_back(static_cast<TcpStream&&>(stream));
    }
    CHECK(WaitUntil([&] {
        return server.Stats().Active == static_cast<u64>(kConnections);
    }, 3000));
    CHECK(server.Stats().Accepted >= static_cast<u64>(kConnections));
    clients.clear();
    CHECK(WaitUntil([&] {
        const ServerStats stats = server.Stats();
        return stats.Active == 0 &&
               stats.Closed >= static_cast<u64>(kConnections);
    }, 5000));
    CHECK(server.Stop() == ReactorError::None);
    std::printf("[ OK ] %d concurrent connections\n", kConnections);
}

void TestServerOopConfigAndSettings() {
    int marker = 0;
    const Address loopback = Address::LoopbackIpv4(45555);
    ServerConfig config;
    CHECK(config.valid());
    CHECK(config.Port == 0);
    CHECK(config.Workers == 0);
    CHECK(config.Backlog == 4096);
    CHECK(config.MaxConnectionsPerWorker == 1024);
    CHECK(config.BufferBlockSize == 4096);
    CHECK(config.BufferPoolBlocks == 0);
    CHECK(config.MaxInputBytes == 0);
    CHECK(config.MaxOutputBytes == 0);
    CHECK(config.HeaderTimeoutMs == 0);
    CHECK(config.BodyTimeoutMs == 0);
    CHECK(config.ReadTimeoutMs == 0);
    CHECK(config.WriteTimeoutMs == 0);
    CHECK(config.ProcessingTimeoutMs == 0);
    CHECK(config.IdleTimeoutMs == 0);
    CHECK(config.SlowlorisTimeoutMs == 0);
    CHECK(config.KeepAliveMaxRequests == 0);
    CHECK(config.ReusePort);
    CHECK(config.TcpNoDelay);
    CHECK(!config.EnableFrameCodec);
    CHECK(config.MaxFramePayload == detail::kDefaultMaxPayload);
    CHECK(config.Context == nullptr);
    CHECK(!config.BindAddress.Valid());

    ServerConfig& chain = config.address(loopback)
        .port(static_cast<u16>(8080))
        .workers(static_cast<u32>(4))
        .backlog(512)
        .maxConnections(256)
        .bufferBlockSize(2048)
        .bufferBlocks(4096)
        .maxInput(4096)
        .maxOutput(8192)
        .headerTimeoutMs(static_cast<u64>(101))
        .bodyTimeoutMs(static_cast<u64>(102))
        .readTimeoutMs(static_cast<u64>(103))
        .writeTimeoutMs(static_cast<u64>(104))
        .processingTimeoutMs(static_cast<u64>(105))
        .idleTimeoutMs(static_cast<u64>(106))
        .slowlorisTimeoutMs(static_cast<u64>(107))
        .keepAlive(static_cast<u32>(33))
        .reusePort(false)
        .tcpNoDelay(false)
        .frameCodec(true, static_cast<u32>(1024))
        .context(&marker);
    CHECK(&chain == &config);
    CHECK(config.BindAddress == Address::LoopbackIpv4(8080));
    CHECK(config.Port == 8080);
    CHECK(config.Workers == 4u);
    CHECK(config.Backlog == 512);
    CHECK(config.MaxConnectionsPerWorker == 256);
    CHECK(config.BufferBlockSize == 2048);
    CHECK(config.BufferPoolBlocks == 4096);
    CHECK(config.MaxInputBytes == 4096);
    CHECK(config.MaxOutputBytes == 8192);
    CHECK(config.HeaderTimeoutMs == 101u);
    CHECK(config.BodyTimeoutMs == 102u);
    CHECK(config.ReadTimeoutMs == 103u);
    CHECK(config.WriteTimeoutMs == 104u);
    CHECK(config.ProcessingTimeoutMs == 105u);
    CHECK(config.IdleTimeoutMs == 106u);
    CHECK(config.SlowlorisTimeoutMs == 107u);
    CHECK(config.KeepAliveMaxRequests == 33u);
    CHECK(!config.ReusePort);
    CHECK(!config.TcpNoDelay);
    CHECK(config.EnableFrameCodec);
    CHECK(config.MaxFramePayload == 1024u);
    CHECK(config.Context == &marker);
    CHECK(config.valid());

    CHECK(&config.buffer(512, 1024) == &config);
    CHECK(config.BufferBlockSize == 512);
    CHECK(config.BufferPoolBlocks == 1024);
    CHECK(&config.frameCodec(false) == &config);
    CHECK(!config.EnableFrameCodec);
    CHECK(config.MaxFramePayload == 1024u);
    CHECK(&config.maxFramePayload(static_cast<u32>(2048)) == &config);
    CHECK(config.MaxFramePayload == 2048u);
    CHECK(&config.frameCodec(true) == &config);
    CHECK(config.EnableFrameCodec);
    CHECK(config.MaxFramePayload == 2048u);

    const Address savedBind = config.BindAddress;
    const u16 savedPort = config.Port;
    CHECK(&config.listenIpv4(nullptr, 1234) == &config);
    CHECK(config.BindAddress == savedBind);
    CHECK(config.Port == savedPort);
    CHECK(&config.listenIpv4("999.1.1.1", 1234) == &config);
    CHECK(config.BindAddress == savedBind);
    CHECK(config.Port == savedPort);
    CHECK(&config.listenIpv4("127.0.0.1", 12345) == &config);
    CHECK(config.BindAddress == Address::LoopbackIpv4(12345));
    CHECK(config.Port == 12345);
    CHECK(&config.listenIpv6(nullptr, 23456) == &config);
    CHECK(config.BindAddress == Address::LoopbackIpv4(12345));
    CHECK(config.Port == 12345);
    CHECK(&config.listenIpv6("::1", 23456) == &config);
    CHECK(config.BindAddress == Address::LoopbackIpv6(23456));
    CHECK(config.Port == 23456);

    ServerConfig boundary;
    boundary.workers(static_cast<u32>(257));
    CHECK(!boundary.valid());
    boundary.workers(static_cast<u32>(256));
    CHECK(boundary.valid());
    boundary.backlog(0);
    CHECK(!boundary.valid());
    boundary.reset();
    CHECK(boundary.valid());
    boundary.maxConnections(0);
    CHECK(!boundary.valid());
    boundary.maxConnections((static_cast<usize>(1) << 20) + 1);
    CHECK(!boundary.valid());
    boundary.maxConnections(static_cast<usize>(1) << 20);
    CHECK(boundary.valid());
    boundary.bufferBlockSize(15);
    CHECK(!boundary.valid());
    boundary.bufferBlockSize(16);
    CHECK(boundary.valid());
    boundary.frameCodec(true, static_cast<u32>(16));
    CHECK(!boundary.valid());
    boundary.bufferBlockSize(17);
    CHECK(boundary.valid());

    ServerConfig resetTarget;
    resetTarget.address(loopback)
        .port(static_cast<u16>(9999))
        .workers(static_cast<u32>(7))
        .backlog(22)
        .maxConnections(33)
        .buffer(64, 77)
        .maxInput(11)
        .maxOutput(22)
        .headerTimeoutMs(static_cast<u64>(1))
        .bodyTimeoutMs(static_cast<u64>(2))
        .readTimeoutMs(static_cast<u64>(3))
        .writeTimeoutMs(static_cast<u64>(4))
        .processingTimeoutMs(static_cast<u64>(5))
        .idleTimeoutMs(static_cast<u64>(6))
        .slowlorisTimeoutMs(static_cast<u64>(7))
        .keepAlive(static_cast<u32>(8))
        .reusePort(false)
        .tcpNoDelay(false)
        .frameCodec(true, static_cast<u32>(88))
        .context(&marker);
    CHECK(!resetTarget.ReusePort);
    CHECK(!resetTarget.TcpNoDelay);
    CHECK(&resetTarget.reset() == &resetTarget);
    CHECK(resetTarget.valid());
    CHECK(resetTarget.Port == 0);
    CHECK(resetTarget.Workers == 0);
    CHECK(resetTarget.Backlog == 4096);
    CHECK(resetTarget.MaxConnectionsPerWorker == 1024);
    CHECK(resetTarget.BufferBlockSize == 4096);
    CHECK(resetTarget.BufferPoolBlocks == 0);
    CHECK(resetTarget.MaxInputBytes == 0);
    CHECK(resetTarget.MaxOutputBytes == 0);
    CHECK(resetTarget.HeaderTimeoutMs == 0);
    CHECK(resetTarget.BodyTimeoutMs == 0);
    CHECK(resetTarget.ReadTimeoutMs == 0);
    CHECK(resetTarget.WriteTimeoutMs == 0);
    CHECK(resetTarget.ProcessingTimeoutMs == 0);
    CHECK(resetTarget.IdleTimeoutMs == 0);
    CHECK(resetTarget.SlowlorisTimeoutMs == 0);
    CHECK(resetTarget.KeepAliveMaxRequests == 0);
    CHECK(resetTarget.ReusePort);
    CHECK(resetTarget.TcpNoDelay);
    CHECK(!resetTarget.EnableFrameCodec);
    CHECK(resetTarget.MaxFramePayload == detail::kDefaultMaxPayload);
    CHECK(resetTarget.Context == nullptr);
    CHECK(!resetTarget.BindAddress.Valid());

    ServerConfig source;
    source.address(loopback)
        .port(static_cast<u16>(9090))
        .workers(static_cast<u32>(3))
        .backlog(64)
        .maxConnections(32)
        .buffer(512, 1024)
        .maxInput(128)
        .maxOutput(256)
        .headerTimeoutMs(static_cast<u64>(11))
        .bodyTimeoutMs(static_cast<u64>(12))
        .readTimeoutMs(static_cast<u64>(13))
        .writeTimeoutMs(static_cast<u64>(14))
        .processingTimeoutMs(static_cast<u64>(15))
        .idleTimeoutMs(static_cast<u64>(16))
        .slowlorisTimeoutMs(static_cast<u64>(17))
        .keepAlive(static_cast<u32>(5))
        .reusePort(false)
        .tcpNoDelay(false)
        .frameCodec(true, static_cast<u32>(300))
        .context(&marker);
    ServerConfig applied;
    CHECK(&applied.apply(source) == &applied);
    CHECK(applied.BindAddress == source.BindAddress);
    CHECK(applied.Port == source.Port);
    CHECK(applied.Workers == source.Workers);
    CHECK(applied.Backlog == source.Backlog);
    CHECK(applied.MaxConnectionsPerWorker == source.MaxConnectionsPerWorker);
    CHECK(applied.BufferBlockSize == source.BufferBlockSize);
    CHECK(applied.BufferPoolBlocks == source.BufferPoolBlocks);
    CHECK(applied.MaxInputBytes == source.MaxInputBytes);
    CHECK(applied.MaxOutputBytes == source.MaxOutputBytes);
    CHECK(applied.HeaderTimeoutMs == source.HeaderTimeoutMs);
    CHECK(applied.BodyTimeoutMs == source.BodyTimeoutMs);
    CHECK(applied.ReadTimeoutMs == source.ReadTimeoutMs);
    CHECK(applied.WriteTimeoutMs == source.WriteTimeoutMs);
    CHECK(applied.ProcessingTimeoutMs == source.ProcessingTimeoutMs);
    CHECK(applied.IdleTimeoutMs == source.IdleTimeoutMs);
    CHECK(applied.SlowlorisTimeoutMs == source.SlowlorisTimeoutMs);
    CHECK(applied.KeepAliveMaxRequests == source.KeepAliveMaxRequests);
    CHECK(applied.ReusePort == source.ReusePort);
    CHECK(applied.TcpNoDelay == source.TcpNoDelay);
    CHECK(applied.EnableFrameCodec == source.EnableFrameCodec);
    CHECK(applied.MaxFramePayload == source.MaxFramePayload);
    CHECK(applied.Context == source.Context);
    CHECK(&applied.apply(applied) == &applied);
    CHECK(applied.Workers == 3u && applied.Context == &marker);

    ServerConfig proxyConfig;
    ServerSettings settings(proxyConfig);
    CHECK(&settings.value() == &proxyConfig);
    const ServerSettings& constSettings = settings;
    CHECK(&constSettings.value() == &proxyConfig);
    CHECK(settings.valid());
    ServerSettings& settingsChain = settings.address(loopback)
        .port(static_cast<u16>(8181))
        .workers(static_cast<u32>(2))
        .backlog(128)
        .maxConnections(64)
        .bufferBlockSize(1024)
        .bufferBlocks(512)
        .maxInput(1111)
        .maxOutput(2222)
        .headerTimeoutMs(static_cast<u64>(201))
        .bodyTimeoutMs(static_cast<u64>(202))
        .readTimeoutMs(static_cast<u64>(203))
        .writeTimeoutMs(static_cast<u64>(204))
        .processingTimeoutMs(static_cast<u64>(205))
        .idleTimeoutMs(static_cast<u64>(206))
        .slowlorisTimeoutMs(static_cast<u64>(207))
        .keepAlive(static_cast<u32>(17))
        .reusePort(false)
        .tcpNoDelay(false)
        .frameCodec(true, static_cast<u32>(512))
        .context(&marker);
    CHECK(&settingsChain == &settings);
    CHECK(proxyConfig.BindAddress == Address::LoopbackIpv4(8181));
    CHECK(proxyConfig.Port == 8181);
    CHECK(proxyConfig.Workers == 2u);
    CHECK(proxyConfig.Backlog == 128);
    CHECK(proxyConfig.MaxConnectionsPerWorker == 64);
    CHECK(proxyConfig.BufferBlockSize == 1024);
    CHECK(proxyConfig.BufferPoolBlocks == 512);
    CHECK(proxyConfig.MaxInputBytes == 1111);
    CHECK(proxyConfig.MaxOutputBytes == 2222);
    CHECK(proxyConfig.HeaderTimeoutMs == 201u);
    CHECK(proxyConfig.BodyTimeoutMs == 202u);
    CHECK(proxyConfig.ReadTimeoutMs == 203u);
    CHECK(proxyConfig.WriteTimeoutMs == 204u);
    CHECK(proxyConfig.ProcessingTimeoutMs == 205u);
    CHECK(proxyConfig.IdleTimeoutMs == 206u);
    CHECK(proxyConfig.SlowlorisTimeoutMs == 207u);
    CHECK(proxyConfig.KeepAliveMaxRequests == 17u);
    CHECK(!proxyConfig.ReusePort);
    CHECK(!proxyConfig.TcpNoDelay);
    CHECK(proxyConfig.EnableFrameCodec);
    CHECK(proxyConfig.MaxFramePayload == 512u);
    CHECK(proxyConfig.Context == &marker);
    CHECK(settings.valid());
    CHECK(&settings.listenIpv4(nullptr, 9999) == &settings);
    CHECK(proxyConfig.BindAddress == Address::LoopbackIpv4(8181));
    CHECK(proxyConfig.Port == 8181);
    CHECK(&settings.listenIpv4("127.0.0.1", 8383) == &settings);
    CHECK(proxyConfig.BindAddress == Address::LoopbackIpv4(8383));
    CHECK(proxyConfig.Port == 8383);
    CHECK(&settings.listenIpv6("::1", 8484) == &settings);
    CHECK(proxyConfig.BindAddress == Address::LoopbackIpv6(8484));
    CHECK(proxyConfig.Port == 8484);
    ServerConfig proxySource;
    proxySource.workers(static_cast<u32>(5)).backlog(99).context(&marker);
    CHECK(&settings.apply(proxySource) == &settings);
    CHECK(proxyConfig.Workers == 5u);
    CHECK(proxyConfig.Backlog == 99);
    CHECK(proxyConfig.Context == &marker);
    CHECK(&settings.reset() == &settings);
    CHECK(proxyConfig.Workers == 0);
    CHECK(proxyConfig.Backlog == 4096);
    CHECK(proxyConfig.Port == 0);
    CHECK(proxyConfig.Context == nullptr);
    CHECK(proxyConfig.valid());

    static_assert(std::is_same_v<Server<DummyHandler>,
                                 HighloadServer<DummyHandler>>);
    static_assert(std::is_same_v<decltype(makeServer<DummyHandler>()),
                                 HighloadServer<DummyHandler>>);
    auto dummyServer = makeServer<DummyHandler>();
    CHECK(!dummyServer.IsRunning());
    ServerSettings& dummySet =
        dummyServer.set.port(static_cast<u16>(1234)).workers(
            static_cast<u32>(1));
    CHECK(&dummySet == &dummyServer.set);
    CHECK(dummyServer.set.value().Port == 1234);
    CHECK(dummyServer.set.value().Workers == 1u);
    CHECK(dummyServer.set.valid());
    Server<DummyHandler> aliasServer;
    ServerSettings& aliasSet =
        aliasServer.set.port(static_cast<u16>(4321)).workers(
            static_cast<u32>(1));
    CHECK(&aliasSet == &aliasServer.set);
    CHECK(aliasServer.set.value().Port == 4321);
    CHECK(aliasServer.set.value().Workers == 1u);

    static_assert(std::is_same_v<
        decltype(std::declval<Connection&>().send(ByteSpan())), bool>);
    static_assert(std::is_same_v<
        decltype(std::declval<Connection&>().send(
            static_cast<const void*>(nullptr), static_cast<usize>(0))),
        bool>);
    static_assert(std::is_same_v<
        decltype(std::declval<Connection&>().sendFrame(
            static_cast<u16>(0), static_cast<u8>(0), ByteSpan())),
        bool>);
    static_assert(std::is_same_v<
        decltype(std::declval<Connection&>().close()), void>);
    static_assert(std::is_same_v<
        decltype(std::declval<Connection&>().closeAfterWrite(
            CloseReason::LocalClose)), void>);
    static_assert(std::is_same_v<
        decltype(std::declval<Connection&>().closeNow(
            CloseReason::LocalClose)), void>);
    static_assert(std::is_same_v<
        decltype(std::declval<const Connection&>().id()), u64>);
    static_assert(std::is_same_v<
        decltype(std::declval<const Connection&>().open()), bool>);
    static_assert(std::is_same_v<
        decltype(std::declval<const Connection&>().isOpen()), bool>);
    static_assert(std::is_same_v<
        decltype(std::declval<const Connection&>().workerId()), u32>);
    std::printf("[ OK ] server config/settings + OOP aliases\n");
}

void TestPacketBuilder() {
    const u8 goldenPayloadBytes[] = {0x10, 0x20, 0x30, 0x40, 0x50};
    PacketBuilder golden;
    CHECK(golden.ok());
    CHECK(golden.error() == NetError::None);
    CHECK(golden.type() == 0);
    CHECK(golden.flags() == 0);
    CHECK(golden.maxPayload() == detail::kDefaultMaxPayload);
    CHECK(golden.endian() == Endian::Big);
    CHECK(golden.empty());
    CHECK(golden.size() == 0);
    CHECK(golden.data().Length == 0);
    CHECK(golden.encodedSize() == detail::kFrameHeaderSize);
    CHECK(&golden.type(static_cast<u16>(42)) == &golden);
    CHECK(&golden.flags(static_cast<u8>(7)) == &golden);
    CHECK(&golden.payload(ByteSpan(goldenPayloadBytes,
                                   sizeof(goldenPayloadBytes))) == &golden);
    CHECK(golden.size() == sizeof(goldenPayloadBytes));
    CHECK(!golden.empty());
    CHECK(golden.ok());
    CHECK(golden.encodedSize() ==
          detail::kFrameHeaderSize + sizeof(goldenPayloadBytes));
    CHECK(golden.data().Length == sizeof(goldenPayloadBytes));
    CHECK(std::memcmp(golden.data().Data, goldenPayloadBytes,
                      sizeof(goldenPayloadBytes)) == 0);

    u8 expectedWire[64] = {};
    usize expectedWritten = 0;
    CHECK(EncodeFrame(static_cast<u16>(42), static_cast<u8>(7),
                      ByteSpan(goldenPayloadBytes, sizeof(goldenPayloadBytes)),
                      MutableByteSpan(expectedWire, sizeof(expectedWire)),
                      &expectedWritten, detail::kDefaultMaxPayload) ==
          NetError::None);
    u8 builderWire[64] = {};
    usize builderWritten = 0;
    CHECK(golden.encode(MutableByteSpan(builderWire, sizeof(builderWire)),
                        &builderWritten) == NetError::None);
    CHECK(builderWritten == expectedWritten);
    CHECK(std::memcmp(builderWire, expectedWire, expectedWritten) == 0);

    FrameView decoded{};
    usize consumed = 0;
    CHECK(TryDecodeFrame(ByteSpan(builderWire, builderWritten), &decoded,
                         &consumed) == NetError::None);
    CHECK(consumed == builderWritten);
    CHECK(decoded.Type == 42);
    CHECK(decoded.Flags == 7);
    CHECK(decoded.Payload.Length == sizeof(goldenPayloadBytes));
    CHECK(std::memcmp(decoded.Payload.Data, goldenPayloadBytes,
                      sizeof(goldenPayloadBytes)) == 0);

    const usize exactSize = golden.encodedSize();
    u8 exactWire[64] = {};
    usize exactWritten = 0;
    CHECK(golden.encode(MutableByteSpan(exactWire, exactSize),
                        &exactWritten) == NetError::None);
    CHECK(exactWritten == exactSize);
    CHECK(std::memcmp(exactWire, builderWire, exactSize) == 0);

    u8 shortWire[64] = {};
    usize shortWritten = 99;
    CHECK(golden.encode(MutableByteSpan(shortWire, exactSize - 1),
                        &shortWritten) == NetError::BufferFull);
    CHECK(shortWritten == 0);
    shortWritten = 99;
    CHECK(golden.encode(MutableByteSpan(static_cast<u8*>(nullptr),
                                        sizeof(shortWire)),
                        &shortWritten) == NetError::BufferFull);
    CHECK(shortWritten == 0);
    CHECK(golden.encode(MutableByteSpan(shortWire, sizeof(shortWire)),
                        nullptr) == NetError::InvalidArgument);

    const Endian endians[] = {Endian::Big, Endian::Little};
    for (usize endianIndex = 0; endianIndex < 2; ++endianIndex) {
        const Endian endian = endians[endianIndex];
        const u8 u8Val = static_cast<u8>(0xABu);
        const u16 u16Val = static_cast<u16>(0x1234u);
        const u32 u32Val = static_cast<u32>(0x89ABCDEFu);
        const u64 u64Val = static_cast<u64>(0x0102030405060708ULL);
        const i16 i16Val = static_cast<i16>(-1234);
        const i32 i32Val = static_cast<i32>(-123456789);
        const i64 i64Val = static_cast<i64>(-1234567890123456789LL);

        PacketBuilder builder;
        CHECK(&builder.endian(endian) == &builder);
        CHECK(builder.endian() == endian);
        u8 expectedPayload[512] = {};
        ByteWriter writer(
            MutableByteSpan(expectedPayload, sizeof(expectedPayload)), endian);
        CHECK(builder.u8(u8Val).ok());
        CHECK(writer.WriteU8(u8Val));
        CHECK(builder.u16(u16Val).ok());
        CHECK(writer.WriteU16(u16Val));
        CHECK(builder.u32(u32Val).ok());
        CHECK(writer.WriteU32(u32Val));
        CHECK(builder.u64(u64Val).ok());
        CHECK(writer.WriteU64(u64Val));
        CHECK(builder.i16(i16Val).ok());
        CHECK(writer.WriteI16(i16Val));
        CHECK(builder.i32(i32Val).ok());
        CHECK(writer.WriteI32(i32Val));
        CHECK(builder.i64(i64Val).ok());
        CHECK(writer.WriteI64(i64Val));
        const u64 varValues[] = {
            static_cast<u64>(0),
            static_cast<u64>(1),
            static_cast<u64>(127),
            static_cast<u64>(128),
            static_cast<u64>(300),
            static_cast<u64>(16384),
            static_cast<u64>(0xFFFFFFFFFFFFFFFFULL),
        };
        for (usize valueIndex = 0;
             valueIndex < sizeof(varValues) / sizeof(varValues[0]);
             ++valueIndex) {
            CHECK(builder.varU64(varValues[valueIndex]).ok());
            CHECK(writer.WriteVarU64(varValues[valueIndex]));
        }
        const u8 lengthPrefixedData[] = {1, 2, 3, 4, 5};
        const ByteSpan lengthPrefixedSpan(lengthPrefixedData,
                                          sizeof(lengthPrefixedData));
        CHECK(builder.lengthPrefixed(lengthPrefixedSpan).ok());
        CHECK(writer.WriteLengthPrefixed(lengthPrefixedSpan));
        CHECK(builder.lengthPrefixed(ByteSpan()).ok());
        CHECK(writer.WriteLengthPrefixed(ByteSpan()));
        CHECK(builder.ok());
        CHECK(builder.error() == NetError::None);
        CHECK(writer.LastError() == NetError::None);
        CHECK(builder.size() == writer.Written());
        CHECK(std::memcmp(builder.data().Data, expectedPayload,
                          builder.size()) == 0);

        PacketBuilder adder;
        adder.endian(endian);
        u8 addExpected[512] = {};
        ByteWriter addWriter(
            MutableByteSpan(addExpected, sizeof(addExpected)), endian);
        const i8 i8Val = static_cast<i8>(-5);
        adder.add(i8Val);
        CHECK(addWriter.WriteU8(static_cast<u8>(i8Val)));
        adder.add(u8Val);
        CHECK(addWriter.WriteU8(u8Val));
        adder.add(u16Val);
        CHECK(addWriter.WriteU16(u16Val));
        adder.add(u32Val);
        CHECK(addWriter.WriteU32(u32Val));
        adder.add(u64Val);
        CHECK(addWriter.WriteU64(u64Val));
        adder.add(i16Val);
        CHECK(addWriter.WriteI16(i16Val));
        adder.add(i32Val);
        CHECK(addWriter.WriteI32(i32Val));
        adder.add(i64Val);
        CHECK(addWriter.WriteI64(i64Val));
        CHECK(adder.ok());
        CHECK(adder.size() == addWriter.Written());
        CHECK(std::memcmp(adder.data().Data, addExpected, adder.size()) == 0);
    }

    PacketBuilder little;
    little.endian(Endian::Little)
        .type(static_cast<u16>(0xABCD))
        .flags(static_cast<u8>(0x11));
    little.u16(static_cast<u16>(0x1234))
        .u32(static_cast<u32>(0x89ABCDEFu))
        .i16(static_cast<i16>(-1234))
        .i32(static_cast<i32>(-123456789))
        .u64(static_cast<u64>(0x0102030405060708ULL))
        .varU64(static_cast<u64>(300));
    CHECK(little.ok());
    CHECK(little.data().Length == 22);
    CHECK(little.data().Data[0] == 0x34 && little.data().Data[1] == 0x12);
    CHECK(little.data().Data[2] == 0xEF && little.data().Data[3] == 0xCD &&
          little.data().Data[4] == 0xAB && little.data().Data[5] == 0x89);
    u8 littleWire[128] = {};
    usize littleWritten = 0;
    CHECK(little.encode(MutableByteSpan(littleWire, sizeof(littleWire)),
                        &littleWritten) == NetError::None);
    FrameView littleView{};
    usize littleConsumed = 0;
    CHECK(TryDecodeFrame(ByteSpan(littleWire, littleWritten), &littleView,
                         &littleConsumed, detail::kDefaultMaxPayload) ==
          NetError::None);
    CHECK(littleConsumed == littleWritten);
    CHECK(littleView.Type == 0xABCD);
    CHECK(littleView.Flags == 0x11);
    ByteReader littleReader(littleView.Payload, Endian::Little);
    u16 readU16 = 0;
    u32 readU32 = 0;
    i16 readI16 = 0;
    i32 readI32 = 0;
    u64 readU64 = 0;
    u64 readVar = 0;
    CHECK(littleReader.ReadU16(&readU16) && readU16 == 0x1234u);
    CHECK(littleReader.ReadU32(&readU32) && readU32 == 0x89ABCDEFu);
    CHECK(littleReader.ReadI16(&readI16) &&
          readI16 == static_cast<i16>(-1234));
    CHECK(littleReader.ReadI32(&readI32) &&
          readI32 == static_cast<i32>(-123456789));
    CHECK(littleReader.ReadU64(&readU64) &&
          readU64 == static_cast<u64>(0x0102030405060708ULL));
    CHECK(littleReader.ReadVarU64(&readVar) && readVar == 300u);
    CHECK(littleReader.Empty());
    CHECK(littleReader.LastError() == NetError::None);

    PacketBuilder big;
    big.endian(Endian::Big)
        .type(static_cast<u16>(0x1357))
        .flags(static_cast<u8>(0x22));
    big.u16(static_cast<u16>(0x1234))
        .u32(static_cast<u32>(0x89ABCDEFu))
        .i64(static_cast<i64>(-1234567890123456789LL));
    CHECK(big.ok());
    CHECK(big.data().Length == 14);
    CHECK(big.data().Data[0] == 0x12 && big.data().Data[1] == 0x34);
    CHECK(big.data().Data[2] == 0x89 && big.data().Data[3] == 0xAB &&
          big.data().Data[4] == 0xCD && big.data().Data[5] == 0xEF);
    u8 bigWire[128] = {};
    usize bigWritten = 0;
    CHECK(big.encode(MutableByteSpan(bigWire, sizeof(bigWire)), &bigWritten) ==
          NetError::None);
    FrameView bigView{};
    usize bigConsumed = 0;
    CHECK(TryDecodeFrame(ByteSpan(bigWire, bigWritten), &bigView, &bigConsumed,
                         detail::kDefaultMaxPayload) == NetError::None);
    CHECK(bigConsumed == bigWritten);
    CHECK(bigView.Type == 0x1357);
    CHECK(bigView.Flags == 0x22);
    ByteReader bigReader(bigView.Payload, Endian::Big);
    u16 bigU16 = 0;
    u32 bigU32 = 0;
    i64 bigI64 = 0;
    CHECK(bigReader.ReadU16(&bigU16) && bigU16 == 0x1234u);
    CHECK(bigReader.ReadU32(&bigU32) && bigU32 == 0x89ABCDEFu);
    CHECK(bigReader.ReadI64(&bigI64) &&
          bigI64 == static_cast<i64>(-1234567890123456789LL));
    CHECK(bigReader.Empty());

    PacketBuilder textBuilder;
    textBuilder.bytes("ab", 2)
        .text("cd")
        .cstr("ef");
    const u8 rawTail[] = {'g', 'h'};
    textBuilder.payload(ByteSpan(rawTail, sizeof(rawTail)));
    CHECK(textBuilder.ok());
    CHECK(textBuilder.size() == 8);
    const char textExpected[] = "abcdefgh";
    CHECK(std::memcmp(textBuilder.data().Data, textExpected, 8) == 0);
    CHECK(textBuilder.text("").cstr("").bytes(nullptr, 0).ok());
    CHECK(textBuilder.size() == 8);

    PacketBuilder badText;
    CHECK(&badText.text(nullptr) == &badText);
    CHECK(!badText.ok());
    CHECK(badText.error() == NetError::InvalidArgument);
    usize badWritten = 77;
    u8 badOut[32] = {};
    CHECK(badText.encode(MutableByteSpan(badOut, sizeof(badOut)),
                         &badWritten) == NetError::InvalidArgument);
    CHECK(badWritten == 0);
    badText.clear();
    CHECK(badText.ok());
    CHECK(badText.error() == NetError::None);
    CHECK(badText.empty());

    PacketBuilder badCstr;
    badCstr.cstr(nullptr);
    CHECK(!badCstr.ok());
    CHECK(badCstr.error() == NetError::InvalidArgument);

    PacketBuilder badBytes;
    badBytes.bytes(nullptr, 1);
    CHECK(!badBytes.ok());
    CHECK(badBytes.error() == NetError::InvalidArgument);
    badBytes.clear();
    CHECK(badBytes.bytes(nullptr, 0).ok());
    CHECK(badBytes.empty());

    PacketBuilder badLengthPrefixed;
    badLengthPrefixed.lengthPrefixed(ByteSpan(static_cast<const u8*>(nullptr),
                                              1));
    CHECK(!badLengthPrefixed.ok());
    CHECK(badLengthPrefixed.error() == NetError::InvalidArgument);
    PacketBuilder badLengthPrefixedMax;
    const u8 oneByte = 1;
    badLengthPrefixedMax.lengthPrefixed(ByteSpan(&oneByte, 1), 0);
    CHECK(!badLengthPrefixedMax.ok());
    CHECK(badLengthPrefixedMax.error() == NetError::MessageTooLarge);

    PacketBuilder lifecycle;
    lifecycle.type(static_cast<u16>(0x1234))
        .flags(static_cast<u8>(0x5A))
        .maxPayload(static_cast<u32>(16))
        .endian(Endian::Little);
    CHECK(lifecycle.u16(static_cast<u16>(0xABCD)).ok());
    CHECK(lifecycle.size() == 2);
    lifecycle.bytes("123456789012345", 15);
    CHECK(!lifecycle.ok());
    CHECK(lifecycle.error() == NetError::MessageTooLarge);
    CHECK(lifecycle.size() == 2);
    CHECK(&lifecycle.clear() == &lifecycle);
    CHECK(lifecycle.ok());
    CHECK(lifecycle.error() == NetError::None);
    CHECK(lifecycle.empty());
    CHECK(lifecycle.type() == 0x1234);
    CHECK(lifecycle.flags() == 0x5A);
    CHECK(lifecycle.maxPayload() == 16);
    CHECK(lifecycle.endian() == Endian::Little);
    CHECK(lifecycle.u8(static_cast<u8>(7)).ok());
    CHECK(lifecycle.size() == 1);
    CHECK(&lifecycle.reset(static_cast<u16>(0x2222),
                           static_cast<u8>(0x33)) == &lifecycle);
    CHECK(lifecycle.ok());
    CHECK(lifecycle.error() == NetError::None);
    CHECK(lifecycle.empty());
    CHECK(lifecycle.type() == 0x2222);
    CHECK(lifecycle.flags() == 0x33);
    CHECK(lifecycle.maxPayload() == detail::kDefaultMaxPayload);
    CHECK(lifecycle.endian() == Endian::Big);
    lifecycle.type(static_cast<u16>(5))
        .flags(static_cast<u8>(6))
        .maxPayload(static_cast<u32>(8))
        .endian(Endian::Little);
    CHECK(&lifecycle.reset() == &lifecycle);
    CHECK(lifecycle.type() == 0);
    CHECK(lifecycle.flags() == 0);
    CHECK(lifecycle.maxPayload() == detail::kDefaultMaxPayload);
    CHECK(lifecycle.endian() == Endian::Big);

    PacketBuilder overflow;
    overflow.maxPayload(static_cast<u32>(4));
    overflow.bytes("1234", 4);
    CHECK(overflow.ok());
    CHECK(overflow.size() == 4);
    overflow.u8(static_cast<u8>(5));
    CHECK(!overflow.ok());
    CHECK(overflow.error() == NetError::MessageTooLarge);
    CHECK(overflow.size() == 4);
    overflow.u8(static_cast<u8>(6));
    CHECK(!overflow.ok());
    CHECK(overflow.error() == NetError::MessageTooLarge);
    CHECK(overflow.size() == 4);
    u8 overflowOut[64] = {};
    usize overflowWritten = 55;
    CHECK(overflow.encode(MutableByteSpan(overflowOut, sizeof(overflowOut)),
                          &overflowWritten) == NetError::MessageTooLarge);
    CHECK(overflowWritten == 0);
    CHECK(overflow.encodedSize() == 0);
    PacketBuilder tooBig;
    tooBig.maxPayload(static_cast<u32>(4));
    tooBig.bytes("12345", 5);
    CHECK(!tooBig.ok());
    CHECK(tooBig.error() == NetError::MessageTooLarge);
    CHECK(tooBig.size() == 0);
    PacketBuilder lengthExact;
    lengthExact.maxPayload(static_cast<u32>(4));
    CHECK(lengthExact.lengthPrefixed(ByteSpan()).ok());
    CHECK(lengthExact.size() == 4);
    PacketBuilder lengthOverflow;
    lengthOverflow.maxPayload(static_cast<u32>(4));
    lengthOverflow.lengthPrefixed(ByteSpan(&oneByte, 1));
    CHECK(!lengthOverflow.ok());
    CHECK(lengthOverflow.error() == NetError::MessageTooLarge);
    CHECK(lengthOverflow.size() == 0);
    PacketBuilder lengthHeaderOverflow;
    lengthHeaderOverflow.maxPayload(static_cast<u32>(3));
    lengthHeaderOverflow.lengthPrefixed(ByteSpan());
    CHECK(!lengthHeaderOverflow.ok());
    CHECK(lengthHeaderOverflow.error() == NetError::MessageTooLarge);

    PacketBuilder moveSource;
    moveSource.type(static_cast<u16>(77))
        .flags(static_cast<u8>(3))
        .maxPayload(static_cast<u32>(1024))
        .endian(Endian::Little)
        .u32(static_cast<u32>(0xAABBCCDDu));
    PacketBuilder moveConstructed(std::move(moveSource));
    CHECK(moveConstructed.ok());
    CHECK(moveConstructed.type() == 77);
    CHECK(moveConstructed.flags() == 3);
    CHECK(moveConstructed.maxPayload() == 1024);
    CHECK(moveConstructed.endian() == Endian::Little);
    CHECK(moveConstructed.size() == 4);
    const u32 movedRaw =
        static_cast<u32>(moveConstructed.data().Data[0]) |
        (static_cast<u32>(moveConstructed.data().Data[1]) << 8) |
        (static_cast<u32>(moveConstructed.data().Data[2]) << 16) |
        (static_cast<u32>(moveConstructed.data().Data[3]) << 24);
    CHECK(movedRaw == 0xAABBCCDDu);
    CHECK(moveSource.ok());
    CHECK(moveSource.error() == NetError::None);
    moveSource.clear();
    CHECK(moveSource.empty());
    CHECK(moveSource.u8(static_cast<u8>(9)).ok());
    CHECK(moveSource.size() == 1);
    CHECK(moveSource.data().Data[0] == 9);
    PacketBuilder moveAssigned;
    CHECK(moveAssigned.u8(static_cast<u8>(1)).ok());
    moveAssigned = std::move(moveConstructed);
    CHECK(moveAssigned.ok());
    CHECK(moveAssigned.type() == 77);
    CHECK(moveAssigned.size() == 4);
    CHECK(moveConstructed.ok());
    CHECK(moveConstructed.error() == NetError::None);
    moveConstructed.clear();
    CHECK(moveConstructed.empty());
    CHECK(moveConstructed.u8(static_cast<u8>(0x42)).ok());
    CHECK(moveConstructed.size() == 1);
    CHECK(moveConstructed.data().Data[0] == 0x42);
    std::printf("[ OK ] PacketBuilder encode/typed/errors/move\n");
}

struct PacketEchoCtx {
    std::atomic<u64> frames{0};
    std::atomic<bool> sendOk{true};
};

struct PacketEchoHandler {
    PacketEchoCtx* ContextOf(WorkerContext& worker) noexcept {
        return static_cast<PacketEchoCtx*>(worker.Config().Context);
    }
    void OnFrame(WorkerContext& worker, Connection& conn,
                 const FrameView& frame) noexcept {
        PacketEchoCtx* context = ContextOf(worker);
        PacketBuilder reply;
        reply.type(frame.Type)
            .flags(static_cast<u8>(frame.Flags ^ 0xFFu))
            .payload(frame.Payload);
        if (!reply.ok() || !reply.send(conn)) {
            context->sendOk.store(false, std::memory_order_relaxed);
        }
        context->frames.fetch_add(1, std::memory_order_relaxed);
    }
};

void TestOopServerLive() {
    PacketEchoCtx context;
    Server<PacketEchoHandler> server;
    CHECK(&server.set.port(0).workers(1) == &server.set);
    server.set.address(Address::LoopbackIpv4(0))
        .backlog(64)
        .maxConnections(8)
        .buffer(1024, 128)
        .maxInput(1024)
        .maxOutput(8192)
        .frameCodec(true, 512)
        .context(&context);
    CHECK(server.set.valid());
    CHECK(server.set.value().Workers == 1u);
    CHECK(server.set.value().Port == 0);
    CHECK(server.Start() == ReactorError::None);
    CHECK(server.IsRunning());
    CHECK(server.Port() != 0);
    CHECK(server.Config().Workers == 1u);
    CHECK(server.Config().EnableFrameCodec);
    CHECK(server.Config().MaxFramePayload == 512u);
    const Address target = Address::LoopbackIpv4(server.Port());
    TcpStream stream;
    CHECK(TcpStream::Connect(target, &stream, 2000).Ok());
    PacketBuilder request;
    request.type(static_cast<u16>(0x1234))
        .flags(static_cast<u8>(0x5A));
    request.u16(static_cast<u16>(0xABCD))
        .u32(static_cast<u32>(0x01020304u))
        .bytes("ok", 2);
    CHECK(request.ok());
    CHECK(request.size() == 8);
    const usize requestSize = request.encodedSize();
    CHECK(requestSize == detail::kFrameHeaderSize + request.size());
    u8 wire[128] = {};
    usize written = 0;
    CHECK(request.encode(MutableByteSpan(wire, sizeof(wire)), &written) ==
          NetError::None);
    CHECK(written == requestSize);
    CHECK(stream.SendAll(wire, written, 2000).Ok());
    u8 replyWire[128] = {};
    CHECK(stream.RecvExact(replyWire, written, 2000).Ok());
    FrameView reply{};
    usize replyConsumed = 0;
    CHECK(TryDecodeFrame(ByteSpan(replyWire, written), &reply,
                         &replyConsumed, 512) == NetError::None);
    CHECK(replyConsumed == written);
    CHECK(reply.Type == 0x1234);
    CHECK(reply.Flags == static_cast<u8>(0x5A ^ 0xFF));
    CHECK(reply.Payload.Length == request.size());
    CHECK(std::memcmp(reply.Payload.Data, request.data().Data,
                      request.size()) == 0);
    CHECK(WaitUntil([&] { return context.frames.load() == 1; }, 2000));
    CHECK(context.sendOk.load(std::memory_order_relaxed));
    CHECK(WaitUntil([&] { return server.Stats().Requests >= 1; }, 2000));
    CHECK(stream.Close().Ok());
    CHECK(WaitUntil([&] { return server.Stats().Closed >= 1; }, 2000));
    CHECK(server.Stop() == ReactorError::None);
    CHECK(!server.IsRunning());
    std::printf("[ OK ] OOP server fluent config + PacketBuilder live frame\n");
}

} // namespace

int main() {
    TestCoreReactor();
    TestBufferAndCodecs();
    TestServerOopConfigAndSettings();
    TestPacketBuilder();
    TestSocketsAndAddresses();
    TestMultiWorkerEcho();
    TestExplicitBackend<EpollBackend>("epoll");
    TestExplicitBackend<PollBackend<1024>>("poll");
    TestExplicitBackend<SelectBackend<1024>>("select");
    TestCustomBackendWithoutAsyncTraits();
    TestBackendCapacityClamp();
    TestDirectSendPhaseTimer();
    TestAsyncInterruptedRetry();
    TestAsyncCancelRetryOnStop();
    TestAsyncBatchCacheInvalidation();
#if !defined(_WIN32)
    TestAsyncWaitCompletionsFlush();
    TestAsyncSubmitEintrOnFullSq();
    TestAsyncWakeRearmFailureKeepsCompletions();
    TestWaitCompletionWakeRearmFault();
    TestReadinessWakeRearmFault();
#endif
    TestKeepAliveHalfCloseAndPartialConsume();
    TestTimeouts();
    TestBackpressure();
    TestFrameServer();
    TestOopServerLive();
    TestThousandConnections();
    std::printf("[ OK ] CoreNetworkTest checks=%d\n", gChecks);
    return 0;
}
