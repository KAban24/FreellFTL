// High-load loopback HTTP keep-alive benchmark: FTL reactors vs Boost.Asio.
// Server and client run as separate processes so the client is never part of
// the server's CPU budget. Every response byte is validated by the client.
//
// Build (FTL only):
//   c++ -std=c++20 -O3 -DNDEBUG -pthread -I.
//       Tests/Bench/BenchNetScale.cpp allocator.cpp mt.cpp -ldl -o bench_net_scale
// Build (with Asio):
//   add -DBENCH_HAVE_BOOST_ASIO=1 -I/path/to/boost
//
// Server:
//   bench_net_scale server --impl ftl_epoll|ftl_io_uring|asio
//       --workers N --max-conns C --block-size 4096 --pipeline P [--affinity LIST]
// Client:
//   bench_net_scale client --port P --connections C --client-threads T
//       --pipeline P --warmup-ms W --ms M [--block-size B] [--affinity LIST]

#if defined(__linux__) && !defined(_GNU_SOURCE)
#  define _GNU_SOURCE
#endif

#include "core/network.hpp"

#if defined(BENCH_HAVE_BOOST_ASIO)
#  include <boost/asio.hpp>
#  include <boost/system/error_code.hpp>
#endif

#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <memory>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <string>
#include <sys/epoll.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {

constexpr char kRequestText[] =
    "GET / HTTP/1.1\r\nHost: x\r\nConnection: keep-alive\r\n\r\n";
constexpr char kResponseText[] =
    "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: keep-alive\r\n\r\nok";
constexpr std::size_t kRequestLen = sizeof(kRequestText) - 1;
constexpr std::size_t kResponseLen = sizeof(kResponseText) - 1;
constexpr unsigned kMaxPipeline = 128;
constexpr std::uint64_t kFnvOffset = 14695981039346656037ULL;
constexpr std::uint64_t kFnvPrime = 1099511628211ULL;

static_assert(kRequestLen == 51, "workload request size changed");
static_assert(kResponseLen == 64, "workload response size changed");

std::uint64_t Fnv1aBytes(const char* data, std::size_t length,
                         std::uint64_t hash = kFnvOffset) {
    for (std::size_t i = 0; i < length; ++i) {
        hash ^= static_cast<unsigned char>(data[i]);
        hash *= kFnvPrime;
    }
    return hash;
}

std::uint64_t NowNs() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<std::uint64_t>(ts.tv_sec) * 1000000000ULL +
           static_cast<std::uint64_t>(ts.tv_nsec);
}

sigset_t StopSignalSet() {
    sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGTERM);
    sigaddset(&set, SIGINT);
    return set;
}

void BlockStopSignals() {
    const sigset_t set = StopSignalSet();
    (void)pthread_sigmask(SIG_BLOCK, &set, nullptr);
}

void WaitForStopSignal() {
    sigset_t set = StopSignalSet();
    int signalNumber = 0;
    for (;;) {
        const int rc = sigwait(&set, &signalNumber);
        if (rc == 0) {
            return;
        }
    }
}

bool ApplyAffinity(const char* mask) {
    if (mask == nullptr || mask[0] == '\0') {
        return true;
    }
    cpu_set_t set;
    CPU_ZERO(&set);
    const char* cursor = mask;
    while (*cursor != '\0') {
        while (*cursor == ',' || *cursor == ' ') {
            ++cursor;
        }
        if (*cursor == '\0') {
            break;
        }
        char* end = nullptr;
        long first = std::strtol(cursor, &end, 10);
        if (end == cursor || first < 0) {
            return false;
        }
        long last = first;
        cursor = end;
        if (*cursor == '-') {
            ++cursor;
            last = std::strtol(cursor, &end, 10);
            if (end == cursor || last < first) {
                return false;
            }
            cursor = end;
        }
        if (last >= CPU_SETSIZE) {
            return false;
        }
        for (long cpu = first; cpu <= last; ++cpu) {
            CPU_SET(static_cast<int>(cpu), &set);
        }
        if (*cursor != ',' && *cursor != ' ' && *cursor != '\0') {
            return false;
        }
    }
    return ::sched_setaffinity(0, sizeof(set), &set) == 0;
}

struct FtlServerHandler {
    static constexpr std::size_t kMaxBatchOut = 16384;

    ftl::usize OnData(ftl::net::WorkerContext&, ftl::net::Connection& conn,
                      ftl::net::ByteSpan data) noexcept {
        char out[kMaxBatchOut];
        ftl::usize outLen = 0;
        ftl::usize consumed = 0;
        ftl::usize pos = 0;
        while (pos + 3u < data.Length) {
            ftl::usize headerEnd = 0;
            for (ftl::usize i = pos; i + 3u < data.Length; ++i) {
                if (data.Data[i] == '\r' && data.Data[i + 1u] == '\n' &&
                    data.Data[i + 2u] == '\r' && data.Data[i + 3u] == '\n') {
                    headerEnd = i + 4u;
                    break;
                }
            }
            if (headerEnd == 0u) {
                break;
            }
            if (outLen + kResponseLen > sizeof(out)) {
                break;
            }
            std::memcpy(out + outLen, kResponseText, kResponseLen);
            outLen += kResponseLen;
            consumed = headerEnd;
            pos = headerEnd;
            conn.MarkRequestComplete();
        }
        if (outLen > 0) {
            (void)conn.Send(ftl::net::ByteSpan(out, outLen));
        }
        return consumed;
    }
};

template <typename Backend>
int RunFtlServer(const char* implName, unsigned workers, unsigned maxConns,
                 std::size_t blockSize, unsigned pipeline) {
    (void)pipeline;
    const std::size_t perWorker =
        (static_cast<std::size_t>(maxConns) + workers - 1u) / workers * 2u +
        256u;
    ftl::net::ServerConfig config;
    config.BindAddress = ftl::net::Address::LoopbackIpv4(0);
    config.Port = 0;
    config.Workers = workers;
    config.Backlog = 4096;
    config.MaxConnectionsPerWorker = perWorker;
    config.BufferBlockSize = blockSize;
    config.BufferPoolBlocks = perWorker * 2u + 256u;
    config.MaxInputBytes = blockSize;
    config.MaxOutputBytes = blockSize * 2u + 4096u;
    config.ReusePort = true;
    config.TcpNoDelay = true;
    config.EnableFrameCodec = false;
    ftl::net::HighloadServer<FtlServerHandler, Backend> server(config);
    const ftl::net::ReactorError error = server.Start();
    if (error != ftl::net::ReactorError::None) {
        std::fprintf(stderr, "FTL server start failed impl=%s error=%d\n",
                     implName, static_cast<int>(error));
        return 3;
    }
    const char* native = server.ActiveBackendName();
    const bool fallback = server.BackendUsingFallback();
    std::printf("PORT=%u backend=%s\n", static_cast<unsigned>(server.Port()),
                implName);
    std::fflush(stdout);
    WaitForStopSignal();
    (void)server.Stop();
    const ftl::net::ServerStats stats = server.Stats();
    std::printf(
        "SERVER impl=%s backend=%s workers=%u requests=%llu bytes_read=%llu "
        "bytes_written=%llu accepted=%llu closed=%llu dropped=%llu "
        "timeouts=%llu backpressure=%llu pool_exhausted=%llu errors=0 "
        "native=%s fallback=%d\n",
        implName, implName, workers,
        static_cast<unsigned long long>(stats.Requests),
        static_cast<unsigned long long>(stats.BytesRead),
        static_cast<unsigned long long>(stats.BytesWritten),
        static_cast<unsigned long long>(stats.Accepted),
        static_cast<unsigned long long>(stats.Closed),
        static_cast<unsigned long long>(stats.Dropped),
        static_cast<unsigned long long>(stats.Timeouts),
        static_cast<unsigned long long>(stats.BackpressureHits),
        static_cast<unsigned long long>(stats.PoolExhausted), native,
        fallback ? 1 : 0);
    std::fflush(stdout);
    return 0;
}

#if defined(BENCH_HAVE_BOOST_ASIO)

class AsioNetServer {
public:
    using tcp = boost::asio::ip::tcp;

    struct Stats {
        std::uint64_t accepted = 0;
        std::uint64_t requests = 0;
        std::uint64_t bytesRead = 0;
        std::uint64_t bytesWritten = 0;
        std::uint64_t errors = 0;
    };

    struct Worker {
        boost::asio::io_context io;
        tcp::acceptor acceptor{io};
        std::thread thread;
        Stats stats;
    };

    struct Session : std::enable_shared_from_this<Session> {
        Session(tcp::socket socket, Worker* worker, std::size_t blockSize)
            : socket_(std::move(socket)), worker_(worker), in_(blockSize),
              filled_(0) {
            const std::size_t reserve =
                blockSize < 8192u ? blockSize * 2u : 16384u;
            out_.reserve(reserve);
            pending_.reserve(reserve);
        }

        void start() { readSome(); }

        void fail() {
            if (closed_) {
                return;
            }
            closed_ = true;
            boost::system::error_code ignored;
            socket_.close(ignored);
        }

        void readSome() {
            if (closed_) {
                return;
            }
            auto self = shared_from_this();
            socket_.async_read_some(
                boost::asio::buffer(in_.data() + filled_,
                                    in_.size() - filled_),
                [self](const boost::system::error_code& error,
                       std::size_t received) {
                    if (self->closed_) {
                        return;
                    }
                    if (error != boost::system::error_code{} ||
                        received == 0) {
                        self->fail();
                        return;
                    }
                    self->worker_->stats.bytesRead += received;
                    self->filled_ += received;
                    self->consume();
                    if (self->closed_) {
                        return;
                    }
                    if (self->filled_ >= self->in_.size()) {
                        self->worker_->stats.errors++;
                        self->fail();
                        return;
                    }
                    self->readSome();
                });
        }

        void consume() {
            std::size_t start = 0;
            std::uint64_t complete = 0;
            for (std::size_t i = 0; i + 3 < filled_; ++i) {
                if (in_[i] == '\r' && in_[i + 1] == '\n' &&
                    in_[i + 2] == '\r' && in_[i + 3] == '\n') {
                    const std::size_t end = i + 4;
                    if (out_.size() + pending_.size() + kResponseLen >
                        1u << 20u) {
                        worker_->stats.errors++;
                        fail();
                        return;
                    }
                    if (writeInFlight_) {
                        pending_.insert(pending_.end(), kResponseText,
                                        kResponseText + kResponseLen);
                    } else {
                        out_.insert(out_.end(), kResponseText,
                                    kResponseText + kResponseLen);
                    }
                    start = end;
                    ++complete;
                    i = end - 1;
                }
            }
            if (start > 0) {
                const std::size_t remain = filled_ - start;
                if (remain > 0) {
                    std::memmove(in_.data(), in_.data() + start, remain);
                }
                filled_ = remain;
            }
            if (complete > 0) {
                worker_->stats.requests += complete;
            }
            if (!writeInFlight_ && !out_.empty()) {
                startWrite();
            }
        }

        void startWrite() {
            writeInFlight_ = true;
            auto self = shared_from_this();
            boost::asio::async_write(
                socket_, boost::asio::buffer(out_),
                [self](const boost::system::error_code& error,
                       std::size_t transferred) {
                    self->worker_->stats.bytesWritten += transferred;
                    self->writeInFlight_ = false;
                    if (self->closed_) {
                        return;
                    }
                    if (error != boost::system::error_code{}) {
                        self->fail();
                        return;
                    }
                    self->out_.clear();
                    if (!self->pending_.empty()) {
                        self->out_.swap(self->pending_);
                        self->pending_.clear();
                        self->startWrite();
                    }
                });
        }

        tcp::socket socket_;
        Worker* worker_;
        std::vector<char> in_;
        std::size_t filled_;
        std::vector<char> out_;
        std::vector<char> pending_;
        bool writeInFlight_ = false;
        bool closed_ = false;
    };

    AsioNetServer(unsigned workers, std::size_t blockSize)
        : workersCount_(workers), blockSize_(blockSize) {}

    ~AsioNetServer() { stop(); }

    bool start() {
        workers_.reserve(workersCount_);
        for (unsigned i = 0; i < workersCount_; ++i) {
            workers_.push_back(std::make_unique<Worker>());
        }
        unsigned port = 0;
        boost::system::error_code error;
        for (unsigned i = 0; i < workersCount_; ++i) {
            Worker& worker = *workers_[i];
            const tcp::endpoint endpoint(
                boost::asio::ip::address_v4::loopback(),
                i == 0 ? 0 : port);
            worker.acceptor.open(endpoint.protocol(), error);
            if (error) {
                return false;
            }
            worker.acceptor.set_option(tcp::acceptor::reuse_address(true),
                                       error);
            if (error) {
                return false;
            }
            const int one = 1;
            if (::setsockopt(worker.acceptor.native_handle(), SOL_SOCKET,
                             SO_REUSEPORT, &one, sizeof(one)) != 0) {
                return false;
            }
            worker.acceptor.bind(endpoint, error);
            if (error) {
                return false;
            }
            if (i == 0) {
                port = worker.acceptor.local_endpoint().port();
            }
        }
        for (unsigned i = 0; i < workersCount_; ++i) {
            Worker& worker = *workers_[i];
            worker.acceptor.listen(4096, error);
            if (error) {
                return false;
            }
        }
        port_ = static_cast<std::uint16_t>(port);
        for (unsigned i = 0; i < workersCount_; ++i) {
            Worker& worker = *workers_[i];
            acceptNext(worker);
            worker.thread = std::thread([&worker]() { worker.io.run(); });
        }
        return true;
    }

    void stop() {
        if (stopped_) {
            return;
        }
        stopped_ = true;
        for (auto& worker : workers_) {
            boost::system::error_code ignored;
            worker->acceptor.close(ignored);
            worker->io.stop();
        }
        for (auto& worker : workers_) {
            if (worker->thread.joinable()) {
                worker->thread.join();
            }
            total_.accepted += worker->stats.accepted;
            total_.requests += worker->stats.requests;
            total_.bytesRead += worker->stats.bytesRead;
            total_.bytesWritten += worker->stats.bytesWritten;
            total_.errors += worker->stats.errors;
        }
        workers_.clear();
    }

    std::uint16_t port() const { return port_; }
    const Stats& stats() const { return total_; }

private:
    void acceptNext(Worker& worker) {
        auto socket = std::make_shared<tcp::socket>(worker.io);
        worker.acceptor.async_accept(
            *socket, [this, &worker, socket](
                         const boost::system::error_code& error) {
                if (error) {
                    if (error == boost::asio::error::operation_aborted) {
                        return;
                    }
                    std::this_thread::sleep_for(
                        std::chrono::milliseconds(1));
                    acceptNext(worker);
                    return;
                }
                worker.stats.accepted++;
                boost::system::error_code optionError;
                socket->set_option(tcp::no_delay(true), optionError);
                if (optionError) {
                    boost::system::error_code ignored;
                    socket->close(ignored);
                } else {
                    std::make_shared<Session>(
                        std::move(*socket), &worker, blockSize_)
                        ->start();
                }
                acceptNext(worker);
            });
    }

    unsigned workersCount_;
    std::size_t blockSize_;
    std::vector<std::unique_ptr<Worker>> workers_;
    Stats total_;
    std::uint16_t port_ = 0;
    bool stopped_ = false;
};

#endif

int RunAsioServer(unsigned workers, std::size_t blockSize) {
#if defined(BENCH_HAVE_BOOST_ASIO)
    AsioNetServer server(workers, blockSize);
    if (!server.start()) {
        std::fprintf(stderr, "Boost.Asio server start failed\n");
        return 3;
    }
    std::printf("PORT=%u backend=asio\n",
                static_cast<unsigned>(server.port()));
    std::fflush(stdout);
    WaitForStopSignal();
    server.stop();
    const AsioNetServer::Stats stats = server.stats();
    std::printf(
        "SERVER impl=asio backend=asio workers=%u requests=%llu "
        "bytes_read=%llu bytes_written=%llu accepted=%llu closed=%llu "
        "dropped=0 timeouts=0 backpressure=0 pool_exhausted=0 errors=%llu "
        "native=epoll fallback=0\n",
        workers, static_cast<unsigned long long>(stats.requests),
        static_cast<unsigned long long>(stats.bytesRead),
        static_cast<unsigned long long>(stats.bytesWritten),
        static_cast<unsigned long long>(stats.accepted),
        static_cast<unsigned long long>(stats.accepted),
        static_cast<unsigned long long>(stats.errors));
    std::fflush(stdout);
    return 0;
#else
    (void)workers;
    (void)blockSize;
    std::fprintf(stderr, "build lacks BENCH_HAVE_BOOST_ASIO\n");
    return 2;
#endif
}

int ConnectClient(std::uint16_t port) {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return -1;
    }
    const int one = 1;
    (void)::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&address),
                  sizeof(address)) != 0) {
        ::close(fd);
        return -1;
    }
    const int flags = ::fcntl(fd, F_GETFL, 0);
    if (flags < 0 || ::fcntl(fd, F_SETFL, flags | O_NONBLOCK) != 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

struct SharedState {
    std::atomic<std::uint64_t> ready{0};
    std::atomic<std::uint64_t> startNs{0};
};

struct BatchEntry {
    std::uint64_t target = 0;
    std::uint64_t sentNs = 0;
};

constexpr unsigned kBatchRingCap = kMaxPipeline + 2u;

struct ClientConn {
    int fd = -1;
    std::uint32_t outOff = 0;
    std::uint32_t outLen = 0;
    std::uint32_t batchRequests = 0;
    std::uint32_t pending = 0;
    std::uint32_t rxPos = 0;
    std::uint64_t respHash = kFnvOffset;
    std::uint64_t sentTotal = 0;
    std::uint64_t completedTotal = 0;
    BatchEntry batches[kBatchRingCap];
    unsigned batchHead = 0;
    unsigned batchTail = 0;
    bool outEnabled = false;
    bool active = false;
};

struct ThreadResult {
    std::uint64_t completed = 0;
    std::uint64_t validated = 0;
    std::uint64_t totalCompleted = 0;
    std::uint64_t errors = 0;
    std::uint64_t connectFail = 0;
    std::uint64_t bytesTx = 0;
    std::uint64_t bytesRx = 0;
    std::uint64_t bytesRxRaw = 0;
    std::uint64_t observedHash = 0;
    std::uint64_t sampleCounter = 0;
    double cpuSec = 0.0;
    std::vector<std::uint32_t> latencyNs;
};

struct WorkerArg {
    std::uint16_t port;
    unsigned connBegin;
    unsigned connEnd;
    unsigned pipeline;
    std::size_t blockSize;
    std::uint64_t warmupNs;
    std::uint64_t measureNs;
    SharedState* shared;
    ThreadResult* result;
};

double RusageSeconds(const rusage& usage) {
    return static_cast<double>(usage.ru_utime.tv_sec +
                               usage.ru_stime.tv_sec) +
           static_cast<double>(usage.ru_utime.tv_usec +
                               usage.ru_stime.tv_usec) /
               1000000.0;
}

void SyncInterest(int epfd, ClientConn& conn, std::uint32_t index) {
    const bool wantOut = conn.outLen > 0;
    if (wantOut == conn.outEnabled || conn.fd < 0) {
        return;
    }
    epoll_event ev{};
    ev.events = EPOLLIN | (wantOut ? EPOLLOUT : 0u);
    ev.data.u32 = index;
    if (::epoll_ctl(epfd, EPOLL_CTL_MOD, conn.fd, &ev) == 0) {
        conn.outEnabled = wantOut;
    }
}

void CloseConn(int epfd, ClientConn& conn) {
    if (conn.fd < 0) {
        return;
    }
    (void)::epoll_ctl(epfd, EPOLL_CTL_DEL, conn.fd, nullptr);
    ::close(conn.fd);
    conn.fd = -1;
    conn.active = false;
}

void TryRefill(ClientConn& conn, unsigned pipeline) {
    if (conn.fd < 0 || conn.outLen != 0 || conn.pending >= pipeline) {
        return;
    }
    const std::uint32_t need = pipeline - conn.pending;
    conn.batchRequests = need;
    conn.outLen = need * static_cast<std::uint32_t>(kRequestLen);
    conn.outOff = 0;
    conn.pending += need;
}

void WorkerMain(WorkerArg arg) {
    ThreadResult res;
    res.latencyNs.reserve(8192);
    const unsigned count = arg.connEnd - arg.connBegin;
    std::vector<ClientConn> conns(count);
    const int epfd = ::epoll_create1(0);
    if (epfd < 0) {
        res.errors = 1;
        res.connectFail = count;
        arg.shared->ready.fetch_add(1, std::memory_order_release);
        *arg.result = std::move(res);
        return;
    }
    std::vector<char> pattern(static_cast<std::size_t>(arg.pipeline) *
                              kRequestLen);
    for (unsigned i = 0; i < arg.pipeline; ++i) {
        std::memcpy(pattern.data() + static_cast<std::size_t>(i) * kRequestLen,
                    kRequestText, kRequestLen);
    }
    std::vector<char> rxBuf(arg.blockSize);
    unsigned active = 0;
    for (unsigned i = 0; i < count; ++i) {
        const int fd = ConnectClient(arg.port);
        if (fd < 0) {
            res.connectFail++;
            continue;
        }
        ClientConn& conn = conns[i];
        conn.fd = fd;
        conn.pending = arg.pipeline;
        conn.batchRequests = arg.pipeline;
        conn.outLen = arg.pipeline * static_cast<std::uint32_t>(kRequestLen);
        conn.outOff = 0;
        conn.outEnabled = true;
        conn.active = true;
        epoll_event ev{};
        ev.events = EPOLLIN | EPOLLOUT;
        ev.data.u32 = i;
        if (::epoll_ctl(epfd, EPOLL_CTL_ADD, fd, &ev) != 0) {
            CloseConn(epfd, conn);
            res.connectFail++;
            continue;
        }
        active++;
    }
    arg.shared->ready.fetch_add(1, std::memory_order_release);
    std::uint64_t base = 0;
    while ((base = arg.shared->startNs.load(std::memory_order_acquire)) == 0) {
        std::this_thread::yield();
    }
    const std::uint64_t warmEnd = base + arg.warmupNs;
    const std::uint64_t endNs = warmEnd + arg.measureNs;
    const std::uint64_t expectedHash = Fnv1aBytes(kResponseText, kResponseLen);
    const std::uint64_t stallNs = 3000000000ULL;
    std::uint64_t lastProgressNs = base;
    bool counting = false;
    bool cpuStarted = false;
    rusage cpuBegin{};
    rusage cpuEnd{};

    auto EnterMeasureIfNeeded = [&](std::uint64_t now) {
        if (!counting && now >= warmEnd) {
            counting = true;
            if (!cpuStarted) {
                (void)getrusage(RUSAGE_THREAD, &cpuBegin);
                cpuStarted = true;
            }
        }
    };

    constexpr int kMaxEvents = 512;
    epoll_event events[kMaxEvents];
    while (active > 0) {
        const std::uint64_t loopNow = NowNs();
        if (loopNow >= endNs) {
            break;
        }
        if (loopNow - lastProgressNs > stallNs) {
            res.errors++;
            break;
        }
        EnterMeasureIfNeeded(loopNow);
        const int got = ::epoll_wait(epfd, events, kMaxEvents, 1);
        if (got < 0) {
            if (errno == EINTR) {
                continue;
            }
            res.errors++;
            break;
        }
        if (got == 0) {
            continue;
        }
        for (int e = 0; e < got; ++e) {
            const std::uint64_t eventNow = NowNs();
            EnterMeasureIfNeeded(eventNow);
            if (counting && eventNow >= endNs) {
                break;
            }
            const std::uint32_t index = events[e].data.u32;
            if (index >= count) {
                continue;
            }
            ClientConn& conn = conns[index];
            if (conn.fd < 0) {
                continue;
            }
            const std::uint32_t mask = events[e].events;
            if ((mask & (EPOLLERR | EPOLLHUP)) != 0u) {
                res.errors++;
                CloseConn(epfd, conn);
                active--;
                continue;
            }
            if ((mask & EPOLLOUT) != 0u) {
                while (conn.outOff < conn.outLen) {
                    const ssize_t sent =
                        ::send(conn.fd, pattern.data() + conn.outOff,
                               conn.outLen - conn.outOff, MSG_NOSIGNAL);
                    if (sent > 0) {
                        conn.outOff += static_cast<std::uint32_t>(sent);
                        if (counting) {
                            res.bytesTx += static_cast<std::uint64_t>(sent);
                        }
                        if (conn.outOff == conn.outLen) {
                            const bool full =
                                conn.batchTail + 1u == kBatchRingCap
                                    ? conn.batchHead == 0u
                                    : conn.batchHead == conn.batchTail + 1u;
                            if (full) {
                                res.errors++;
                                CloseConn(epfd, conn);
                                active--;
                                break;
                            }
                            conn.sentTotal += conn.batchRequests;
                            conn.batches[conn.batchTail].target =
                                conn.sentTotal;
                            conn.batches[conn.batchTail].sentNs = NowNs();
                            conn.batchTail =
                                (conn.batchTail + 1u) % kBatchRingCap;
                            conn.outOff = 0;
                            conn.outLen = 0;
                            conn.batchRequests = 0;
                            break;
                        }
                        continue;
                    }
                    if (sent == 0) {
                        res.errors++;
                        CloseConn(epfd, conn);
                        active--;
                        break;
                    }
                    if (errno == EINTR) {
                        continue;
                    }
                    if (errno == EAGAIN || errno == EWOULDBLOCK) {
                        break;
                    }
                    res.errors++;
                    CloseConn(epfd, conn);
                    active--;
                    break;
                }
                if (conn.fd < 0) {
                    continue;
                }
                if (conn.outLen == 0) {
                    TryRefill(conn, arg.pipeline);
                }
                SyncInterest(epfd, conn, index);
            }
            if ((mask & EPOLLIN) != 0u && conn.fd >= 0) {
                for (;;) {
                    const ssize_t received =
                        ::recv(conn.fd, rxBuf.data(), rxBuf.size(), 0);
                    if (received > 0) {
                        if (counting) {
                            res.bytesRxRaw +=
                                static_cast<std::uint64_t>(received);
                        }
                        bool bad = false;
                        std::size_t pos = 0;
                        const std::size_t total =
                            static_cast<std::size_t>(received);
                        while (pos < total) {
                            const std::size_t remain =
                                kResponseLen - conn.rxPos;
                            const std::size_t take =
                                (total - pos) < remain ? (total - pos) : remain;
                            if (std::memcmp(rxBuf.data() + pos,
                                            kResponseText + conn.rxPos,
                                            take) != 0) {
                                bad = true;
                                break;
                            }
                            for (std::size_t k = 0; k < take; ++k) {
                                conn.respHash ^=
                                    static_cast<unsigned char>(rxBuf[pos + k]);
                                conn.respHash *= kFnvPrime;
                            }
                            conn.rxPos += static_cast<std::uint32_t>(take);
                            pos += take;
                            if (conn.rxPos == kResponseLen) {
                                if (conn.respHash != expectedHash ||
                                    conn.pending == 0) {
                                    bad = true;
                                    break;
                                }
                                if (counting) {
                                    res.observedHash = conn.respHash;
                                }
                                conn.respHash = kFnvOffset;
                                conn.rxPos = 0;
                                conn.pending--;
                                conn.completedTotal++;
                                if (counting) {
                                    res.completed++;
                                    res.validated++;
                                    res.bytesRx += kResponseLen;
                                }
                                res.totalCompleted++;
                                if (conn.batchHead != conn.batchTail) {
                                    std::uint64_t popNow = 0;
                                    while (conn.batchHead != conn.batchTail &&
                                           conn.batches[conn.batchHead]
                                                   .target <=
                                               conn.completedTotal) {
                                        if (popNow == 0) {
                                            popNow = NowNs();
                                        }
                                        const std::uint64_t sentAt =
                                            conn.batches[conn.batchHead].sentNs;
                                        const std::uint64_t latency =
                                            popNow > sentAt ? popNow - sentAt
                                                            : 0;
                                        conn.batchHead =
                                            (conn.batchHead + 1u) %
                                            kBatchRingCap;
                                        if (counting) {
                                            if ((res.sampleCounter & 31u) ==
                                                0u) {
                                                res.latencyNs.push_back(
                                                    latency > 0xFFFFFFFFULL
                                                        ? 0xFFFFFFFFu
                                                        : static_cast<
                                                              std::uint32_t>(
                                                              latency));
                                            }
                                            res.sampleCounter++;
                                        }
                                    }
                                }
                            }
                        }
                        if (bad) {
                            res.errors++;
                            CloseConn(epfd, conn);
                            active--;
                            break;
                        }
                        lastProgressNs = eventNow;
                        continue;
                    }
                    if (received == 0) {
                        res.errors++;
                        CloseConn(epfd, conn);
                        active--;
                        break;
                    }
                    if (errno == EINTR) {
                        continue;
                    }
                    if (errno == EAGAIN || errno == EWOULDBLOCK) {
                        break;
                    }
                    res.errors++;
                    CloseConn(epfd, conn);
                    active--;
                    break;
                }
                if (conn.fd < 0) {
                    continue;
                }
                if (conn.outLen == 0) {
                    TryRefill(conn, arg.pipeline);
                }
                SyncInterest(epfd, conn, index);
            }
        }
    }
    if (!cpuStarted) {
        (void)getrusage(RUSAGE_THREAD, &cpuBegin);
    }
    (void)getrusage(RUSAGE_THREAD, &cpuEnd);
    res.cpuSec = RusageSeconds(cpuEnd) - RusageSeconds(cpuBegin);
    for (unsigned i = 0; i < count; ++i) {
        CloseConn(epfd, conns[i]);
    }
    ::close(epfd);
    *arg.result = std::move(res);
}

int RunClient(int argc, char** argv) {
    std::uint16_t port = 0;
    unsigned connections = 128;
    unsigned threads = 4;
    unsigned pipeline = 8;
    std::size_t blockSize = 4096;
    int warmupMs = 500;
    int measureMs = 1500;
    const char* affinity = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            port = static_cast<std::uint16_t>(std::atoi(argv[++i]));
        } else if (std::strcmp(argv[i], "--connections") == 0 &&
                   i + 1 < argc) {
            connections = static_cast<unsigned>(std::atoi(argv[++i]));
        } else if ((std::strcmp(argv[i], "--client-threads") == 0 ||
                    std::strcmp(argv[i], "--threads") == 0) &&
                   i + 1 < argc) {
            threads = static_cast<unsigned>(std::atoi(argv[++i]));
        } else if (std::strcmp(argv[i], "--pipeline") == 0 && i + 1 < argc) {
            pipeline = static_cast<unsigned>(std::atoi(argv[++i]));
        } else if (std::strcmp(argv[i], "--block-size") == 0 &&
                   i + 1 < argc) {
            blockSize = static_cast<std::size_t>(std::strtoull(
                argv[++i], nullptr, 10));
        } else if (std::strcmp(argv[i], "--warmup-ms") == 0 && i + 1 < argc) {
            warmupMs = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--ms") == 0 && i + 1 < argc) {
            measureMs = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--affinity") == 0 && i + 1 < argc) {
            affinity = argv[++i];
        } else {
            std::fprintf(stderr, "unknown client argument: %s\n", argv[i]);
            return 2;
        }
    }
    if (port == 0 || connections < 1 || connections > 65535 ||
        threads < 1 || threads > 64 || connections < threads ||
        pipeline < 1 || pipeline > kMaxPipeline || blockSize < 256 ||
        blockSize > 65536 || warmupMs < 0 || measureMs < 100 ||
        measureMs > 600000) {
        std::fprintf(stderr, "invalid client arguments\n");
        return 2;
    }
    if (!ApplyAffinity(affinity)) {
        std::fprintf(stderr, "invalid client affinity: %s\n",
                     affinity == nullptr ? "" : affinity);
        return 2;
    }
    rlimit limit{};
    if (::getrlimit(RLIMIT_NOFILE, &limit) == 0) {
        limit.rlim_cur = limit.rlim_max;
        (void)::setrlimit(RLIMIT_NOFILE, &limit);
    }
    SharedState shared;
    std::vector<ThreadResult> results(threads);
    std::vector<std::thread> pool;
    pool.reserve(threads);
    for (unsigned t = 0; t < threads; ++t) {
        const unsigned begin = static_cast<unsigned>(
            static_cast<std::uint64_t>(connections) * t / threads);
        const unsigned end = static_cast<unsigned>(
            static_cast<std::uint64_t>(connections) * (t + 1) / threads);
        WorkerArg arg{port, begin, end, pipeline, blockSize,
                      static_cast<std::uint64_t>(warmupMs) * 1000000ULL,
                      static_cast<std::uint64_t>(measureMs) * 1000000ULL,
                      &shared, &results[t]};
        pool.emplace_back([arg]() { WorkerMain(arg); });
    }
    const std::uint64_t waitStart = NowNs();
    while (shared.ready.load(std::memory_order_acquire) < threads) {
        if (NowNs() - waitStart > 15000000000ULL) {
            std::fprintf(stderr, "client connect barrier timeout\n");
            for (auto& thread : pool) {
                if (thread.joinable()) {
                    thread.join();
                }
            }
            return 1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    shared.startNs.store(NowNs(), std::memory_order_release);
    for (auto& thread : pool) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    const std::uint64_t expectedHash = Fnv1aBytes(kResponseText, kResponseLen);
    std::uint64_t completed = 0;
    std::uint64_t validated = 0;
    std::uint64_t totalCompleted = 0;
    std::uint64_t errors = 0;
    std::uint64_t connectFail = 0;
    std::uint64_t bytesTx = 0;
    std::uint64_t bytesRx = 0;
    std::uint64_t bytesRxRaw = 0;
    std::uint64_t checksum = 0;
    double cpuSec = 0.0;
    std::vector<std::uint32_t> samples;
    for (auto& entry : results) {
        completed += entry.completed;
        validated += entry.validated;
        totalCompleted += entry.totalCompleted;
        errors += entry.errors;
        connectFail += entry.connectFail;
        bytesTx += entry.bytesTx;
        bytesRx += entry.bytesRx;
        bytesRxRaw += entry.bytesRxRaw;
        cpuSec += entry.cpuSec;
        if (entry.completed > 0) {
            if (entry.observedHash != expectedHash) {
                errors++;
            } else if (checksum == 0) {
                checksum = entry.observedHash;
            } else if (checksum != entry.observedHash) {
                errors++;
            }
        }
        samples.insert(samples.end(), entry.latencyNs.begin(),
                       entry.latencyNs.end());
    }
    const double seconds = static_cast<double>(measureMs) / 1000.0;
    const double rps =
        seconds > 0.0 ? static_cast<double>(completed) / seconds : 0.0;
    const double cpuPct =
        seconds > 0.0 ? cpuSec * 100.0 / seconds : 0.0;
    double p50Us = 0.0;
    double p99Us = 0.0;
    if (!samples.empty()) {
        std::sort(samples.begin(), samples.end());
        const std::size_t last = samples.size() - 1;
        p50Us = static_cast<double>(samples[last / 2]) / 1000.0;
        p99Us = static_cast<double>(samples[last * 99 / 100]) / 1000.0;
    }
    const bool ok =
        errors == 0 && connectFail == 0 && completed > 0 &&
        validated == completed && bytesRx == kResponseLen * completed &&
        checksum == expectedHash && samples.size() > 0;
    std::printf(
        "NET_CLIENT connections=%u client_threads=%u pipeline=%u "
        "block_size=%zu warmup_ms=%d ms=%d requests=%llu validated=%llu "
        "total_requests=%llu errors=%llu connect_fail=%llu rps=%.0f "
        "bytes_tx=%llu bytes_rx=%llu bytes_rx_raw=%llu "
        "checksum=0x%016llx cpu_pct=%.1f p50_us=%.2f p99_us=%.2f "
        "samples=%zu\n",
        connections, threads, pipeline, blockSize, warmupMs, measureMs,
        static_cast<unsigned long long>(completed),
        static_cast<unsigned long long>(validated),
        static_cast<unsigned long long>(totalCompleted),
        static_cast<unsigned long long>(errors),
        static_cast<unsigned long long>(connectFail), rps,
        static_cast<unsigned long long>(bytesTx),
        static_cast<unsigned long long>(bytesRx),
        static_cast<unsigned long long>(bytesRxRaw),
        static_cast<unsigned long long>(checksum), cpuPct, p50Us, p99Us,
        samples.size());
    std::fflush(stdout);
    return ok ? 0 : 1;
}

int RunServer(int argc, char** argv) {
    const char* impl = nullptr;
    unsigned workers = 4;
    unsigned maxConns = 1024;
    std::size_t blockSize = 4096;
    unsigned pipeline = 8;
    const char* affinity = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--impl") == 0 && i + 1 < argc) {
            impl = argv[++i];
        } else if (std::strcmp(argv[i], "--workers") == 0 &&
                   i + 1 < argc) {
            workers = static_cast<unsigned>(std::atoi(argv[++i]));
        } else if (std::strcmp(argv[i], "--max-conns") == 0 &&
                   i + 1 < argc) {
            maxConns = static_cast<unsigned>(std::atoi(argv[++i]));
        } else if (std::strcmp(argv[i], "--block-size") == 0 &&
                   i + 1 < argc) {
            blockSize = static_cast<std::size_t>(std::strtoull(
                argv[++i], nullptr, 10));
        } else if (std::strcmp(argv[i], "--pipeline") == 0 && i + 1 < argc) {
            pipeline = static_cast<unsigned>(std::atoi(argv[++i]));
        } else if (std::strcmp(argv[i], "--affinity") == 0 && i + 1 < argc) {
            affinity = argv[++i];
        } else {
            std::fprintf(stderr, "unknown server argument: %s\n", argv[i]);
            return 2;
        }
    }
    if (impl == nullptr || workers < 1 || workers > 256 || maxConns < 1 ||
        maxConns > 65535 || blockSize < 256 || blockSize > 65536 ||
        pipeline < 1 || pipeline > kMaxPipeline) {
        std::fprintf(stderr, "invalid server arguments\n");
        return 2;
    }
    if (!ApplyAffinity(affinity)) {
        std::fprintf(stderr, "invalid server affinity: %s\n",
                     affinity == nullptr ? "" : affinity);
        return 2;
    }
    BlockStopSignals();
    if (std::strcmp(impl, "ftl_epoll") == 0) {
        return RunFtlServer<ftl::net::EpollBackend>(
            impl, workers, maxConns, blockSize, pipeline);
    }
    if (std::strcmp(impl, "ftl_io_uring") == 0) {
        return RunFtlServer<
            ftl::net::IoUringBackend<ftl::net::kHighloadReactorCapacity>>(
            impl, workers, maxConns, blockSize, pipeline);
    }
    if (std::strcmp(impl, "asio") == 0) {
        return RunAsioServer(workers, blockSize);
    }
    std::fprintf(stderr, "unknown impl: %s\n", impl);
    return 2;
}

void PrintUsage(const char* program) {
    std::fprintf(
        stderr,
        "usage:\n"
        "  %s server --impl ftl_epoll|ftl_io_uring|asio [--workers N] "
        "[--max-conns C] [--block-size B] [--pipeline P] [--affinity LIST]\n"
        "  %s client --port P [--connections C] [--client-threads T] "
        "[--pipeline P] [--warmup-ms W] [--ms M] [--block-size B] "
        "[--affinity LIST]\n",
        program, program);
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        PrintUsage(argv[0]);
        return 2;
    }
    if (std::strcmp(argv[1], "server") == 0) {
        return RunServer(argc - 1, argv + 1);
    }
    if (std::strcmp(argv[1], "client") == 0) {
        return RunClient(argc - 1, argv + 1);
    }
    PrintUsage(argv[0]);
    return 2;
}
