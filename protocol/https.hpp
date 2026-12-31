#pragma once

// HTTPS server facade with TLS 1.3 termination in front of the HTTP/1.1
// server, plus the HTTPS-capable HTTP client alias.
// No std/CRT, no exceptions, no RTTI, no virtual dispatch.

#include "tls.hpp"
#include "http_server.hpp"
#include "http_client.hpp"

namespace ftl::protocol {

using namespace ftl::http;

class httpsServer {
public:
    class settings {
    public:
        settings() noexcept = default;
        explicit settings(httpsServer* owner) noexcept : owner_(owner) {}

        settings& host(const char* value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.host(value);
            }
            return *this;
        }
        settings& bind(const char* value) noexcept { return host(value); }
        settings& bind(const char* value, u16 listenPort) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.host(value).port(listenPort);
            }
            return *this;
        }
        settings& port(u16 value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.port(value);
            }
            return *this;
        }
        settings& workers(u32 value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.workers(value);
            }
            return *this;
        }
        settings& backlog(int value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.backlog(value);
            }
            return *this;
        }
        settings& maxConnections(usize value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.maxConnections(value);
            }
            return *this;
        }
        settings& timeouts(u64 headerMs, u64 readMs, u64 writeMs,
                           u64 idleMs) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.headerTimeoutMs(headerMs)
                    .bodyTimeoutMs(readMs)
                    .writeTimeoutMs(writeMs)
                    .idleTimeoutMs(idleMs);
            }
            return *this;
        }
        settings& headerTimeoutMs(u64 value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.headerTimeoutMs(value);
            }
            return *this;
        }
        settings& bodyTimeoutMs(u64 value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.bodyTimeoutMs(value);
            }
            return *this;
        }
        settings& writeTimeoutMs(u64 value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.writeTimeoutMs(value);
            }
            return *this;
        }
        settings& idleTimeoutMs(u64 value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.idleTimeoutMs(value);
            }
            return *this;
        }
        settings& processingTimeoutMs(u64 value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.processingTimeoutMs(value);
            }
            return *this;
        }
        settings& keepAlive(bool value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.keepAlive(value);
            }
            return *this;
        }
        settings& keepAliveMaxRequests(u32 value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.keepAliveMaxRequests(value);
            }
            return *this;
        }
        settings& maxHeader(usize bytes) noexcept {
            return maxHeaderBytes(bytes);
        }
        settings& maxHeaderBytes(usize bytes) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.maxHeaderBytes(bytes);
            }
            return *this;
        }
        settings& maxBody(usize bytes) noexcept { return maxBodyBytes(bytes); }
        settings& maxBodyBytes(usize bytes) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.maxBodyBytes(bytes);
            }
            return *this;
        }
        settings& certPem(const char* pem, usize length = 0) noexcept {
            mutateTls([&]() noexcept {
                (void)owner_->targetTls().setCertificatePem(pem, length);
            });
            return *this;
        }
        settings& cert(const char* pem) noexcept {
            return certPem(pem, 0);
        }
        settings& certDer(const u8* der, usize length) noexcept {
            mutateTls([&]() noexcept {
                (void)owner_->targetTls().setCertificateDer(der, length);
            });
            return *this;
        }
        settings& addCertPem(const char* pem, usize length = 0) noexcept {
            mutateTls([&]() noexcept {
                (void)owner_->targetTls().addCertificatePem(pem, length);
            });
            return *this;
        }
        settings& addCertDer(const u8* der, usize length) noexcept {
            mutateTls([&]() noexcept {
                (void)owner_->targetTls().addCertificateDer(der, length);
            });
            return *this;
        }
        settings& privateKeyPem(const char* pem, usize length = 0) noexcept {
            mutateTls([&]() noexcept {
                (void)owner_->targetTls().setPrivateKeyPem(pem, length);
            });
            return *this;
        }
        settings& keyPem(const char* pem, usize length = 0) noexcept {
            return privateKeyPem(pem, length);
        }
        settings& key(const char* pem) noexcept {
            return privateKeyPem(pem, 0);
        }
        settings& tlsContext(tls::tlsServerContext& context) noexcept {
            mutateTls([&]() noexcept {
                owner_->externalTlsContext_ = &context;
            });
            return *this;
        }
        settings& alpn(const char* protocol) noexcept {
            mutateTls([&]() noexcept {
                (void)owner_->targetTls().setAlpn(protocol);
            });
            return *this;
        }
        settings& alpn(const char* first, const char* second) noexcept {
            mutateTls([&]() noexcept {
                tls::tlsServerContext& context = owner_->targetTls();
                (void)context.setAlpn(first);
                if (second != nullptr) {
                    (void)context.addAlpn(second);
                }
            });
            return *this;
        }
        settings& alpn(const char* first, const char* second,
                       const char* third) noexcept {
            mutateTls([&]() noexcept {
                tls::tlsServerContext& context = owner_->targetTls();
                (void)context.setAlpn(first);
                if (second != nullptr) {
                    (void)context.addAlpn(second);
                }
                if (third != nullptr) {
                    (void)context.addAlpn(third);
                }
            });
            return *this;
        }
        settings& alpn(const char* first, const char* second,
                       const char* third, const char* fourth) noexcept {
            mutateTls([&]() noexcept {
                tls::tlsServerContext& context = owner_->targetTls();
                (void)context.setAlpn(first);
                if (second != nullptr) {
                    (void)context.addAlpn(second);
                }
                if (third != nullptr) {
                    (void)context.addAlpn(third);
                }
                if (fourth != nullptr) {
                    (void)context.addAlpn(fourth);
                }
            });
            return *this;
        }
        settings& addAlpn(const char* protocol) noexcept {
            mutateTls([&]() noexcept {
                (void)owner_->targetTls().addAlpn(protocol);
            });
            return *this;
        }
        settings& verifyClient(bool enabled) noexcept {
            mutateTls([&]() noexcept {
                (void)owner_->targetTls().setVerifyClient(enabled);
            });
            return *this;
        }
        settings& clientCaPem(const char* pem, usize length = 0) noexcept {
            mutateTls([&]() noexcept {
                (void)owner_->targetTls().setClientCaPem(pem, length);
            });
            return *this;
        }
        settings& context(void* value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.context(value);
            }
            return *this;
        }
        settings& fileRoot(const char* value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.fileRoot(value);
            }
            return *this;
        }
        settings& tcpNoDelay(bool value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.tcpNoDelay(value);
            }
            return *this;
        }
        settings& reusePort(bool value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.reusePort(value);
            }
            return *this;
        }
        settings& maxFileBytes(u64 value) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->http_.set.maxFileBytes(value);
            }
            return *this;
        }

    private:
        template <typename Fn>
        void mutateTls(Fn&& fn) noexcept {
            if (owner_ != nullptr) {
                (void)owner_->mutateTlsConfiguration(fn);
            }
        }
        httpsServer* owner_ = nullptr;
    };

    httpsServer() noexcept : set(this) {}
    ~httpsServer() noexcept { stop(); }
    httpsServer(const httpsServer&) = delete;
    httpsServer& operator=(const httpsServer&) = delete;

    settings set;

    httpsServer& get(const char* pattern, routeHandler handler,
                     void* context = nullptr) noexcept {
        (void)http_.get(pattern, handler, context);
        return *this;
    }
    httpsServer& post(const char* pattern, routeHandler handler,
                      void* context = nullptr) noexcept {
        (void)http_.post(pattern, handler, context);
        return *this;
    }
    httpsServer& put(const char* pattern, routeHandler handler,
                     void* context = nullptr) noexcept {
        (void)http_.put(pattern, handler, context);
        return *this;
    }
    httpsServer& patch(const char* pattern, routeHandler handler,
                       void* context = nullptr) noexcept {
        (void)http_.patch(pattern, handler, context);
        return *this;
    }
    httpsServer& del(const char* pattern, routeHandler handler,
                     void* context = nullptr) noexcept {
        (void)http_.del(pattern, handler, context);
        return *this;
    }
    httpsServer& delete_(const char* pattern, routeHandler handler,
                         void* context = nullptr) noexcept {
        (void)http_.delete_(pattern, handler, context);
        return *this;
    }
    httpsServer& head(const char* pattern, routeHandler handler,
                      void* context = nullptr) noexcept {
        (void)http_.head(pattern, handler, context);
        return *this;
    }
    httpsServer& options(const char* pattern, routeHandler handler,
                         void* context = nullptr) noexcept {
        (void)http_.options(pattern, handler, context);
        return *this;
    }
    httpRouteBuilder route(const char* pattern) noexcept {
        return http_.route(pattern);
    }
    httpGroup group(const char* prefix) noexcept { return http_.group(prefix); }
    httpsServer& use(middlewareFn function, void* context = nullptr) noexcept {
        (void)http_.use(function, context);
        return *this;
    }
    httpsServer& use(const middleware& item) noexcept {
        (void)http_.use(item);
        return *this;
    }
    httpsServer& notFound(routeHandler handler,
                          void* context = nullptr) noexcept {
        (void)http_.notFound(handler, context);
        return *this;
    }
    httpsServer& methodNotAllowed(routeHandler handler,
                                  void* context = nullptr) noexcept {
        (void)http_.methodNotAllowed(handler, context);
        return *this;
    }
    httpsServer& errorHandler(routeHandler handler,
                              void* context = nullptr) noexcept {
        (void)http_.errorHandler(handler, context);
        return *this;
    }
    httpsServer& staticDir(const char* prefix, const char* rootDir,
                           const httpStaticOptions& options =
                               httpStaticOptions()) noexcept {
        (void)http_.staticDir(prefix, rootDir, options);
        return *this;
    }

    bool start() noexcept {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
        if (running_.load(ftl::memoryOrder::acquire) != 0 ||
            http_.isRunning()) {
            lastError_ = ftl::net::ReactorError::Busy;
            return false;
        }
        tls::tlsServerContext* context = activeContext();
        if (context == nullptr || !context->isValid()) {
            lastError_ = ftl::net::ReactorError::InvalidArgument;
            return false;
        }
        if (context->alpn().size() == 0) {
            (void)context->addAlpn("h2");
            (void)context->addAlpn("http/1.1");
        }
        (void)http_.tls(*context);
        const bool ok = http_.start();
        lastError_ = http_.lastError();
        if (ok) {
            running_.store(1, ftl::memoryOrder::release);
        }
        return ok;
    }

    void stop() noexcept {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
        running_.store(0, ftl::memoryOrder::release);
        http_.stop();
    }
    [[nodiscard]] bool running() const noexcept { return http_.isRunning(); }
    [[nodiscard]] bool isRunning() const noexcept { return http_.isRunning(); }
    [[nodiscard]] u16 port() const noexcept { return http_.port(); }
    [[nodiscard]] u32 workerCount() const noexcept {
        return http_.workerCount();
    }
    [[nodiscard]] httpStats stats() const noexcept { return http_.stats(); }
    [[nodiscard]] ftl::net::ReactorError lastError() const noexcept {
        return lastError_;
    }
    [[nodiscard]] void* context() const noexcept { return http_.context(); }
    [[nodiscard]] httpServer& http() noexcept { return http_; }
    [[nodiscard]] const httpServer& http() const noexcept { return http_; }
    [[nodiscard]] const tls::tlsServerContext& tlsContext() const noexcept {
        return tlsContext_;
    }

private:
    template <typename Fn>
    bool mutateTlsConfiguration(Fn&& fn) noexcept {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(lifecycleMutex_);
        if (running_.load(ftl::memoryOrder::acquire) != 0 ||
            http_.isRunning()) {
            return false;
        }
        fn();
        return true;
    }

    tls::tlsServerContext& targetTls() noexcept {
        return externalTlsContext_ != nullptr ? *externalTlsContext_
                                              : tlsContext_;
    }

    tls::tlsServerContext* activeContext() noexcept {
        return externalTlsContext_ != nullptr ? externalTlsContext_
                                              : &tlsContext_;
    }

    tls::tlsServerContext tlsContext_;
    tls::tlsServerContext* externalTlsContext_ = nullptr;
    httpServer http_;
    ftl::net::ReactorError lastError_ = ftl::net::ReactorError::None;
    ftl::mt::mutex lifecycleMutex_;
    ftl::atomic<u32> running_{0};
};

using httpsClient = httpClient;

} // namespace ftl::protocol
