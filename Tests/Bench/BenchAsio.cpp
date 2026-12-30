// Loopback HTTP keep-alive benchmark: FTL HighloadServer vs Boost.Asio.
// Build with FTL core headers and optionally -DBENCH_HAVE_BOOST_ASIO=1.
// Run: bench_asio --impl ftl|asio [--ms 2000] [--clients 4] [--workers 2]

#include "core/network.hpp"

#if defined(BENCH_HAVE_BOOST_ASIO)
#  include <boost/asio.hpp>
#  include <boost/system/error_code.hpp>
#endif

#include <arpa/inet.h>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>
#include <vector>

#if defined(BENCH_HAVE_BOOST_ASIO)
#  include <boost/asio/strand.hpp>
#endif

namespace {

constexpr char kRequestText[] =
    "GET / HTTP/1.1\r\nHost: x\r\nConnection: keep-alive\r\n\r\n";
constexpr char kResponseText[] =
    "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: keep-alive\r\n\r\nok";
constexpr std::size_t kRequestLen = sizeof(kRequestText) - 1;
constexpr std::size_t kResponseLen = sizeof(kResponseText) - 1;

inline std::uint64_t Mix(std::uint64_t hash, std::uint64_t value) {
    hash ^= value + 0x9E3779B97F4A7C15ULL + (hash << 6) + (hash >> 2);
    return hash;
}

#if !defined(BENCH_HAVE_BOOST_ASIO)
struct AsioUnavailableServer {
    bool start() { return false; }
    std::uint16_t port() const { return 0; }
    void stop() {}
};
#else
class AsioHttpServer {
public:
    using tcp = boost::asio::ip::tcp;

    struct session : std::enable_shared_from_this<session> {
        explicit session(tcp::socket socket)
            : socket_(std::move(socket)),
              strand_(boost::asio::make_strand(socket_.get_executor())) {}

        void start() { readSome(); }

        void readSome() {
            auto self = shared_from_this();
            socket_.async_read_some(
                boost::asio::buffer(in_.data() + filled_,
                                    in_.size() - filled_),
                boost::asio::bind_executor(
                    strand_, [self](const boost::system::error_code& error,
                                    std::size_t received) {
                        if (error != boost::system::error_code{} ||
                            received == 0 || self->closed_) {
                            return;
                        }
                        self->filled_ += received;
                        self->consume();
                        if (self->filled_ >= self->in_.size()) {
                            self->closed_ = true;
                            boost::system::error_code ignored;
                            self->socket_.close(ignored);
                            return;
                        }
                        self->readSome();
                    }));
        }

        void consume() {
            std::size_t start = 0;
            for (std::size_t i = 0; i + 3 < filled_; ++i) {
                if (in_[i] == '\r' && in_[i + 1] == '\n' &&
                    in_[i + 2] == '\r' && in_[i + 3] == '\n') {
                    const std::size_t end = i + 4;
                    if (writeInFlight_) {
                        pending_.append(kResponseText, kResponseLen);
                    } else {
                        out_.append(kResponseText, kResponseLen);
                    }
                    start = end;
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
            if (!writeInFlight_ && !out_.empty()) {
                startWrite();
            }
        }

        void startWrite() {
            writeInFlight_ = true;
            auto self = shared_from_this();
            boost::asio::async_write(
                socket_, boost::asio::buffer(out_),
                boost::asio::bind_executor(
                    strand_, [self](const boost::system::error_code& error,
                                    std::size_t) {
                        self->writeInFlight_ = false;
                        if (error != boost::system::error_code{} ||
                            self->closed_) {
                            return;
                        }
                        self->out_.clear();
                        if (!self->pending_.empty()) {
                            self->out_.swap(self->pending_);
                            self->pending_.clear();
                            self->startWrite();
                        }
                    }));
        }

        tcp::socket socket_;
        boost::asio::strand<boost::asio::any_io_executor> strand_;
        std::array<char, 4096> in_{};
        std::size_t filled_ = 0;
        std::string out_;
        std::string pending_;
        bool writeInFlight_ = false;
        bool closed_ = false;
    };

    explicit AsioHttpServer(unsigned workers) : workers_(workers) {}

    bool start() {
        boost::system::error_code error;
        const tcp::endpoint endpoint(boost::asio::ip::address_v4::loopback(),
                                     0);
        acceptor_.open(endpoint.protocol(), error);
        if (error) {
            return false;
        }
        acceptor_.set_option(tcp::acceptor::reuse_address(true), error);
        acceptor_.bind(endpoint, error);
        if (error) {
            return false;
        }
        acceptor_.listen(512, error);
        if (error) {
            return false;
        }
        port_ = acceptor_.local_endpoint().port();
        acceptNext();
        for (unsigned i = 0; i < workers_; ++i) {
            threads_.emplace_back([this]() { io_.run(); });
        }
        return true;
    }

    void stop() {
        boost::system::error_code ignored;
        acceptor_.close(ignored);
        io_.stop();
        for (auto& thread : threads_) {
            if (thread.joinable()) {
                thread.join();
            }
        }
        threads_.clear();
    }

    std::uint16_t port() const { return port_; }

private:
    void acceptNext() {
        auto socket = std::make_shared<tcp::socket>(io_);
        acceptor_.async_accept(
            *socket, [this, socket](const boost::system::error_code& error) {
                if (error) {
                    return;
                }
                boost::system::error_code optionError;
                socket->set_option(tcp::no_delay(true), optionError);
                if (optionError) {
                    boost::system::error_code ignored;
                    socket->close(ignored);
                } else {
                    std::make_shared<session>(std::move(*socket))->start();
                }
                acceptNext();
            });
    }

    boost::asio::io_context io_;
    tcp::acceptor acceptor_{io_};
    std::vector<std::thread> threads_;
    unsigned workers_;
    std::uint16_t port_ = 0;
};
#endif

using FtlServerBackend = ftl::net::BestReactorBackend;
struct FtlHttpHandler {
    static constexpr std::size_t kMaxBatchOut = 8192;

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

class FtlHttpServer {
public:
    FtlHttpServer(unsigned workers, unsigned clients)
        : server_(configFor(workers, clients)) {}

    bool start() {
        const ftl::net::ReactorError error = server_.Start();
        if (error != ftl::net::ReactorError::None) {
            return false;
        }
        port_ = server_.Port();
        return port_ != 0u;
    }

    void stop() {
        if (server_.IsRunning()) {
            (void)server_.Stop();
        }
    }

    std::uint16_t port() const { return port_; }

private:
    static ftl::net::ServerConfig configFor(unsigned workers,
                                             unsigned clients) {
        const std::size_t perWorker =
            (static_cast<std::size_t>(clients) + workers - 1u) / workers * 2u +
            256u;
        ftl::net::ServerConfig config;
        config.BindAddress = ftl::net::Address::LoopbackIpv4(0);
        config.Port = 0;
        config.Workers = workers;
        config.Backlog = 512;
        config.MaxConnectionsPerWorker = perWorker;
        config.BufferBlockSize = 4096;
        config.BufferPoolBlocks = perWorker * 2u + 64u;
        config.MaxInputBytes = 4096;
        config.MaxOutputBytes = 16384;
        config.ReusePort = true;
        config.TcpNoDelay = true;
        config.EnableFrameCodec = false;
        return config;
    }

    ftl::net::HighloadServer<FtlHttpHandler, FtlServerBackend> server_;
    std::uint16_t port_ = 0;
};

int ConnectClient(std::uint16_t port) {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return -1;
    }
    const int one = 1;
    (void)::setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    const timeval timeout{5, 0};
    if (::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) !=
            0 ||
        ::setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) !=
            0) {
        ::close(fd);
        return -1;
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&address),
                  sizeof(address)) != 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

bool SendAll(int fd, const char* data, std::size_t length) {
    std::size_t offset = 0;
    while (offset < length) {
        const ssize_t sent =
            ::send(fd, data + offset, length - offset, MSG_NOSIGNAL);
        if (sent < 0 && errno == EINTR) {
            continue;
        }
        if (sent <= 0) {
            return false;
        }
        offset += static_cast<std::size_t>(sent);
    }
    return true;
}

bool ReceiveAll(int fd, char* data, std::size_t length) {
    std::size_t offset = 0;
    while (offset < length) {
        const ssize_t received = ::recv(fd, data + offset, length - offset, 0);
        if (received < 0 && errno == EINTR) {
            continue;
        }
        if (received <= 0) {
            return false;
        }
        offset += static_cast<std::size_t>(received);
    }
    return true;
}

struct alignas(64) ClientStats {
    std::uint64_t completed = 0;
    std::uint64_t errors = 0;
    std::uint64_t contentChecksum = 0;
};
static_assert(sizeof(ClientStats) % 64 == 0);

void RunClient(std::uint16_t port, const std::atomic<bool>& stop,
               const std::atomic<bool>& measure,
               std::atomic<std::uint32_t>& ready, ClientStats* stats) {
    const int fd = ConnectClient(port);
    if (fd < 0) {
        stats->errors = 1;
        ready.fetch_add(1, std::memory_order_release);
        return;
    }
    ready.fetch_add(1, std::memory_order_release);
    char response[kResponseLen];
    std::uint64_t completed = 0;
    std::uint64_t errors = 0;
    std::uint64_t contentChecksum = 0;
    while (!stop.load(std::memory_order_relaxed)) {
        if (!SendAll(fd, kRequestText, kRequestLen) ||
            !ReceiveAll(fd, response, kResponseLen) ||
            std::memcmp(response, kResponseText, kResponseLen) != 0) {
            ++errors;
            break;
        }
        if (contentChecksum == 0) {
            // Hash the actual received bytes once per client; every response is
            // still validated byte-for-byte against kResponseText by memcmp.
            contentChecksum = 0xCBF29CE484222325ULL;
            for (std::size_t i = 0; i < kResponseLen; ++i) {
                contentChecksum = Mix(
                    contentChecksum,
                    static_cast<std::uint64_t>(
                        static_cast<unsigned char>(response[i])));
            }
        }
        if (measure.load(std::memory_order_relaxed)) {
            ++completed;
        }
    }
    ::close(fd);
    stats->completed = completed;
    stats->errors = errors;
    stats->contentChecksum = contentChecksum;
}

} // namespace

int main(int argc, char** argv) {
    const char* impl = "ftl";
    int measureMs = 2000;
    int clients = 4;
    unsigned workers = 2;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--impl") == 0 && i + 1 < argc) {
            impl = argv[++i];
        } else if (std::strcmp(argv[i], "--ms") == 0 && i + 1 < argc) {
            measureMs = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--clients") == 0 && i + 1 < argc) {
            clients = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--workers") == 0 && i + 1 < argc) {
            workers = static_cast<unsigned>(std::atoi(argv[++i]));
        }
    }
    if (clients < 1 || clients > 64 || workers < 1 || workers > 64 ||
        measureMs < 100) {
        std::fprintf(stderr, "invalid arguments\n");
        return 2;
    }

    std::unique_ptr<FtlHttpServer> ftlServer;
    std::uint16_t port = 0;
#if defined(BENCH_HAVE_BOOST_ASIO)
    std::unique_ptr<AsioHttpServer> asioServer;
#endif
    const char* backend = "unknown";
    if (std::strcmp(impl, "ftl") == 0) {
        ftlServer = std::make_unique<FtlHttpServer>(workers, clients);
        if (!ftlServer->start()) {
            std::fprintf(stderr, "FTL server start failed\n");
            return 3;
        }
        port = ftlServer->port();
        backend = "ftl_highload";
    } else if (std::strcmp(impl, "asio") == 0) {
#if defined(BENCH_HAVE_BOOST_ASIO)
        asioServer = std::make_unique<AsioHttpServer>(workers);
        if (!asioServer->start()) {
            std::fprintf(stderr, "Asio server start failed\n");
            return 3;
        }
        port = asioServer->port();
        backend = "boost_asio";
#else
        std::fprintf(stderr, "build lacks BENCH_HAVE_BOOST_ASIO\n");
        return 2;
#endif
    } else {
        std::fprintf(stderr, "unknown impl: %s\n", impl);
        return 2;
    }

    std::atomic<bool> stop{false};
    std::atomic<bool> measure{false};
    std::atomic<std::uint32_t> ready{0};
    std::vector<ClientStats> stats(static_cast<std::size_t>(clients));
    std::vector<std::thread> threads;
    for (int i = 0; i < clients; ++i) {
        threads.emplace_back([&, i]() {
            RunClient(port, stop, measure, ready,
                      &stats[static_cast<std::size_t>(i)]);
        });
    }
    const auto waitStart = std::chrono::steady_clock::now();
    while (ready.load(std::memory_order_acquire) <
               static_cast<std::uint32_t>(clients) &&
           std::chrono::steady_clock::now() - waitStart <
               std::chrono::seconds(5)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    // Warmup runs with measure=false, so clients keep local counters and no
    // shared counter is reset while workers are running.
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    const auto start = std::chrono::steady_clock::now();
    measure.store(true, std::memory_order_relaxed);
    std::this_thread::sleep_for(std::chrono::milliseconds(measureMs));
    const auto end = std::chrono::steady_clock::now();
    measure.store(false, std::memory_order_relaxed);
    stop.store(true, std::memory_order_relaxed);
    for (auto& thread : threads) {
        if (thread.joinable()) {
            thread.join();
        }
    }
    std::uint64_t completed = 0;
    std::uint64_t errors = 0;
    std::uint64_t responseChecksum = 0;
    for (const auto& entry : stats) {
        completed += entry.completed;
        errors += entry.errors;
        if (entry.contentChecksum != 0) {
            if (responseChecksum == 0) {
                responseChecksum = entry.contentChecksum;
            } else if (responseChecksum != entry.contentChecksum) {
                ++errors;
            }
        }
    }
    const double seconds =
        std::chrono::duration<double>(end - start).count();
    const double rps = seconds > 0.0 ? static_cast<double>(completed) / seconds
                                     : 0.0;
    if (ftlServer) {
        ftlServer->stop();
    }
#if defined(BENCH_HAVE_BOOST_ASIO)
    if (asioServer) {
        asioServer->stop();
    }
#endif
    std::printf(
        "BENCH_ASIO impl=%s backend=%s workers=%u clients=%d ms=%d "
        "requests=%llu errors=%llu rps=%.0f checksum=0x%016llx\n",
        impl, backend, workers, clients, measureMs,
        static_cast<unsigned long long>(completed),
        static_cast<unsigned long long>(errors), rps,
        static_cast<unsigned long long>(responseChecksum));
    return errors == 0 && completed > 0 ? 0 : 1;
}
