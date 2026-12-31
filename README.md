# FreellFTL — Free Low-Level Freestanding Template Library (v0.6.3-beta)

[![CI](https://github.com/KAban24/FreellFTL/actions/workflows/ci.yml/badge.svg)](https://github.com/KAban24/FreellFTL/actions/workflows/ci.yml)
[![Docs — GitHub Pages](https://img.shields.io/badge/docs-GitHub%20Pages-9ccc65?style=flat-square)](https://kaban24.github.io/FreellFTL/)
[![License — Apache 2.0](https://img.shields.io/badge/license-Apache--2.0-blue?style=flat-square)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square)](#)
[![Beta](https://img.shields.io/badge/status-beta%20v0.6.3--beta-orange?style=flat-square)](#status-and-limitations)

**Documentation: [kaban24.github.io/FreellFTL](https://kaban24.github.io/FreellFTL/)** — 100-page bilingual EN/RU manual (API, benchmarks, 3D lab, roadmap, community, Telegram DM [@kaban2402](https://t.me/kaban2402)).

**C++20 low-level runtime, safety framework, highload networking and engine tooling — without STL, CRT, exceptions, RTTI or virtual dispatch in library and application code.**

`C++20` · `-fno-exceptions -fno-rtti` · header-first · `Apache-2.0` · **v0.6.3-beta** · Linux x86-64 usermode verified · Windows x86-64 (MinGW-w64) compile-verified + Wine 11.23 compatibility probe (not native Windows)

FTL is a self-contained C++20 library for systems, network services, real-time/embedded and engine-adjacent code. It has **two release paths**:

- **Core release (`ftl.hpp` + `ftl_core`) — maximum speed, zero SF.** Pure `ftl::` core containers (`ftl::vector`, `ftl::string`, `ftl::deque`, `ftl::list`, `ftl::hashMap`, ...), core highload network (`ftl::net::Server<Handler>` with fluent `server.set` and `PacketBuilder`), crypto (`ftl::crypto`), OOP random (`ftl::random<T>`, low-level `ftl::rng`), convert, hybrid sleep, math, algorithms, core concurrency (`ftl::mt::pool`, `slice`, `ThreadPool`, `Counter`, `Flag`, `Channel`, `mt::vector`), OS/native APIs. No `SF_SAFETY_LEVEL`, no contracts, no diagnostics code, no logs, no per-operation checks. Core headers compile and link without SF headers/sources; `Tests/audit_core_no_sf.sh` proves it.
- **SF release/debug layer (`ftl_sf.hpp` + `ftl`) — optional stability/debug crutch.** Checked `ftl::sf::` containers, smart pointers, contracts, bilingual EN/RU diagnostics, Scheduler/parallel, SF network layer. Debug SF = fail-fast (`ftl::Trap()`); **Release SF = soft containment: bugs are logged and held, program stays alive** (bool `false`, thread-local OOB sink, ignored double-free, clamps). Use it for prototypes, debugging, staging, or a release build where stability matters more than the last percent of performance.

Naming convention for FTL releases: first word lowercase, subsequent words camelCase — `ftl::vector`, `ftl::string`, `ftl::deque`, `ftl::list`, `ftl::hashMap`, `ftl::ringBuffer`, `ftl::uniquePtr`/`sharedPtr`, plus fluent objects such as `ftl::random<T>`, `ftl::mt::pool`, `ftl::mt::slice`, `ftl::net::PacketBuilder` and `server.set`. SF checked aliases `ftl::sf::vector`, `ftl::sf::string`, `ftl::sf::hashMap` exist alongside legacy PascalCase names.

**Contents:** [Priorities](#engineering-priorities) · [Highlights](#highlights) · [Quick start](#quick-start) · [OOP fluent primitives](#oop-fluent-primitives) · [Safety model](#safety-model) · [Highload networking](#highload-networking) · [Protocol layer](#protocol-layer-integrated-in-v063-beta) · [Cryptography](#cryptography) · [Benchmarks](#benchmarks-fresh-final-run-one-noisy-host) · [Projects, STL comparison and stress test](#projects-stl-comparison-and-stress-test) · [Verification](#verification-v063-beta-final-tree-2026-12-31) · [Repository layout](#repository-layout) · [Build and test](#build-and-test) · [Status and limitations](#status-and-limitations) · [License](#license)

## Engineering priorities

1. **Correctness and verified behavior first.** Crypto changes are checked against RFC/NIST/OpenSSL vectors, scalar and accelerated paths must agree bit-for-bit, and container/parser changes keep deterministic workload checksums.
2. **Speed on hot paths with size-aware builds.** Runtime-dispatched x86 fast paths (`AVX2` up to 256 bits, `AES-NI`, `PCLMUL`, `SHA-NI`) with a correct scalar fallback: bulk memory copy/move/fill/find, trivially-copyable container copies/shifts, SSO strings, integer parse/format, sorting, and crypto primitives. Hot loops avoid allocation, per-block dispatch and redundant zeroing. `FTL_OPTIMIZE_FOR_SIZE=ON` switches to `-Os` (GCC) or `-Oz` (Clang) with LTO and keeps container/memory hot paths fast instead of outlining them.
3. **Safety is a selectable layer, not hidden core overhead.** `ftl.hpp`/`ftl_core` stay raw and fast; `ftl_sf.hpp`/`ftl` adds contracts, checked containers, Debug fail-fast and Release soft containment. Sanitizer profiles (`FTL_SAFETY_COMPILE`) and constant-time/wipe rules apply to crypto regardless of tier.
4. **Binary size and footprint.** `ftl_core`/`ftl` propagate `-ffunction-sections -fdata-sections` and `-Wl,--gc-sections`, omit unwind tables in non-sanitizer builds, avoid per-TU constructors/atexit-pinned globals and keep allocator metadata compact. The static executable carries its own runtime, so raw executable bytes are not directly comparable to a dynamically linked STL binary whose implementation lives in `libstdc++.so`; total deployed footprint (executable + runtime) is much smaller. See **Size-optimized builds** below.
5. **Zero STL/CRT and portability.** Library code uses no `std::`/C++ standard headers, no exceptions/RTTI/virtual dispatch, and no libc calls in freestanding paths; every SIMD path compiles out cleanly. Default builds compile runtime-dispatched AVX2 (256-bit max; AVX-512 is never emitted automatically/implicitly) with CPUID checks and scalar/SSE2 fallbacks, so one binary runs on older and newer x86-64 CPUs of the same OS. CMake `FTL_SIMD_LEVEL=SCALAR|SSE2|AVX2` (default `AVX2`) caps the compiled ISA; `-DFTL_SIMD_MAX_LEVEL=0|1|2` works for direct compilation and maps the legacy `SF_CRYPTO_DISABLE_SIMD`/`FTL_MEM_DISABLE_AVX2`/`FTL_MA_DISABLE_AVX2` switches. Per-function `FTL_SIMD_FUN_128/256/512/ALL/ALL_512` annotations force vectorization; `_512`/`ALL_512` are the only explicit AVX-512 opt-ins (see below). `Tools/run_simd_matrix.sh` builds/tests all levels with GCC and Clang. No global `-mavx2`/`-march=native` is passed: AVX2/SSE kernels use per-function target attributes plus runtime CPU checks, keeping one binary safe on older/newer CPUs.
6. **Measure, don't claim.** Benchmarks live in `Tests/` with identical checksums across variants; numbers are from one noisy host and are not universal guarantees.

## Highlights

- **Zero-SF core release path.** `ftl_core` target and `ftl.hpp` core umbrella; lowercase core containers in `core/` (`vector`, `string`, `deque`, `list`, `hashMap`, `optional`, `array`, `span`, `ringBuffer`), release network `ftl::net::{Reactor, HighloadServer, Server, ServerSettings, PacketBuilder, BufferPool, FrameDecoder, ...}` (`core/network.hpp`, `core/packet.hpp`, `core/reactor.hpp`), OOP concurrency/pool/slice in `core/concurrency.hpp` (`ftl::mt::pool`, `slice`, `ThreadPool`, `Counter`, `Flag`, `Channel`, locked `mt::vector`), crypto facade `ftl::crypto::*` (`core/crypto.hpp`), SF-free `random.hpp` (`ftl::random<T>` + `ftl::rng` back-compat namespace)/`convert.hpp`/`time.hpp`/`math`. Zero forbidden SF headers in dependency graph, zero SF symbols linked.
- **Optional SF stability layer in Release too.** Debug SF stops at the fault with bilingual diagnostic + `ftl::Trap()`; Release SF soft-contains active tier failures: EN/RU log, `false`, thread-local out-of-bounds sink, ignored double-free — the process keeps running.
- **No STL / no CRT in library and application code.** Zero `std::` and zero C++ standard headers outside `Tests/` and the opt-in boundary adapter `Bridge/StlBridge.hpp`; own FTL replacements (`traits.hpp`, `utility.hpp`, `limits.hpp`, `placement.hpp`, `atomic.hpp`, `source_location.hpp`, `concepts.hpp`, `cstr.hpp`, `fmt.hpp`, `sys.hpp`). `Tests/audit_no_stl.sh` enforces it and compiles a freestanding core object with zero undefined libc symbols.
- **Three named safety tiers + automatic build-config behavior.** `SF_SAFETY_LEVEL_LIGHT`, `SF_SAFETY_LEVEL_MEDIUM` (default), `SF_SAFETY_LEVEL_HARD`. Debug builds stop at the fault with a bilingual diagnostic and `ftl::Trap()`; Release builds stay alive with soft containment (log EN/RU, `false`, thread-local out-of-bounds sink, ignored double-free).
- **Contract engine (`contract.hpp`).** `FTL_CONTRACT`, precondition/postcondition/invariant/bounds/null/overflow/alignment/range/no-overlap/finite/thread-owner/canary/liveness macros, `FTL_CHECKED_INDEX`, hooks and rate filter, bilingual format `file:line:col: error: [FTL-CONT-XX] EN: ... | RU: ... | expr: ... | FIX: ...`.
- **Highload/Reactors:** core reactor/highload HTTP keep-alive on one noisy host: separate-process BenchNetScale reaches **2.96M RPS** (epoll) / **3.23M RPS** (io_uring) at 2 workers, 4 client threads, 128 connections, pipeline 8 vs Boost.Asio 2.52M (1.17× / 1.28×), and is at noisy parity at 4/8/16 workers (up to ~21.0M RPS at 16w/8ct/512c/p32). The 1.5× over Asio target was not reached; max measured edge is ~1.28× at 2w/p8 io_uring. Historical 2026-12-30 same-process ReactorBench reached ~0.95M RPS C1K and ~0.73M RPS C10K with 8 workers. See tables and caveats.
- **Protocol layer (integrated in v0.6.3-beta, experimental).** `protocol/` stack with lowercase-first APIs: `httpServer`/`httpClient` (HTTP/1.1, static ETag/304, SSE, keep-alive/pipelining, redirect safety, DNS), `httpsServer`/TLS 1.3 (X25519/Ed25519/X.509), `http2Server`/HPACK (h2c and h2 over TLS ALPN), `http3Server`/QUIC v1/QPACK, `wsServer`/`wssServer`/`wssClient`, `redisClient` (RESP2/RESP3) and `mqttClient` (MQTT 3.1.1); legacy PascalCase aliases remain. TLS chain validation enforces BasicConstraints CA/pathLen, KeyUsage and ExtendedKeyUsage, validity/hostname/SAN; HTTP/2 static buffers are bounded; QUIC/HTTP3 has a hardened single event loop. POSIX-only tests (`FTL_BUILD_PROTOCOL_TESTS=ON` default) with curl/OpenSSL/Node interop and RFC vectors; MinGW runtime for new protocol modules unverified. Experimental/unaudited with documented limits (TLS 1.3 Ed25519/X25519 only; no RSA/ECDSA/TLS 1.2/PSK/OCSP/CRL/HRR; no HTTP/2 push/client or streaming response; no HTTP/3 client; Redis/MQTT TLS gaps; no protocol throughput claims).
- **Complete math/parallel layer.** Core OOP concurrency: `ftl::mt::pool`, `ftl::mt::slice`, `ThreadPool` + free `parallelFor`/`parallelReduce`, lock-free atomic `Counter`/`Flag`, `Channel<T>`, locked `mt::vector` with `edit`/`view` and `sort::basic`; plus SF `ParallelFor` Static/Dynamic/Guided, `ParallelReduce`, `TaskGroup`, `Pipeline<T>`, `ThreadLocal<T>`, `Scheduler`. Math: vectors/matrices/quaternions/dual quaternions, geometry, ray tests, PBR, noise, XPBD, explicit `scalar`/`avx2`/`Simd` dispatch (AVX2 max 256-bit, scalar tails).
- **Verified cryptography (experimental status).** 172,304 checks against official RFC/NIST/official vectors for SHA-2/3/SHAKE, BLAKE2/3, HMAC/HKDF/PBKDF2, Argon2, ChaCha20/Poly1305/XChaCha20, AES-CTR/GCM/SIV, ASCON, SipHash, Threefish, Base64/hex; constant-time tag/secret comparison; optimization-resistant secure wipe. See [`CRYPTO_AUDIT.md`](CRYPTO_AUDIT.md) — **not externally audited, not production TLS**.
- **Practical utilities.** `random.hpp` (`ftl::random<T>` typed fluent generator + low-level `ftl::rng::Random`, xoshiro256**, unbiased ranges, distributions, OS-seeded secrets/tokens/UUIDv4), `convert.hpp` (checked string ↔ int/float/bool/hex), `time.hpp` (`ftl::time::sleep::nano(100)`, hybrid sleep), `nt.hpp` raw native OS layer, `os/` abstraction, console, filesystem, mmap, Linux kernel module demo.

---

## Quick start

Build and run the quickstart example:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/quickstart
```

```cpp
#include "ftl.hpp"   // core release umbrella (zero SF)

int main() {
    ftl::print("FTL — Freestanding Template Library (core release)");

    ftl::vector<int> values;
    for (int i = 1; i <= 8; ++i) {
        values.push_back(i * i);
    }

    ftl::string text = ftl::conv::ToString(values[7]);
    int parsed = 0;
    const bool ok = ftl::conv::TryParse<int>(text.c_str(), &parsed);

    ftl::random<uint16_t> cords(42u);
    const uint16_t die = cords.gen(1, 6);
    const ftl::string token = ftl::rng::TokenString(16);

    ftl::time::sleep::nano(100);   // sleeps 100 ns
    ftl::print("value =", parsed, "die =", die,
               "token =", token.c_str(), "ok =", ok);
    return 0;
}
```

Direct compile of the core release path without SF sources:

```sh
g++ -std=c++20 -O2 -DNDEBUG -fno-exceptions -fno-rtti \
  -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow \
  -Wcast-align -Wdouble-promotion -Wformat=2 -Werror -I. \
  Examples/QuickStart.cpp allocator.cpp mt.cpp console.cpp filesystem.cpp \
  mmap.cpp os/error.cpp os/system.cpp os/environment.cpp os/process.cpp \
  os/dynamic_library.cpp os/pipe.cpp os/terminal.cpp os/virtual_memory.cpp \
  nt.cpp -pthread -ldl
```

CMake targets: **`ftl_core`** (release core sources only) and **`ftl`** (SF layer linked on top of `ftl_core` for compatibility/prototypes/tests). `Examples/QuickStart.cpp` links only `ftl_core`.

> Use granular headers (`core/containers.hpp`, `core/concurrency.hpp`, `core/network.hpp`, `core/packet.hpp`, `core/crypto.hpp`, `math/math.hpp`, ...) for faster builds. Include `ftl_sf.hpp` and link `ftl` only when you want the SF crutch/stability layer; `ftl.hpp` stays SF-free.

> Use granular headers (`network.hpp`, `parallel.hpp`, `math/math.hpp`, ...) for faster builds; `ftl.hpp` is the one-include convenience umbrella.

---

## OOP fluent primitives

New user-facing APIs are per-object fluent primitives with lowercase operations; the legacy PascalCase low-level APIs keep working:

- **Random:** `ftl::random<T>` for arithmetic `T` (`uint16_t`, `int`, `uint64_t`, `double`, ...): `gen()` / `gen(low, high)` (inclusive integer bounds, half-open floating), `gen(low, high, out)`, `operator()`, `chance(p)`, `real(low, high)`, `normal(mean, stddev)`, `fill`/`bytes`, `shuffle`, `pick`, `text`/`string`, CSPRNG `hex`/`token`/`tokenString`/`uuid`/`tokenBytes`; `seed(seed[, stream])`, `reseedFromOS()`, `jump()`.
- **Network:** `ftl::net::Server<Handler>` (alias of `HighloadServer`, plus `makeServer<Handler>()`) with non-copyable `server.set` settings proxy (fluent lowercase setters, applied on the next `start()`, `value()`/`apply()`/`reset()`/`valid()`), lowercase `start`/`stop`/`shutdown`/`running`/`port`/`workerCount`/`workers`/`config`/`stats`/`backendName`/`wakeWorker`/`wakeAll`, `Connection` lowercase `send`/`sendFrame`/`close`/`closeAfterWrite`/`closeNow`/`id`/`open`/`isOpen`/`workerId`, and move-only `PacketBuilder` (`type`/`flags`/`endian`/`u8`..`u64`/`i16`..`i64`/`varU64`/`text`/`bytes`/`payload`/`lengthPrefixed`/`add<T>`/`encode`/`send`/`sendRaw`/`ok`/`error`/`clear`/`reset`).
- **Concurrency:** `ftl::mt::pool` (bound callable/argument executor with `args`, `parallel`, `start`, `start(width)`, `sync`, `async`, `wait`, `stop`; RAII wait + stop), `ftl::mt::slice` (`chunks(K)` with `K=0` auto, `for_each`, `run`, `sort`, `reduce`), `ThreadPool` + free `parallelFor`/`parallelReduce`, atomic `Counter<T>`/`Flag`, bounded `Channel<T>`, locked `mt::vector<T>` with `edit`/`view` (one lock per block) and `sort::basic`, plus SF `mt::Vector`/`HashMap`/`String`/`Locked` `edit`/`view`.
- **Migration:** the low-level random namespace `ftl::random` moved to `ftl::rng` (`ftl::rng::Random`, `ThreadRandom`, `TokenString`, `SecureBytes`, `FillRandom`, ...) so the class template can take the short name `ftl::random<T>`. Low-level `ftl::rng` remains the advanced/back-compatibility layer.

```cpp
#include "ftl.hpp"

int main() {
    ftl::random<uint16_t> cords;
    uint16_t cord = cords.gen(0, 100);
    ftl::random<int> dice(42u);
    int roll = dice.gen(1, 6);

    int total = 0;
    ftl::mt::pool task([&total](int value) noexcept { total += value; }, 21);
    task.parallel(4).sync();

    ftl::vector<int> values;
    values.push_back(3);
    values.push_back(1);
    values.push_back(2);
    ftl::mt::slice(values).chunks(0).for_each([](int& v) noexcept { v *= 2; });
    ftl::mt::slice(values).sort();
    const int sum = ftl::mt::slice(values).reduce(
        0, [](int acc, int value) noexcept { return acc + value; });

    return cord <= 100u && roll >= 1 && roll <= 6 &&
                   total == 21 && sum == 12 ? 0 : 1;
}
```

Interactive examples and explanations live in the [Learn tab](site/learn.html).

### Packet-session facade, highload/HFT presets and C ABI

- **Real OOP network (`core/net_facade.hpp`):** `ftl::net::server`, `ftl::net::connect` and typed `ftl::net::packet<T>` with `send`/`wait`/`check`, background I/O workers (`set.workers`), TCP, UDP and POSIX Unix-domain IPC, frame CRC32 validation, lazy outgoing connections, per-peer queues and self-describing crypto envelopes (SHA-256/SHA-512/BLAKE3 digest verification, AES-256-GCM and ChaCha20-Poly1305 AEAD). `https`/`tls`/`http`/`quic`/`ws`/`wss` are reserved and return `status::notSupported`.
- **Worker pool (`mt_facade.hpp`):** `ftl::mt::workerPool` with fluent `set.workers/queue/autoStart/drain/flags`, real `ThreadPool` workers, `task`/`submitBatch`/`parallelFor`, status and stats.
- **Highload/HFT namespaces:** `hl.hpp` (`ftl::hl::server` / `ftl::hl::pool`) and `hf.hpp` (`ftl::hf::server` / `ftl::hf::pool`) expose bitfield option structs, worker selection and the same fluent lifecycle; `hf` presets default to one worker, bounded queue and spin polling.
- **C ABI (`C-api/`):** C11 headers (`C-api/ftlC.h`) and static `ftl_c` library covering memory, buffers/strings/containers, crypto, packet networking, worker pools/mutex/thread, filesystem, time/console and OSDev platform/backend callback tables.
- **OSDev HAL (`osdev/backend.hpp`, `host_backend.hpp`, `net.hpp`, `net_facade.hpp`):** function-pointer tables for alloc/sync/thread/time/console/network drivers, hosted Linux backend, freestanding arena backend, and a freestanding framed `netServer`/`netFacade` over driver `tx`/`rx`/`poll`/`close` callbacks with endpoint/CRC validation.

```cpp
#include "ftl.hpp"

int main() {
    ftl::net::server back;
    back.set.ip("127.0.0.1");
    back.set.port(0);
    back.set.protocol(ftl::net::protocol::tcp);
    back.set.workers(2);
    back.start();

    ftl::net::connect home;
    home.set.ip("127.0.0.1");
    home.set.port(back.boundPort());
    home.set.protocol(ftl::net::protocol::tcp);

    ftl::net::server front;
    ftl::net::packet<ftl::int16_t> temp;
    temp = static_cast<ftl::int16_t>(7);
    temp.crypto.enc(ftl::net::sha256);
    front.send(home, temp);

    ftl::net::packet<ftl::int16_t> incoming;
    ftl::net::connect from;
    back.wait(incoming, &from, 2000);
    back.send(from, incoming);
    ftl::net::packet<ftl::int16_t> answer;
    front.wait(home, answer, 2000);
    back.stop();
    front.stop();
    return answer.value == 7 ? 0 : 1;
}
```

---

## Forced SIMD vectorization macros (`vectorize.hpp`)

Per-function annotations are placed before a function definition:

```cpp
FTL_SIMD_FUN_256 void scale_avx2(float* out, const float* in, int n) noexcept {
    for (int i = 0; i < n; ++i) out[i] = in[i] * 2.0f + 1.0f;
}
FTL_SIMD_FUN_ALL       void scale_best(...) noexcept { /* runtime clones up to 256-bit */ }
FTL_SIMD_FUN_ALL_512   void scale_wide(...) noexcept { /* runtime clones up to 512-bit */ }
```

| Macro | Meaning |
|---|---|
| `FTL_SIMD_FUN_128` | Fixed SSE2 (128-bit) target + forced vectorization |
| `FTL_SIMD_FUN_256` | Fixed AVX2 (256-bit) target + forced vectorization |
| `FTL_SIMD_FUN_512` | Fixed AVX-512 (512-bit) explicit opt-in (GCC adds prefer-vector-width=512) |
| `FTL_SIMD_FUN_ALL` | Multiversioned clones `default`, `sse4.2`, `avx`, `avx2` with runtime dispatch |
| `FTL_SIMD_FUN_ALL_512` | Multiversioned clones `default`, `sse4.2`, `avx`, `avx2`, `avx512f` |

GCC applies `optimize("O3", "tree-vectorize", "tree-slp-vectorize")` on the annotated function; Clang uses the translation-unit optimization level (`-O2`/`-O3` vectorizes; add `FTL_IVDEP`/`FTL_VECTORIZE_LOOP_BEGIN` around hot loops if needed). `target_clones` runtime dispatch is used on hosted Linux x86 GCC/Clang; elsewhere `FTL_SIMD_FUN_ALL*` degrades to a plain function (ThreadSanitizer builds also use plain functions because TSan + ifunc `target_clones` segfaults; fixed-width targets still work under TSan) and single-width macros degrade to no-ops on unsupported targets. Default `FTL_SIMD_MAX_LEVEL=2` caps library auto-vectorization at 256-bit AVX2; `FTL_SIMD_FUN_512`/`FTL_SIMD_FUN_ALL_512` are explicit per-function AVX-512 opt-ins. Building with `FTL_SIMD_LEVEL=SSE2` clamps annotations to 128-bit, and `SCALAR` makes them no-ops. `Tests/SimdFunTest.cpp` verifies all macro families across the SIMD matrix.

---

## STL interoperability bridge

`Bridge/StlBridge.hpp` is an opt-in adapter for moving data between core FTL and the standard library without hand-written loops. It is deliberately outside `ftl.hpp`/`ftl_sf.hpp`: core and SF headers never include it, the no-STL audit exempts only `Bridge/*`, and it is the only public header that includes standard headers.

```cpp
#include "Bridge/StlBridge.hpp"

std::vector<int> input = {1, 2, 3};
ftl::vector<int> ftlValues = ftl::bridge::toFtl(input);
std::vector<int> back = ftl::bridge::toStl(ftlValues);
const ftl::span<const int> ftlView = ftl::bridge::viewFtl(input);
const std::span<const int> stlView = ftl::bridge::viewStl(ftlValues);

std::string text = "binary\0string";
ftl::string ftlText = ftl::bridge::toFtl(text);        // exact size, embedded NUL preserved
std::string roundTrip = ftl::bridge::toStl(ftlText);
std::string_view textView = ftl::bridge::viewStl(ftlText);

ftl::hashMap<int, int> map = ftl::bridge::toFtlMap(std::map<int, int>{{1, 10}});
auto unordered = ftl::bridge::toStlMap(map);
```

Supported copy/move conversions: `std::vector`/`std::array`/C arrays/`std::deque`/`std::list`/`std::optional`/`std::string`/`std::string_view`/`std::span`/`std::map`/`std::unordered_map` to core FTL equivalents, plus zero-copy views (`viewFtl`, `viewStl`, `mutableViewFtl`, `mutableViewStl`) and `moveToFtl`/`moveToStl` for vector/string handoff. Views do not own memory; keep the source alive while using them. `Tests/StlBridgeTest.cpp` verifies binary strings, embedded NULs, long heap strings, arrays/spans, sequence containers, options, maps and move semantics.

---

## Safety model

SF is an **optional** layer (`ftl_sf.hpp` / target `ftl`), not a requirement for the release core. When you enable SF, behavior comes from standard build configuration: **Debug SF** fails fast (diagnostic + `ftl::Trap()`); **Release SF** uses soft containment and keeps the program running. Tier is an explicit named compile-time constant:

### Tiers

| Tier | Named constant | Active checks |
|---|---|---|
| Light | `SF_SAFETY_LEVEL_LIGHT` | bounds, null, overflow, failed allocation |
| Medium (default) | `SF_SAFETY_LEVEL_MEDIUM` | Light + double-free, alignment, poisoning, invariants, numeric guards, aliasing/overlap |
| Hard | `SF_SAFETY_LEVEL_HARD` | Medium + threading/races, lock-order/concurrency checks, canaries, liveness and live-pointer registry |

`ftl::` core without `ftl::sf` simply carries no SF checks. There is no numeric `1/2/3` public interface and no `CORE`/`NONE` safety tier.

CMake sets the named definition automatically:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug     # AUTO -> SF_SAFETY_LEVEL_HARD
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # AUTO -> SF_SAFETY_LEVEL_MEDIUM
# Optional explicit override:
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DSF_SAFETY_LEVEL=HARD
```

### Failure behavior (automatic from `NDEBUG`)

| Path / build | Configuration | On an active SF contract/check failure |
|---|---|---|
| **Core release** (`ftl.hpp`, `ftl_core`) | any build | No SF checks/logs/contracts in core headers; standard C++ UB on invalid use (fast path) |
| Debug SF (`ftl_sf.hpp`, `ftl`) | `CMAKE_BUILD_TYPE=Debug` (`NDEBUG` undefined) | Bilingual EN/RU diagnostic + `ftl::Trap()` fail-fast |
| Release SF (`ftl_sf.hpp`, `ftl`) | `CMAKE_BUILD_TYPE=Release` (`NDEBUG` defined) | **Soft containment (stability):** bilingual EN/RU log (never compiled out), no crash; bool APIs return `false`; `operator[]`/empty dereference return thread-local `OutOfBoundsSink<T>()`; double-free is logged and ignored; clamps/false/ignore for numeric guards |

Containers, strings, smart pointers and the Hard allocator are integrated with these rules. Expected graceful errors (`at()` returning `nullptr`, `reserve`/`insert`/allocation overflow returning `false`) log and return safely at all tiers.

### SF layer/namespace advisor (Debug)

SF in Debug also acts as a layer guide when the wrong namespace/variant is used. Plain core/checked containers track their owning thread in Debug builds (zero field/overhead in Release); cross-thread access logs a one-time bilingual `SF-LAYER-XX` warning explaining why plain `ftl::vector`/`ftl::sf::vector` is unsafe and recommending `ftl::sf::mt::vector<T>`, `ftl::sf::Locked<T>`, or external synchronization. `ftl::sf::mt::vector`/`mt::HashMap`/`Locked` bypass the guard. Fixed-size 16-byte strings and pointer control blocks are not auto-guarded for size/atomicity reasons; use the compile-time macros/concepts below. Every module family has an advice table (`containers`, strings, pointers, parallel, network, packet codec `ftl::nw`, crypto, `ftl::os` vs `ftl::nt`, math `Simd`/`scalar`/`avx2`, allocator, filesystem, core safety):

```cpp
#include "ftl_sf.hpp"

const auto& hint = ftl::sf::advice::AdviceFor(ftl::sf::advice::Module::Containers);
ftl::sf::advice::Hint(ftl::sf::advice::Module::PacketCodec); // debug-only, once per category
ftl::sf::diag::Explain("layers");                            // prints all namespace guidance
// Compile-time guards with bilingual messages:
// SF_REQUIRE_MT_CONTAINER(T), SF_REQUIRE_CHECKED_CONTAINER(T),
// SF_REQUIRE_PACKET_CODEC(T), SF_REQUIRE_NATIVE_LAYER(T), SF_ADVISE_LAYER(...)
```

Release SF does not emit advisor hints; it keeps soft containment. Core release carries no SF advisor/guard code at all.

### Debug forensics (hidden-bug analytics) and Release containment

`ftl_sf.hpp` also includes `forensics.hpp` and `containment.hpp`:

- **Debug (`!NDEBUG`) — single-run hidden-bug analytics.** A bounded, allocation-free shadow allocation tracker covers all SF allocations/tiers, records typed bug events and correlates them with deterministic heuristic rules (`FORENSIC-HEUR-*`): bounds read/write, use-after-free, double-free, invalid free, uninitialized read, overflow, leak, data race, corruption, null access and aliasing. Default Debug remains fail-fast. `forensics::AuditScope`/`SetAuditMode(true)` turns active failures into recorded, safely contained events so one run can uncover multiple hidden bugs; `forensics::Analyze()` returns ranked findings with confidence, causal chain, root cause and recommended containment action; `FormatReport`/`EmitReport` print the bilingual EN/RU diagnosis + fixes without allocation. Example:
  ```cpp
  ftl::sf::forensics::Reset();
  ftl::sf::forensics::AuditScope audit;
  // exercise checked containers / SF allocations / worker threads
  ftl::sf::forensics::FinalizeLeaks();
  const auto report = ftl::sf::forensics::Analyze();
  ftl::sf::forensics::EmitReport(report);
  ```
- **Release (`NDEBUG`) — fast soft containment decisions.** The forensics tracker is compiled out; the success path is untouched. On a failure path the containment policy engine picks a safe action (`ReturnFalse`, `UseSink`, `Clamp`, `Rebuild`, `Quarantine`, `ClearCorrupted`, `Fallback`, `Ignore`), updates thread-safe `containment::Stats`, rate-limits repeated logs, and emits the bilingual EN/RU diagnostic (never compiled out). Bool APIs return `false`, OOB indexing returns a thread-local sink, double-free/corrupted Hard allocations are refused and ignored, and the process stays alive for stable-release operation.

### Compile-time safety profile (`FTL_SAFETY_COMPILE`)

Rust-like compile-time hardening switch: configure with `-DFTL_SAFETY_COMPILE=ON`. It forces `SF_SAFETY_LEVEL_HARD`, defines `FTL_SAFETY_COMPILE=1` for SF/core targets (config rejects non-HARD SF levels in this profile), and adds the `ftl_safety_compile` target (also part of `ALL`) that builds the project **twice** in nested build trees and runs **54 tests** in each pass (`FTL_BUILD_PROTOCOL_TESTS=OFF`; the no-CRT audit is excluded in sanitizer builds; the default Linux CTest tree has 69 tests = 55 base + 14 POSIX protocol tests):

1. **memory pass** — Debug HARD + ASan+UBSan+LSan with `-fsanitize=address,undefined -fno-sanitize-recover=all`, leak detection, abort/halt on error;
2. **threads pass** — Debug HARD + TSan with `-fsanitize=thread`, `halt_on_error=1:second_deadlock_stack=1`.

So compile-time contracts/static checks/strict `-Werror` catch what they can at compile time; the two sanitizer passes prove memory/UB cleanliness and data-race freedom at runtime; then Debug SF's contracts + layer advisor catch what remains at runtime. Core release stays zero-SF (no checks/logs/contracts).

There are no `SF_DEBUG`, `SF_FAIL_FAST`, `SF_DIAG_LANGUAGE` or `SF_FORBID_STD_CONTAINERS` configuration macros. Diagnostics are always bilingual EN/RU. Contract sinks/rate hooks:

```cpp
ftl::sf::SetContractHandler(my_sink, my_user_data);
ftl::sf::SetContractRateHook(my_rate_filter, my_user_data);
```

---

## Highload networking

Core release networking lives in `core/network.hpp`, `core/reactor.hpp` and `core/packet.hpp` (all reachable via `ftl.hpp`); the SF compatibility facade in `network.hpp` keeps the same static-dispatch design — no virtual functions, no RTTI, no exceptions, no `std::`/CRT and no heap allocation per packet/event.

```cpp
#include "ftl.hpp"

using namespace ftl::net;

struct Handler {
    usize OnData(WorkerContext&, Connection& conn, ByteSpan data) noexcept {
        conn.MarkRequestComplete();
        if (!conn.send(data)) {                 // pooled output, no extra copy
            return 0;
        }
        return data.Length;
    }
    void OnClose(WorkerContext&, Connection&, CloseReason /*reason*/) noexcept {}
};

static_assert(HighloadHandler<Handler>);

bool ServeDemo() {
    Server<Handler> server;                     // alias of HighloadServer<Handler>
    server.set.address(Address::LoopbackIpv4(0))
        .port(0)
        .workers(8)                             // 0 = hardware concurrency
        .backlog(4096)
        .maxConnections(2048)
        .buffer(4096, 8192)
        .maxInput(65536)
        .maxOutput(1u << 20)
        .keepAlive(1000)
        .headerTimeoutMs(1500)
        .bodyTimeoutMs(2000)
        .writeTimeoutMs(2000)
        .idleTimeoutMs(1500)
        .slowlorisTimeoutMs(1500)
        .frameCodec(false)                      // true for FrameView zero-copy packets
        .reusePort(true)
        .tcpNoDelay(true);
    if (!server.set.valid()) return false;
    if (server.start() != ReactorError::None) return false;  // config applies on start

    PacketBuilder packet;
    packet.type(7).flags(1).u32(42).text("hello");
    const bool running = server.running();
    const u16 boundPort = server.port();
    (void)boundPort;
    const bool ok = packet.ok() && packet.size() == 11;
    server.stop();
    return running && ok;
}
```

- **OOP server surface:** `Server<Handler>` aliases `HighloadServer<Handler, BestReactorBackend>`, and `makeServer<Handler>()` returns a default-configured instance. `server.set` is a non-copyable `ServerSettings` proxy bound to the server's `ServerConfig`: fluent lowercase setters (`address`, `port`, `workers`, `backlog`, `maxConnections`, `bufferBlockSize`, `bufferBlocks`, `buffer`, `maxInput`, `maxOutput`, `headerTimeoutMs`, `bodyTimeoutMs`, `readTimeoutMs`, `writeTimeoutMs`, `processingTimeoutMs`, `idleTimeoutMs`, `slowlorisTimeoutMs`, `keepAlive`, `reusePort`, `tcpNoDelay`, `frameCodec`, `maxFramePayload`, `context`, `listenIpv4`, `listenIpv6`) return the proxy; `value()`, `apply`, `reset`, `valid` inspect/copy/reset/validate it. Changes take effect on the next `start()`; Pascal `Start`/`Stop`/`IsRunning`/`Port`/`Config`/`Stats` remain available alongside lowercase `start`/`stop`/`shutdown`/`running`/`port`/`workerCount`/`workers`/`config`/`stats`/`backendName`/`wakeWorker`/`wakeAll`.
- **Connections and packets:** `Connection` keeps pooled zero-copy `AcquireOutput`/`CommitOutput` and adds lowercase `send`, `sendFrame`, `close`, `closeAfterWrite`, `closeNow`, `id`, `open`, `isOpen`, `workerId` (Pascal `Send`/`SendFrame`/`Close`/`MarkRequestComplete` still work). `PacketBuilder` is a move-only builder with typed writes (`type`, `flags`, `maxPayload`, `endian`, `u8`/`u16`/`u32`/`u64`, `i16`/`i32`/`i64`, `varU64`, `payload`, `bytes`, `cstr`, `text`, `add<T>`, `lengthPrefixed`), `clear`/`reset`/`reserve`, views (`data`, `size`, `empty`, `encodedSize`, `ok`, `error`), `encode` into a caller buffer, and `send`/`sendRaw` through a `Connection` frame codec.
- **Backends:** `EpollBackend` (Linux primary; packed `RawEvent`), `IoUringBackend` (Linux; `SINGLE_ISSUER`/`DEFER_TASKRUN`/deferred rearm), `KqueueBackend` (BSD/macOS guarded; filter cache/wake fixes), `PollBackend`/`SelectBackend` fallback. Core `core/reactor.hpp`/`core/network.hpp` carry the async io_uring completion path (`kAsyncIo`, `HighloadWorker::RunAsync`, generation tokens, accept slots, fallback to readiness); the root SF `reactor.hpp`/`network.hpp` mirror is readiness-only and does not contain the async completion path. `core/reactor_iocp.hpp` is a standalone experimental IOCP completion backend not integrated into `HighloadWorker`. Windows `SelectBackend` uses Winsock `select`, one worker, max 2046 connections/worker and a wake UDP pair; it is functional under MinGW/Wine. `SetExclusiveAddressUse`/`SO_EXCLUSIVEADDRUSE` policy means `reusePort` on Windows returns `NotSupported` (POSIX reuse preserved). Max connections are clamped by `CapacityValue()-1`. `DetectBestBackend()` and `BestReactorBackend` choose at compile time + runtime fallback. `Reactor<Backend>` remains available directly.
- **Core reactor hot-path work:** hot/cold `Connection` layout ≤256 B, per-event cached `FastNowNs`, one `recv` per visit, `sendmsg`/`writev` batching up to 16 iovecs, direct send when output is empty, batched atomic request counters, keep-alive/slowloris fast paths, POSIX `accept4`/nonblocking sockets and direct `::send`/`::recv`, bounded `Address::Format` `ipLength` loop. Core `ftl::string` stays 16 B with no ABI/layout change after a squeeze pass (single-`ctz` inline size decode, one 8-byte store for integers <10000, single-multiply small-word hash, `FingerprintByte` bits 13..19, inline append 9..15 restored).
- **Thread-per-core:** each worker creates its own `SO_REUSEPORT` listener, its own `Reactor`, eventfd wake path, timer heap, connection slots, buffer pool and output queue; no shared work queue or locks between cores. Per-worker/aggregate atomic stats via `Stats()`/`WorkerStatsFor()`.
- **Built-in server behavior:** keep-alive, header/body/read/write/processing/idle/slowloris deadlines (timer heap, not fixed polling), input/output limits, bounded buffer pool backpressure, `FrameDecoder` zero-copy `FrameView` payloads, pooled `Send`/`SendFrame`/`AcquireOutput`/`CommitOutput`.
- `site/server.cpp` runs on this facade (HTTP/1.1 static docs site with ETag/304, traversal protection, slowloris 1.5 s timeout, 503 drain, graceful SIGINT/SIGTERM, workers=1 or 4).

### Scalable network benchmark (BenchNetScale, 2026-12-31)

Separate server and client processes over loopback, HTTP keep-alive, byte-wise response validation and checksum, idle check, CPU accounting, 3×1500 ms trials per configuration (2 trials for 16w io_uring where noted), 0 errors, response checksum `0x7a4f9eebdb6f59ef`, idle 0%. Same noisy 24-thread AMD Ryzen 9 7845HX host; loopback and a busy client thread (client CPU ~230–560%) mean these are not hardware limits and not a production deployment claim. FTL epoll/io_uring vs pipeline-safe Boost.Asio:

| Config (workers / clients / connections / pipeline) | FTL epoll RPS | Asio RPS | FTL vs Asio | FTL io_uring RPS | io_uring vs Asio |
|---|---:|---:|---:|---:|---:|
| 2w / 4ct / 128c / p8 | 2,957,301 | 2,522,912 | **1.17×** | **3,231,995** (min 3,221,403, max 3,338,235) | **1.28×** |
| 4w / 4ct / 128c / p4 | 1,979,216 | 1,986,624 | 0.996× (Asio +0.4%, parity) | — | — |
| 8w / 8ct / 1024c / p1 | 889,420 | 878,046 | 1.013× (FTL +1.3%, parity) | — | — |
| 16w / 8ct / 512c / p32 | 21,022,656 | 20,828,757 | 1.009× (FTL +0.9%, parity) | 20,874,698 (2×1500 ms) | parity (~20.83M) |

2w/p8 detail: epoll p50/p99 305.67/669.74 µs, server/client CPU 125.2%/229.7%; io_uring p50/p99 287.87/524.03 µs, CPU 118.4%/246.8%; Asio p50/p99 386.10/654.48 µs, CPU 131.5%/221.7%. The 1.5× target over Asio was **not** reached; maximum measured edge is ~1.28× at 2w/p8 io_uring while the 2.5–3.3M RPS target was reached. Limitations: loopback same-host measurement; root SF async path is not mirrored (core-only async io_uring completion); Windows Select is single-worker and not comparable; experimental IOCP backend is unintegrated. Reproduce with `Tools/run_net_scale.sh`.

### Historical same-process ReactorBench (recorded 2026-12-30, full SF build)

Historical record only (not the current scalable-network result): one noisy 24-thread AMD Ryzen 9 7845HX machine, loopback, client and server in the same process, 8 client threads, 3 s per case, keep-alive small request, 1 outstanding request per connection, all backends native (`fallback=0`). Numbers are indicative for this configuration, not a hardware limit; run-to-run variation on this host is roughly ±5–10% (an earlier run on the same setup reached 1.00M RPS at C1K and 755k RPS at C10K).

| Case | Connections | Backend / workers | RPS | p50 | p99 | p999 | RSS | CPU |
|---|---:|---|---:|---:|---:|---:|---:|---:|
| C1K, 1 worker | 1024/1024 | epoll / 1 | 140,692 | 7,117 µs | 9,494 µs | 11,139 µs | 12.8 MB | 160% |
| C1K, all workers | 1024/1024 | epoll / 8 | **953,955** | 1,019 µs | 2,335 µs | 3,567 µs | 17.7 MB | 994% |
| C1K, poll fallback | 1024/1024 | poll / 1 | 150,131 | 3,337 µs | 4,657 µs | 5,162 µs | 18.0 MB | 165% |
| C10K, 1 worker | 10000/10000 | epoll / 1 | 115,964 | 84,960 µs | 101,248 µs | 109,536 µs | 26.2 MB | 153% |
| C10K, all workers | 10000/10000 | epoll / 8 | **734,521** | 13,519 µs | 17,378 µs | 19,720 µs | 38.0 MB | 947% |
| C10K, all workers | 10000/10000 | io_uring / 8 | 726,902 | 13,650 µs | 17,139 µs | 19,184 µs | 45.0 MB | 939% |
| C10K, all workers (best) | 10000/10000 | io_uring / 8 | 722,668 | 13,739 µs | 17,265 µs | 20,500 µs | 44.9 MB | 936% |

C1K all-workers may include a loopback/client-side contribution; `poll`/`select` fallbacks are capacity-limited (`PollBackend<1024>`, `FD_SETSIZE`). See `Tests/HighloadTest.cpp`, `Tests/ReactorBench.cpp` and `Tests/Bench/BenchNetScale.cpp`.

---

## Protocol layer (integrated in v0.6.3-beta)

`protocol/` is the integrated experimental protocol stack of **v0.6.3-beta** in `ftl::protocol` (HTTP types in `ftl::http`, HTTP/3 in `ftl::protocol::http3`, TLS/QUIC/QPACK/X.509 helpers in nested namespaces). It is verified by POSIX-only tests (`if(UNIX)`, CMake option `FTL_BUILD_PROTOCOL_TESTS=ON` by default) on Linux x86-64. Protocol TLS and services remain experimental and are not externally audited; the recorded performance benchmark tables in this file are historical v0.6.2 measurements and no protocol throughput claims are made. New protocol entities use lowercase-first camelCase naming; legacy PascalCase names remain aliases. Lowercase aliases also cover core concurrency and crypto: `ftl::mt::mutex`, `ftl::mt::lockGuard`, `ftl::mt::thread`, `ftl::atomic<T>`, `ftl::memoryOrder::relaxed`, `ftl::crypto::sha256`, `ftl::crypto::aes128Gcm`, and similar names.

| Area | Headers | API and behavior | Current limits |
|---|---|---|---|
| HTTP/1.1 server | `protocol/http.hpp`, `http_types.hpp`, `http_message.hpp`, `http_router.hpp`, `http_parse.hpp`, `http_server.hpp`, `http_fs.hpp` | `httpServer` over core `HighloadServer`; `get/post/put/patch/del/delete_/head/options`, `route/group`, `{param}` and `*wildcard`, `use(middleware)`, `notFound/methodNotAllowed/errorHandler`, `staticDir` (POSIX `openat`/`O_NOFOLLOW` + `openBeneath` symlink containment, MIME, metadata ETag + bounded LRU cache, 304, HEAD, `maxStaticFileBytes=4 MiB` with 413 above); request `method/path/target/param/query/header/cookie/body/text/contentLength/keepAlive/remoteAddress/version`; response `status/header/json/text/html/bytes/redirect/noContent/file/fileAt/sseOpen/sseEvent/sseRetry`; keep-alive/pipelining, Expect 100-continue, HTTP/1.0, 431/413 limits, stats; `router()`/`tlsContext()` are const-only and `httpsServer::set.*` mutates under the lifecycle lock; configuration/routes freeze while running | Chunked request bodies return 501; `Range`/`Last-Modified` not implemented; SSE is finite and handler-scoped (no push after handler returns); ETag is metadata-based; POSIX static containment with Windows fallback |
| HTTP client + DNS | `protocol/http_client.hpp`, `protocol/dns.hpp` | Synchronous `httpClient`/`httpsClient`: GET/POST/PUT/PATCH/DELETE/HEAD, URL parser, Content-Length/chunked responses, 1xx skip, keep-alive reuse, redirects 301/302/303/307/308 with same-origin checks and sensitive-header stripping, HTTPS-to-HTTP downgrade rejection (`insecureRedirect`), retry only for safe idempotent requests when zero bytes were sent, header/user-agent validation, timeouts/limits; HTTPS through `tlsClientStream` (CA/insecure/verifyPeer/verifyHost/tlsContext); `dnsResolver`/`dns` resolves A/AAAA/CNAME with compression-pointer safety, UDP + TCP fallback, retries, `/etc/resolv.conf` parsing (FTL fs), literal fast path, `resolve`/`resolveAll`, `set.server/timeout/retries/tcpFallback` | HTTPS without CA or insecure mode returns `notSupported`; no HTTP/2 client; TLS limited to Ed25519/X25519/TLS 1.3; DNS resolver instance is not thread-safe (one per thread) and has no EDNS |
| TLS 1.3, HTTPS, X.509 | `protocol/tls.hpp`, `protocol/https.hpp`, `protocol/wss.hpp`, `protocol/x25519.hpp`, `protocol/ed25519.hpp`, `protocol/x509.hpp` | TLS 1.3 server and client (`tlsServerContext`/`tlsClientContext`, `tlsServerSession`/`tlsClientSession`, `tlsClientStream`), X25519, Ed25519/X.509 PEM/DER/chain, HKDF-SHA256, `TLS_AES_128_GCM_SHA256` and `TLS_CHACHA20_POLY1305_SHA256`, record layer/alerts/`close_notify` (data after close rejected via `readClosed`)/CCS ignore/fragmentation/ALPN/SNI/mTLS/KeyUpdate receive; chain validation checks BasicConstraints CA/pathLen, KeyUsage keyCertSign/digitalSignature, ExtendedKeyUsage serverAuth/clientAuth/any on leaf/intermediate/trust anchor, validity/hostname/SAN; `httpsServer` with routes/middleware/static and `set.alpn("h2","http/1.1")` (defaults to `h2` + `http/1.1`), `httpsClient = httpClient`; `wssServer = wsServer`, `wssClient`; `x509` parse/verify/validity/SAN/wildcard/IP/CN and PKCS#8 keys | Only TLS 1.3 with Ed25519/X25519/SHA-256 suites; no RSA, ECDSA, TLS 1.2, PSK/resumption tickets, OCSP, CRL or HelloRetryRequest; experimental and not externally audited |
| WebSocket | `protocol/websocket.hpp`, `protocol/sha1.hpp` | `wsServer`/`wsConnection` over `HighloadServer`; strict RFC 6455 host validation/handshake (`wsComputeAccept`, `wsClientRequest` host/path/key/subprotocol); WSS enforces strict `101`/`Upgrade`/`Connection`/subprotocol and unmasked server frames; frame codec with masking, 7/16/64-bit lengths, fragmentation/continuation, ping/pong, close, UTF-8 and minimal-length validation, payload limits; `onOpen/onMessage/onClose/onPing/onPong`; lifecycle freeze and snapshots | WSS uses TLS hooks (`wss.hpp`); `send*` must be called from the worker callback/connection context; no extensions; subprotocol is a single configured name |
| HTTP/2 + HPACK | `protocol/http2.hpp`, `protocol/hpack.hpp` | HTTP/2 h2c prior-knowledge `http2Server` over `HighloadServer`, h2 over TLS ALPN via `httpsServer` (`curl --http2`), and transport-agnostic `http2Session` feed/emit; HPACK static table (61), dynamic table, RFC 7541 Huffman/integer/string codecs, pseudo-header/uppercase/connection-specific validation and RFC C.1–C.6 vectors; frames/flags, SETTINGS/PING/CONTINUATION/DATA/WINDOW_UPDATE/RST_STREAM/GOAWAY, stream states, flow control, Content-Length validation/rewrite, header validation (internal HTAB allowed; CR/LF/CTL/edge whitespace rejected), lifecycle freeze/snapshot; static h2 responses buffered under `maxH2FileBytes=4 MiB`, `maxH2TotalBufferedBytes=16 MiB`, `maxH2ConcurrentLargeResponses=4`, `maxConcurrentStreams=16`, 413/429/503, lease held until send/reset, `keepAlive`/`keepAliveMaxRequests` via GOAWAY/RST REFUSED_STREAM/close | No server push; PRIORITY parsed without a scheduler; no incremental/streaming response-body API; h2 over TLS requires `httpsServer` ALPN while `http2Server` is h2c; no HTTP/2 client; `httpServer::stop()` hard-closes active h2/TLS connections (no graceful GOAWAY/close_notify drain because core closes sockets before `OnWorkerStop`) |
| HTTP/3 + QUIC + QPACK | `protocol/quic_crypto.hpp`, `quic_tls.hpp`, `quic.hpp`, `qpack.hpp`, `http3.hpp` | QUIC v1 and HTTP/3 with TLS 1.3 in CRYPTO frames (X25519/Ed25519/X.509, ALPN `h3`), Initial/Handshake/1-RTT protection (AES-128-GCM/ChaCha20), header protection, varints/PNs, ACK/CRYPTO/STREAM/flow control/reorder/PTO/cwnd/retransmit, streams, SETTINGS/HEADERS/DATA; Initial >=1200 bytes and 3× anti-amplification; `onConnected`/STREAM callbacks only after ClientFinished/1-RTT; unique flow control; 256 streams (100 bidi + 100 uni advertised); HTTP/3 stream table 256 with unknown-uni cleanup; QPACK `decoderMaxCapacity`, base<=insertCount, post-base literals/delta base; control/QPACK stream uniqueness, SETTINGS-first validation, decoded `MAX_FIELD_SECTION_SIZE` and application error codes `0x1d` H3/QPACK; QPACK static/literal encoder and dynamic/basic decoder; `curl --http3-only` (ngtcp2/nghttp3) GET/POST/200 KB/parallel/ChaCha/QPACK | Single event loop (`workers > 1` rejected, `start()==false`); no Retry, 0-RTT, stateless reset, connection migration, key update, server push, datagrams, trailers or CONNECT; retransmission repeats the original datagram on PTO; no HTTP/3 client; same Ed25519/X25519/TLS limits |
| Redis | `protocol/redis.hpp` | RESP2/RESP3 codec (fixed `parseDouble`) and blocking TCP `redisClient`: `connect/command/get/set/del/incr/hash/list/publish/subscribe/receivePush/pipeline` (`sendCommand` + `readReply`), limits, binary-safe values, auth/select, fake-server tests | No TLS, cluster, Sentinel or RESP3 streamed types |
| MQTT | `protocol/mqtt.hpp` | MQTT 3.1.1 codec and blocking `mqttClient`: CONNECT/SUBSCRIBE/PUBLISH QoS 0/1/2, PUBACK/PUBREC/PUBREL/PUBCOMP, PING, DISCONNECT, will, auto-ACK, `poll`/`receive`, wildcards, UTF-8/topic validation, fake-broker tests | No MQTT 5, WebSocket transport or TLS; keep-alive is synchronous (`poll`/`receive` drive it) |
Lowercase API examples (headers compile in v0.6.3-beta; PEM constants are caller-supplied):

```cpp
#include "protocol/http.hpp"

using namespace ftl::protocol;
namespace http = ftl::http;

void hello(http::httpRequest&, http::httpResponse& response, void*) noexcept {
    response.status(200).header("Content-Type", "text/plain").text("hello");
}

void serveHttp() {
    httpServer server;
    server.set.bind("127.0.0.1").port(0).workers(2).maxBodyBytes(1u << 20);
    server.get("/hello", hello);
    server.get("/items/{id}", [](http::httpRequest& request,
                                 http::httpResponse& response, void*) noexcept {
        const http::stringRef id = request.param("id");
        response.text(id.data != nullptr ? id.data : "", id.length);
    });
    server.group("/api").get("/info", hello);
    server.staticDir("/static", "site");
    if (server.start()) {
        const ftl::u16 port = server.port();
        (void)port;
        server.stop();
    }
}
```

```cpp
#include "protocol/https.hpp"
#include "protocol/http2.hpp"
#include "protocol/http3.hpp"

using namespace ftl::protocol;
namespace http = ftl::http;

void serveTlsAndHttp2(const char* certPem, const char* keyPem) {
    httpsServer tls;
    tls.set.bind("127.0.0.1", 0).workers(2).maxBody(1u << 20)
        .cert(certPem).key(keyPem).alpn("h2", "http/1.1");
    tls.get("/hello", hello);

    http2Server h2c;
    h2c.set.bind("127.0.0.1", 0).workers(2);
    h2c.onRequest([](const http2Request& request, http2Response& response,
                     void*) noexcept {
        if (request.pathEquals("/hello")) {
            response.status(200);
            (void)response.header("content-type", "text/plain");
            response.body("hello");
        }
    });

    ftl::protocol::http3::http3Server h3;
    h3.set.bind("127.0.0.1").port(0).cert(certPem).key(keyPem)
        .alpn("h3").workers(1);
    h3.onRequest([](const ftl::protocol::http3::http3Request&,
                    ftl::protocol::http3::http3Response& response,
                    void*) noexcept {
        response.status(200).text("hello");
    });
    if (tls.start() && h2c.start() == ftl::net::ReactorError::None && h3.start()) {
        const ftl::u16 h3Port = h3.boundPort();
        (void)h3Port;
    }
    tls.stop();
    h2c.stop();
    h3.stop();
}
```

```cpp
#include "protocol/websocket.hpp"
#include "protocol/wss.hpp"

using namespace ftl::protocol;

void onOpen(wsConnection& connection, void*) noexcept {
    (void)connection.sendText("welcome");
}

void onMessage(wsConnection& connection, const wsMessage& message,
               void*) noexcept {
    if (message.isText()) {
        (void)connection.sendText(message.payload);
    } else if (message.isBinary()) {
        (void)connection.sendBinary(message.payload);
    }
}

void serveWebSocket(const char* certPem, const char* keyPem) {
    wsServer ws;
    ws.set.bind("127.0.0.1", 0).workers(2).path("/ws").subprotocol("chat");
    ws.onOpen(onOpen).onMessage(onMessage);
    wssServer wss;
    wss.set.bind("127.0.0.1", 0).workers(2).path("/ws")
        .certPem(certPem).keyPem(keyPem).alpn("http/1.1");
    wss.onOpen(onOpen).onMessage(onMessage);
    (void)ws.start();
    (void)wss.start();
    ws.stop();
    wss.stop();
}
```

```cpp
#include "protocol/http_client.hpp"
#include "protocol/dns.hpp"

using namespace ftl::protocol;

void fetch() {
    dnsResolver resolver;
    resolver.set.server("1.1.1.1").timeout(2000).retries(1)
        .tcpFallback(true);

    httpClient client;
    client.set.context(resolver).timeout(5000).followRedirects(true)
        .maxRedirects(4).userAgent("ftl-demo/1.0");
    const httpClientResponse response = client.get("http://127.0.0.1:8080/hello");
    if (response.ok()) {
        const ftl::string& body = response.body();
        (void)body;
    }

    httpsClient secure;
    secure.set.caPem("-----BEGIN CERTIFICATE-----\n...").verifyHost(true);
    const httpClientResponse tlsResponse = secure.get("https://localhost:8443/hello");
    (void)tlsResponse;
}
```

```cpp
#include "protocol/tls.hpp"

using namespace ftl::protocol;

void tlsSession(const char* certPem, const char* keyPem) {
    tlsServerContext context;
    context.set.certPem(certPem).privateKeyPem(keyPem).alpn("http/1.1");
    tlsServerSession session;
    session.init(context);
    ftl::vector<ftl::u8> encrypted;
    ftl::vector<ftl::u8> input;
    (void)session.feed(ftl::net::ByteSpan(input.data(), input.size()));
    const bool ok = session.write(ftl::net::ByteSpan("hello", 5), encrypted);
    (void)ok;

    tlsClientContext clientContext;
    clientContext.set.caPem(certPem).verifyHost(true);
    tlsClientStream stream;
    const bool connected = stream.connect("localhost", 8443, clientContext, 5000);
    (void)connected;
    stream.closeNow();
}
```

```cpp
#include "protocol/redis.hpp"
#include "protocol/mqtt.hpp"

using namespace ftl::protocol;

void clients() {
    redisClient redis;
    redis.set.host("127.0.0.1").port(6379).timeout(2000);
    if (redis.connect() == redisStatus::ok) {
        const redisReply reply = redis.command("SET", "key", "value");
        const redisReply value = redis.get("key");
        (void)reply;
        (void)value;
        redis.close();
    }

    mqttClient mqtt;
    mqtt.set.host("127.0.0.1").port(1883).clientId("ftl-demo")
        .timeout(2000);
    if (mqtt.connect() == mqttError::ok) {
        (void)mqtt.subscribe("sensors/+/temp", mqttQos::atLeastOnce);
        (void)mqtt.publish("sensors/room1/temp", "21.5",
                           mqttQos::atLeastOnce);
        mqttMessage message;
        if (mqtt.receive(&message, 2000) == mqttError::ok) {
            (void)message.topic;
        }
        (void)mqtt.disconnect();
    }
}
```

**Protocol verification (v0.6.3-beta):** POSIX test targets are registered under `if(UNIX)` when `FTL_BUILD_PROTOCOL_TESTS=ON` (default) and add 14 tests: `dns_test`, `http_client_test`, `http_server_test`, `websocket_test`, `tls_crypto_test`, `http2_test`, `tls_test`, `https_test`, `https2_test`, `wss_test`, `quic_test`, `http3_test`, `redis_test`, `mqtt_test` (sources `Tests/HttpServerTest.cpp`, `HttpClientTest.cpp`, `DnsTest.cpp`, `WebSocketTest.cpp`, `WssTest.cpp`, `TlsCryptoTest.cpp`, `TlsTest.cpp`, `HttpsTest.cpp`, `Https2Test.cpp`, `Http2Test.cpp`, `QuicTest.cpp`, `Http3Test.cpp`, `RedisTest.cpp`, `MqttTest.cpp`; plus `TlsTestPems.hpp`). Linux Release default CTest: **69 tests = 55 base + 14 protocol**. GCC 16.2.1 and Clang 23.1.6 Release build with 0 warnings and pass **69/69**; ASan+UBSan smoke covers the protocol tests; `audit_no_stl.sh`, `audit_core_no_sf.sh`, `audit_no_crt.sh` and freestanding syntax probes PASS. `FTL_SAFETY_COMPILE` nested memory/threads sanitizer passes run with `FTL_BUILD_PROTOCOL_TESTS=OFF` and **54 tests each** (`no_crt_audit` excluded in sanitizer builds); TSan full matrix has pre-existing core/network races documented honestly. Interop checks use `curl` HTTP/1.1, HTTP/2 h2c, HTTPS (Ed25519), HTTP/2 over TLS ALPN, `curl --http3-only` (ngtcp2/nghttp3), `openssl s_client`/`s_server`, and Node WebSocket/wss; RFC vectors include X25519/Ed25519, HPACK RFC 7541 C.1–C.6, and QUIC Initial derivation. MinGW runtime for the new protocol modules is unverified (POSIX-only tests); the base MinGW 55-test/build path is unchanged. Protocol TLS and services are experimental, not externally audited and not a production security boundary; no protocol throughput claims are made.

---

## Cryptography

`crypto/` is self-contained (no STL/CRT) and implements:

SHA-256/512, SHA-3 (224/256/384/512)+SHAKE128/256, HMAC-SHA-2/3, HKDF, PBKDF2, BLAKE2b/s, BLAKE3, Argon2i/d/id (RFC 9106), ChaCha20, Poly1305, ChaCha20-Poly1305, XChaCha20/XChaCha20-Poly1305, AES-128/256-CTR/GCM (AES-NI + PCLMUL GHASH + software fallback), AES-SIV, ASCON-128/AEAD, SipHash-2-4/1-3, Threefish-256/512, Base64/Base64URL/hex, `SecureRandom` (OS CSPRNG).

- **Runtime SIMD / ISA dispatch (`crypto/crypto_simd.hpp`):** x86-64 hosted GCC/Clang only (32-bit x86/freestanding stay scalar): SHA-NI SHA-256, AES-NI 8-block CTR + PCLMUL GHASH/GCM + AES-SIV, AVX2 ChaCha20/Poly1305/XChaCha, AVX2 BLAKE2b/BLAKE2s/BLAKE3 (8-way chunk batching), AVX2 Argon2 block fill; ASCON/Threefish/SipHash scalar unrolling. `SF_CRYPTO_DISABLE_SIMD` forces all-scalar builds and `SF_CRYPTO_FORCE_SOFTWARE_AES` forces software AES; no AVX-512/VAES/VPCLMUL is emitted.
- **Vector verification:** `Tests/CryptoVectorTest.cpp` — **172,304** checks against official RFC/NIST/OpenSSL vectors, including empty/large (up to 1 MiB)/unaligned (offsets 1..15) inputs, every tag bit flip, all digest/key sizes, Argon2 RFC vectors, wrong password/salt/secret/AD, and hardware-vs-software AAD-aliasing GCM parity.
- **Constant-time and wipe:** centralized constant-time equality in `crypto_detail.hpp` (volatile byte reads + barrier, no early exit), `CryptoSecureZero` via x86 `cld; rep stosb` (volatile inline asm, memory clobber) / volatile byte loop elsewhere; object keys/streams/tags/state wiped in destructors, `Zeroize()` and failure paths. Per-block hot-loop temporaries are compiler-managed (documented in `CRYPTO_AUDIT.md`); caller-owned buffers are never auto-wiped.
- **UB/overflow audit:** Argon2 workspace is accessed bytewise with no `u64*` aliasing; shift masks and length-overflow guards added; hardware paths share scalar vector/tamper tests; tested with ASan/UBSan, `-O3 -DNDEBUG -fstrict-aliasing`, `-flto`, forced scalar/software-AES builds, GCC and Clang.
- **Reproducibility:** `python3 Tests/crypto_reference_check.py` recomputes/validates embedded boundary tables and independent spot checks (stdlib + optional libcrypto for GCM).

**Status:** experimental / not independently audited. Do not use for production TLS, long-term secrets or side-channel-sensitive deployments without external review. See [`CRYPTO_AUDIT.md`](CRYPTO_AUDIT.md) for the full matrix and honest caveats (hardware register scrubbing not guaranteed, AES-GCM uses 128-bit AES-NI/PCLMUL rather than wider VAES/AVX-512, SHA-512 is scalar, unverified platforms).

---

## Utilities

### Randomization (`random.hpp`)

`ftl::random<T>` is the primary typed fluent generator for arithmetic `T`:

```cpp
#include "ftl.hpp"

ftl::random<uint16_t> cords;
uint16_t a = cords.gen(0, 100);
uint16_t b = cords.gen(0, 100);
ftl::random<int> dice(42u);
int d = dice.gen(1, 6);
double r = dice.real(0.0, 1.0);
bool lucky = dice.chance(0.25);
ftl::string token = dice.token(16);
```

- Constructors: default (OS-CSPRNG seeded with counter fallback), `random(seed)`, `random(seed, stream)` deterministic; `seed(seed[, stream])`, `reseedFromOS()`, `jump()`.
- Integer `gen()` / `gen(low, high)` uses inclusive bounds (`gen(low, high, out)` returns bool and `operator()` mirrors both forms); floating `gen(low, high)`/`real(low, high)` uses half-open bounds with safe fallback on `low >= high`/non-finite values. `chance(p)`, `normal(mean, stddev)`, `fill`/`bytes`, `shuffle(ptr, count)`/`shuffle(span)`, `pick(ptr, count)`/`pick(span)`, `text`/`string` (PRNG alphabet string), and OS-CSPRNG `hex(byteCount[, uppercase])`, `token(byteCount)` (hex), `tokenString(chars)` (alphanumeric), `uuid()`, `tokenBytes(out, count)`.
- Advanced/back-compat layer: namespace `ftl::rng` (`Random` xoshiro256**, `ThreadRandom`, `FillRandom`, `SecureBytes`, `Token`/`TokenString`/`Hex`/`UUIDv4`, `SecureRandomAdapter`); same engine and helpers behind `ftl::rng::Random` etc. `uint16_t`/`usize` aliases live in `types.hpp`; user code may also use `uint16_t` from `<cstdint>` if it wants standard integer types.
- **Migration:** the low-level namespace `ftl::random` moved to `ftl::rng` so the class template can use `ftl::random<T>`; update `ftl::random::Random` → `ftl::rng::Random`, `ftl::random::TokenString` → `ftl::rng::TokenString`, and similar references. No modulo bias, no heap per numeric call; xoshiro256** is non-cryptographic — use `token`/`hex`/`tokenString`/`uuid`/`tokenBytes` or `ftl::rng::SecureBytes` for secrets.

### Concurrency (`core/concurrency.hpp`)

`ftl::mt::pool` (bound callable/arguments, `.args()`, `.parallel(width)`, `.start()`, `.start(width)`, `.sync()`, `.async()`, `.wait()`, `.stop()`, RAII wait/stop), `ftl::mt::slice` (`.chunks(K)` with `K=0` auto, `.for_each`, `.run`, `.sort`, `.reduce`), `ThreadPool` + free `parallelFor`/`parallelReduce`, atomic `Counter<T>`/`Flag`, bounded `Channel<T>`, locked `mt::vector<T>` with `.edit(lambda)`/`.view(lambda)` (one lock per block), and `ftl::sort::basic` overloads for core/SF locked vectors, raw pointers and `span`.

### Conversions (`convert.hpp`)

`ftl::conv::ToString/ToChars/Append` with `IntFormat` (base 2..36, prefixes, uppercase) and `FloatFormat`; checked `TryParseBool/Signed/Unsigned/Float/Double/LongDouble`, generic `TryParse<T>/Parse<T>/FromString<T>`, `Result<T>/TryParseResult<T>`, `ToHex/FromHex/AppendHex/ToHexString`. Null/empty/overflow/unaligned-safe, no exceptions/CRT.

### Time and sleep (`time.hpp`)

```cpp
ftl::time::sleep::nano(100);      // 100 ns
ftl::time::sleep::micro(250);
ftl::time::sleep::milli(1);
ftl::time::sleep::seconds(1);
ftl::time::sleep::until(deadlineNs);
ftl::time::sleep::pure(10'000'000); // OS-only sleep, zero busy CPU
```

Adaptive hybrid sleep: short sleeps spin with `pause` using calibrated `HwClock`; longer sleeps wait with absolute `clock_nanosleep` and spin only the final margin. Measured: `nano(100ns)` median part ~221 ns fast clock / ~591 ns external raw wall; overshoot ~4 µs at 1 ms, ~15 µs at 20 ms, ~11.8 µs at 100 ms; CPU for a 50 ms sleep ~5 µs. Core `now_ns()`/`now::nano()` use the calibrated hardware counter mapped to the monotonic epoch at calibration (`Clock::MappedNowNs`, no syscall on the fast path) with the raw OS monotonic clock as fallback; `ftl::net::Crc32` uses constexpr-generated 8x256 slicing-by-8 tables (same CRC-32, seed-compatible).

---

## Benchmarks (fresh final run, one noisy host)

Host: AMD Ryzen 9 7845HX (12C/24T, 24 allowed CPUs), Linux x86-64, GCC 16.2 / Clang 23, Release build, unpinned unless noted. Indicative only; re-run on your hardware.

### Framework and memory (`FrameworkBench`)

| Case | FTL/SF | Reference | Speedup |
|---|---:|---:|---:|
| 64 B alloc+free pair | 5.63 ns | `new/delete` 10.56 ns | **1.87×** |
| `Vector` push_back 300k ints | 5.13 ns/elem | `std::vector` 5.75 ns/elem | **1.12×** |
| `HashMap` 100k insert+find | 44.76 ns/elem | `std::unordered_map` 32.58 ns/elem | 0.73× |
| `SharedPtr` copy+destroy | 4.27 ns | `std::shared_ptr` 7.15 ns | **1.67×** |
| `String` sizeof | 16 B (`mt::String` 32 B) | std 32 B | object layout |
| `String` 15-char ctor+copy+move | 6.81 ns | 24.53 ns | **3.60×** |
| `String` 255 B ctor+destroy | 46.48 ns | 19.76 ns | 0.43× |

Current `FrameworkBench` run (GCC 16.2.1 Release, single noisy host): SSO 15-char string path is now faster than libstdc++ in this harness, while 255 B single-allocation construct/destroy remains slower. Core `ftl::string` container torture below is near parity / faster depending on compiler. Allocator/vector/hashmap results remain workload-dependent; relieve cache/CPU-frequency noise by re-running locally.

### Memory, vector and string copy (`CopyBench`, final run)

| Case (size) | FTL | libc/STL | FTL speedup |
|---|---:|---:|---:|
| `mem::Copy` (16 B / 64 B / 4 KiB / 1 MiB) | 38.5 / 37.5 / 148.8 / 63.9 GB/s | `memcpy` 6.8 / 33.9 / 149.1 / 63.8 GB/s | **5.67× / 1.10× / 1.00× / 1.00×** |
| `mem::Fill` (16 B / 64 B / 4 KiB / 1 MiB) | 37.3 / 79.0 / 157.4 / 119.5 GB/s | `memset` 3.6 / 31.3 / 157.0 / 121.1 GB/s | **10.27× / 2.53× / 1.00× / 0.99×** |
| overlapping `mem::Move` (4 KiB / 64 KiB / 1 MiB) | 143.0 / 129.5 / 108.4 GB/s | `memmove` 121.8 / 109.9 / 94.8 GB/s | **1.17× / 1.18× / 1.14×** |
| `mem::Equal` (16 B / 64 B / 4 KiB / 1 MiB) | 34.0 / 33.1 / 138.5 / 60.7 GB/s | `memcmp` 7.1 / 27.3 / 142.0 / 58.6 GB/s | 4.79× / 1.21× / 0.98× / 1.04× |
| `mem::FindByte` (16 B / 64 B / 4 KiB / 64 KiB / 1 MiB) | 20.7 / 33.3 / 92.7 / 95.8 / 75.3 GB/s | `memchr` 7.1 / 27.6 / 177.7 / 148.3 / 115.3 GB/s | 2.91× / 1.20× / 0.52× / 0.65× / 0.65× |
| `vector<int>` copy ctor / copy assign (1 MiB) | 59.2 / 59.9 GB/s | `std::vector` 51.9 / 58.7 GB/s | **1.14× / 1.02×** |
| `vector<int>` insert/erase at front (64K elems ×512) | 66.8k GB/s* | `std::vector` 59.6k GB/s* | **1.12×** |
| `string` copy ctor (15 B / 4 KiB / 64 KiB) | 17.6 / 102.4 / 72.0 GB/s | `std::string` 3.6 / 99.7 / 69.7 GB/s | **4.92× / 1.03× / 1.03×** |
| `string` copy ctor (16 B / 64 B heap) | 1.27 / 5.07 GB/s | `std::string` 1.66 / 6.67 GB/s | 0.77× / 0.76× |
| `string` empty + append 13 B inline (9..15 fast path) | ~24.1 GB/s (one run) | `std::string` ~15.2 GB/s | **1.57–1.66×** |

\*`vec_shift` normalizes by the nominal bytes moved per operation; the useful number is the **1.12×** time ratio. Honest note: small heap-string copies and `FindByte` on medium/large buffers remain slower than libstdc++/glibc; raw copy/fill/move, vector bulk copies/shifts, SSO string copy and inline append are faster or at parity. The 13 B inline append row is refreshed after the 16 B `ftl::string` squeeze (no ABI/layout change: single-`ctz` inline size, <10000 one-store decimal write, single-multiply small-word hash, `FingerprintByte` bits 13..19, append 9..15 fast path restored; range 1.57–1.66× vs `std::string` across runs). Host noisy; re-run `copy_bench` locally.

### Core containers vs STL (`TortureCompare`)

GCC 16.2.1, `-O3 -DNDEBUG`, 7 trials, pinned to CPU 23, same harness/checksums before and after the v0.2.0 container pass (FTL containers in `core/` link `allocator.cpp mt.cpp`).

| Workload | Earlier FTL ns/op | Earlier STL ns/op | Current FTL ns/op | Current STL ns/op | Current FTL/STL |
|---|---:|---:|---:|---:|---:|
| `hash_collision_tombstone` | 28.924 | 18.929 | **13.005** | 18.506 | **0.70×** |
| `hash_random_churn` | 56.188 | 37.676 | **31.124** | 37.559 | **0.83×** |
| `vector_churn_48b` | 2.832 | 2.619 | **2.338** | 2.638 | **0.89×** |
| `sso_string_torture` | 171.757 | 132.203 | 131.031 | 128.375 | 1.02× |

Checksums: `0x11ac4db062cc2985`, `0xa60fa20495e644f6`, `0x2454123b14687acd`, `0x621f1929db95c2c5`.

GCC 12.2.0 container run after review fixes (`-O3 -DNDEBUG`, 5 trials, same checksums): collision **8.907** vs STL 19.666; churn **30.568** vs 39.108; vector_48b **3.109** vs 3.462; sso_string **127.375** vs 136.398. Earlier independent baselines (GCC 12, collision/churn/vector/sso) are fixed by tombstone-free backward-shift hash deletion with a 1-bit occupancy bitmap and fast multiply/xor hash mixing, 3-pointer vector layout with noinline growth helpers and split size-mode slow paths, and branchless/SWAR/SSE2 SSO string paths with AVX2 substring/byte search. GCC16 `sso_string_torture` stays within ~2% of STL; GCC12 is faster.

`vector_churn_48b` also exposed a 4K store-to-load aliasing pathology in the `-Os` path: small-segment data starts at page offset `0x40`, while the 80-byte `MtLargeHeader` placed large data at `0x50`, making `rep movsl` relocation loops ~6× slower. The header is now 128-byte aligned to avoid that page-offset collision.

### Extreme suite: 33-case historical table (`Tests/Bench/`, v0.5.2) + final 34-case core run (2026-12-31)

Final core run (`extreme_bench_core --trials 15`, 34 cases, checksums OK, threshold PASS): **33/34 wins**, geomean **1.540×**, arithmetic mean **1.668×**, min **0.984×** (`drv_bitmap_page_alloc`), max **4.330×**, min-based 0.985×. Honest parity/loss cases: `drv_bitmap_page_alloc` 0.984×, `drv_irq_safe_log` 1.001×, `torture_cache_murder` 1.002×, `torture_vector_churn_nontrivial` 1.023×, `torture_hash_random_churn` 1.061×, `hl_rate_limiter_sliding` 1.059×. Average ~1.54× overall, not 2×; near-parity controls are reported as measured.

Historical table below: Host AMD Ryzen 9 7845HX, Linux x86-64, GCC 16.2.1 / Clang 23.1.6, `-O3 -DNDEBUG`, strict warnings, 7 trials, pinned CPU 23, one noisy host. Ratio = STL median ÷ FTL median (>1 = FTL faster). Both sides get identical inputs/RNG/logical work and must produce bit-identical checksums and `ops`; FTL/STL trial order alternates each trial (ABBA).

Note: the `hft_spsc_mpsc_ring` row below predates a later split into `hft_spsc_ring` and `hft_mpsc_ring` (suite is now 34 cases); its numbers are kept as the historical 33-case record of that run.

| Case | GCC ns/op FTL / STL / × | Clang ns/op FTL / STL / × |
|---|---:|---:|
| `hft_l2_l3_orderbook` | 27.785 / 33.721 / 1.214× | 25.927 / 32.828 / 1.266× |
| `hft_itch_wire_codec` | 25.745 / 26.461 / 1.028× | 37.510 / 35.483 / 0.946× |
| `hft_spsc_mpsc_ring` | 3.462 / 3.238 / 0.935× | 5.373 / 5.290 / 0.984× |
| `hft_clock_latency` | 12.606 / 25.469 / 2.020× | 18.604 / 34.571 / 1.858× |
| `hft_cancel_storm` | 6.243 / 9.042 / 1.448× | 12.094 / 17.851 / 1.476× |
| `hl_sharded_sessions_ttl` | 12.881 / 18.295 / 1.420× | 18.235 / 25.533 / 1.400× |
| `hl_rate_limiter_sliding` | 11.706 / 19.869 / 1.697× | 29.010 / 35.823 / 1.235× |
| `hl_http_router_parser` | 388.812 / 663.073 / 1.705× | 400.508 / 699.288 / 1.746× |
| `hl_json_kv_log_ingest` | 98.784 / 115.449 / 1.169× | 127.441 / 150.780 / 1.183× |
| `hl_economy_orderbook` | 48.823 / 66.973 / 1.372× | 44.373 / 67.543 / 1.522× |
| `hl_session_storm` | 14.795 / 22.048 / 1.490× | 15.799 / 25.591 / 1.620× |
| `gfx_transform_soa_1m` | 0.463 / 1.443 / 3.118× | 0.475 / 1.173 / 2.470× |
| `gfx_vertex_skinning` | 8.266 / 9.501 / 1.149× | 8.166 / 10.772 / 1.319× |
| `gfx_bvh_frustum_cull` | 28.714 / 59.021 / 2.055× | 26.935 / 62.450 / 2.319× |
| `gfx_software_tile_raster` | 155.867 / 655.114 / 4.203× | 164.259 / 286.499 / 1.744× |
| `gfx_particle_depth_sort` | 2.670 / 6.456 / 2.418× | 2.740 / 6.377 / 2.327× |
| `gfx_ecs_archetype_churn` | 3.211 / 3.224 / 1.004× | 2.507 / 3.321 / 1.324× |
| `gui_layout_dirty_tree` | 4.622 / 6.217 / 1.345× | 5.312 / 7.063 / 1.330× |
| `gui_drawlist_batch` | 21.263 / 37.053 / 1.743× | 24.438 / 44.001 / 1.801× |
| `gui_text_glyph_cache` | 29.373 / 51.065 / 1.739× | 34.655 / 61.365 / 1.771× |
| `drv_bitmap_page_alloc` | 4.884 / 5.006 / 1.025× | 5.216 / 5.147 / 0.987× |
| `drv_dma_desc_ring` | 134.643 / 163.302 / 1.213× | 142.922 / 146.014 / 1.022× |
| `drv_irq_safe_log` | 1.453 / 1.711 / 1.178× | 1.452 / 1.451 / 0.999× |
| `drv_strict_freestanding` | 45.181 / 62.694 / 1.388× | 54.689 / 56.290 / 1.029× |
| `torture_hash_collision_tombstone` | 9.246 / 12.549 / 1.357× | 5.881 / 12.806 / 2.178× |
| `torture_hash_random_churn` | 20.707 / 24.197 / 1.169× | 19.641 / 23.806 / 1.212× |
| `torture_vector_churn_nontrivial` | 3.621 / 3.732 / 1.031× | 1.663 / 1.851 / 1.113× |
| `torture_string_sso_heap_mix` | 124.387 / 134.377 / 1.080× | 119.351 / 130.874 / 1.097× |
| `torture_sort_adversarial` | 7.037 / 21.560 / 3.064× | 6.718 / 22.548 / 3.356× |
| `torture_cache_murder` | 8.527 / 8.486 / 0.995× | 8.074 / 8.075 / 1.000× |
| `torture_mutex_atomic_contention` | 491.551 / 484.210 / 0.985× | 478.847 / 486.971 / 1.017× |
| `torture_alloc_fragmentation` | 12.247 / 16.332 / 1.334× | 13.664 / 17.520 / 1.282× |
| `torture_sf_matrix` | 11.537 / 23.196 / 2.011× | 13.880 / 23.705 / 1.708× |

- **Historical 33-case summary (2026-12-21):** GCC O3 arithmetic mean **1.579×**, geomean **1.465×**, wins 30/33, max 4.203×, min 0.935× (`hft_spsc_mpsc_ring`, atomic parity control). Clang O3 mean **1.504×**, geomean **1.426×**, wins 29/33, max 3.356× (`torture_sort_adversarial`), min 0.946×. GCC `-O3 -flto` mean **1.590×** / geomean 1.476×. Size builds: GCC `-Os -flto` mean **1.507×** / geomean 1.399×; Clang `-Oz -flto` mean **1.667×** / geomean 1.493×. The final 34-case core rerun above supersedes these for current claims.
- **SF tiers:** GCC LIGHT mean 1.557×, MEDIUM 1.547×, HARD 1.560× (wins 29/30/29); Clang HARD 1.468× (wins 29/33). HARD `torture_sf_matrix` is 0.397× GCC / 0.429× Clang: expected cost of Hard checks vs unchecked STL, while core and LIGHT/MEDIUM win that case 1.7–2.0×.
- **Honest near-parity controls:** lock-free rings, mutex contention, cache pointer chase, bitmap, IRQ log and wire codec do the same atomic/memory work on both sides and land around 0.95–1.05× depending on host noise; individual reruns of `hft_l2_l3_orderbook`/`torture_cache_murder` can swing across 1.0×. No artificial work is added to either side. The strict freestanding codec is 1.029× Clang / 1.388× GCC (compiler inlining difference, reported separately).
- **Fairness notes:** STL references are idiomatic (`std::sort`, `std::unordered_map`, plain loops). FTL's public API contributes the integral `ftl::Sort` MSD/LSD radix fast path; for HFT/Gfx hot loops the SIMD kernels (`HasAvx2()` runtime dispatch, SSE2/scalar fallback in `Tests/Bench/BenchGfx.cpp`) are benchmark-local hand-vectorized reference paths, not calls to a public FTL SIMD API. `gui_layout_dirty_tree` uses the same implicit ternary tree representation on both sides. Where parity matters both sides share the same approach: generic JSON parser, slicing-by-8 CRC32, equivalent bitmap/IRQ ordering, direct wire encode/decode, same `std::thread` harness for lock-free ring tests.

### Size-optimized builds

Built with `-Os -flto` (GCC 16.2.1) or `-Oz -flto` (Clang 23.1.6), `-fno-exceptions -fno-rtti -fno-asynchronous-unwind-tables -fno-unwind-tables -ffunction-sections -fdata-sections -Wl,--gc-sections`, STL baseline with the matching optimization and link flags. Runtime ratios (FTL ns/op / STL ns/op, lower = FTL faster; 5 trials pinned):

| Workload | GCC `-Os -flto` | Clang `-Oz -flto` |
|---|---:|---:|
| `string_sso` | **0.75×** | **0.77×** |
| `string_heap` | 1.09× | **0.92×** |
| `hash_u64` | **0.87×** | **0.82×** |
| `hash_str` | **0.92×** | **0.85×** |
| `vector_int` | **1.00×** | **0.88×** |
| `vector_48b` | **0.94×** | **0.86×** |
| `vector_sort` | **0.33×** | **0.30×** |
| `mem_copy_256` | **0.55×** | **0.65×** |

Executable sizes for the multi-workload benchmark (bytes, stripped includes no symbol table; `-Wl,-z,noseparate-code` optional to remove segment page padding):

| Compiler / flags | FTL file / stripped | STL file / stripped | Note |
|---|---:|---:|---|
| GCC `-Os -gc -nu` | 59,432 / 44,808 | 32,232 / 23,408 | without LTO |
| GCC `-Os -flto -gc -nu` | 53,416 / 40,712 | 31,416 / 23,416 | default size-mode comparison |
| Clang `-Oz -flto -gc -nu` | 51,864 / 40,816 | 33,112 / 23,488 | default size-mode comparison |
| GCC `-Os -flto -gc -nu -Wl,-z,noseparate-code` | 49,320 / 36,616 | 27,320 / 19,320 | optional link packing |

The FTL executable is still larger in raw bytes than the dynamic STL baseline because FTL statically embeds its allocator/thread runtime and container/string/hash implementation, whereas the STL binary omits `libstdc++.so` (2.88 MB) and dispatches hot out-of-line operations into it. Counting the linked runtime, FTL's standalone total footprint is far smaller (~36–41 KB vs ~2.9 MB for STL's executable + libstdc++). Size-mode wins came from one lazy AVX2 state instead of per-TU constructors, BSS-backed constant-initialized default heap without `atexit`-pinned Heap destruction/release, compact size-class tables, leaf-only forced inlining, size-mode vector slow-path splitting and header/layout fixes rather than removing correctness checks.

`FTL_OPTIMIZE_FOR_SIZE=ON` enables `-Os`/`-Oz` + LTO and appends sections/gc/unwind suppression automatically (CMake compile lines put `-Os` after `-O3`). `ftl::mt` and `ftl::mem` keep runtime-dispatched AVX2 scalar fallbacks under all size flags.

### Parallelism (`ParallelBench`, 24 workers, 10M/100M elements, final 2026-12-31 run)

| Workload | Mode | Speedup |
|---|---|---:|
| 10M light | Static / Dynamic / Guided | 1.97× / 2.32× / 2.26× |
| 10M heavy | Static / Dynamic / Guided | 8.78× / 11.91× / 11.36× |
| 100M light | Static / Dynamic / Guided | 0.92× / 0.94× / 0.91× (memory-bound, honest loss) |
| `ParallelSum` 10M / 100M | — | 1.60× / 1.03× |

Executor start+stop p50 0.072 ms / p99 0.094 ms. Small arrays 1/16/64/512/1024/2048/4095 elements run inline with loop/parallel ratios 1.50/1.50/1.50/1.20/1.11/1.07/1.04; the default `minParallelCount` is 4096 with explicit override, and 4096 elements hits the dispatch cliff (~103× versus inline, queue/wake cost). `FTL-MT-06` warning is deduplicated per call site (1 warning in the benchmark rather than spam). Previous 4-worker run (2026-12-30 historical): heavy 8.88/11.90/12.06×, light 10M 2.54/2.55/3.04×, light 100M 1.04/1.07/1.07×, reduce 2.22/1.07×, default minParallelCount 256, start+stop 0.079/0.099 ms. Light 100M and reduce saturate on memory/merge; no universal scaling claim.

### Math and algorithms

`MathBench` final GCC Release, runtime AVX2 vs scalar: Vec3 cross **2.59×**, normalize **9.12×**, transform **1.36×**, Mat4 multiply **2.02×**, Ray-AABB **5.02×**, Ray-Triangle **3.78×**, Perlin2D batch **13.04×**, Fbm2D 4-octave batch **22.20×**, PBR Cook-Torrance **2.94×**; Vec3 dot **1.00×** (GCC L2-bound; Clang earlier measured 3.58×). Perlin2D/Fbm2D 8-lane AVX2 batches are bit-exact with scalar including FMA-contraction builds (`-march=native`/`-mfma`), with scalar fallback; `DotBlocks` contract/self-check tests added. `memory.hpp` uses AVX2 256-byte backward copy for overlapping moves; `hash_map` uses full 64-bit fingerprints and a fast small-string hash; `convert.hpp` adds fast decimal paths; vector copy-assign reuses capacity; allocator/TLS has a fast path.

`AlgorithmsBench` (final run): default integral `ftl::Sort` uses a stack-LSD radix path for small integral inputs (in-place MSD/LSD radix overall) and is **1.73× / 3.89× / 3.44× faster** than `std::sort` at 1k / 10k / 100k elements (`speedup(std/ftl)`, default `Sort` only; custom comparators use introsort). AVX2 sum **8.03×** vs plain loop.

### Crypto throughput (`CryptoBench`, final run, GB/s, 64 KiB)

| Primitive | Auto (runtime SIMD/ISA) | Scalar (`SF_CRYPTO_DISABLE_SIMD`) | Speedup |
|---|---:|---:|---:|
| SHA-256 | **2.47** | 0.38 | 6.5× |
| SHA-512 | 0.68 | 0.68 | 1.0× (scalar-unrolled) |
| SHA3-256 | 0.45 | 0.44 | 1.0× (scalar-unrolled) |
| BLAKE2b-512 | **1.19** | 0.86 | 1.4× |
| BLAKE2s-256 | **0.76** | 0.53 | 1.4× |
| BLAKE3-256 | **3.47** (3.69 at 1 MiB) | 0.70 | 4.9× |
| ChaCha20 XOR | **3.50** | 0.54 | 6.5× |
| Poly1305 | **7.36** | 2.08 | 3.5× |
| ChaCha20-Poly1305 seal / open | **2.26 / 2.28** | 0.53 / 0.55 | 4.3× / 4.2× |
| XChaCha20-Poly1305 seal | **2.27** | 0.55 | 4.1× |
| AES-128-CTR / AES-256-CTR | **12.86 / 9.36** | 0.007 / 0.005 | ~1800× / ~1900× |
| AES-128-GCM seal / open | **4.16 / 6.76** (seal 4.45 at 1 MiB) | 0.006 / 0.079 | ~700× / ~86× |
| AES-256-GCM seal | **3.71** (4.06 at 1 MiB) | 0.005 | ~740× |
| ASCON-AEAD128 seal | **0.69** | 0.68 | 1.02× |
| SipHash-2-4 | **3.62** | 3.61 | 1.0× |

Reference on the same noisy host (OpenSSL 4.0.3 `speed -bytes 65536`): SHA-256 ~1.93, SHA-512 ~0.89, SHA3-256 ~0.46, BLAKE2b512 ~1.05, BLAKE2s256 ~0.67, ChaCha20-Poly1305 ~4.58, AES-128-GCM ~12.98, AES-256-GCM ~10.04, AES-128-CTR ~10.45 GB/s. FTL beats OpenSSL on SHA-256, BLAKE2/BLAKE3, AES-CTR and is honest below it on ChaCha20-Poly1305 (fusion gap; 2.26 vs 4.58), AES-GCM (128-bit AES-NI/PCLMUL vs OpenSSL wider VAES/AVX-512), SHA-512 and SHA3. Additional agent-measured speedups: Argon2 AVX2 **2.15–2.54×** (4–16 MiB cases, up to ~4.8 GB/s), Threefish-256/512 **~12.7×/~9.8×** scalar unrolling, ASCON Hash256 **1.41×**, ASCON-AEAD128 seal ~1.04× (sequential dependency limit without multi-buffer API). Crypto is experimental/unaudited; these are one-host indicative numbers, not a guarantee. 256 B frame encode+decode 1455 ns (0.35 GB/s) from the earlier `FrameworkBench` run.

### Native API layer (`NtBench`)

Raw syscalls are not automatically faster: `gettid` 211 vs glibc 227 ns; `mmap/munmap` 4K/64K/1M 4236/4256/5660 ns vs libc 4266/4148/5621 ns (noise); raw `clock_gettime` 266.75 ns vs vDSO 15.54 ns (**17.16× slower**). Raw-futex `nt::Mutex` is comparable to `ftl::mt::Mutex` (132.6/126.2 Mops/s at 2 threads; 43.6/44.3 at 8). `NativeAllocator` (~19.5 ns/small alloc) is slower than `ftl::mt::alloc` (2.6–3.0 ns) and `malloc` (4.5–11.5 ns); keep `ftl::mt::alloc` on hot allocation paths. Use `ftl::nt` for direct OS control and portability.

---

## Wine benchmark probe (compatibility only, not native Windows performance)

> **Warning:** this is a compatibility and order-of-magnitude probe, **not a
> native Windows benchmark**. Wine 11.23 (Staging) runs MinGW-w64 PE binaries on
> the Linux kernel and translates Win32/NT calls through Wine's
> ntdll/kernel32/ws2_32 layers. Scheduler, affinity, timers, heap/CRT, Winsock
> and I/O paths are Linux/Wine, not Windows. Do not cite these numbers as
> Windows performance; claims about Windows speed require a native Windows
> runner (MSVC or MinGW on real Windows). Wine cannot replace it.

Probe setup: AMD Ryzen 9 7845HX (12C/24T), Linux x86-64, MinGW-w64 GCC 16.2.1
C++ (Clang 23.1.8 for C), CMake Release, Wine 11.23 Staging, `WINEDEBUG=-all`.
Per-target timeouts were 60–300 s; `torture_compare_*` and `extreme_bench*`
used `--trials 3` (below the reportable minimum of 15), `reactor_bench` used a
500 ms measurement window. One noisy host; reruns vary (an `extreme_bench_core`
rerun moved geomean from 1.568× to 1.612×).

| Target | Wine result (exit/status, key numbers) | Note |
|---|---|---|
| `framework_bench` | exit 0; 64 B alloc 2.99 vs `new/delete` 17.10 ns; String SSO 5.47 vs 18.03 ns; SHA-256 1 MiB 2313 MB/s; net encode/decode 256 B 1548.51 ns/op | Timer, heap and CRT are Wine/MinGW; mixed CPU + runtime probe |
| `parallel_bench` | exit 0; 24 workers; heavy 10M dynamic 15.7 ms (11.46× vs single 180.1 ms); light 100M 0.91–0.94× (slower than single) | Small cases show 0/1000 ns clock quantization; not Windows scheduling/affinity |
| `math_bench` | exit 0; AVX2 backend; Vec3 normalize 1.06 vs 8.77 ns (8.30×); Ray-AABB 1.38 vs 9.59 ns (6.94×); Mat4 2.15 vs 4.18 ns | Pure CPU path; relatively portable, still MinGW codegen and Wine timing |
| `algorithms_bench` | exit 0; sort 100k 10.71 vs `std::sort` 36.42 ns/elem (3.40×); AVX2 sum 0.0268 vs 0.2133 ns/elem (7.97×) | Pure CPU path; same caveat |
| `nt_bench` | exit 0; `backend=win32-api platform=Windows`; uncontended mutex 3.44/3.55/4.08 ns (`nt`/`ftl_mt`/`std`); 64 B alloc pair 20.47/4.05/18.60 ns; raw syscall section skipped; `raw_mmap=0.00` | Win32 API path is Wine's implementation over Linux, not the Windows kernel |
| `allocator_bench` | exit 0; 64 B pair 1.05 vs `malloc` 17.51 ns (16.70×); 1024 B 1.01 vs 56.04 ns; 1 MiB 12.70 vs 11313 ns | `malloc`/CRT/Wine heap affects the baseline; not Windows heap |
| `reactor_bench 500` | compatibility probe only: `native_backend=select`; epoll/poll/io_uring cases `status=start_failed`; select backend is now functional under MinGW/Wine (single worker, max 2046 conns/worker, wake UDP pair), so probe coverage exists but throughput/cases are not comparable to native | Windows has no epoll/io_uring; Select is single-worker and not comparable; compatibility probe, not a performance result |
| `mt_bench` | after fix: with CPU pin completed `rc=0`; without pin may exceed the 120–150 s timeout | The earlier crash was a real Windows TLS/FLS use-after-free (`mt.cpp`: raw FLS pointer vs `thread_local` `ThreadCacheSlot` destructor), fixed; `mt_test` passes under Wine. Not a Windows scheduling/perf claim |
| `copy_bench` | exit 0 (older probe run recorded before the append 9..15 fix; 1 MiB memcpy 48.4 vs 45.6 GB/s, fill 88.3 vs 60.6 GB/s, FindByte 94.9 vs 3.22 GB/s; old 13 B append 0.932 vs 11.621 GB/s is superseded) | Native Linux CopyBench after the inline append 9..15 fast-path restoration: append_13B **1.57–1.66×** vs `std::string`; libc/CRT/Wine timing still not native Windows perf |
| `crypto_bench` | exit 0; 1 MiB AES-256-GCM seal/open 4.25/4.35 GB/s; AES-128-CTR 10.26 GB/s; BLAKE3 3.52 GB/s; SHA-256 2.27 GB/s | CPU/AVX2 paths work under Wine; still not a Windows claim |
| `torture_compare_core` | exit 0, 3 trials; hash collision 10.26 ns vs STL 16.71; random churn 20.51 vs 26.56; vector 1.73 vs 2.08; SSO string 72.97 vs 101.30 | Checksums match the STL-side reference |
| `torture_compare_stl` | exit 0, 3 trials; STL reference run; checksums match | Paired with `torture_compare_core` |
| `extreme_bench` | exit 0; 34 cases, 3 trials; wins 31/34, geomean 1.582×, arithmetic 1.746×, min 0.562×, max 4.066×, `checksums=OK` | `FTL_BENCH_SF=1`; 3 trials below reportable minimum 15 |
| `extreme_bench_core` | exit 0; 34 cases, 3 trials; wins 30/34, geomean 1.568×, arithmetic 1.758×, min 0.434×, max 4.130×, `checksums=OK` | Core-only link; historical 3-trial probe below reportable minimum 15; noisy rerun 1.612×; native Linux final 15-trial run is in the extreme section |
| `math_test` / `math_core_geo_test` | `rc=3`: CHECK failed `MathCoreGeoTest.cpp:1356 sinAcc.MaxAbs <= 2.0e-7` | Wine libm sin accuracy differs from native Linux; both tests pass natively on Linux; compatibility caveat, not a library regression |
| 13 key test executables (GCC and Clang) | `rc=0`: reactor 90 checks, highload 7267, core_network 5616, net_facade PASS, socket 496, filesystem 448, os_system_io 20954, c_api PASS, mt_test PASS, core_containers PASS, string PASS, allocator PASS, convert_test 646 | Wine 11.23 compatibility only, not native Windows runtime coverage |

MinGW build and direct Wine run:

```sh
cmake -S . -B build-wine \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/mingw-toolchain.cmake \
  -DCMAKE_BUILD_TYPE=Release \
  -DFTL_BUILD_TESTS=ON -DFTL_BUILD_EXAMPLES=ON -DFTL_BUILD_BENCHMARKS=ON
cmake --build build-wine --target framework_bench parallel_bench math_bench \
  algorithms_bench nt_bench allocator_bench reactor_bench mt_bench copy_bench \
  crypto_bench torture_compare_core torture_compare_stl extreme_bench \
  extreme_bench_core -j"$(nproc)"
cp /path/to/mingw/bin/libgcc_s_seh-1.dll /path/to/mingw/bin/libstdc++-6.dll \
   /path/to/mingw/bin/libwinpthread-1.dll /path/to/mingw/bin/libatomic-1.dll build-wine/
cd build-wine
WINEDEBUG=-all timeout 120s wine framework_bench.exe
```

Or run all targets with timeouts, logs and a TSV summary
(`build-wine/wine-logs/summary.tsv`):

```sh
FTL_WINE_BENCH_DIR="$PWD/build-wine" Tools/run_wine_bench.sh
# optional, if runtime DLLs are not beside the executables:
# WINEPATH='Z:\path\to\mingw\bin' FTL_WINE_BENCH_DIR="$PWD/build-wine" Tools/run_wine_bench.sh
```

Reading the probe:

- **Closest to meaningful (still caveated):** pure CPU/container/math/SIMD/crypto
  paths (`math_bench`, `algorithms_bench`, `crypto_bench`, `copy_bench`,
  `framework_bench`, `torture_compare_*`, `extreme_bench*`) run mostly in user
  space with runtime AVX2 dispatch; checksums match. They remain MinGW GCC
  numbers under Wine's timing/scheduling, with no MSVC codegen or PGO, and are
  not native Windows measurements.
- **Least transferable:** OS/syscall/concurrency/network paths. `nt_bench`
  exercises Wine's `win32-api` layer; `reactor_bench` is a compatibility probe on
  the functional Windows `SelectBackend` (single worker, not a throughput result);
  `mt_bench` had a real Windows FLS use-after-free that is now fixed (`mt_test`
  passes; pinned `mt_bench` completed `rc=0`, unpinned can exceed 120–150 s).
  `math_test`/`math_core_geo_test` fail under Wine on `sinAcc` tolerance (Wine
  libm) while passing on native Linux. `parallel_bench` timings reflect Wine's
  threads/timers on the Linux scheduler, not Windows affinity/thread pools.
- **Wine verification:** 13/13 key test executables (GCC and Clang) exited `rc=0`:
  reactor (90 checks), highload (7267), core_network (5616), net_facade, socket
  (496), filesystem (448), os_system_io (20954), c_api, mt_test, core_containers,
  string, allocator, convert_test (646).
- **Not verified here:** native MSVC/Windows build and runtime, macOS, BSD,
  real Windows Winsock/IOCP/io_uring performance, Windows heap/CRT allocator
  behavior. Use a native Windows runner before making any Windows performance
  claim.

---

## Projects, STL comparison and stress test

### Console projects on core FTL

- **`Examples/Battleship.cpp`** — playable 10×10 console Battleship on `ftl.hpp` core only: 5/4/3/3/2 fleet, rotation, random placement, hunt-target AI, `show` / `fire x y` / `help` / `quit`, deterministic `--smoke`, headless `--bench N`. Zero `std::`/CRT headers, compiles with `-nostdinc++ -fno-exceptions -fno-rtti`, strict GCC/Clang Debug/Release, ASan/UBSan clean.
  - STL equivalent (`Tests/BattleshipStl.cpp`, same headless engine/rules/AI using `std::array/vector/mt19937_64`) comparison on one host, 5×100k games: FTL **2484 ns/game** (20.1 ns/shot) vs STL **4435 ns/game** (35.9 ns/shot) → **~1.79× faster**; STL `_GLIBCXX_ASSERTIONS` 4566 ns/game (+~3%), `-fno-exceptions/-fno-rtti` 4435 ns. Hot-loop allocations: 0 in both (fixed boards/arrays). Difference is mostly RNG (`ftl::random<T>`/`ftl::rng` xoshiro + unbiased range vs `std::mt19937_64` + `uniform_int_distribution`); game is light, absolute delta ~2 µs/game.
  - Code/build: FTL 929 lines incl. interactive/render/parser, **1 include, 0 `std::`**; STL 727 lines headless, **8 includes, 37 `std::`**. FTL single-TU compile 1.40 s vs STL 0.95 s; binary with `--gc-sections` 88.8 KB vs 30.4 KB (FTL carries its core runtime; STL links libstdc++). STL is more compact/idiomatic; FTL is freestanding, zero-runtime, faster and stricter under the same `-Werror`.
- **`Examples/Calculator.cpp`** — cold-start prototype written from `FOR_LLM.md` alone by a fresh-context agent: lexer/recursive parser/evaluator (`+ - * / %`, parentheses, unary, decimals, variables/assignment, `pi/e`, `sqrt/abs/min/max/sin/cos`), column-accurate errors, REPL/history, immediate-mode ASCII panel on TTY, `--smoke` 48 checks, `--eval`, `--bench N`. Zero `std`/CRT, strict GCC/Clang Debug/Release, ASan/UBSan clean, `--bench 500000` ~499 ns/op GCC Release. Docs feedback was folded into `FOR_LLM.md`.

### FTL core vs SF tiers vs STL vs hardened STL (stress)

Full methodology, probes, commands and safety matrix: [`STRESS_REPORT.md`](STRESS_REPORT.md). Four deterministic workloads, GCC 16.2.1 `-O3 -DNDEBUG`, taskset CPU, 7 trials; one noisy host. Rust (`rustc 1.100.1`), Abseil (flat_hash_map/InlinedVector), Boost 1.88 (unordered_flat_map/container::vector), mimalloc and Boost.Asio were first added to the comparison on 2026-12-30; the final 2026-12-31 rerun is in the external-alternatives section below and `STRESS_REPORT.md` section 11.

Median ns/op (2026-12-20 historical post-optimization pass; the final 2026-12-31 rerun and the historical 2026-12-30 matrix are in the external-alternatives section below):

| Variant | entity_sim | command_parse | vector_churn | map_churn |
|---|---:|---:|---:|---:|
| FTL core | 43.04 | 49.38 | 4.143 | 10.75 |
| FTL SF LIGHT | 43.39 | 48.37 | 4.213 | 11.43 |
| FTL SF MEDIUM | 46.92 | 49.36 | 7.771 | 20.27 |
| FTL SF HARD | 46.60 | 49.32 | 9.696 | 27.97 |
| STL release | 84.11 | 49.54 | 4.157 | 18.55 |
| STL `_GLIBCXX_ASSERTIONS` | 88.65 | 50.07 | 4.155 | 18.72 |
| STL `_GLIBCXX_DEBUG` | 543.31 | 96.79 | 7.652 | 57.15 |

- **FTL core / SF LIGHT** are close; faster than STL release on `entity_sim` (**1.95×/1.92×**) and `map_churn` (**1.73×/1.62×**), at parity on `vector_churn` (4.143/4.213 vs 4.157) and `command_parse` (49.38/48.37 vs 49.54; paired CPU-9 run core 50.68 vs STL 51.64). The previous 1.53× `command_parse` loss is gone; no universal winner — default hashers/container designs differ and ±3% is host noise.
- **SF cost is workload-dependent:** LIGHT within ~1–7% of core; MEDIUM/HARD add ~1.9–2.6× on allocation/poisoning churn (vector/map), ~8–9% on preallocated entity sim, parity on `command_parse`. SF HARD is faster than STL `_GLIBCXX_DEBUG` on 3/4 workloads (`entity_sim` 46.6 vs 543.3 ns/op = 11.66×, `command_parse` 1.96×, `map_churn` 2.04×) but **slower on `vector_churn`** (9.696 vs 7.652 ns/op = 1.27×) while covering far more bugs.
- **STL `_GLIBCXX_ASSERTIONS`** is nearly free (~0–5%) but abort-only on libstdc++ container preconditions; no raw-allocation/double-free/numeric tracking. **STL `_GLIBCXX_DEBUG`** costs 1.84–6.46× vs STL release.
- **Safety matrix (forked probes, Release):** SF LIGHT/MEDIUM/HARD soft-contain vector OOB (log `[FTL-CONT-06]` EN/RU + thread-local sink, vector intact), huge reserve/OOM (`false` + log), map OOM `operator[]` (log + sink); only **HARD** diagnoses raw double-free/invalid SF free (log + ignore, alive); SF Hard Debug traps (`SIGILL`). Core FTL and STL release have silent UB on OOB/double-free/overflow; STL `_GLIBCXX_ASSERTIONS`/debug abort (`SIGABRT`); ASan catches STL heap OOB but **FTL core ASan misses custom mmap-allocator OOB** (no malloc redzones — honest caveat). Missing `find()->` deref still segfaults everywhere non-sanitized. Soft containment is logging + safe fallback, not full memory safety; Rust std was measured on 2026-12-31 with `rustc 1.100.1` (2026-12-30 matrix historical); all four stress checksums match FTL/STL exactly.

### External STL alternatives · Abseil, Boost, Rust, mimalloc, Boost.Asio, BenchNetScale (2026-12-31 final; 2026-12-30 historical)

Final run measured 2026-12-31 on the same host (AMD Ryzen 9 7845HX, Linux x86-64): GCC 16.2.1 `-O3 -DNDEBUG`, 7 trials, `taskset -c 2`; `rustc 1.100.1`, Abseil HEAD (`absl::flat_hash_map` + `absl::InlinedVector<T, 8>` with its 8-element inline-buffer caveat), Boost 1.88 (`boost::unordered_flat_map` + `boost::container::vector<T>`, no inline buffer), `mimalloc` static, Boost.Asio 1.88. Every variant uses identical deterministic inputs and matches checksums (`entity_sim 0x5c5f339f720a7864`, `command_parse 0x8066daf0abfd7fed`, `vector_churn 0x175db760ea74ce03`, `map_churn 0xf9f46d5419f065c0`). `Tests/StressCompare.rs` reuses line/token buffers and writes integers without intermediate `String`s. Reproduce with `Tools/run_external_compare.sh` (`ABSL_PREFIX`, `BOOST_ROOT`, `MIMALLOC_ROOT`, compiler via `CXX`; builds/runs every available variant, checksums, and both Asio configurations 3 times each; full commands in `STRESS_REPORT.md` section 11).

Median ns/op, final 2026-12-31 (lower is better):

| Workload | FTL core | STL | Abseil | Boost | Rust | FTL ratio vs STL / Abseil / Boost / Rust |
|---|---:|---:|---:|---:|---:|---|
| `entity_sim` | **29.23** | 86.67 | 41.31 | 35.07 | 118.07 | 2.97× / 1.41× / 1.20× / 4.04× |
| `command_parse` | **40.05** | 52.11 | 47.10 | 41.31 | 54.27 | 1.30× / 1.18× / 1.03× / 1.36× |
| `vector_churn` | **4.06** | 4.25 | 4.59 | 4.38 | 4.14 | 1.05× / 1.13× / 1.08× / 1.02× |
| `map_churn` | **9.37** | 19.05 | 13.28 | 10.96 | 22.03 | 2.03× / 1.42× / 1.17× / 2.35× |

- **Verdict (latest):** FTL wins 4/4 vs STL, Abseil and Rust. FTL is also faster on all four vs Boost in this run, but `command_parse` (40.05 vs 41.31 ns/op, 1.03×) is **parity / slight edge within ±5% run-to-run noise** — a previous clean run had FTL 42.13 vs Boost 41.64, and earlier A/B runs were 38.86–39.68 vs 40.47–41.15. Do not claim a guaranteed win or the old 1.35× Boost lead. Geomean speedup FTL vs STL **1.69×**, Abseil **1.28×**, Boost **1.12×**, Rust **1.90×**. FTL uses `ftl::string`/`ftl::conv::ToChars`/`TryParse`; STL, Abseil and Boost use `std::string`/`std::to_chars`/`std::from_chars` on that row.
- **Rust caveat:** Rust `std::collections::HashMap` uses randomized SipHash-1-3 for DoS resistance, while FTL/Boost/Abseil use fast hashes; `Vec` is near parity (4.14 vs 4.06 ns/op). Tuned Rust with a fast hasher, `itoa`-style formatting and SSO would likely be closer; this was not measured. EASTL was not measured.
- **Historical 2026-12-30 matrix (superseded):** FTL 35.76/54.82/3.98/9.74; STL 85.70/50.03/4.36/19.06; Abseil 41.55/46.71/4.57/13.49; Boost 34.92/40.75/4.30/10.86; Rust 116.19/53.91/4.19/22.16 ns/op for entity_sim/command_parse/vector_churn/map_churn. That run had Boost faster on entity_sim and command_parse (54.82 vs 40.75, ~1.35×) and FTL geomean 1.47×/1.12×/0.97×/1.66× vs STL/Abseil/Boost/Rust; it is retained only as historical evidence.

Allocator pairs (`Tests/Bench/BenchAlloc.cpp`, 7 trials, CPU 2, identical checksums, final 2026-12-31):

| Workload | FTL `mt` | libc `malloc/free` | mimalloc | Notes |
|---|---:|---:|---:|---|
| `batch_churn` (1024 mixed blocks ×768) | **5.25** | 12.58 | 6.95 | FTL **2.4×** faster than malloc; mimalloc batch is inconsistent across runs (previous clean run 5.45 vs FTL 5.57; current run 6.95) |
| `single_churn` (allocate+free loop) | 5.87 | **5.70** | 6.52 | FTL ~3% behind malloc; prior clean run single 6.26/6.10/6.08 (mimalloc still noisy) |

Network loopback HTTP keep-alive (`Tests/Bench/BenchAsio.cpp`, 1500 ms after warmup, median of 3 repeats per configuration, 0 errors, checksum `0xd6ce69e12164b29d`, unpinned noisy host; small-request same-process loopback, **not** the main scalable-network benchmark):

| Server | 4 clients / 2 workers | 8 clients / 4 workers |
|---|---:|---:|
| FTL `ftl::net::HighloadServer` | 253,049 RPS | **406,493 RPS** |
| Boost.Asio async TCP server (epoll) | **266,620 RPS** | 379,488 RPS |
| FTL / Asio | 0.95× (Asio 1.05× faster) | 1.07× (FTL faster) |

Small-request loopback results are noisy parity: Asio leads by 1.05× at 4c/2w and FTL leads by 1.07× at 8c/4w; the separate-process scalable benchmark below is the relevant comparison. Asio fairness note as before: common blocking POSIX client, FTL production keep-alive handler, Asio epoll server with `tcp::no_delay(true)`, 5 s send/recv timeouts and `alignas(64)` stats.

Scalable separate-process HTTP keep-alive (`Tests/Bench/BenchNetScale.cpp` + `Tools/run_net_scale.sh`, 2026-12-31): see the table in the highload section above. Summary: 2w/4ct/128c/p8 epoll 2,957,301 vs Asio 2,522,912 RPS (1.17×), io_uring 3,231,995 RPS (1.28×); 4w parity (1,979,216 vs 1,986,624); 8w parity (889,420 vs 878,046); 16w/p32 parity (21,022,656 vs 20,828,757; io_uring 20,874,698). Target 1.5× over Asio not reached; max ~1.28× at 2w/p8 io_uring; 2.5–3.3M RPS target reached. Caveats: loopback, same host, busy client CPU ~230–560%, not a hardware limit; core async io_uring not mirrored in SF; Windows Select single-worker; IOCP experimental/unintegrated.
---

## Verification (v0.6.3-beta final tree, 2026-12-31)

Final checks on Linux x86-64, GCC 16.2.1 and Clang 23.1.6, C++20:

- **Final verification (v0.6.3-beta):** GCC 16.2.1 Release **69/69**, Clang 23.1.6 Release **69/69** (0 warnings; default Linux CTest = 55 base + 14 POSIX protocol tests with `FTL_BUILD_PROTOCOL_TESTS=ON`); GCC Debug **69/69**; GCC ASan+UBSan Debug **68/68** (`no_crt_audit` excluded); `audit_no_stl.sh`, `audit_core_no_sf.sh`, `audit_no_crt.sh` and freestanding probes PASS; `Tools/platform_matrix.sh` PASS (including `wasm32-unknown-emscripten` and `wasm32-wasip1`); `crypto_reference_check.py` PASS; MinGW GCC/Clang base cross-build 0 warnings. Recorded v0.6.2 baseline: GCC/Clang Release 55/55, ASan+UBSan 12/12 and TSan 12/12 smoke; Wine 11.23 compatibility: 13/13 key exe GCC and Clang `rc=0` with `math_test`/`math_core_geo_test` `rc=3` on Wine libm `sinAcc` tolerance (Linux native PASS) and `mt_bench` caveats described in the Wine section. TSan full matrix has pre-existing core/network races documented honestly. Native Windows CTest log follow-up (2026-12-31): fixed Win32 `RemoveDirectory` error mapping (`ERROR_DIR_NOT_EMPTY`) and `ProcessExists` `SYNCHRONIZE` access; Windows CTest now prepends the compiler and detected runtime DLL directories to test `PATH` for every test target (CMake >=3.22 via `ENVIRONMENT_MODIFICATION`, older CMake via `ENVIRONMENT`) so MinGW/Clang runtime DLLs resolve from non-toolchain shells; remaining silent failures in that log are consistent with missing toolchain runtime DLLs off `PATH` (missing-DLL loader exit produces empty output). Full native rerun pending; native Windows/MSVC, macOS and BSD runtime remain unverified (compile/syntax/mock only); MinGW runtime for the new protocol modules is unverified.
- **Protocol tests (v0.6.3-beta):** 14 POSIX-only protocol targets under `if(UNIX)` with `FTL_BUILD_PROTOCOL_TESTS=ON` (default): `http_server_test`, `http_client_test`, `dns_test`, `websocket_test`, `wss_test`, `tls_crypto_test`, `tls_test`, `https_test`, `https2_test`, `http2_test`, `quic_test`, `http3_test`, `redis_test`, `mqtt_test`. Interop with `curl` (HTTP/1.1, HTTP/2 h2c/ALPN, HTTPS Ed25519, HTTP/3), OpenSSL and Node; RFC vectors X25519/Ed25519/HPACK/QUIC Initial; strict GCC/Clang, ASan+UBSan smoke, freestanding syntax and audits.
- **Post-optimization notes:** 16 B `ftl::string` squeeze with no ABI/layout change; `hash_map` 64-bit fingerprint/fast small-string hash; convert decimal fast paths; memory AVX2 256 B backward copy; allocator/TLS fast path; vector copy-assign capacity reuse; algorithms stack-LSD radix for small integral `Sort`; AVX2 8-lane Perlin2D/Fbm2D batch + `DotBlocks`; parallel `minParallelCount` default 4096 with override and per-callsite `FTL-MT-06` dedup; Windows TLS/FLS UAF fixed in `mt.cpp`; platform errno tables for Linux/Android/Emscripten/WASI/Darwin/BSD/Windows; async io_uring completion path in core reactor/highload (not mirrored in SF readiness mirror); Windows `SelectBackend` functional under MinGW/Wine and experimental `core/reactor_iocp.hpp` not integrated.
- **Historical v0.5.2-beta updates:** unified usermode/driver mode (`FTL_KERNEL_MODE`, `FTL_NO_TLS`, `FTL_CORE_CUSTOM_ALLOC` in `core/concurrency.hpp` and core headers); tick-domain sniper sleep (`1 us` p50 `42 ns` vs STL `52721 ns`, `1255×`), seqlock `FastNowNs` (`6.877 ns` vs `std::steady_clock::now()` `17.140 ns`, `2.49×`), scaled `HwClock::NowNs` (`7.073 ns`, `2.42×`), single-alloc `core/hash_map.hpp`, and SSE2 SSO `find(char)` cleanup in `core/string.hpp` (`1.023 vs 2.253 ns` GCC `2.203×`, `1.298 vs 2.481 ns` Clang `1.912×`); `core/network.hpp` highload fixes (`LifecycleLock_` around `Start`/`Stop`, `AcceptLoop` batch cap 256, atomic CAS `WorkerCounters::Sub`, 0B-overhead `BufferPool::ReleaseBlock` double-free guard, invalid IP in `ServerConfig::valid()`); 3D `core/linear.hpp` `resize(d)`, `planeProxy::resize(r)`, and `rowProxy::resize(c)` (ASan+UBSan clean); expanded freestanding `osdev/` toolkit (`config.hpp`, `math.hpp`, PMM `pageFrameAllocator`, `freeListAllocator` with ptr validation & coalescing, `poolAllocator` 1-bit `inUse_` double-free guard, SMP `sync.hpp`, `monotonicClock`, ChaCha20 + Lemire `rng`, `priorityScheduler`, clamped `ramFs::read`, `osdev_flags.cmake`).
- **Fresh 3-tier benchmark (`Tests/Bench/BenchTiered.cpp`, GCC `-O3 -DNDEBUG -march=native`, 7 trials):**
  - `J_vs_J`: 3/6 wins (**1.898×** geomean — `vector_push_scan` **11.515×**, `vector_3d` **12.576×**, `hashmap_churn_200k` **1.125×**).
  - `S_vs_S`: 4/6 wins (**1.152×** geomean — `vector_push_scan` **1.016×**, `vector_2d` **1.292×**, `vector_3d` **2.352×**, `string_heap_find` **1.102×**).
  - `O_vs_O`: 5/6 wins (**1.004×** geomean — `vector_push_scan` **1.018×**, `vector_2d` **1.006×**, `vector_3d` **1.089×**, `hashmap_churn_200k` **1.505×**, `sort_u64_200k` **1.101×**; `string_heap_find` 0.553× vs glibc `memchr`).
- **Highload & OSDev verification:** `Tests/HighloadTest.cpp` (`7267 checks` in the final Wine run) and `Tests/CoreNetworkTest.cpp` (`5616 checks`) pass; `osdev/` passes GCC+Clang freestanding `-ffreestanding -fno-exceptions -fno-rtti -mno-red-zone -mno-sse -mno-sse2 -mcmodel=kernel -nostdlib -Wall -Wextra -Wpedantic -Werror`, `Tests/osdevTest.cpp`, ASan+UBSan torture suites, and Clang TSan.
- **Prior v0.5.1-beta baseline:** Live GitHub Actions CI (`675f1ff`) 6/6 green; CTest 48/48 across GCC/Clang Debug/Release.
- **v0.5.1-beta core updates:** `core/linear.hpp` (`ftl::vector<ftl::vector<T>>`, `ftl::vector<ftl::vector<ftl::vector<T>>>`, `ftl::linear<T, 2|3>` — single contiguous 1D buffer, zero-descriptor `uniform` mode, automatic `ragged` promotion, `compact()` demotion); `algorithms.hpp` 2-way Hoare + Tukey ninther partition, fused `RadixSortIntegral`, caller-scratch `RadixSortLsd`, `ftl::mem::*` dispatch, paired `MinMaxElement`, overflow-guarded `StableSort`; `memory.hpp` straight-line SSE2 `FindByte` (17..64 B) and `CopyOverlap*` AVX2 threshold; `core/vector.hpp` implicit-lifetime direct assignment fast path + `InsertNoAlias`; `core/hash_map.hpp` single-probe `FindSlotOrHole` + shift-only `LoadLimit` + word-by-word iterator scan + short-string avalanche; `core/deque.hpp`/`core/ring_buffer.hpp` trivial-destructor skip, bulk `Copy`, division-free wrap; `allocator.cpp` arch-guarded `mremap` syscall (`25` x86_64 / `216` aarch64, riscv64) + early return after `BufferOverflow` hook; paired atomic `gDebugCrossThreadHook` (core + SF); MSVC portability guards in `core/vector.hpp`, `algorithms.hpp`, and `BenchTiered.cpp` (MSVC runtime unverified locally).
- **Crypto verified (still experimental, no external audit):** `CryptoVectorTest` **172,304 checks PASS** (SIMD + forced scalar `-DSF_CRYPTO_DISABLE_SIMD` + forced software AES `-DSF_CRYPTO_FORCE_SOFTWARE_AES=1`); `CryptoTest` 13,035; `CryptoAdvancedTest` 5,032; `python3 Tests/crypto_reference_check.py` passes (incl. OpenSSL EVP AES-128-GCM). Fixed `Tests/CryptoBench.cpp` `aes128-gcm-open` tag mismatch and added `aes256-gcm-open` + `pbkdf2-hmac-sha256-1000` (measured: AES-128-CTR **13.41 GB/s**, AES-256-CTR **10.10 GB/s**, Poly1305 **7.25 GB/s**, AES-128-GCM seal/open **4.58 / 4.70 GB/s**, AES-256-GCM seal/open **4.09 / 4.20 GB/s**, BLAKE3 **3.46 GB/s**, ChaCha20 **3.41 GB/s**, SHA-256 **2.42 GB/s**, PBKDF2-1000 **111.1 ns/iter**). Added `AesGcmHashPowers` stack wipe, public `hasData_` flag in `Poly1305::Update()`, and precomputed `innerMid_`/`outerMid_` midstates in `HmacSha256`.
- **Nested `FTL_SAFETY_COMPILE=ON`:** `ftl_safety_compile` runs memory (ASan+UBSan+LSan) and threads (TSan) Debug HARD passes with **54 tests each** (`FTL_BUILD_PROTOCOL_TESTS=OFF`; `no_crt_audit` is excluded when sanitizer flags are present); the default Linux CTest tree has **69 tests** (55 base + 14 protocol tests).
- **SF tier matrix:** `sh Tools/run_sf_matrix.sh` passes GCC CORE/LIGHT/MEDIUM/HARD Debug+Release and Clang CORE/HARD Release; Debug audit mode finds the seeded matrix bugs (`seeded=7 detected=7 root=MATRIX-UAF`); Release containment `events=3` for LIGHT/MEDIUM/HARD; `ForensicsTest` passes.
- **SIMD level matrix:** `sh Tools/run_simd_matrix.sh` configures, builds and runs selected core/SF/math/crypto/`simd_fun_test` tests for GCC+Clang × `FTL_SIMD_LEVEL=SCALAR|SSE2|AVX2`; default is AVX2 256-bit runtime-dispatched with scalar fallback, AVX-512 never emitted automatically. Forced per-function macros `FTL_SIMD_FUN_128/256/512/ALL/ALL_512` (`vectorize.hpp`) are covered by `Tests/SimdFunTest.cpp`: fixed 256 emits `ymm`, fixed 512/`ALL_512` AVX-512 clone emits `zmm`, `ALL_512` AVX2 clone emits `ymm`, and `ALL`/`ALL_512` resolvers exist on Linux x86 GCC/Clang; `_512`/`ALL_512` are explicit AVX-512 opt-ins only. Default AVX2-built Clang test binaries also run under `qemu-x86_64 -cpu qemu64` and `-cpu Nehalem` (no AVX2) and pass `core_containers_test`, `crypto_vector_test` (172,304 checks), `math_test` (378,705 checks) and `core_network_test` — one binary covers older/newer CPUs.
- **Extreme suite:** historical 33-case matrix passed with identical checksums across GCC/Clang O3, GCC LTO, GCC `-Os`, Clang `-Oz` (each mean ≥1.5× threshold), SF LIGHT/MEDIUM/HARD, ASan+UBSan smoke cases, TSan smoke cases and GCC+Clang freestanding probes. Final 34-case core run (`--trials 15`): 33/34 wins, geomean 1.540×, arithmetic 1.668×, min 0.984×, max 4.330×, checksums OK, threshold PASS. Reproduce with `sh Tools/run_extreme_matrix.sh all`.
- **No-STL audit:** `sh Tests/audit_no_stl.sh` passes (zero `std::` and forbidden standard headers outside `Tests/` and opt-in `Bridge/*`; library/app code cannot include Bridge; freestanding core object with zero undefined libc symbols).
- **Core no-SF audit:** `sh Tests/audit_core_no_sf.sh` passes (GCC+Clang): `ftl.hpp` dependency graph has zero root SF headers, core probe links only `allocator.cpp mt.cpp` and has zero SF symbols. Core tests (`core_containers_test`, `core_network_test`, `core_crypto_test`, `random_test`, `convert_test`, `time_sleep_test`) link only `ftl_core`.
- **No-CRT audit:** `sh Tests/audit_no_crt.sh build/libftl_core.a build/libftl.a` (CTest `no_crt_audit`) verifies no `__cxa_*`, `__dso_handle`, `_Unwind*`, `__gxx_personality*`, static initializer sections or `std::` symbols in the static libraries, and compiles freestanding `allocator.cpp` (`-DFTL_ALLOC_FREESTANDING -ffreestanding`) with zero undefined symbols on GCC and Clang.
- **Platform cross-target probes:** `sh Tools/platform_matrix.sh` passes Linux x86-64/aarch64/armv7/riscv64, Android aarch64/armv7, `wasm32-unknown-emscripten`/`wasm32-wasip1` and Darwin x86-64/arm64 freestanding syntax checks, ARM64 kernel-header syntax (`FTL_SYS_FREESTANDING -DFTL_ALLOC_FREESTANDING -DFTL_ENTRY_KERNEL_MODULE -D__KERNEL__`), and compiles/runs a bounded freestanding clock probe with GCC and Clang. Runtime verified on Linux x86-64 only; see `STRESS_REPORT.md` section 9 for limits.
- **Crypto:** `CryptoVectorTest` 172,304 checks; `CryptoTest` 13,035; `CryptoAdvancedTest` 5,032; `python3 Tests/crypto_reference_check.py` passes; forced-software-AES and scalar fallback builds pass.
- **Examples/site smoke:** `QuickStart`, `MiniGame --smoke`, `LocalhostDemo --smoke`, `HighloadTest`, `ReactorTest`, `LayerAdviceTest` and site server routes (`/`, `/docs.html`, `/benchmarks.html`, `/lab.html`, `/api/health`, `/api/benchmarks`, `/api/roadmap`) — pass (site smoke rerun for this tree).
- **Adversarial reviews:** independent SF, benchmark, bridge/platform and crypto/container review rounds were run; findings were fixed with regressions and rechecked until clean (see `FOR_LLM.md` fairness notes and `STRESS_REPORT.md` section 10).
- **Kernel demos:** `ftl_kernel_demo.ko` (minimal FTL entry/algorithm smoke test) and `ftl_kernel_server.ko` (driver-level KV server backend on root-only `/dev/ftl_server` mode `0600`: 4 kthread workers, FTL `hashMap`/`string`/`vector`/`ringBuffer`/`deque`/`Sort`/`Atomic`, FTL `freeListAllocator` custom core allocator over a kernel `vmalloc` arena, kernel mutex bridge, `copy_from_user`/`copy_to_user`, internal container + 32-request concurrent self-test, OOM-safe bounded replies, interruptible/non-blocking I/O, zero-arena-leak shutdown) build against host kernel headers (`vermagic=7.3.4-300.fc45.x86_64`, `license=GPL`, objtool/RETHUNK/IBT/SLS flags) and pass `make -C Examples/kernel qemu-test` in QEMU with `-smp 2` (load, self-test, PING/PUT/GET/KEYS/STATS/DEL protocol, burst PUT/GET/DEL concurrency, non-blocking EAGAIN, non-root EACCES, SIGKILL-interrupted blocking read, small-read EMSGSIZE preserving response, clean unload, no warnings/oopses or arena leak) without root or sudo.
- **Valgrind:** previously run per-module on base/console/filesystem/math/algorithms/os/crypto paths with 0 errors/leaks (not part of this final run).

CI workflows: `.github/workflows/ci.yml` (GCC/Clang Debug/Release, CTest, quickstart, no-STL audit, crypto reference/fallback builds, `FTL_SAFETY_COMPILE` memory+thread passes, `Tools/run_sf_matrix.sh` tier matrix and `Tools/run_simd_matrix.sh` SCALAR/SSE2/AVX2 × GCC/Clang level matrix) and `.github/workflows/pages.yml` (deploys static `site/` to GitHub Pages when Pages is enabled for the repository).

---

## Repository layout

| Area | Namespace | Files |
|---|---|---|
| Base types/memory/support | `ftl`, `ftl::cstr`, `ftl::fmt`, `ftl::sys` | `types.hpp`, `bit.hpp`, `memory.hpp`, `traits.hpp`, `utility.hpp`, `limits.hpp`, `placement.hpp`, `atomic.hpp`, `source_location.hpp`, `concepts.hpp`, `cstr.hpp`, `fmt.hpp`, `sys.hpp` |
| Core release containers | `ftl` | `core/vector.hpp` (`ftl::vector`), `core/linear.hpp` (`ftl::linear<T, 2\|3>`, 2D/3D contiguous specializations), `core/string.hpp` (`ftl::string` 16 B SSO), `core/deque.hpp` (`deque`), `core/list.hpp` (`list`), `core/hash_map.hpp` (`hashMap`), `core/optional.hpp`, `core/array.hpp`, `core/span.hpp`, `core/ring_buffer.hpp` (`ringBuffer`), `core/ptr.hpp` (`uniquePtr`, `sharedPtr`, `weakPtr`, `make_unique`, `make_shared`), `core/containers.hpp` |
| Core release network/crypto | `ftl::net`, `ftl::crypto` | `core/reactor.hpp`, `core/network.hpp`, `core/packet.hpp` (`PacketBuilder`), `core/network_sockets_impl.hpp`, `core/crypto.hpp` |
| Core release concurrency | `ftl::mt`, `ftl::sort` | `core/concurrency.hpp` (`pool`, `slice`, `ThreadPool`, `Counter`, `Flag`, `Channel`, `mt::vector`, `parallelFor`, `parallelReduce`, `sort::basic`) |
| Core release clock/time | `ftl::time` | `core/clock.hpp`, `time.hpp` (`sleep::nano/micro/milli/seconds`, hybrid sleep), `random.hpp` (`ftl::random<T>`, `ftl::rng`), `convert.hpp`, `math/` |
| Umbrellas | `ftl` / `ftl::sf` | `ftl.hpp` (core release only), `ftl_sf.hpp` (SF stability/prototype umbrella) |
| OPTIONAL STL bridge | `ftl::bridge` | `Bridge/StlBridge.hpp` (boundary-only copy/move/view adapters; never included by core/SF) |
| SF forensics/containment | `ftl::sf::forensics`, `ftl::sf::containment` | `forensics.hpp`, `containment.hpp` (Debug hidden-bug analytics, Release soft-containment policy) |
| Allocators | `ftl`, `ftl::mt` | `allocator.hpp/.cpp` (`ftl::Heap`), `mt.hpp/.cpp` (`ftl::mt` primitives + thread-safe allocator) |
| SF safety/core (optional) | `ftl::sf` | `config.hpp`, `contract.hpp/.cpp`, `diagnostics.hpp/.cpp`, `checks.hpp`, `alloc.hpp`, `ptr.hpp`, `clock.hpp/.cpp`, `scheduler.hpp/.cpp`; lowercase aliases `ftl::sf::vector/string/deque/list/hashMap/...` |
| Containers/strings | `ftl::sf`, `ftl::sf::mt` | `containers.hpp`, `vector.hpp`, `string.hpp`, `deque.hpp`, `list.hpp`, `map.hpp`, `set.hpp`, `queue.hpp`, `stack.hpp`, `ring_buffer.hpp`, `array.hpp`, `span.hpp`, `optional.hpp`, `pair.hpp`, `locked.hpp`, `hash.hpp`, `container_base.hpp` |
| Parallel/algorithms/entry | `ftl::mt`, `ftl::algo`, `ftl` | `core/concurrency.hpp`, `parallel.hpp`, `algorithms.hpp`, `vectorize.hpp`, `entry.hpp` |
| Math | `ftl::ma`, `ftl::ma::scalar`, `ftl::ma::avx2` | `math/math.hpp`, `math/core.hpp`, `math/geo.hpp`, `math/simd.hpp`, `math/phys.hpp`, `math/render.hpp`, `math/noise.hpp`, `math/interp.hpp`, `math/rng.hpp` |
| Reactor/highload/net | `ftl::sf::net` | `reactor.hpp/.cpp`, `network.hpp/.cpp` |
| Packet codec | `ftl::nw` | `network_codec.hpp` |
| Protocol layer (v0.6.3-beta, experimental) | `ftl::protocol`, `ftl::http`, `ftl::protocol::http3`, `ftl::protocol::tls`, `ftl::protocol::quic`, `ftl::protocol::qpack`, `ftl::protocol::x509` | `protocol/http.hpp` (+ `http_types/message/router/parse/server/fs.hpp`), `http_client.hpp`, `dns.hpp`, `websocket.hpp`, `sha1.hpp`, `tls.hpp`, `https.hpp`, `wss.hpp`, `x25519.hpp`, `ed25519.hpp`, `x509.hpp`, `http2.hpp`, `hpack.hpp`, `quic_crypto.hpp`, `quic_tls.hpp`, `quic.hpp`, `qpack.hpp`, `http3.hpp`, `redis.hpp`, `mqtt.hpp` |
| Crypto | `ftl::sf` | `crypto/crypto.hpp`, `crypto/*.hpp` |
| Native/OS | `ftl::nt`, `ftl::os`, `ftl::osdev` | `nt.hpp/.cpp`, `os/os.hpp`, `os/*.hpp/.cpp`, `osdev/osdev.hpp` (**experimental** zero-syscall bare-metal kit: `bumpAllocator`, `poolAllocator`, `spinlock`/`mmio`/`portIo`, `tickTimer`, `rng`, cooperative `scheduler`, `ramFs`) |
| Utilities | `ftl::random<T>`, `ftl::rng`, `ftl::conv`, `ftl::time` | `random.hpp`, `convert.hpp`, `time.hpp` |
| Console/FS/mmap | `ftl`, `ftl::fs` | `console.hpp/.cpp`, `filesystem.hpp/.cpp`, `mmap.hpp/.cpp` |
| Site | — | `site/` (100-page bilingual EN/RU docs, benchmarks, 3D lab, roadmap, community, FTL HTTP server on core `ftl::net::HighloadServer`, zero comments, no external CDN) |
| Examples/tests/tools | — | `Examples/` (`QuickStart`, `Calculator`, `Battleship`, `MiniGame`, `LocalhostDemo`, `kernel/`), `Tests/` (69 CTest targets on default Linux Release = 55 base + 14 POSIX protocol tests `HttpServerTest.cpp`, `HttpClientTest.cpp`, `DnsTest.cpp`, `WebSocketTest.cpp`, `WssTest.cpp`, `TlsCryptoTest.cpp`, `TlsTest.cpp`, `HttpsTest.cpp`, `Https2Test.cpp`, `Http2Test.cpp`, `QuicTest.cpp`, `Http3Test.cpp`, `RedisTest.cpp`, `MqttTest.cpp`, `TlsTestPems.hpp` + `Tests/Bench/BenchTiered.cpp` 3-tier bench + `Tests/Bench/` extreme benchmarks + `Tests/Bench/BenchAlloc.cpp`/`BenchAsio.cpp`/`BenchNetScale.cpp` external comparisons + `Tools/run_external_compare.sh` + `Tools/run_net_scale.sh` + `audit_no_stl.sh` + `audit_core_no_sf.sh` + `audit_no_crt.sh` + `crypto_reference_check.py`), `Tools/` (`run_extreme_matrix.sh`, `run_sf_matrix.sh`, `run_simd_matrix.sh`, `platform_matrix.sh`, `run_external_compare.sh`, `run_net_scale.sh`, `run_wine_bench.sh`, `summarize_bench.py`), `FOR_LLM.md`, `CRYPTO_AUDIT.md`, `STRESS_REPORT.md`, `LICENSE` |

`FOR_LLM.md` is a compact token-efficient contract for AI agents working on the repository.

---

## Build and test

```sh
# Debug: Hard safety tier + fail-fast trap diagnostics
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug \
    -DFTL_BUILD_TESTS=ON -DFTL_BUILD_EXAMPLES=ON -DFTL_BUILD_BENCHMARKS=ON
cmake --build build-debug -j
ctest --test-dir build-debug --output-on-failure

# Release: Medium safety tier + soft containment
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release \
    -DFTL_BUILD_TESTS=ON -DFTL_BUILD_EXAMPLES=ON -DFTL_BUILD_BENCHMARKS=ON
cmake --build build-release -j
ctest --test-dir build-release --output-on-failure

# Explicit tier (LIGHT | MEDIUM | HARD; AUTO default is Debug=HARD, Release=MEDIUM)
cmake -S . -B build-hard -DCMAKE_BUILD_TYPE=Release -DSF_SAFETY_LEVEL=HARD

# SIMD ISA cap (default AVX2 = 256-bit runtime-dispatched; AVX-512 only via explicit FTL_SIMD_FUN_512/ALL_512 annotations)
cmake -S . -B build-sse2 -DCMAKE_BUILD_TYPE=Release -DFTL_SIMD_LEVEL=SSE2
cmake -S . -B build-scalar -DCMAKE_BUILD_TYPE=Release -DFTL_SIMD_LEVEL=SCALAR
```

Run the FTL site server:

```sh
./build-release/site_server --root site --bind 127.0.0.1 --port 8080 --workers 4
```

Examples:

```sh
./build-release/quickstart
./build-release/mini_game --smoke
./build-release/localhost_demo --smoke
```

Linux kernel module demos:

```sh
make -C /lib/modules/$(uname -r)/build M=$PWD/Examples/kernel modules
modinfo Examples/kernel/ftl_kernel_demo.ko
modinfo Examples/kernel/ftl_kernel_server.ko

# Rootless load/self-test/unload + char-device protocol check in QEMU (KVM when available)
make -C Examples/kernel qemu-test
```

`ftl_kernel_server.ko` is a driver-level key-value server backend exposed through root-only misc char device `/dev/ftl_server` (mode `0600`): four kthread workers execute requests from FTL ring-buffer queues; the store uses FTL `hashMap`/`string`, `KEYS` uses `vector` + `Sort`, `STATS` uses FTL `Atomic` counters, and every core-container allocation goes through the FTL `freeListAllocator` (8 MiB `vmalloc` arena, custom `FTL_CORE_CUSTOM_ALLOC` hooks) protected by kernel mutexes from the C bridge. Module init also exercises FTL `bumpAllocator`, `poolAllocator`, local `freeListAllocator`, vector/hashMap/ringBuffer/deque, then starts workers and runs a 32-request concurrent PUT/GET/DEL self-test. Protocol: one `<id> <CMD> ...` line per write (`PING`, `PUT key value`, `GET key`, `DEL key`, `KEYS`, `STATS`), one `<id> OK ...`/`<id> ERR ...` response per read; requests may complete out of order; responses are bounded to 512 bytes and never partially reported as `OK` on allocation failure. Blocking I/O uses interruptible waits and returns `ERESTARTSYS` on pending signals; `O_NONBLOCK` returns `EAGAIN`; a read buffer smaller than the queued response returns `EMSGSIZE` without consuming the response. Module exit stops workers, unregisters the device, destroys containers and verifies `arena_used=0`. The current demo exposes one global backend/session shared by all openers (single-client assumption; per-open sessions are not implemented).

`qemu-test` boots the current kernel image with a minimal freestanding init and `-smp 2`, loads/unloads `ftl_kernel_demo.ko`, then loads `ftl_kernel_server.ko`, mounts devtmpfs, exercises the full protocol and 32-request PUT/GET/DEL bursts over `/dev/ftl_server`, checks non-blocking `EAGAIN`, non-root open denial, `SIGKILL` interruption of a blocked read (with pipe handshake proving the child reached `read`), small-buffer `EMSGSIZE` response preservation and `KEYS` truncation (`...` indicator, <=512 bytes), unloads it, and fails if the kernel log contains a warning, BUG, oops, panic, fail marker, arena leak or return-thunk warning. No root/sudo is required; direct `insmod` on the live host is optional and still needs root. GCC and Clang C++ builds are supported (`CXX=clang++ make -C Examples/kernel qemu-test`).

CMake targets: **`ftl_core`** (pure release core, no SF defines/sources), **`ftl`** (SF layer + `ftl_core`) and **`ftl_c`** (C ABI from `C-api/`). CMake options: `SF_SAFETY_LEVEL` (`AUTO` default, or `LIGHT`/`MEDIUM`/`HARD`; emits `SF_SAFETY_LEVEL=SF_SAFETY_LEVEL_<tier>` for SF targets), `FTL_SAFETY_COMPILE` (compile-time safety profile + two nested ASan/UBSan and TSan test passes), `FTL_ENABLE_SANITIZERS`, `FTL_OPTIMIZE_FOR_SIZE` (`-Os`/`-Oz` + LTO), `FTL_SIMD_LEVEL` (`AVX2` default = 256-bit runtime-dispatched AVX2 max, `SSE2` = disable AVX2 kernels, `SCALAR` = no explicit SIMD; AVX-512 is rejected/never emitted), `FTL_BUILD_TESTS`, `FTL_BUILD_PROTOCOL_TESTS` (`ON` default; POSIX-only `if(UNIX)` protocol tests, 14 targets on Linux Release; off in `FTL_SAFETY_COMPILE` nested passes), `FTL_BUILD_EXAMPLES`, `FTL_BUILD_BENCHMARKS`, `FTL_BUILD_C_API` (`ON` default).

---

## v0.6.3-beta updates

- Integrated the experimental `protocol/` stack into the release: HTTP/1.1 server/client, HTTPS/TLS 1.3, HTTP/2 (h2c + h2 over TLS ALPN), HTTP/3/QUIC, WebSocket/WSS, DNS resolver, Redis RESP2/RESP3 and MQTT 3.1.1 with lowercase-first APIs and legacy aliases. Linux Release default CTest: **69 tests = 55 base + 14 POSIX protocol tests**; `FTL_SAFETY_COMPILE` nested sanitizer passes run with `FTL_BUILD_PROTOCOL_TESTS=OFF` and **54 tests each** (`no_crt_audit` excluded). GCC 16.2.1/Clang 23.1.6 Release 69/69 with 0 warnings; ASan+UBSan smoke over protocol tests; audits and freestanding probes PASS.
- TLS 1.3: chain validation enforces BasicConstraints CA/pathLen, KeyUsage keyCertSign/digitalSignature and ExtendedKeyUsage serverAuth/clientAuth/any on leaf/intermediate/trust anchor, validity/hostname/SAN; mTLS, ALPN/SNI, KeyUpdate receive and `readClosed` after `close_notify` (data after close rejected). X25519/Ed25519/X.509 with `TLS_AES_128_GCM_SHA256` and `TLS_CHACHA20_POLY1305_SHA256`.
- HTTPS/HTTP2: `httpsServer` serves HTTPS/1.1 and h2 over TLS ALPN (`set.alpn("h2","http/1.1")`, `curl --http2`); HPACK/Huffman, flow control, Content-Length validation/rewrite, header validation (internal HTAB allowed; CR/LF/CTL/edge whitespace rejected), lifecycle freeze/snapshot; h2 static limits `maxH2FileBytes=4 MiB`, `maxH2TotalBufferedBytes=16 MiB`, `maxH2ConcurrentLargeResponses=4`, `maxConcurrentStreams=16`, 413/429/503, lease until send/reset, `keepAlive`/`keepAliveMaxRequests` via GOAWAY/RST REFUSED_STREAM/close. `httpServer::stop()` hard-closes active h2/TLS (no graceful GOAWAY/close_notify drain). HTTP/1 static `maxStaticFileBytes=4 MiB` (413 above).
- QUIC/HTTP3: single event loop (`workers > 1` rejected, `start()==false`); Initial >=1200 + 3× anti-amplification; `onConnected`/STREAM only after ClientFinished/1-RTT; unique flow control; 256 streams (100 bidi + 100 uni advertised); HTTP/3 stream table 256 with unknown-uni cleanup; QPACK `decoderMaxCapacity`, base<=insertCount, post-base literals/delta base; control/QPACK stream uniqueness, SETTINGS-first validation, decoded `MAX_FIELD_SECTION_SIZE`, application error codes `0x1d` H3/QPACK. WS/WSS strict host/101/Upgrade/Connection/subprotocol/unmasked server frames; Redis RESP2/3 `parseDouble` fix; HTTP client redirect/sensitive-header/downgrade/non-idempotent retry/userAgent hardening.
- Honest limits: protocol TLS/services are experimental and not externally audited; no RSA/ECDSA/TLS 1.2/PSK tickets/OCSP/CRL/HRR; no HTTP/2 push, streaming response API or client; no HTTP/3 client; QUIC lacks Retry/0-RTT/stateless reset/migration/key update/push/datagrams/trailers/CONNECT; HTTP chunked requests return 501, no Range/Last-Modified, finite SSE; Redis lacks TLS/cluster/Sentinel/RESP3 streamed; MQTT lacks 5/WS/TLS; MinGW runtime for new protocol modules is unverified (POSIX-only tests); TSan full matrix has pre-existing core/network races documented honestly; no protocol throughput claims. Recorded benchmark tables remain historical v0.6.2 measurements.
- Windows test fixes from a native Windows CTest log: `RemoveDirectory` maps `ERROR_DIR_NOT_EMPTY` to `Error::DirectoryNotEmpty` via `RemoveDirectoryA`/`GetLastError`; `ProcessExists` opens with `PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE` so `WaitForSingleObject` works; Windows CTest prepends the compiler and `-print-file-name` detected runtime DLL directories to test `PATH` for all test targets (CMake >=3.22 `ENVIRONMENT_MODIFICATION`, older CMake `ENVIRONMENT`). Full native rerun pending; MSVC/MinGW runtime caveats unchanged.

## v0.6.2-beta updates

- Completed Windows portability: MinGW-w64 cross-build (GCC and Clang 23) is clean (zero errors and warnings across all targets). A Wine 11.23 compatibility probe runs 13/13 key test executables (GCC and Clang) with the caveats in the Wine section (math tests fail on Wine libm sine tolerance; mt_bench pinned result; Select compatibility only); native Windows/MSVC runtime remains unverified and Wine is not native Windows performance.
- MSVC paths are guarded (`/EHs-c-`, `/GR-`, `__fastfail` trap, builtin integer fallbacks, dllimport guards for the static CRT) and statically analyzed, but not yet compiled or tested on an MSVC host.
- Windows hardening details: `_WIN32` errno/syscall tables, reactor backend stubs for non-Linux, shared atomic load/store helpers, `ws2_32` link on MinGW, project-wide `-fno-exceptions -fno-rtti` in CMake, and fork-free child-process re-exec in platform tests for MinGW.
- Benchmark suite stabilization: CPU topology pinning with SMT sibling pairs, RAII affinity restore per case, ring benchmark split into SPSC and MPSC variants (34 cases), median and min statistics.
- Implemented the real OOP network facade (`core/net_facade.hpp`) with TCP/UDP/IPC sessions, typed packets, crypto envelopes and worker threads; real `mt_facade.hpp::workerPool`; `hl.hpp`/`hf.hpp` presets; OSDev function-pointer HAL (`osdev/backend.hpp`, `host_backend.hpp`) and driver-bound framed network (`osdev/net.hpp`, `net_facade.hpp`); full C ABI module set in `C-api/` with `ftl_c` target, pure-C smoke test and demo. Added `net_facade_test`, `mt_facade_test`, `osdev_backend_test`, `hl_hf_test`, `c_api_test`, `c_api_demo`, `oop_network`.
- Final optimization pass (2026-12-31): core 16 B `ftl::string` squeeze (no ABI/layout change), `hash_map` 64-bit fingerprint + fast small-string hash, convert decimal fast paths, AVX2 256 B backward copy, allocator/TLS fast path, vector copy-assign capacity reuse, stack-LSD radix for small integral `Sort`, AVX2 8-lane Perlin2D/Fbm2D batch + `DotBlocks`, parallel `minParallelCount` default 4096 (override; `FTL-MT-06` dedup per call site), network/reactor hot-path work (`Connection` ≤256 B, cached `FastNowNs`, one recv per visit, `sendmsg`/`writev` batching, direct send, batched request counters, keepalive/slowloris fast paths), core async io_uring completion path (SF mirror readiness-only), Windows Select backend + `SetExclusiveAddressUse` policy + TLS/FLS UAF fix, platform errno tables; new `Tests/Bench/BenchNetScale.cpp`, `Tools/run_net_scale.sh`, `Tools/run_wine_bench.sh`, `core/reactor_iocp.hpp` (experimental); final verification GCC/Clang Release 55/55, 12/12 sanitizer smoke, MinGW full cross-build, Wine 13/13 key exe with caveats.

## v0.6.0-beta updates

- Fixed Windows/MinGW/MSVC compile issues: added `_WIN32` `ftl::sys::Errno()` in `sys.hpp`, guarded `Yield` and `RemoveDirectory` macro collisions, added `<stdio.h>` for `SEEK_*` in `filesystem.cpp`, and replaced raw `FARPROC` function casts with `memcpy` in `os/system.cpp` and `nt.cpp`.
- Expanded `camelCase` naming across `array.hpp`, `span.hpp`, `vector.hpp`, and `allocator.hpp`, plus ASan region poison/unpoison macros (`FTL_ALLOC_POISON`/`FTL_ALLOC_UNPOISON`).
- Added declarative facades: `core/net_facade.hpp`, `mt_facade.hpp`, `osdev/net.hpp`, `osdev/commands.hpp`, and driver-bound `osdev/net_facade.hpp`.

## Status and limitations

Beta v0.6.3-beta (**FreellFTL** — Free Low-Level Freestanding Template Library; CMake `VERSION 0.6.3`). Verified on Linux x86-64 usermode with GCC 16.2.1 and Clang 23.1.6; default Linux Release CTest 69/69 (55 base + 14 POSIX protocol tests), `FTL_SAFETY_COMPILE` nested sanitizer passes 54 tests each with protocol tests off. CI runs GCC/Clang Debug/Release, sanitizers, audits, and SIMD matrices. Windows x86-64 is compile-verified through a MinGW-w64 cross-build (GCC and Clang, 0 warnings) and covered by a Wine 11.23 compatibility probe (13/13 key exe rc=0; math tests rc=3 on Wine libm sine tolerance; not native Windows performance). Native MSVC/Windows runtime, macOS and BSD runtime remain unverified; the MSVC path is guarded but not yet built.

- Core/SF split: `ftl.hpp` (`ftl_core`) is zero-STL/CRT raw C++20; `ftl_sf.hpp` (`ftl`) adds optional checked containers, contracts, and soft containment.
- Platform coverage: runtime tests run on Linux x86-64; Windows x86-64 has MinGW-w64 compile verification plus a Wine 11.23 compatibility probe (not native Windows); other cross-platform and kernel targets are compile/syntax-guarded via `Tools/platform_matrix.sh` and `osdev/`. Platform errno tables exist for Linux/Android/Emscripten/WASI/Darwin/BSD/Windows.
- Benchmarks: indicative multi-trial Release measurements (`extreme_bench_core` final 34-case/15-trial: 33/34 wins vs STL, geomean 1.540×, arithmetic 1.668×, min 0.984×; historical 33-case matrix retains older numbers); host noise and CPU frequency scaling can shift individual cases. Network: BenchNetScale 2.5–3.3M RPS target reached, 1.5× over Asio target not reached (max ~1.28× at 2w/p8 io_uring); Linux epoll/io_uring core runtime verified, SF mirror is readiness-only, Windows Select compatibility verified under MinGW/Wine only, IOCP experimental and unintegrated.
- Protocol layer (v0.6.3-beta, experimental): `protocol/` stack with HTTP/1.1 server/client, HTTPS/TLS 1.3, HTTP/2 (h2c and h2 over TLS ALPN), HTTP/3/QUIC, WebSocket/WSS, DNS resolver, Redis RESP2/RESP3 client and MQTT 3.1.1 client. New APIs use lowercase-first names (`httpServer`, `httpsServer`, `http2Server`, `http3Server`, `wsServer`, `wssServer`, `tlsServerSession`, `httpClient`, `dnsResolver`, `redisClient`, `mqttClient`); legacy PascalCase names remain aliases. Tests are POSIX-only (`if(UNIX)`, `FTL_BUILD_PROTOCOL_TESTS=ON` default); MinGW runtime for the new modules is unverified. Honest bounds: TLS 1.3 only with Ed25519/X25519/SHA-256 suites (no RSA/ECDSA/TLS 1.2/PSK tickets/OCSP/CRL/HRR; chain validation enforces BasicConstraints CA/pathLen, KeyUsage and EKU, validity/hostname/SAN); HTTP chunked requests return 501, no Range/Last-Modified, finite SSE, static `maxStaticFileBytes=4 MiB`; HTTP/2 has no push/streaming response and static buffers are bounded (`maxH2FileBytes=4 MiB`, `maxH2TotalBufferedBytes=16 MiB`, `maxH2ConcurrentLargeResponses=4`, `maxConcurrentStreams=16`, 413/429/503); `httpServer::stop()` hard-closes active h2/TLS without graceful GOAWAY/close_notify drain; QUIC/HTTP3 is a single event loop (`workers > 1` rejected) with no Retry/0-RTT/stateless reset/migration/key update/push/datagrams/trailers/CONNECT and no HTTP/3 client; Redis has no TLS/cluster/Sentinel/RESP3 streamed; MQTT has no MQTT 5/WS/TLS and synchronous keep-alive. TSan full matrix has pre-existing core/network races documented honestly. Protocol TLS and crypto remain experimental and not externally audited; not a production security boundary and no protocol throughput claims.
- Scope: C++20 systems, networking, crypto, and OSDev facades; feedback and bug reports go to Telegram DM `@kaban2402`.
## License

Apache-2.0. See [`LICENSE`](LICENSE).
