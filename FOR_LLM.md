# FTL for AI agents (compact contract)

FTL = **Freestanding Template Library**: C++20, header-first, Apache-2.0, beta `v0.6.3-beta`
(CMake project `VERSION 0.6.3`; C ABI version macros `0.7.0`). Read this first; do not
re-derive APIs from memory. If an API is not listed here, inspect the header, README, or
`STRESS_REPORT.md` / `CRYPTO_AUDIT.md` / `C-api/README.md` / `osdev/README.md`.

## Two release paths plus C ABI

| Path | Umbrella / CMake target | Contract |
|---|---|---|
| **Core release** | `ftl.hpp` / `ftl_core` | Pure `ftl::` code with no SF headers, checks, contracts, diagnostics or logs. Core containers (`core/`), core highload/network + packet-session/mt/hl/hf facades, crypto facade, OOP random, convert, time, math, algorithms, OS/native APIs. `Tests/audit_core_no_sf.sh` proves a core probe links only `allocator.cpp mt.cpp` with zero SF symbols. |
| **SF layer** | `ftl_sf.hpp` / `ftl` | Optional checked layer on top of `ftl_core` (`ftl_core` + `contract.cpp diagnostics.cpp clock.cpp scheduler.cpp network.cpp reactor.cpp`): `ftl::sf::` containers/pointers/network, contracts, bilingual diagnostics, forensics/containment, Scheduler/parallel, advice. Lowercase aliases (`ftl::sf::vector/string/deque/list/hashMap/...`, `ftl::sf::mt::vector/string/hashMap`) exist alongside legacy PascalCase names. |
| **C ABI** | `C-api/ftlC.h` / `ftl_c` | C11 opaque-handle API implemented in C++20 without STL/CRT/exceptions/RTTI/virtual; links `ftl`. Built when `FTL_BUILD_C_API=ON` (default). |

Naming rule for new/release APIs: **lowercase first word, camelCase following words**
(`ftl::vector`, `ftl::string`, `ftl::hashMap`, `ftl::ringBuffer`, `ftl::uniquePtr`,
`ftl::random<T>`, `ftl::mt::pool`, `ftl::mt::slice`, `ftl::mt::workerPool`,
`ftl::net::Server<Handler>`, `ftl::net::server`, `ftl::net::PacketBuilder`,
`server.set`, `ftl::hl::server`, `ftl::hf::pool`, `ftl::protocol::httpServer`,
`ftl::protocol::wsServer`, `ftl::protocol::redisClient`, `ftl::atomic<T>`,
`ftl::mt::lockGuard`, `ftl::crypto::sha256`). Legacy PascalCase low-level APIs remain
available as aliases. Do not introduce new PascalCase names.

Random namespace migration: low-level `ftl::random::*` moved to `ftl::rng::*`
(`Random`, `ThreadRandom`, `TokenString`, `SecureBytes`, `FillRandom`, ...);
`ftl::random<T>` is the class template. No `ftl::random::` namespace exists.

## Hard rules (non-negotiable)

- C++20; `-fno-exceptions -fno-rtti` project-wide (MSVC `/EHs-c- /GR-`); no `virtual`,
  no RTTI, no exceptions in library/app code. Polymorphism is static/templates/switch.
- **Zero `std::` and zero C++ standard headers** outside `Tests/` and the opt-in boundary
  header `Bridge/StlBridge.hpp`. OS/POSIX headers are only allowed in hosted OS/socket
  paths; freestanding core paths must stay raw-syscall/guard clean. `protocol/` follows the
  same zero-STL/CRT, no-exception/RTTI/virtual rule; its new tests are POSIX-only
  (`if(UNIX)`) and MinGW runtime for them is unverified. `Tests/audit_no_stl.sh`
  enforces this and rejects library/app includes of `Bridge/*`; freestanding core object has
  zero undefined libc symbols.
- **C++ headers are `.hpp` only.** C ABI headers are `.h` under `C-api/`; kernel C bridge
  uses `.h/.c`. No duplicate `sf_*.hpp` files.
- Strict warnings clean on GCC and Clang:
  `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wcast-align
  -Wdouble-promotion -Wformat=2 -Werror`.
- **Ultra-strict build**: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
  -DSF_SAFETY_LEVEL=AUTO|LIGHT|MEDIUM|HARD`, options below; `FTL_OPTIMIZE_FOR_SIZE=ON`
  gives `-Os` (GCC) / `-Oz` (Clang) + LTO. Core/SF targets propagate
  `-ffunction-sections -fdata-sections`, `-Wl,--gc-sections`, and omit unwind tables in
  non-sanitizer builds.
- SIMD: max **256-bit AVX2**, runtime-dispatched with cached CPUID/atomic state and always
  a correct scalar fallback (SSE2 where applicable). No global `-mavx2`/`-march=native`;
  no AVX-512/VAES/VPCLMUL automatically. `FTL_SIMD_LEVEL=SCALAR|SSE2|AVX2` (default AVX2);
  direct `-DFTL_SIMD_MAX_LEVEL=0|1|2`; AVX-512 only via explicit per-function
  `FTL_SIMD_FUN_512` / `FTL_SIMD_FUN_ALL_512` annotations in `vectorize.hpp`.
- No heap allocation per packet/event in reactor/highload/containers/parallel hot paths;
  use fixed buffers/pools/caller spans. No hidden global locks on hot paths.
- Crypto: exact RFC/NIST/official vectors, constant-time tag compare, wipes on
  destructor/`Zeroize()`/failure; caller buffers are not auto-wiped. Crypto is
  **experimental**, not externally audited, not production TLS.
- Site (`site/*.js`, `site/*.html`, `site/server.cpp`): **no comments**, no external CDN,
  bilingual EN/RU content; `site/server.cpp` uses core `HighloadServer`.
- `PROJECT.md`, `AGENTS.md`, `SESSION_NOTES.md`, `.pangkas/`, build dirs, logs, binaries,
  keys and `.env` are local-only and ignored by git. Never commit them.
- License Apache-2.0. Feedback: Telegram DM `@kaban2402`.

## SF safety model

Compile-time tier macro accepts only named constants:
`SF_SAFETY_LEVEL=SF_SAFETY_LEVEL_LIGHT|SF_SAFETY_LEVEL_MEDIUM|SF_SAFETY_LEVEL_HARD`
(default MEDIUM). No numeric/public `CORE`/`NONE` level. There are no `SF_DEBUG`,
`SF_FAIL_FAST`, `SF_DIAG_LANGUAGE` or `SF_FORBID_*` macros.

CMake `SF_SAFETY_LEVEL=AUTO|LIGHT|MEDIUM|HARD`; `AUTO` emits `SF_SAFETY_LEVEL_HARD` for
Debug and `SF_SAFETY_LEVEL_MEDIUM` for Release; unknown/`CORE` is a configure error.

| Tier | Active checks |
|---|---|
| LIGHT | bounds, null, overflow, failed allocation |
| MEDIUM (default) | LIGHT + double-free, alignment, poisoning, invariants, numeric guards, aliasing/overlap |
| HARD | MEDIUM + threading/races, lock order/concurrency, canaries, liveness, live-pointer registry |

Failure mode derives only from `NDEBUG`:

- **Debug SF (`!NDEBUG`)**: fail-fast with bilingual EN/RU diagnostic + `ftl::Trap()`.
- **Release SF (`NDEBUG`)**: soft containment, process stays alive; EN/RU log never
  compiled out; bool APIs return `false`; `operator[]`/empty deref returns thread-local
  `detail::OutOfBoundsSink<T>()`/`OutOfBoundsConstSink<T>()`; double-free logged+ignored;
  numeric clamp/false/ignore. This is logging + safe fallback, not full memory safety.
- **Core release**: no SF checks/logs/contracts; invalid use is ordinary C++ UB. ASan/UBSan
  do not see `ftl::mt` custom-allocator OOB (no malloc redzones).

Contract engine (`contract.hpp`): `FTL_CONTRACT`, `FTL_PRECONDITION`, `FTL_POSTCONDITION`,
`FTL_INVARIANT`, `FTL_REQUIRE_{BOUNDS,NONNULL,ALLOCATION,ADD_OVERFLOW,MUL_OVERFLOW,ALIGNED,
RANGE,NO_OVERLAP,FINITE,DIVISOR,QUATERNION_NORMALIZED,NOT_FREED}`,
`FTL_REQUIRE_{THREAD_OWNER,CANARY,LIVE}`, `FTL_HEAVY_REQUIRE_*`, `FTL_CHECKED_INDEX`/
`kInvalidContractIndex`, `FTL_CONTRACT_OR_RETURN/OR_TRAP`, `FTL_SOFT_FAIL`,
`FTL_CONTRACT_FAIL`, `FTL_STATIC_REQUIRE`, `FTL_STATIC_CONTRACT`, `ContractGuard`,
`ftl::Trap()`, `SetContractSink/Handler/RateHook`, `ResetContractHooks`. Message format:
`file:line:col: error: [FTL-CONT-XX] EN: ... | RU: ... | expr: ... | FIX: ...`.

Diagnostics/forensics/containment:
- `forensics.hpp` (`ftl::sf::forensics`, Debug only; Release no-ops): bounded 4096-entry
  allocation-free shadow tracker, `BugClass`, `Report`/`Finding`, `AuditScope`,
  `SetAuditMode`/`BeginAudit`/`EndAudit`, `ShadowRecordAlloc`/`ShadowCheckFree`/
  `CheckRead`/`CheckWrite`, `Record*`, `FinalizeLeaks`, `Analyze`, `FormatReport`,
  `EmitReport`, `RootCause`; rule IDs `FORENSIC-HEUR-*`. Default Debug remains fail-fast;
  `AuditScope` records+contains failures for one-run multi-bug analysis.
- `containment.hpp` (`ftl::sf::containment`, Release failure path also updates Debug):
  `Action` (`Ignore`, `ReturnFalse`, `UseSink`, `Clamp`, `Rebuild`, `Quarantine`,
  `ClearCorrupted`, `Fallback`), `BugKind`, `Stats`, `Decision`, `OnFailure`,
  `RecommendedAction`, `GetStats`, `ResetStats`; rate limiter first 1024 logs then every
  256th per site; no locks on success paths, no allocation; Release never traps.
- `advice.hpp` (`ftl::sf::advice`, via `ftl_sf.hpp`): module hints `AdviceFor(Module)`,
  `DescribeLayerHints()`, `Hint(Module)` debug-only once; macros/concepts
  `SF_REQUIRE_MT_CONTAINER`, `SF_REQUIRE_CHECKED_CONTAINER`, `SF_REQUIRE_PACKET_CODEC`,
  `SF_REQUIRE_NATIVE_LAYER`, `SF_ADVISE_LAYER`, `SF_THREAD_SAFE`; `diag::Explain("layers")`.
  Debug cross-thread guard logs once for plain core/SF containers; 16-byte strings and
  pointer control blocks are not auto-guarded.
- CMake `-DFTL_SAFETY_COMPILE=ON`: forces SF HARD, defines `FTL_SAFETY_COMPILE=1`, config
  rejects non-HARD SF, builds `ftl_safety_compile` (also ALL) with two nested Debug HARD
  passes via `Tools/SafetyCompile.cmake`: memory (ASan+UBSan+LSan) and threads (TSan).
  `no_crt_audit` is skipped in sanitizer/flag builds.

SF gotchas:
- `operator[]` OOB in Release returns a thread-local sink, never a shared static.
- Non-movable `Optional<T>` non-empty `emplace`: scalar args only; pointer/class/reference
  args are rejected (`CONT-40`) leaving value intact.
- Hard allocator quarantine is bounded: ~1024 retired/small blocks, 4 MiB retired + 4 MiB
  blocked pool + tombstones; blocks >4 MiB release immediately; `Retire` never deallocs
  under registry lock.
- `HashMap::insert/try_insert/operator[]` handle aliased keys/values; OOM leaves source
  entries untouched. `Vector::insert` moves once; `String` copy/assign OOM leaves
  destination unchanged.

## Module and file map (all under `ftl` unless noted)

| Need | Header / namespace | Key API |
|---|---|---|
| Base/support | `types.hpp`, `bit.hpp`, `memory.hpp`, `traits.hpp`, `utility.hpp`, `limits.hpp`, `placement.hpp`, `atomic.hpp`, `source_location.hpp`, `concepts.hpp`, `cstr.hpp`, `fmt.hpp`, `sys.hpp` | CRT-style types (`uint8_t..uint64_t`, `int8_t..int64_t`, `size_t`, `ptrdiff_t`, `intptr_t`, `uintptr_t`) plus compatibility aliases; `ftl::mem::{Copy,Move,Fill,Zero,Equal,Compare,Load/Store}`; portable SFINAE traits/`IsTriviallyDestructibleV`; `NumericLimits<T>`; `Place`/`ConstructAt`; `Atomic<T>`/`MemoryOrder`; `cstr::{Len,Cmp,Copy,FindChar}`; `fmt::TextBuilder`/`FormatDouble`/`ParseFloat`; `sys::RawSyscall`/`Errno`/error constants (`kE*` redirect on hosted errno collisions); freestanding `-nostdinc++` verified |
| Core containers | `core/containers.hpp` umbrella; `core/vector.hpp`, `core/linear.hpp`, `core/string.hpp`, `core/deque.hpp`, `core/list.hpp`, `core/hash_map.hpp`, `core/optional.hpp`, `core/array.hpp`, `core/span.hpp`, `core/ring_buffer.hpp`, `core/ptr.hpp` | `ftl::vector<T>`, `ftl::linear<T,2|3>` (contiguous 2D/3D), `ftl::string` (16 B, 15-char SSO, inline byte 15 NUL invariant, embedded NUL forces heap, binary-safe; squeezed without ABI/layout change: single-`ctz` size decode, one-store <10000 decimal, single-multiply small-word hash, `FingerprintByte` bits 13..19, append 9..15 inline fast path), `deque`, `list`, `hashMap` (tombstone-free backward-shift, full 64-bit fingerprint, fast small-string hash, `Entry{key,value}`), `optional`, `array`, `span`, `ringBuffer`; `uniquePtr`/`sharedPtr`/`weakPtr`, `make_unique`/`make_unique_array`/`make_shared`; raw unchecked fast paths, bool/nullptr failures, OOM leaves destination unchanged |
| Core highload network | `core/network.hpp`, `core/reactor.hpp`, `core/packet.hpp`, `core/network_sockets_impl.hpp`; `ftl::net` | `HighloadServer<Handler, Backend>` / `Server<Handler>` alias / `makeServer<Handler>()`; `Reactor<Backend>`; `ServerConfig` + `server.set` (`ServerSettings`); `Connection`; `PacketBuilder`; `WorkerContext`; `BufferPool`; `FrameDecoder`; `Address`, `Socket`, `TcpListener`, `TcpStream`, `UdpSocket`; `Crc32`; epoll/io_uring/kqueue/poll/select backends; thread-per-core SO_REUSEPORT |
| Packet-session facade | `core/net_facade.hpp`; `ftl::net` | `server`, `connect`, `packet<T>`, `packetCodec<T>`, `cryptoConfig`; `protocol`, `status`, `cryptoAlgorithm`, `serverStats`; TCP/UDP/POSIX IPC sessions, background workers, CRC32 framing, crypto envelopes. **Not** the same type as `Server<Handler>` above |
| SF network (legacy) | `network.hpp`, `reactor.hpp/.cpp`; `ftl::sf::net` | Pascal `HighloadServer`/`ReactorServer`/`HighloadHandler` (`OnData`/`OnFrame`/`OnOpen`/`OnClose`/`OnReject`), `ServerConfig` fields, `Connection::{Send,SendFrame,AcquireOutput,CommitOutput,MarkRequestComplete,SetPhase}`; `ReactorBackend` concept, `EpollBackend`, `IoUringBackend<N>`, `KqueueBackend`, `PollBackend<N>`, `SelectBackend<N>`, `ReactorBackendKind`, `DetectBestBackend()`, `BestReactorBackend` |
| SF sockets/codec | `network.hpp` (`ftl::sf::net`), `network_codec.hpp` (`ftl::nw`, built on `network.hpp`/`ftl::sf::` types) | `Address`, `Socket`, `TcpListener`, `TcpStream`, `UdpSocket`, `Poll`; `ByteSpan`/`MutableByteSpan`, `Buffer`, `BufferPool`, `ByteReader/Writer`, `EncodeFrame/TryDecodeFrame/FrameDecoder`, `TransportOps`, `Packet`; `nw::Connection`, `PlainCodec`, `EncryptedCodec` (ChaCha20-Poly1305/AAD/replay window), `PacketGuard`, `WirePipeline`, `Result` |
| Core concurrency | `core/concurrency.hpp`; `ftl::mt`, `ftl::sort` | `pool<Fn,Args...>`, `slice<T>`, `ThreadPool`, `Counter<T>`, `Flag`, `Channel<T>`, locked `mt::vector<T>` (`edit`/`view`), `DefaultThreadPool()`, `hardwareThreads()`, free `parallelFor`/`parallelReduce`, `sort::basic` overloads |
| MT facade | `mt_facade.hpp`; `ftl::mt` | `workerPool`, `poolOptions`, `poolStatus`, `task`, `poolStats`; real ThreadPool wrapper with lifecycle/settings/stats |
| Highload/HFT presets | `hl.hpp` (`ftl::hl`), `hf.hpp` (`ftl::hf`) | `server`/`pool` fluent wrappers over packet-session/workerPool with bitfield options (`hl::serverOptions`, `hl::poolOptions`; `hf` aliases same structs); `hf` = single-worker/spin presets |
| Core crypto | `core/crypto.hpp`; `ftl::crypto` | Aliases all `crypto/*.hpp`: `Sha256`, `Sha512`, `Blake3`, `Aes256Gcm`, `ChaCha20Poly1305`, `SecureRandom`, `Argon2*`, `ConstantTimeEqual`, ...; SF-free namespace aliases |
| Crypto primitives | `crypto/crypto.hpp`, `crypto/*.hpp`; `ftl::sf`/`ftl::crypto` | SHA-256/512, SHA-3/SHAKE, HMAC/HKDF/PBKDF2, BLAKE2b/s, BLAKE3, Argon2i/d/id (workspace), ChaCha20/Poly1305/AEAD, XChaCha20, AES-CTR/GCM/SIV, ASCON, SipHash, Threefish, Base64/hex, `SecureRandom::Fill/Bytes/U32/U64`; runtime x86-64 dispatch (AES-NI/PCLMUL/SHA-NI/AVX2); fallbacks `SF_CRYPTO_DISABLE_SIMD`, `SF_CRYPTO_FORCE_SOFTWARE_AES` |
| Allocators | `allocator.hpp/.cpp` (`ftl::Heap`), `mt.hpp/.cpp` (`ftl::mt`) | `Heap::{alloc,alloc_zeroed,realloc,dealloc,validate,report_leaks}`; `mt::alloc/dealloc/realloc`; `mt::{Mutex,SpinMutex,SharedMutex,ConditionVariable,Semaphore,Latch,Barrier,OnceFlag,AtomicFlag,Atomic,Thread,ThisThread,LockGuard}` + free `call_once(OnceFlag&, fn, args...)` (`ThisThread::sleep_for/yield`); kernel/RTOS can override core allocator via `FTL_CORE_CUSTOM_ALLOC` |
| SF containers/parallel | `containers.hpp`, `vector.hpp`, `string.hpp`, `deque.hpp`, `list.hpp`, `map.hpp`, `set.hpp`, `queue.hpp`, `stack.hpp`, `ring_buffer.hpp`, `array.hpp`, `span.hpp`, `optional.hpp`, `pair.hpp`, `locked.hpp`, `hash.hpp`; `parallel.hpp`, `scheduler.hpp/.cpp` | `ftl::sf::{Vector,String,HashMap,Deque,List,Array,Span,Optional,Pair,RingBuffer}`; `sf::mt::{Locked,Vector,HashMap,String}` (`edit`/`view`; `Locked`/`Vector` also `WithLock`/`TryWithLock`); legacy `Scheduler`, `Executor`, `ParallelFor/Reduce/Sum/Min/Max`, `ParallelTransform`, `TaskGroup`, `Scope`, `Pipeline<T>`, `ThreadLocal<T>` |
| Algorithms/vectorize | `algorithms.hpp` (`ftl::algo`/`ftl`), `vectorize.hpp` | `Sort/StableSort/PartialSort/LowerBound/UpperBound/BinarySearch/MinElement/MaxElement/MinMaxElement/Transform/Reduce`; `FTL_SIMD_FUN_128/256/512/ALL/ALL_512`, `FTL_IVDEP`, `FTL_VECTORIZE_ZONE_BEGIN/END`, `FTL_TARGET_AVX2`; `target_clones` degrades to plain under TSan/off-target |
| Math | `math/math.hpp` (`ftl::ma`) | `Vec2/3/4`, `Mat3/4`, `Quat`, `DualQuat`; `geo`: Ray/Aabb/Obb/Sphere/Capsule/Triangle/Frustum; `phys` integrators/inertia/contacts/XPBD; `render` PBR/ACES/sRGB; `noise`/`interp`/`rng`; explicit `ftl::ma::scalar`/`avx2` and runtime `ftl::ma::Simd` |
| Random | `random.hpp` (`ftl::random<T>`, `ftl::rng`) | Primary OOP `random<T>` arithmetic `T`: ctor default OS-seeded / `(seed)` / `(seed, stream)`, `seed`, `reseedFromOS`, `jump`, `gen()`/`gen(low,high)` (inclusive int, half-open float), `gen(low,high,out)`, `operator()`, `chance`, `real`, `normal`, `fill`/`bytes`, `shuffle`, `pick`, `text`/`string`, CSPRNG `hex`/`token`/`tokenString`/`uuid`/`tokenBytes`. Back-compat `ftl::rng`: `Random` (xoshiro256**), `ThreadRandom`, `FillRandom`, `SecureBytes`, legacy methods/free token helpers. xoshiro is non-crypto; secrets use OS CSPRNG |
| Convert | `convert.hpp` (`ftl::conv`) | Returns/parses `ftl::string`; `ToString/ToChars/Append`, `IntFormat{Base,Uppercase,Prefix}`, `FloatFormat{Precision,Fixed}` (default double 15 significant digits), checked `TryParseBool/Signed/Unsigned/Float/Double/LongDouble`, `TryParse<T>/Parse<T>/FromString<T>`, `Result<T>/TryParseResult<T>`, `ToHex/FromHex/AppendHex/ToHexString/FromHexBuffer` |
| Time/sleep | `core/clock.hpp`, `time.hpp` (`ftl::time`); `clock.hpp/.cpp` (SF legacy) | `sleep::{nano,micro,milli,seconds,zero,until,until_deadline,pure,hybrid}`, `SleepParams/SleepReport`, `now_ns()`/`now::nano()` (calibrated TSC mapped to monotonic epoch with raw OS fallback), `SaturatingAdd/Multiply`; SF `HwClock/Stopwatch/ScopedTimer` |
| Native/OS | `nt.hpp/.cpp` (`ftl::nt`), `os/os.hpp` (`ftl::os`) | `nt`: `linux_sys`, `Mapping`, `Futex`, `Mutex`, `LockGuard`, `ConditionVariable`, `NativeAllocator`, `ClockGettime`, `SleepNs`, `GetRandomBytes` (`posix::GetRandom` where POSIX); aliases `ftl::nt::sf`/`ftl::sf::nt`. `os`: `Error`/`Result<T>` (fields `value`/`error`, `operator bool`, `HasError()`, `Get()`), `OsString`/`PathString`; free queries `CpuCount`/`QuerySystemInfo`/`PageSize`/`CacheLineSize`/`Hostname`/dirs; `GetEnv`/`SetEnv`/`UnsetEnv`/`HasEnv`/`ForEachEnv`; `Process`/`Spawn`, `DynamicLibrary`, `Pipe`, `IsTerminal`/`RawModeGuard`, `MemoryRegion`/`VirtualMemory` |
| Console/FS/mmap | `console.hpp/.cpp`, `filesystem.hpp/.cpp` (`ftl::fs`), `mmap.hpp/.cpp` | `ftl::print(...)`, `output >> ...`, `input >> ...` (typed, not whole-line), `console::{ReadLine,Prompt,Clear,Flush}`; `fs::Path/File/FileSystem/Stat/Open/Read/Write/read_file/write_file`; `MappedFile` |
| Entry/kernel | `entry.hpp` (`ftl`) | `FTL_DEFINE_MAIN`, `FTL_DEFINE_KERNEL_MODULE_MAIN`, `FTL_DEFINE_RTOS_MAIN`, freestanding `_start`; demos `Examples/kernel/` |
| C ABI | `C-api/ftlC.h`, `C-api/*.h` (`extern "C"`) | `ftlAlloc*`, `ftlBuffer`/`ftlString`, `ftlVector`/`ftlHashMap`/`ftlRingBuffer`, `ftlCrypto*`, `ftlNetServer`/`ftlNetConnect`/`ftlNetPacket`, `ftlWorkerPool`/`ftlMutex`/`ftlThread`, `ftlOsPlatform`/`ftlOsNetServer`, `ftlFs*`, `ftlTime*`/`ftlConsoleWrite` |
| OSDev toolkit/HAL | `osdev/osdev.hpp` umbrella; `osdev/*.hpp`; `ftl::osdev` | Bare-metal kit: `config/math/allocator/sync/timer/random/scheduler/ramfs`; HAL `backend.hpp`/`host_backend.hpp`; framed driver network `net.hpp`/`net_facade.hpp`; standalone `commands.hpp` hook table |

## OOP facades (through v0.6.3)

All are core/SF-free and included by `ftl.hpp`. Do not confuse the two network layers:
`ftl::net::Server<Handler>` is the reactor/HighloadServer; `ftl::net::server` is the
packet-session facade below.

### Packet-session network (`core/net_facade.hpp`, `ftl::net`)

```cpp
#include "ftl.hpp"

int main() {
    ftl::net::server back;
    back.set.ip("127.0.0.1").port(0).protocol(ftl::net::protocol::tcp).workers(2);
    if (back.start() != ftl::net::status::ok) return 1;

    ftl::net::connect home;
    home.set.ip("127.0.0.1").port(back.boundPort())
        .protocol(ftl::net::protocol::tcp).timeout(2000);

    ftl::net::server front;
    ftl::net::packet<ftl::int16_t> request;
    request = static_cast<ftl::int16_t>(7);
    request.crypto.enc(ftl::net::sha256);
    if (front.send(home, request) != ftl::net::status::ok) return 1;

    ftl::net::packet<ftl::int16_t> incoming;
    ftl::net::connect from;
    if (back.wait(incoming, &from, 2000) != ftl::net::status::ok) return 1;
    if (back.send(from, incoming) != ftl::net::status::ok) return 1;

    ftl::net::packet<ftl::int16_t> answer;
    if (front.wait(home, answer, 2000) != ftl::net::status::ok) return 1;
    back.stop();
    front.stop();
    return answer.value == 7 ? 0 : 1;
}
```

- **Protocols:** `tcp`, `udp`, `ipc` (POSIX Unix-domain stream sockets; `FTL_NET_FACADE_POSIX_IPC`
  is 0 on Windows/Emscripten/LWIP). `tls`, `https`, `http`, `quic`, `ws`, `wss` are reserved;
  `isProtocolSupported` is false and `start`/`open`/`send` return `status::notSupported`.
  `protocolName()`, `statusName()`.
- **`server`** (move-only, heap-allocated impl): `set.ip/port/protocol/proto/path/workers/
  backlog/timeout/maxPacket/reusePort/tcpNoDelay`; methods `start/stop/update/isRunning/
  boundPort/activeWorkers/peerCount/peer(index,connect*)/stats/open/close/send/wait/check`.
  Defaults: `tcp`, workers 1, backlog 128, timeout 1000 ms, maxPacket `kDefaultMaxPayload`
  (1 MiB), reusePort/tcpNoDelay true. `set.workers` clamps to 256; in this facade
  `workers(0)` resolves to **1** (not hardware concurrency). `start()` validates
  backlog>0, maxPacket in `(0, INT32_MAX]`, supported protocol, IPC path; fail returns
  `status::alreadyRunning`/`invalidArgument`/`ioError`/`notSupported`. `stop()` closes listeners/peers,
  clears received queues and reaps dead peers; returns `ok` even if not started.
  Outgoing `send` lazily connects (or use `open`); accepted peers get `sessionId()`, and
  `connect.set.session(id)` can address them later without IP/port. `boundPort()` gives
  ephemeral port. `serverStats{packetsSent,packetsReceived,bytesSent,bytesReceived,peers,errors}`.
- **`connect`**: settings `ip/port/protocol/proto/path/timeout/session`; getters `valid()`,
  `address()`, `ipText()`, `portValue()`, `protoValue()`, `pathText()`, `timeoutMs()`,
  `sessionId()`. `valid()` requires supported protocol; TCP/UDP need IP or session id; IPC
  needs path or session id. `ip` accepts IPv4/IPv6/`localhost`; `timeout` default 1000.
- **`packet<T>`**: fields `value`, `type` (u16), `flags` (u8), `crypto`;
  `operator=(const T&)`, `get()`, `clear()`, `lastStatus()`. Wire decode uses `Endian::Big`.
  `packetCodec<T>`: integral (u8..u64/i16..i64/bool), `ftl::string` (u32 length + bytes),
  trivially copyable types raw bytes (`static_assert`); specialize `packetCodec<T>` for
  custom types. Decode rejects trailing bytes (`status::protocolError`).
- **Calls:** `send(target, packet)` (returns `status`, sets `packet.lastStatus()`);
  `wait(target, out[, timeoutMs])`, `check(target, out)`; any-peer
  `wait(out[, timeoutMs])`, `check(out)`, `wait(out, connect* from, timeoutMs)`,
  `check(out, connect* from)`; same overloads on `front`/`back`. `wait` default 1000 ms,
  `timeoutMs=0` returns `timeout` immediately. With background workers `waitRaw` polls
  with up to 1 ms sleep (known minor); `check` is non-blocking (`wouldBlock` -> false).
  `status` values: `ok, invalidArgument, notSupported, outOfMemory, alreadyRunning,
  notRunning, notConnected, timeout, wouldBlock, closed, ioError, cryptoError,
  protocolError, notFound, messageTooLarge, busy, notImplemented`.
- **Framing/buffers:** each payload is prefixed by a 16-byte FTL frame header with CRC32
  validation; per-peer receive queue and send mutex/refcount; UDP uses 64 KiB receive
  buffer; maxPacket bounds outgoing/incoming payload.
- **Crypto envelopes (`packet.crypto`, `cryptoConfig`):** self-describing first algorithm
  byte; per-packet SHA-256/SHA-512/BLAKE3 digest (`enc(alg)`; digest is integrity/checksum,
  not keyed authentication; receiver must not have a key set) or AEAD
  (`enc(aes256Gcm|chacha20Poly1305, key, 32[, nonce, 12])`, or `enc(alg)` +
  `crypto.key(key, 32)`); AEAD uses AAD = algorithm byte, random 12-byte nonce when none
  is supplied, 16-byte tag. Receiver configures the expected key with
  `incoming.crypto.key(key, 32)` before `wait`/`check`; mismatch/wrong key/downgraded
  algorithm/unexpected unencrypted payload returns `status::cryptoError`. No TLS/HTTP/WS
  is provided; do not describe this as transport encryption/TLS.

### Worker pool facade (`mt_facade.hpp`, `ftl::mt`)

- Types: `poolStatus{ok,invalidArgument,notRunning,alreadyRunning,rejected,timeout,stopped}`,
  `poolOptions` bitfield (`autoStart=1, drainOnStop=1, rejectWhenFull=1, batchSubmit=1,
  spin=0`), `task{void(*function)(void*), void* context}`, `poolStats{submitted,executed,
  rejected,active,queued,workers}`.
- `workerPool` (non-copyable, movable, RAII stops backend): `set.workers(n).queue(depth)`
  (alias `.depth`), `.autoStart(bool)`, `.drain(bool)`, `.flags(poolOptions)`,
  `.flag(poolOptions)`; methods `start()`, `stop()` / `stop(drain)`, `submit(task)`,
  `submit(fn, ctx)`, `submit(callable)` (requires invocable), `submitBatch(task*, count)`,
  `wait()`, `waitFor(timeoutNs)`, `running()`, `workers()`, `queued()`, `stats()`,
  `lastStatus()`, `options()`, `parallelFor(count, fn(index, ctx), ctx)`.
- Defaults: workers 4, queue 256. `workers` 0 = hardware threads (clamped 256); explicit
  `workers > 256` invalid; `queue > (1<<20)` invalid; `rejectWhenFull` must stay 1 or
  `start()` fails (`invalidArgument`). `submitBatch` rejects whole batch on null entry or
  `batchSubmit=0`; if queue fills mid-batch, accepted tasks stay queued and it returns
  false with `poolStatus::rejected`. `parallelFor` returns true when dispatched to workers;
  small counts may run inline and return false while last status stays `ok`. Destructor
  stops with `drainOnStop` setting.

### Highload/HFT presets (`hl.hpp`, `hf.hpp`)

- `ftl::hl::server` / `ftl::hl::pool` and `ftl::hf::server` / `ftl::hf::pool` wrap the two
  facades with bitfield options (same structs aliased in `ftl::hf`):
  `serverOptions{workers:9, reusePort=1, tcpNoDelay=1, autoStart=0, multiWorker=0, reserved:19}`,
  `poolOptions` same bit layout as `mt::poolOptions`.
- Common server surface: `set.ip/port/protocol/proto/path/workers/backlog/timeout/maxPacket/
  flags/reusePort/tcpNoDelay/autoStart/multiWorker`; `start/stop/update/isRunning/boundPort/
  peerCount/peer/stats/options/impl/open/close/send/wait/check` (targeted `send`/`wait`/`check`
  and `open` auto-start when `autoStart` is set). Pool surface: `set.workers/queue/depth/
  autoStart/drain/spin/batchSubmit/flags`; `start/stop/submit/submitBatch/wait/waitFor/
  running/workers/queued/stats/lastStatus/options/impl`.
- Defaults: `hl::server`: workers 0 + `multiWorker=1` -> hardware threads (fallback 2),
  reusePort true, backlog 4096, timeout 1000; `hl::pool`: workers 0 (hardware), queue 0
  (auto: `min(workers * 1024, 65536)`), autoStart true, drainOnStop true, spin false.
  `hf::server`: workers 1, reusePort false, tcpNoDelay true, backlog 256, timeout 100,
  multiWorker false; `hf::pool`: workers 1, queue 64, spin true, drainOnStop false,
  autoStart true. `hf` is intended for single-worker low-latency spin polling.

### C ABI (`C-api/`, target `ftl_c`)

C11 headers (`#include "C-api/ftlC.h"`), opaque handles, lowerCamelCase names, errors via
`ftlStatus` (`ftlStatusOk=0`, ... `ftlStatusRejected`, `ftlStatusStopped`,
`ftlStatusEndOfFile`, `ftlStatusPermissionDenied`, `ftlStatusBufferTooSmall`);
`ftlStatusName()`, API version helpers (`0.7.0`). No C++ types cross the ABI; header
implementation files: `C-api/{types,memory,buffer,containers,crypto,net,mt,os,fs}.cpp`.

| Header | API |
|---|---|
| `ftlC.h` | Umbrella including all modules |
| `types.h` | `ftlStatus`, `ftlStatusName`, `ftlApiVersion*` |
| `memory.h` | `ftlAlloc/AllocZeroed/Realloc/Free`, `ftlAllocStatsGet`, `ftlAllocValidate`, `ftlAllocReportLeaks` |
| `buffer.h` | `ftlBuffer*` owning byte buffer, `ftlString*` binary-safe string |
| `containers.h` | `ftlVector*` (element copy/destroy callbacks), `ftlHashMap*` (string map), `ftlRingBuffer*` |
| `crypto.h` | `ftlCryptoSha256/Sha512/Blake3/Random/ConstantTimeEqual/HexEncode/Base64Encode`, AES-256-GCM and ChaCha20-Poly1305 Seal/Open |
| `net.h` | `ftlNetServer/Connect/Packet` + `ftlNetStats`, `ftlProtocol*`, `ftlCryptoAlgorithm*`; TCP/UDP/IPC, packet type/flags/data/crypto, Open/Close/Send/Wait/Check/WaitAny/CheckAny |
| `mt.h` | `ftlWorkerPool*` (SetWorkers/Queue/AutoStart/Drain/Flags/Start/Stop/Submit/Wait/WaitFor/IsRunning/Workers/Stats), `ftlMutex*`, `ftlThread*`, `ftlThreadHardwareCount` |
| `os.h` | `ftlOsBackend` callback tables, `ftlOsPlatform*` (UseHostBackend/UseFreestandingBackend/SetBackend + alloc/sync/thread/time/console), `ftlTimeNowNs/SleepNs`, `ftlConsoleWrite`, `ftlOsNetServer*` |
| `fs.h` | `ftlFsReadFile/WriteFile/AppendFile/Exists/Stat/Remove/Rename/Mkdir`, `ftlFileInfo` |

C API network mirrors the C++ facade: reserved protocols return `ftlStatusNotSupported`;
AEAD crypto needs a 32-byte key, 12-byte nonce (random nonce generated on send if none),
receiver configures the same key before waiting; `ftlNetServerPeer`/`WaitAny` give sender
endpoint. `ftlOsNetServer` wraps the single-threaded fixed-4-frame OSDev queue;
`ftlOsNetServerSetWorkers`/`SetBacklog` always return `ftlStatusNotSupported`. Small output
buffers return `ftlStatusBufferTooSmall` without consuming the queued packet. Build/test:
`cmake --build build --target ftl_c c_api_test c_api_demo`; CTests `c_api_test`; pure-C
demo `Examples/C-api/demo.c`.

### OSDev HAL and freestanding toolkit (`osdev/`)

Freestanding, zero-syscall, zero-CRT, zero-exception/RTTI foundation (`osdev/osdev.hpp`
umbrella; all `ftl::osdev`). Modules: `config.hpp` (arch/flags/barriers/`panic`/assert),
`math.hpp` (integer/fixed/soft-double), `allocator.hpp` (`bumpAllocator`, `poolAllocator`,
`pageFrameAllocator`, `freeListAllocator` with coalescing/double-free checks),
`sync.hpp` (`atomic<T>`, `spinlock`, `irqSpinlock`, `ticketLock`, `rwSpinlock`, `seqlock`,
`onceFlag`, `barrier`, `spscRing`, `mmio`, `portIo`), `timer.hpp`
(`readCycles`, `tickTimer`, `clockSource`, `monotonicClock`), `random.hpp` (`hardwareEntropy`,
`rng`, `chacha20Rng`), `scheduler.hpp` (cooperative/priority), `ramfs.hpp`
(`ramFs<MaxFiles,MaxFileSize,MaxNameLen>`), `osdev_flags.cmake`
(`ftl_osdev_configure_target`). `commands.hpp` is standalone (not in umbrella): macro
`FTL_OSDEV_CMD_HOOK(cmdId, arg0, arg1)`, `cmdResult`, `shellCmd`, `execCmd`, `cmdPs/Ls/Kill/Uptime`.

- **HAL (`backend.hpp`)**: function-pointer tables `allocOps` (`alloc/realloc/free`),
  `syncOps` (`create/destroy/lock/unlock`), `threadOps` (`start/join/detach/yield`),
  `timeOps` (`nowNs/sleepNs`), `consoleOps` (`write`), `netDriverOps`
  (`tx/rx/poll/close`), `netBackendBinding{driverCtx, ops, mtu=1500, mac[6]}`;
  `backend{alloc,sync,thread,time,console,net}`; `isValid()` requires alloc+time;
  `hasNetwork()` requires tx+rx+poll.
- **`makeHostBackend()`** (hosted only, declared when `__STDC_HOSTED__==1`; included by
  `osdev.hpp` only hosted): `ftl::mt` allocator/threads/mutex, `ftl::time::MonotonicNowNs`,
  `sleep::pure`, fd 1 console write.
- **`makeFreestandingBackend(Byte* arena, Size arenaBytes, timeOps time={})`**: bump
  allocator over caller arena + arena-allocated spinlocks; `free` is no-op, `realloc` copies into new
  bump space; `thread`/`console`/`net` left empty for caller; time is caller-supplied.
- **Framed driver network (`net.hpp` / `net_facade.hpp`)**: `netEndpoint{ipv4Host, port,
  proto}`, `netOptions{checksum=1, fragmented, broadcast, reuse, reserved}`, `netConfig
  {portValue=8080, maxFrame=2048, mtu=1500, options}`, `netStats`, `netServer`, `netFacade`
  (`set.bind/port/mtu/maxFrame/options/checksum`, `start/update/stop/isActive/stats/
  lastReceiveStatus/sendPacket/receivePacket/checkPacket/waitPacket` with endpoint
  filtering). Frame has 21-byte header + CRC32 validation; `kNetBufferCapacity=2048`,
  `kNetMaxPayload=2027`, `kNetQueueDepth=4`; payload bounded by `mtu` and `maxFrame`;
  `netReceiveStatus{ok,empty,bufferTooSmall,invalid}`; buffer-too-small preserves queued
  packet and reports needed size. **Single-threaded fixed 4-frame RX queue**; worker/backlog
  knobs are not exposed (C API returns `NotSupported`).
- Recommended kernel flags (README): `-std=c++20 -O2 -ffreestanding -fno-exceptions
  -fno-rtti -fno-stack-protector -fno-pie -fno-pic -fno-use-cxa-atexit
  -fno-threadsafe-statics -nostdlib -m64 -mno-red-zone -mno-mmx -mno-sse -mno-sse2
  -mcmodel=kernel -DFTL_OSDEV=1 -DFTL_KERNEL_MODE=1 -DFTL_FREESTANDING=1 -DFTL_NO_TLS=1
  -Wall -Wextra -Wpedantic -Werror`. Usermode tests leave
  `FTL_OSDEV_ALLOW_PRIVILEGED_OPS` default 0 so privileged ops are no-ops.

## Protocol layer (integrated in v0.6.3-beta)

Experimental integrated `protocol/` stack in v0.6.3-beta, namespace `ftl::protocol` (HTTP
types `ftl::http`, HTTP/3 `ftl::protocol::http3`, plus `tls`, `quic`, `qpack`, `x509`
nested namespaces). Recorded performance benchmark tables remain historical v0.6.2
measurements; no protocol throughput claims. New protocol entities use lowercase-first
camelCase (`httpServer`, `httpsServer`, `http2Server`, `http3Server`, `wsServer`,
`wssServer`, `tlsServerSession`, `httpClient`, `dnsResolver`, `redisClient`,
`mqttClient`); legacy PascalCase names remain aliases. The same naming rule adds lowercase
aliases `ftl::mt::mutex`, `ftl::mt::lockGuard`, `ftl::mt::thread`, `ftl::atomic<T>`,
`ftl::memoryOrder::relaxed`, `ftl::crypto::sha256`, `ftl::crypto::aes128Gcm`, etc.; old
names stay valid.

| File(s) | API | Behavior | Limits / notes |
|---|---|---|---|
| `http.hpp` (`http_types/message/router/parse/server/fs.hpp`) | `httpServer` over core `HighloadServer`; `get/post/put/patch/del/delete_/head/options`, `route/group`, `{param}`, `*wildcard`, `use`, `notFound/methodNotAllowed/errorHandler`, `staticDir`, `maxH2FileBytes/maxH2TotalBufferedBytes/maxH2ConcurrentLargeResponses`; `httpRequest`/`httpResponse`, `httpStats` | keep-alive/pipelining, Expect 100-continue, HTTP/1.0, 413/431, static `openat/O_NOFOLLOW` + `openBeneath` containment, MIME, metadata ETag/bounded LRU/304/HEAD, `maxStaticFileBytes=4 MiB`; SSE finite; config/routes frozen; `router()`/`tlsContext()` const-only, `httpsServer::set.*` under lifecycle lock | chunked request -> 501; no Range/Last-Modified; SSE finite handler-scoped; POSIX containment (Windows fallback); `stop()` hard-closes active h2/TLS without GOAWAY/close_notify drain |
| `http_client.hpp` | `httpClient`, `httpsClient = httpClient`, `httpClientRequest/Response`; `get/post/put/patch/del/head/send`; `set.host/port/timeout/keepAlive/maxRedirects/userAgent/header/followRedirects/maxBody/context/tlsContext/caPem/verifyPeer/verifyHost/insecure/tlsAlpn/tlsClientCertificatePem` | sync HTTP/1.1, URL parse, Content-Length/chunked responses, 1xx skip, keep-alive reuse, redirects 301/302/303/307/308 with same-origin/sensitive-header stripping and HTTPS->HTTP rejection (`insecureRedirect`), retry only safe idempotent with 0 bytes sent, header/userAgent validation; HTTPS via `tlsClientStream` | no HTTP/2 client; HTTPS without CA/insecure -> `notSupported`; TLS limits below |
| `dns.hpp` | `dnsResolver`/`dns`; `set.server/timeout/retries/tcpFallback`, `resolve/resolveAll/query`; `dnsError`, A/AAAA/CNAME | UDP + TCP fallback, compression-pointer bounds, retries/timeout, `/etc/resolv.conf` via FTL fs, literal IP fast path | instance not thread-safe (one per thread); no EDNS |
| `websocket.hpp`, `sha1.hpp` | `wsServer`, `wsConnection`, `wsMessage`, `wsFrame`, `wsComputeAccept`, `wsClientRequest`; `onOpen/onMessage/onClose/onPing/onPong`; `sendText/sendBinary/sendPing/sendPong/close` | strict host validation/handshake, masking, 7/16/64-bit lengths, fragmentation/continuation, control frames, close/UTF-8, limits, lifecycle freeze/snapshot; WSS strict 101/Upgrade/Connection/subprotocol and unmasked server frames | WSS via TLS hooks (`wss.hpp`); send from worker callback/connection context; single configured subprotocol; no extensions |
| `tls.hpp`, `https.hpp`, `wss.hpp`, `x25519.hpp`, `ed25519.hpp`, `x509.hpp` | `tlsServerContext/ClientContext`, `tlsServerSession/ClientSession`, `tlsClientStream`; `httpsServer`; `wssServer = wsServer`, `wssClient`; `x509Certificate` parse/verify/validity/SAN/wildcard/IP/CN/PKCS#8 | TLS 1.3 only, X25519, Ed25519, X.509 PEM/DER/chain, HKDF-SHA256, `TLS_AES_128_GCM_SHA256`/`TLS_CHACHA20_POLY1305_SHA256`, alerts/close_notify (readClosed rejects data after close)/CCS ignore/fragmentation/ALPN/SNI/mTLS/KeyUpdate receive; chain validates BasicConstraints CA/pathLen, KeyUsage keyCertSign/digitalSignature, EKU serverAuth/clientAuth/any at leaf/intermediate/anchor, validity/hostname/SAN; `httpsServer` routes/middleware/static + ALPN (`h2`, `http/1.1`) | no RSA/ECDSA/TLS 1.2/PSK tickets/OCSP/CRL/HRR; only Ed25519/X25519/SHA-256 suites; experimental, not externally audited |
| `http2.hpp`, `hpack.hpp` | `http2Server` (h2c prior-knowledge) over `HighloadServer`, h2 over TLS ALPN via `httpsServer`; transport-agnostic `http2Session` feed/emit; `hpackEncoder/Decoder` | HPACK static 61 + dynamic table + RFC 7541 Huffman/integer/string + pseudo/uppercase/connection-header validation (C.1-C.6 vectors); frames/flags, SETTINGS/PING/CONTINUATION/DATA/WINDOW_UPDATE/RST_STREAM/GOAWAY, stream states, flow control, Content-Length validation/rewrite, header validation (internal HTAB allowed; CR/LF/CTL/edge whitespace rejected), lifecycle freeze/snapshot; static h2 limits 4 MiB file / 16 MiB buffered / 4 large / 16 streams, 413/429/503, lease until send/reset, keepAlive limits via GOAWAY/RST REFUSED_STREAM/close | no server push; PRIORITY no scheduler; no incremental/streaming response-body API (static buffered); no HTTP/2 client; `http2Server` is h2c; `stop()` hard-closes active h2/TLS |
| `quic_crypto.hpp`, `quic_tls.hpp`, `quic.hpp`, `qpack.hpp`, `http3.hpp` | `quicServer`, `http3Server`, `http3Session`, `quicConnection`; `onRequest`; `qpackEncoder/Decoder` | QUIC v1 + HTTP/3, TLS 1.3 in CRYPTO (X25519/Ed25519/X.509, ALPN h3), Initial/Handshake/1-RTT protection (AES-128-GCM/ChaCha20), header protection, varint/PN, ACK/CRYPTO/STREAM/flow control/reorder/PTO/cwnd/retransmit, streams, SETTINGS/HEADERS/DATA; Initial >=1200 + 3x anti-amplification; callbacks/STREAM only after ClientFinished/1-RTT; unique flow control; 256 streams (100 bidi + 100 uni advertised); HTTP/3 stream table 256/unknown-uni cleanup; QPACK decoderMaxCapacity/base<=insertCount/post-base/delta base, stream uniqueness/SETTINGS-first/MAX_FIELD_SECTION_SIZE decoded/0x1d errors; single UDP event loop (`workers > 1` rejected, `start()==false`) | no Retry/0-RTT/stateless reset/migration/key update/push/datagrams/trailers/CONNECT; retransmit original datagram on PTO; no HTTP/3 client; same TLS limits |
| `redis.hpp` | RESP2/RESP3 codec (`redisEncodeValue/DecodeValue`, fixed `parseDouble`), `redisClient` (`set` callable proxy, `connect/command/get/set/del/incr/hset/hget/publish/subscribe/receivePush/sendCommand/readReply`, `set.host/port/timeout/username/password/database/limits/context`) | blocking TCP client, RESP2/RESP3 values, binary-safe, pipeline via `sendCommand`+`readReply`, limits | no TLS/cluster/Sentinel/RESP3 streamed types |
| `mqtt.hpp` | MQTT 3.1.1 codec (`mqttEncode/Decode`), `mqttClient` (`connect/publish/subscribe/unsubscribe/ping/poll/receive/disconnect`, `set.host/port/clientId/username/password/keepAliveSeconds/timeout/maxPacketSize/will*/context`), `mqttMessage/Suback` | CONNECT/SUBSCRIBE/PUBLISH QoS 0/1/2, PUBACK/PUBREC/PUBREL/PUBCOMP, PING, DISCONNECT, will, auto-ACK, wildcards, UTF-8/topic validation | no MQTT 5/WebSocket/TLS; keep-alive synchronous via `poll`/`receive` |

Backend/threading model: HTTP/1.1, HTTPS, HTTP/2 and WS/WSS servers reuse core
`HighloadServer` workers and freeze config/routes while running; HTTPS terminates TLS in
front of the same handler stack. QUIC/HTTP3 runs one UDP event loop (`workers=1` only,
`quicMaxConnections=16`, `quicMaxStreams=256`). `httpClient`, `dnsResolver`, `redisClient`
and `mqttClient` are blocking and single-threaded per instance; do not share instances
across threads. All protocol headers follow zero-STL/CRT, `-fno-exceptions -fno-rtti`, no
`virtual`/RTTI rules. Protocol tests are POSIX-only (`if(UNIX)`, CMake option
`FTL_BUILD_PROTOCOL_TESTS=ON` default): 14 tests `dns_test`, `http_client_test`,
`http_server_test`, `websocket_test`, `tls_crypto_test`, `http2_test`, `tls_test`,
`https_test`, `https2_test`, `wss_test`, `quic_test`, `http3_test`, `redis_test`,
`mqtt_test` (sources `Tests/*Test.cpp`, `TlsTestPems.hpp`). Default Linux Release CTest:
69 = 55 base + 14 protocol; `FTL_SAFETY_COMPILE` nested passes run with
`FTL_BUILD_PROTOCOL_TESTS=OFF` -> 54 tests each (`no_crt_audit` excluded); TSan full
matrix has pre-existing core/network races documented honestly. MinGW runtime for the new
protocol modules is unverified; MinGW base 55-test/build path is unaffected.

## Core usage patterns and contract details

### Core release quickstart

```cpp
#include "ftl.hpp"  // core release umbrella (zero SF)

ftl::vector<int> v; v.push_back(1);
int x = ftl::conv::Parse<int>("42", 0);
ftl::string s = ftl::conv::ToString(v.size());
ftl::print("x =", x, "s =", s.c_str());

ftl::hashMap<ftl::string, int> m; m.insert(s, x);
ftl::random<uint16_t> cords; uint16_t c = cords.gen(0, 100);
ftl::random<int> dice(42u); int d = dice.gen(1, 6);
double unit = dice.real(0.0, 1.0); bool lucky = dice.chance(0.25);
ftl::string token = dice.token(16);
ftl::rng::Random& tr = ftl::rng::ThreadRandom();
uint32_t roll = tr.RangeU32(1u, 6u);
ftl::time::sleep::nano(100);
```

SF checked code: `#include "ftl_sf.hpp"` (target `ftl`), then
`ftl::sf::vector<int>`, `ftl::sf::string`, `ftl::sf::hashMap<int,int>`, etc.

Random OOP semantics: requires arithmetic `T`; default ctor OS-seeds via CSPRNG (counter
fallback), `(seed)`/`(seed, stream)` deterministic; integer `gen` inclusive, `low >= high`
returns `low`; floating `gen/real` half-open `[low, high)` with safe fallback on
reversed/non-finite bounds; `fill`/`bytes`, `shuffle`, `pick`, `text`/`string` use
xoshiro256**; `hex`/`token`/`tokenString`/`uuid`/`tokenBytes` and `rng::SecureBytes` use OS
CSPRNG. Never use PRNG output for secrets. Low-level namespace is `ftl::rng` (not
`ftl::random::`).

### Core OOP concurrency (`core/concurrency.hpp`)

```cpp
ftl::mt::Counter<uint64_t> counter(0); counter.add(2);
ftl::mt::Flag ready; ready.set();
ftl::mt::Channel<int> ch(4); ch.send(7); int got = 0; ch.recv(got);

ftl::mt::pool task([&counter](int amount) noexcept {
    (void)counter.add(static_cast<uint64_t>(amount));
}, 5);
task.parallel(4).sync();

ftl::vector<int> data; data.push_back(3); data.push_back(1); data.push_back(2);
ftl::mt::slice(data).chunks(0).for_each([](int& v) noexcept { v *= 2; });
ftl::mt::slice(data).chunks(4).sort();
int total = ftl::mt::slice(data).reduce(0, [](int acc, int v) noexcept {
    return acc + v;
});
ftl::mt::vector<int> locked; locked.push_back(7);
int first = locked.view([](const auto& raw) noexcept {
    return raw.empty() ? -1 : raw[0];
});
ftl::sort::basic(locked);

ftl::mt::ThreadPool workers;
workers.set.workers(4).queue(1024);
workers.start();
bool posted = workers.submit([]() noexcept {});
workers.waitIdle();
workers.stop(true);
```

- `mt::pool(fn[, args...])`: inline stored callable/args (<=256 B each); `args(...)`,
  `parallel(width=0)` (0=hardware cores, clamped to 256), `start()` (one worker) /
  `start(width)` (0=hardware cores, clamped to 256), `sync()`,
  `async()`, `wait()` (false from own worker), `stop()`; chain returns `pool&`; destructor
  waits/stops; callable takes bound args or bound args + `Uint32 workerIndex`.
- `mt::slice(container|ptr,count|span).chunks(K)`: `K=0` selects `hardwareThreads()`;
  `for_each(element&)`, `run(span<T> | (T*,T*))`, `sort()` (parallel chunk sort+merge,
  mutable elements only), `reduce(initial, (acc, element))`; no mutex in loops; works with
  `ftl::vector`, `ftl::span`, C arrays and containers exposing `data/size`.
- `mt::vector<T>`: `.edit(fn)`/`.view(fn)` hold one non-recursive mutex per block (no nested
  edit/view); `push_back/emplace_back/pop_back/size/capacity/empty/clear/reserve/snapshot`.
  `sort::basic` accepts `(T*, count)`, `(span<T>)`, `(ftl::vector<T>&)`,
  `(ftl::mt::vector<T>&)`, `(ftl::sf::mt::Vector<T>&)`.
- `Counter<T>`: `inc/dec/add/sub/get/set/try_set/reset/exchange` (+`++`/`--`). `Flag`:
  `set/clear/raise/lower/get/test/toggle/wait(waitFor=true)` (no timeout). `Channel<T>`:
  `set.capacity(n)` (default 1024, 1..1<<20), `open/close/closed/send/try_send/recv/
  try_recv/size/capacity/empty/full`, camel aliases, auto-opens on first use.
- `ThreadPool`: `set.workers`/`threads(n)`, `set.queue`/`queueCapacity(n)`, `set.autoStart`,
  `start/stop(drain=true)/submit/post/waitIdle/waitIdleFor(ns)/running/workers/queued/stats`.
  Free `parallelFor(count, fn, chunkSize=0)` (`fn(index)` or `fn(begin,end)`) and
  `parallelReduce(count, initial, map, combine, chunkSize=0)` use `DefaultThreadPool()`.
- SF legacy parallel (`parallel.hpp`/`scheduler.hpp`): `ftl::sf::Scheduler pool(0)`
  (0=hardware), `pool.Start()`; `ftl::mt::ParallelFor(pool, count, fn)`,
  `ParallelSum(pool, data, count, out)` / `ParallelSum(pool, span, out)`,
  `ParallelOptions`/`ExecMode::Dynamic`, `pool.Stop(true)`.
  Caller participates, nested parallel runs inline.
  ```cpp
  ftl::sf::Scheduler pool(0); pool.Start();
  int data[64] = {}; int sum = 0;
  ftl::mt::ParallelOptions opt; opt.mode = ftl::mt::ExecMode::Dynamic;
  ftl::mt::ParallelSum(pool, data, 64u, sum, opt);
  ftl::mt::ParallelSum(pool, ftl::sf::Span<const int>(data, 64u), sum);
  pool.Stop(true);
  ```

### Highload reactor server (`core/network.hpp` + `core/packet.hpp`)

```cpp
#include "ftl.hpp"

struct Echo {
    ftl::net::usize OnData(ftl::net::WorkerContext&,
                           ftl::net::Connection& conn,
                           ftl::net::ByteSpan data) noexcept {
        conn.MarkRequestComplete();
        return conn.send(data) ? data.Length : 0;
    }
    void OnClose(ftl::net::WorkerContext&, ftl::net::Connection&,
                 ftl::net::CloseReason) noexcept {}
};
static_assert(ftl::net::HighloadHandler<Echo>);

bool Serve() {
    ftl::net::Server<Echo> server;  // alias of HighloadServer<Echo, BestReactorBackend>
    server.set.address(ftl::net::Address::LoopbackIpv4(0))
        .port(0).workers(4).backlog(1024).maxConnections(1024)
        .buffer(4096, 8192).maxInput(65536).maxOutput(1u << 20)
        .keepAlive(1000).frameCodec(true, 512).reusePort(true);
    if (!server.set.valid()) return false;
    if (server.start() != ftl::net::ReactorError::None) return false;
    ftl::net::PacketBuilder packet;
    packet.type(7).flags(1).u32(42).text("hello");
    bool ok = packet.ok() && server.running();
    server.stop();
    return ok;
}
```

- `ServerConfig` fluent setters: `address/port/workers/backlog/maxConnections/
  bufferBlockSize/bufferBlocks/buffer/maxInput/maxOutput/headerTimeoutMs/bodyTimeoutMs/
  readTimeoutMs/writeTimeoutMs/processingTimeoutMs/idleTimeoutMs/slowlorisTimeoutMs/
  keepAlive/reusePort/tcpNoDelay/frameCodec(enable,maxFramePayload=0)/maxFramePayload/
  context/listenIpv4/listenIpv6/apply/reset/valid`. `server.set` is non-copyable
  `ServerSettings` bound to config; changes apply on next `start()`; `value()`/`apply`/
  `reset`/`valid`. Lowercase server methods: `start/stop/shutdown/running/port/
  workerCount/workers/config/stats/backendName/wakeWorker/wakeAll`.
- `Connection`: lowercase `send(ByteSpan|ptr,size)`, `sendFrame(type,flags,payload=
  ByteSpan())`, `close()`, `closeAfterWrite(reason)`, `closeNow(reason=
  CloseReason::LocalClose)`, `id()`, `open()`, `isOpen()`, `workerId()`; Pascal `Send/
  SendFrame/Close/MarkRequestComplete/AcquireOutput/CommitOutput` remain.
- `PacketBuilder(reserveBytes=128)` move-only: `type/flags/maxPayload/endian/clear/reset/
  reserve/payload/bytes/cstr/text/u8..u64/i16..i64/varU64/lengthPrefixed/add<T>/data/size/
  empty/encodedSize/ok/error/encode/send/sendRaw`; errors sticky until `clear`/`reset`.
- Backends: epoll (Linux primary; packed `RawEvent`), io_uring (Linux; `SINGLE_ISSUER`/
  `DEFER_TASKRUN`/deferred rearm), kqueue (BSD/macOS guarded; filter cache/wake fixes),
  poll/select fallback. Core `core/reactor.hpp`/`core/network.hpp` include the async
  io_uring completion path (`kAsyncIo`, `HighloadWorker::RunAsync`, generation tokens,
  accept slots, fallback to readiness); root SF `reactor.hpp`/`network.hpp` are a
  readiness-only mirror and do **not** contain async completion. `core/reactor_iocp.hpp`
  is a standalone experimental IOCP backend not integrated into `HighloadWorker`.
  Windows `SelectBackend` uses Winsock `select`, one worker, max 2046 connections/worker
  and a wake UDP pair; functional under MinGW/Wine. `SetExclusiveAddressUse` policy:
  `reusePort` on Windows returns `NotSupported` (POSIX preserved). Max connections are
  clamped by `CapacityValue()-1`; `Address::Format` uses bounded `ipLength` loop.
  `DetectBestBackend()`/`BestReactorBackend`; each worker owns its Reactor/eventfd/
  timer heap/slots/buffer pool/SO_REUSEPORT listener; built-in keep-alive, header/body/
  read/write/processing/idle/slowloris deadlines, backpressure, zero-copy `FrameDecoder`
  `FrameView` payloads. Hot path: `Connection` hot/cold ≤256 B, per-event cached
  `FastNowNs`, one recv per visit, `sendmsg`/`writev` batching up to 16 iovecs, direct
  send when output empty, batched atomic request counters, keepalive/slowloris fast paths,
  POSIX `accept4`/nonblocking + direct `::send`/`::recv`. Never hand-roll epoll for app
  servers; keep pool caps bounded.
  `site/server.cpp` runs on this facade (HTTP/1.1, ETag/304, traversal protection 403,
  slowloris 1.5 s, 503 drain, SIGINT/SIGTERM, workers 1/4).
- SF compatibility `network.hpp` exposes the same concepts with `ftl::sf::net` /
  Pascal names; prefer core `ftl::net::Server`.

### Utilities / cold-start notes

- `console.hpp`: `ftl::print(...)`, `ftl::output >> ...`, `ftl::input >>` reads typed
  values (does not read whole line as string); `ftl::console::{ReadLine,Prompt,Clear,Flush}`.
- `convert.hpp`: `Append(ftl::string&, value[, format])`; default `ToString(double)` 15
  significant digits.
- Time: `nano(100)` median ~221 ns fast clock / ~591 ns raw external wall; hybrid sleep spins short tail;
  core `now_ns()`/`now::nano()` calibrated hardware counter with monotonic continuity clamp
  and raw OS fallback; freestanding disables hardware calibration. `Crc32` slicing-by-8
  constexpr tables, exact CRC-32 (`123456789 -> 0xCBF43926`).
- Math: trig in `math/core.hpp` is float (`ftl::ma::core::Sin/Cos`); double sqrt via
  `SqrtDouble`; `ftl::ma::scalar`/`avx2` explicit, `ftl::ma::Simd` runtime dispatch.
- `ftl::hashMap` range-for entry exposes `e.key`/`e.value`.
- OS: `ftl::os::Result<T>` has `value`/`error` fields, `operator bool`, `HasError()`, `Get()`; no exceptions.
- `Bridge/StlBridge.hpp` (`ftl::bridge`, opt-in, never included by core/SF): `toFtl/toStl/
  moveToFtl/moveToStl`, `toFtlMap`, `toStlMap`, `toStlMapAs<StdMap>`, zero-copy
  `viewFtl/viewStl/mutableViewFtl/mutableViewStl`; converts `std::vector/string/array/
  deque/list/optional/map/unordered_map`, C arrays, spans/string_view; preserves embedded
  NULs. Views do not own memory.
- Forced SIMD macros (`vectorize.hpp`): `FTL_SIMD_FUN_128` (SSE2), `FTL_SIMD_FUN_256`
  (AVX2), `FTL_SIMD_FUN_512` (explicit AVX-512), `FTL_SIMD_FUN_ALL` (target_clones default/
  sse4.2/avx/avx2), `FTL_SIMD_FUN_ALL_512` (+avx512f). GCC adds `optimize("O3",
  "tree-vectorize","tree-slp-vectorize")`; Clang uses TU optimization and
  `FTL_IVDEP`/`FTL_VECTORIZE_LOOP_BEGIN`. `target_clones` only hosted Linux x86 GCC/Clang
  and disabled under TSan (fixed-width targets still work); unsupported targets degrade
  to plain/no-op. `FTL_SIMD_MAX_LEVEL` clamps (2 default, 1 SSE2, 0 scalar).

## Build, tests, audits, tools

```sh
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug \
  -DFTL_BUILD_TESTS=ON -DFTL_BUILD_EXAMPLES=ON -DFTL_BUILD_BENCHMARKS=ON
cmake --build build-debug -j"$(nproc)"
ctest --test-dir build-debug --output-on-failure -j"$(nproc)"

cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release \
  -DFTL_BUILD_TESTS=ON -DFTL_BUILD_EXAMPLES=ON -DFTL_BUILD_BENCHMARKS=ON
cmake --build build-release -j"$(nproc)"
ctest --test-dir build-release --output-on-failure -j"$(nproc)"

# Safety profile: SF HARD + nested ASan+UBSan+LSan and TSan Debug HARD passes
cmake -S . -B build-safety -DCMAKE_BUILD_TYPE=Release -DFTL_SAFETY_COMPILE=ON
cmake --build build-safety --target ftl_safety_compile -j"$(nproc)"

# SIMD caps (default AVX2 = 256-bit runtime-dispatched; AVX-512 explicit opt-in only)
cmake -S . -B build-sse2 -DCMAKE_BUILD_TYPE=Release -DFTL_SIMD_LEVEL=SSE2
cmake -S . -B build-scalar -DCMAKE_BUILD_TYPE=Release -DFTL_SIMD_LEVEL=SCALAR
cmake -S . -B build-hard -DCMAKE_BUILD_TYPE=Release -DSF_SAFETY_LEVEL=HARD
cmake -S . -B build-size -DCMAKE_BUILD_TYPE=Release -DFTL_OPTIMIZE_FOR_SIZE=ON
```

CMake options (top-level defaults):

| Option | Default | Meaning |
|---|---|---|
| `SF_SAFETY_LEVEL` | `AUTO` | `AUTO` (Debug HARD, Release MEDIUM), `LIGHT`, `MEDIUM`, `HARD`; `HIGH` alias accepted, `CORE` rejected |
| `FTL_SAFETY_COMPILE` | `OFF` | Force SF HARD + `FTL_SAFETY_COMPILE=1` + nested memory/thread sanitizer passes target `ftl_safety_compile` (also ALL); nested passes set `FTL_BUILD_PROTOCOL_TESTS=OFF` and run 54 tests each |
| `FTL_ENABLE_SANITIZERS` | `OFF` | ASan+UBSan for CMake test targets (`-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all`); TSan separate, never mixed with ASan |
| `FTL_OPTIMIZE_FOR_SIZE` | `OFF` | GCC `-Os` / Clang `-Oz` + LTO |
| `FTL_SIMD_LEVEL` | `AVX2` | `SCALAR` (defines FTL_SIMD_MAX_LEVEL=0 + disable macros), `SSE2` (level 1), `AVX2` (level 2); invalid rejected |
| `FTL_BUILD_TESTS` | `ON` | CMake tests/audits |
| `FTL_BUILD_PROTOCOL_TESTS` | `ON` | POSIX-only (`if(UNIX)`) protocol tests: 14 targets on Linux Release; set `OFF` in sanitizer/safety runs where protocol tests are covered separately |
| `FTL_BUILD_EXAMPLES` | `ON` | `site_server`, `mini_game`, `localhost_demo`, `quickstart`, `calculator`, `battleship`, `battleship_stl`, `oop_concurrency`, `oop_network`, `c_api_demo` (as available) |
| `FTL_BUILD_BENCHMARKS` | `OFF` | Bench targets; skipped with status message on MSVC |
| `FTL_BUILD_C_API` | `ON` | Enables C language and builds `ftl_c`, `c_api_test`, `c_api_demo` |

- **CTest in Release Linux (default options): 69 targets = 55 base + 14 POSIX protocol tests** with `FTL_BUILD_PROTOCOL_TESTS=ON` (`if(UNIX)`). The 55 base targets include core
  (`core_containers_test`, `linear_test`, `core_network_test`, `core_crypto_test`,
  `random_test`, `convert_test`, `time_sleep_test`, `concurrency_test`), new
  (`net_facade_test`, `mt_facade_test`, `osdev_backend_test`, `hl_hf_test`, `c_api_test`),
  legacy/SF (`allocator*`, `mt*`, `core_test`, `containers_test`, `string_test`,
  `safety_test`, `soft_contain_test`, `forensics_test`, `crypto_vector_test` 172,304 checks,
  `stl_bridge_test`, ...), and audits/probes (`freestanding_probe`, `platform_matrix_test`,
  `no_stl_audit`, `core_no_sf_audit`, `no_crt_audit`). Protocol targets: `dns_test`,
  `http_client_test`, `http_server_test`, `websocket_test`, `tls_crypto_test`,
  `http2_test`, `tls_test`, `https_test`, `https2_test`, `wss_test`, `quic_test`,
  `http3_test`, `redis_test`, `mqtt_test`. `FTL_SAFETY_COMPILE` nested sanitizer passes
  use `FTL_BUILD_PROTOCOL_TESTS=OFF` and run **54 tests each** (`no_crt_audit` skipped in
  sanitizer/flag builds). GCC 16.2.1 and Clang 23.1.6 Release pass 69/69 with 0 warnings;
  ASan+UBSan smoke covers protocol tests; TSan full matrix has pre-existing core/network
  races documented honestly.
- Audits: `sh Tests/audit_no_stl.sh`, `sh Tests/audit_core_no_sf.sh`,
  `sh Tests/audit_no_crt.sh <ftl_core.a> <ftl.a>` (no `__cxa_*`, `__dso_handle`,
  `_Unwind*`, `__gxx_personality*`, static-init sections, `std::` symbols; freestanding
  allocator probe), `python3 Tests/crypto_reference_check.py`.
- Matrices: `sh Tools/run_sf_matrix.sh` (GCC Debug/Release CORE/LIGHT/MEDIUM/HARD, Clang
  Release CORE/HARD), `sh Tools/run_simd_matrix.sh` (GCC+Clang x SCALAR/SSE2/AVX2 selected
  tests including `simd_fun_test`), `sh Tools/platform_matrix.sh` (cross-target freestanding
  syntax/probes), `sh Tools/run_extreme_matrix.sh [speed|lto|size|sf|sanitize|freestanding|all]`
  (bench matrix, default 15 trials; `FTL_BENCH_OUT`, `FTL_BENCH_TRIALS`, `FTL_BENCH_CPU`).
- Examples: `quickstart`, `calculator` (parser/REPL, `--smoke`, `--eval`, `--bench`),
  `battleship` (`--smoke`, `--bench N`), `mini_game --smoke`, `localhost_demo --smoke`,
  `oop_concurrency`, `oop_network` (core/SF OOP demo), `c_api_demo`.
- Site smoke: `./build-release/site_server --root site --bind 127.0.0.1 --port 8080
  --workers 4` (routes `/`, `/docs.html`, `/benchmarks.html`, `/lab.html`,
  `/api/health`, `/api/benchmarks`, `/api/roadmap`; ETag 304, traversal 403, 404,
  slowloris timeout).
- CI (`.github/workflows/ci.yml`): Linux Ubuntu GCC+Clang Debug/Release build+CTest+
  quickstart+no-STL/crypto checks+scalar/software-AES crypto vectors; `safety-profile`
  (nested sanitizers + SF matrix); `simd-levels`. External comparisons are optional and
  dependency-free CI does not run them.
- **Kernel demos** (`Examples/kernel/`): `Makefile` builds `ftl_kernel_demo.ko` and
  `ftl_kernel_server.ko` (kbuild composite, kernel objtool/mitigations); rootless QEMU test
  `make -C Examples/kernel qemu-test` or `sh Tools/test_kernel_qemu.sh` (KVM when available,
  `-smp 2`, GCC and Clang via `CXX=clang++`). `ftl_kernel_server.ko`: mode `0600` misc
  char device `/dev/ftl_server`, 4 kthread workers, FTL containers + `osdev::freeListAllocator`
  over 8 MiB `vmalloc` arena (`FTL_CORE_CUSTOM_ALLOC`), kernel mutex/copy_user bridge,
  in-kernel self-test + 32-request concurrent PUT/GET/DEL, protocol `PING/PUT/GET/DEL/KEYS/
  STATS` lines, bounded 512 B replies (OOM => `ERR oom`, never truncated `OK`), interruptible
  blocking reads + `O_NONBLOCK` `EAGAIN` + small-read `EMSGSIZE` preserving response,
  shutdown verifies `arena_used=0`. Current arch limit: one global backend session shared
  by openers (per-open sessions not implemented). QEMU covers load/protocol/concurrency/
  non-root open denial/SIGKILL interruption/clean unload/no warnings; live-host `sudo
  insmod` is unverified/optional.
- Direct core compile (no CMake): `g++ -std=c++20 -O2 -DNDEBUG -fno-exceptions -fno-rtti
  -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wcast-align
  -Wdouble-promotion -Wformat=2 -Werror -I. Example.cpp allocator.cpp mt.cpp console.cpp
  filesystem.cpp mmap.cpp os/error.cpp os/system.cpp os/environment.cpp os/process.cpp
  os/dynamic_library.cpp os/pipe.cpp os/terminal.cpp os/virtual_memory.cpp nt.cpp -pthread
  -ldl`, or link CMake targets `ftl_core` / `ftl` / `ftl_c` (Windows targets link
  `synchronization bcrypt ws2_32 advapi32` as applicable).

## Platform status and claims (honest)

- **Linux x86-64 usermode: runtime-verified** (GCC 16.2.1, Clang 23.1.6; v0.6.3-beta
  GCC/Clang Release 69/69 = 55 base + 14 POSIX protocol tests, 0 warnings; GCC Debug 69/69;
  GCC ASan+UBSan Debug 68/68 with `no_crt_audit` excluded; audits
  no_stl/core_no_sf/no_crt PASS, `platform_matrix.sh` PASS incl.
  `wasm32-unknown-emscripten` + `wasm32-wasip1`, `crypto_reference_check.py` PASS;
  `FTL_SAFETY_COMPILE` nested passes 54 tests each with
  `FTL_BUILD_PROTOCOL_TESTS=OFF`; recorded v0.6.2 baseline GCC/Clang Release 55/55,
  ASan+UBSan 12/12 smoke, TSan 12/12 smoke, MinGW full cross-build 0 warnings). Protocol
  TLS/services are experimental and not externally audited; MinGW runtime for the new
  protocol modules is unverified. TSan full matrix has pre-existing core/network races
  documented honestly.
- **Windows x86-64: MinGW-w64 compile-verified + Wine 11.23 compatibility probe, not native
  Windows runtime.** Native Windows CTest log follow-up (2026-12-31): fixed
  `RemoveDirectoryA`/`ERROR_DIR_NOT_EMPTY` mapping and `ProcessExists` `SYNCHRONIZE`
  access, and CTest prepends the compiler and detected runtime DLL directories to test
  `PATH` for all test targets on Windows (`ENVIRONMENT_MODIFICATION` on CMake >=3.22,
  `ENVIRONMENT` fallback on older CMake) so MinGW/Clang runtime DLLs resolve from
  non-toolchain shells; silent failures in the native log are consistent with missing
  runtime DLLs off `PATH`; full native rerun pending. 13/13 key test executables (GCC and Clang) rc=0: reactor 90 checks,
  highload 7267, core_network 5616, net_facade PASS, socket 496, filesystem 448,
  os_system_io 20954, c_api PASS, mt_test PASS after the TLS/FLS UAF fix, core_containers,
  string, allocator PASS, convert_test 646. `math_test`/`math_core_geo_test` rc=3 under
  Wine on `sinAcc` tolerance (Wine libm; Linux native PASS). `mt_bench`: old crash was a
  real Windows FLS use-after-free, fixed; pinned `mt_bench` rc=0, unpinned may exceed
  120–150 s. `reactor_bench` under Wine is a Select compatibility probe (single worker,
  max 2046 conns/worker, wake UDP pair), not throughput. Wine is compatibility only, not
  native Windows performance. **MSVC** native build/runtime remains unverified (guards and
  static analysis only; benchmarks skipped on MSVC).
- **Kernel modules**: x86-64 host kernel build + QEMU load/self-test/unload verified with
  GCC and Clang; no live-host `insmod`, no device/GKI tree test.
- **Cross-target static checks** (`Tools/platform_matrix.sh`): freestanding core syntax
  passes Linux aarch64/armv7/riscv64, Android aarch64/armv7,
  `wasm32-unknown-emscripten`/`wasm32-wasip1`, Darwin x86-64/arm64, ARM64 kernel headers;
  no sysroot/runtime/device verification. Platform errno tables exist for
  Linux/Android/Emscripten/WASI/Darwin/BSD/Windows. macOS/BSD kqueue, Emscripten/lwIP,
  32-bit, io_uring->epoll error-fallback branch and generic non-x86 SIMD are not
  runtime-verified. Native Windows/MSVC, macOS and BSD runtime remain unverified. Crypto
  has no external audit.
- Linux `io_uring`/epoll are exercised in tests; core async io_uring completion path is
  NOT mirrored in SF readiness reactor/network. Windows Select is single-worker;
  `core/reactor_iocp.hpp` is experimental and not integrated into `HighloadWorker`.
  `poll`/`select` fallbacks are capacity-limited (`PollBackend<1024>`, `FD_SETSIZE`;
  Windows Select max 2046 worker connections).

## Benchmarks (one noisy host; indicative only)

Host for all reported numbers below: AMD Ryzen 9 7845HX (12C/24T, 24 logical CPUs),
Linux 7.3.4-300.fc45.x86_64, `powersave` governor, GCC 16.2.1 / Clang 23.1.6,
`-O3 -DNDEBUG`, 7 trials unless noted. Ratios are more reliable than absolute ns/op;
differences under ~5-8% are noise. Never present these as hardware limits.

### External STL alternatives (final 2026-12-31, `STRESS_REPORT.md` section 11; 2026-12-30 historical)

7 trials pinned to CPU 2 for `StressCompare`/`BenchAlloc`; Rust `rustc 1.100.1`; Abseil
HEAD (`flat_hash_map`/`InlinedVector<T,8>`), Boost 1.88 (`unordered_flat_map`/
`container::vector<T>`, no inline buffer), mimalloc static, Boost.Asio 1.88. Identical
deterministic inputs/checksums (`0x5c5f339f720a7864`, `0x8066daf0abfd7fed`,
`0x175db760ea74ce03`, `0xf9f46d5419f065c0`); `StressCompare.rs` reuses line/token buffers
and writes integers without intermediate `String`s (`fmt::Write`).

| Workload (median ns/op) | FTL core | STL release | Abseil | Boost | Rust std | FTL vs STL / Abseil / Boost / Rust |
|---|---:|---:|---:|---:|---:|---|
| `entity_sim` | **29.23** | 86.67 | 41.31 | 35.07 | 118.07 | 2.97x / 1.41x / 1.20x / 4.04x |
| `command_parse` | **40.05** | 52.11 | 47.10 | 41.31 | 54.27 | 1.30x / 1.18x / 1.03x / 1.36x |
| `vector_churn` | **4.06** | 4.25 | 4.59 | 4.38 | 4.14 | 1.05x / 1.13x / 1.08x / 1.02x |
| `map_churn` | **9.37** | 19.05 | 13.28 | 10.96 | 22.03 | 2.03x / 1.42x / 1.17x / 2.35x |

Verdict: FTL wins 4/4 vs STL/Abseil/Rust and is nominally faster on all four vs Boost, but
`command_parse` (40.05 vs 41.31 = 1.03x) is **parity/slight edge within ±5% run-to-run
noise** (previous clean run FTL 42.13 vs Boost 41.64; earlier A/B 38.86–39.68 vs
40.47–41.15); do not claim 1.35x or a guaranteed win. Geomean FTL ratio: **1.69x STL,
1.28x Abseil, 1.12x Boost, 1.90x Rust**. Rust std `HashMap` uses randomized SipHash-1-3
(DoS-resistant) vs fast hashes in FTL/Boost/Abseil; `Vec` near parity (4.14 vs 4.06);
tuned Rust with fast hasher/`itoa`/SSO likely closer (not measured). EASTL not measured.
Historical 2026-12-30 matrix (superseded): FTL 35.76/54.82/3.98/9.74; STL 85.70/50.03/4.36/
19.06; Abseil 41.55/46.71/4.57/13.49; Boost 34.92/40.75/4.30/10.86; Rust 116.19/53.91/4.19/
22.16; Boost was faster on entity_sim/command_parse (1.35x) then.

`BenchAlloc.cpp`, `BenchAsio.cpp`, `BenchNetScale.cpp` are standalone comparison sources
compiled by `Tools/run_external_compare.sh` / `Tools/run_net_scale.sh`, not CMake targets.

Allocator final 2026-12-31: `batch_churn` FTL `mt` 5.25, libc malloc 12.58, mimalloc 6.95
(FTL 2.4x faster than malloc; mimalloc inconsistent 5.45–6.95 across runs; previous clean
run 5.45 vs FTL 5.57); `single_churn` FTL 5.87, malloc 5.70, mimalloc 6.52 (FTL ~3% behind
malloc; prior 6.26/6.10/6.08). Identical checksums.

Loopback HTTP keep-alive (`BenchAsio`, 1500 ms after warmup, 0 errors, checksum
`0xd6ce69e12164b29d`, median of 3, unpinned noisy host): 4c/2w FTL 253,049 vs **Asio
266,620** (Asio 1.05x); 8c/4w FTL **406,493** vs Asio 379,488 (FTL 1.07x) — noisy parity,
not the main scalable benchmark.

Scalable separate-process HTTP keep-alive (`Tests/Bench/BenchNetScale.cpp` +
`Tools/run_net_scale.sh`, 3×1500 ms, byte-wise validation, checksum `0x7a4f9eebdb6f59ef`,
idle 0%, config workers/clients/connections/pipeline):

| Config | FTL epoll RPS | Asio RPS | epoll vs Asio | FTL io_uring RPS | io_uring vs Asio |
|---|---:|---:|---:|---:|---:|
| 2w/4ct/128c/p8 | 2,957,301 | 2,522,912 | **1.17x** | **3,231,995** (min 3,221,403, max 3,338,235) | **1.28x** |
| 4w/4ct/128c/p4 | 1,979,216 | 1,986,624 | 0.996x (Asio +0.4%, parity) | — | — |
| 8w/8ct/1024c/p1 | 889,420 | 878,046 | 1.013x (parity) | — | — |
| 16w/8ct/512c/p32 | 21,022,656 | 20,828,757 | 1.009x (parity) | 20,874,698 (2×1500) | parity |

2w/p8 p50/p99: epoll 305.67/669.74 µs, io_uring 287.87/524.03 µs, Asio 386.10/654.48 µs.
Target 1.5x over Asio NOT reached (max ~1.28x at 2w/p8 io_uring); 2.5–3.3M RPS target
reached. Caveats: same-host loopback, busy client CPU ~230–560%, not hardware limit; root
SF async not mirrored (core-only async completion); Windows Select single-worker; IOCP
experimental/unintegrated.

Reproduce external comparisons with `Tools/run_external_compare.sh` (respects `CXX`,
checks exit codes/`errors=0`/all workloads/checksums, skips missing optional deps, outputs
to `FTL_COMPARE_OUT` default `/tmp/ftl-compare`):

```sh
ABSL_PREFIX=/tmp/absl-install BOOST_ROOT=/path/boost_1_88_0 \
MIMALLOC_ROOT=/path/mimalloc FTL_COMPARE_TRIALS=7 FTL_COMPARE_CPU=2 \
CXX=g++ sh Tools/run_external_compare.sh
# Rust alone: rustc -O Tests/StressCompare.rs -o /tmp/stress_rust
# Scalable network benchmark: sh Tools/run_net_scale.sh
# Windows compatibility probe: FTL_WINE_BENCH_DIR="$PWD/build-wine" Tools/run_wine_bench.sh
# Script env: ABSL_PREFIX, BOOST_ROOT, MIMALLOC_ROOT, CXX (default g++), RUSTC,
# FTL_COMPARE_OUT (default /tmp/ftl-compare), FTL_COMPARE_TRIALS, FTL_COMPARE_CPU
# (optional taskset CPU). CI stays dependency-free.
# Direct variants: StressCompare.cpp -DSTRESS_VARIANT_CORE|SF|STL|ABSL|BOOST
# (+ -DSTRESS_LABEL='"..."'); BenchAlloc.cpp -DALLOC_VARIANT_FTL|MALLOC|MIMALLOC
# (+ ALLOC_LABEL); BenchAsio.cpp -DBENCH_HAVE_BOOST_ASIO=1 --impl ftl|asio
# [--ms 1500] [--clients 4] [--workers 2].
```

### Core/SF vs STL stress (`Tests/StressCompare.cpp`, 4 workloads, 7 trials, CPU-pinned)

2026-12-20 historical matrix: FTL core medians `entity_sim` 43.04, `command_parse` 49.38,
`vector_churn` 4.143, `map_churn` 10.75 ns/op. FTL core/SF LIGHT beat STL release on
`entity_sim` (1.95x/1.92x) and `map_churn` (1.73x/1.62x), parity on `vector_churn` and
`command_parse`; SF LIGHT within ~1-7% of core; SF MEDIUM/HARD add ~1.9-2.6x on
allocation/poisoning churn (~8-9% on preallocated entity sim). SF HARD is faster than STL
`_GLIBCXX_DEBUG` on 3/4 workloads but slower on `vector_churn` (9.696 vs 7.652 ns/op).
Release soft containment logs + safe fallback; raw double-free/invalid-free detection is
HARD-only; unchecked `find()->` still segfaults everywhere; core FTL ASan misses custom
allocator OOB. Latest external numbers above (section 11) are from 2026-12-31.

### Extreme suite (`Tests/Bench/`, `extreme_bench` / `extreme_bench_core`)

Run with `sh Tools/run_extreme_matrix.sh [speed|lto|size|sf|sanitize|freestanding|all]`
(default 15 trials, JSON output, checksum/ops gate). `extreme_bench` CLI: `--trials N`,
`--suite <name>`, `--case <name>`, `--json out.json`, `--mode LABEL`, `--list`,
`--require-mean X`/`--require-min X`; `--allow-few-trials` is development-only. Final
34-case core run (`extreme_bench_core --trials 15`, 2026-12-31): 33/34 wins, geomean
**1.540x**, arithmetic **1.668x**, min **0.984x** (`drv_bitmap_page_alloc`), max **4.330x**,
minbased 0.985x, checksums OK, threshold PASS. Honest parity/loss cases: `drv_bitmap_page_alloc`
0.984, `drv_irq_safe_log` 1.001, `torture_cache_murder` 1.002,
`torture_vector_churn_nontrivial` 1.023, `torture_hash_random_churn` 1.061,
`hl_rate_limiter_sliding` 1.059; average ~1.54x, not 2x. Pinned historical 33-case run
(7 trials, CPU 23): GCC O3 30/33 wins, mean 1.579x / geomean 1.465x; Clang O3 29/33 wins,
mean 1.504x / geomean 1.426x; GCC LTO mean 1.590x; GCC `-Os` mean 1.507x, Clang `-Oz`
mean 1.667x; SF LIGHT/MEDIUM/HARD GCC means 1.557/1.547/1.560x, Clang HARD 1.468x (HARD
`torture_sf_matrix` 0.397x/0.429x is expected check overhead). Suite is now **34 cases**
(SPSC/MPSC ring split) with topology pinning/AffinityGuard. Fairness: identical
inputs/RNG/checksums/ops both sides, STL idiomatic, FTL public API contributes integral
`ftl::Sort` radix path, Gfx benchmark-local hand-vectorized SIMD kernels (`HasAvx2()`
dispatch + scalar fallback) are not public API, shared JSON parser/slicing-by-8 CRC/bitmap/
IRQ/ring `std::thread` harness; near-parity controls (rings, mutex, bitmap, IRQ, cache
chase, wire codec) land ~0.95-1.05x. Average speedup is the target, not every-case wins.
Historical 33-case table: `README.md` / `STRESS_REPORT.md` section 10.

### Final math / algorithms / parallel (2026-12-31, GCC Release)

- MathBench runtime AVX2 vs scalar: dot 1.00x (GCC L2-bound; Clang earlier 3.58x), cross
  2.59x, normalize 9.12x, transform 1.36x, Mat4 2.02x, Ray-AABB 5.02x, Ray-triangle 3.78x,
  Perlin2D 13.04x, Fbm2D 22.20x, PBR 2.94x. Perlin/Fbm batch bit-exact scalar incl. FMA
  contraction (`-march=native`/`-mfma`), scalar fallback; `DotBlocks` tests added.
- AlgorithmsBench: sort 1k 1.73x, 10k 3.89x, 100k 3.44x vs `std::sort`; AVX2 sum 8.03x vs
  plain (stack-LSD radix for small integral `Sort`).
- ParallelBench (24 workers): light 10M 1.97x/2.32x/2.26x (Static/Dynamic/Guided), heavy
  10M 8.78x/11.91x/11.36x, light 100M 0.92x/0.94x/0.91x (memory-bound honest loss);
  ParallelSum 10M 1.60x, 100M 1.03x; executor start+stop 0.072 ms p50 / 0.094 ms p99;
  small arrays 1..4095 inline ratios 1.50/1.50/1.50/1.20/1.11/1.07/1.04, 4096 dispatch
  cliff ~103x; default `minParallelCount` 4096 with override and `FTL-MT-06` warning
  dedup per call site. Previous 4-worker run is historical (2026-12-30).

Crypto throughput and size-build tables are in `README.md` / `CRYPTO_AUDIT.md` (crypto
still experimental; OpenSSL comparison honest: FTL behind on ChaCha20-Poly1305, AES-GCM,
SHA-512, SHA3; historical same-process C10K/ReactorBench numbers are kept as 2026-12-30
historical record).

## Pitfalls checklist before editing

- Core release files (`ftl.hpp`, `core/*`, `random.hpp`, `convert.hpp`, `time.hpp`,
  SF-free `math/`, `hl.hpp`, `hf.hpp`, `mt_facade.hpp`, `osdev/*`) must not include SF
  headers (`config.hpp`, `contract*.hpp`, `diagnostics*`, `checks.hpp`, `alloc.hpp`, root
  SF containers/clock/scheduler/parallel/network/reactor) or use `std::`/CRT; run
  `Tests/audit_core_no_sf.sh` and `Tests/audit_no_stl.sh`. New OOP network/concurrency/
  facade headers stay SF-free; `core::net_facade` uses only core headers.
- Naming: no new PascalCase for types/containers/functions; core containers lowercase
  (`ftl::vector`, `string`, `deque`, `list`, `hashMap`); keep SF legacy aliases.
  Random: use `ftl::rng::*` for low-level, `ftl::random<T>` for OOP; never reintroduce
  `ftl::random::` namespace.
- Network layers: `ftl::net::server` (packet session, `core/net_facade.hpp`) vs
  `ftl::net::Server<Handler>` (reactor HighloadServer, `core/network.hpp`) vs
  `ftl::hl::server`/`ftl::hf::server` wrappers. `server.set` on Highload applies on next
  `start()`; packet-session `server.set` mutates impl settings under lock and `workers(0)`
  means 1; packet-session `stop()` discards queued received packets. Crypto envelopes are
  not TLS; hash modes are integrity only and AEAD needs both sides keyed with 32-byte key;
  never claim production TLS.
- `mt::vector`/SF `Locked` locks are non-recursive: no nested `edit`/`view`/`WithLock`.
  `mt::pool` (bound callable executor) is not `mt::workerPool` (facade) nor
  `mt::ThreadPool` (backend); `hl::pool`/`hf::pool` wrap `workerPool`.
- Threading: `FTL_CORE_CUSTOM_ALLOC`/`FTL_NO_TLS`/`FTL_KERNEL_MODE` exist for kernel/RTOS
  ports; kernel code must use local heap/`osdev` allocators, no pthread/TLS/sockets/
  reactor; core `mt` allocator/TLS is user-mode oriented.
- Changing containers/allocator: run Debug+Release LIGHT/MEDIUM/HARD, `soft_contain_test`,
  `core_test`, `containers_test`, `string_test`, ASan/UBSan + TSan; update alias/OOM/
  quarantine probes. Keep 16 B `ftl::string` ABI/layout stable (squeeze uses same layout).
  `core/reactor_iocp.hpp` is experimental and must not be presented as integrated.
- Changing network/reactor/facades: run `reactor_test`, `highload_test`, `network_test`,
  `socket_test`, `net_facade_test`, `mt_facade_test`, `hl_hf_test`, `c_api_test`,
  site smoke workers=1/4, ASan/UBSan/TSan; cover half-close, partial-consume pipelining,
  timeouts, backpressure, fd cleanup, restart, concurrent send/stop.
- Changing protocol layer: keep `protocol/` zero-STL/CRT, no virtual/RTTI/exceptions,
  lowercase-first new names with legacy aliases; POSIX tests are under `if(UNIX)` with
  `FTL_BUILD_PROTOCOL_TESTS` (default ON) and MinGW runtime is unverified. Protocol
  TLS/HTTP/QUIC remain experimental, not externally audited and not production security
  boundaries; do not claim RSA/ECDSA/TLS 1.2, OCSP/CRL/HRR, HTTP/3 client, QUIC
  workers/migration/0-RTT/Retry/push, or HTTP/2 push/streaming response API. `httpsServer`
  serves h2 via ALPN; `http2Server` is h2c. `httpServer::stop()` hard-closes active h2/TLS
  without graceful GOAWAY/close_notify drain; keep static h2 limits (4 MiB file / 16 MiB
  buffered / 4 large / 16 streams). TSan full matrix has pre-existing core/network races
  documented honestly (protocol tests are off in the nested safety passes).
- Changing crypto: run `CryptoVectorTest`, `CryptoTest`, `CryptoAdvancedTest`,
  `crypto_reference_check.py`, forced-scalar/software-AES builds, strict-aliasing/LTO;
  never add secret-dependent branches/early exits; wipe keys/state on failure/reset/dtors;
  caller buffers are not auto-wiped; Argon2 workspace bytewise.
- Changing OSDev/net/POSIX-IPC paths: test `osdev_test`, `osdev_backend_test`,
  `osdev_backend_test` C API smoke (`BufferTooSmall`, reserved workers/backlog
  `NotSupported`), non-Linux guards (`FTL_NET_FACADE_POSIX_IPC=0`), aligned realloc/free
  semantics, and freestanding `-nostdlib`/no-SSE kernel flags.
- Changing platform/tests: MinGW tests use fork-free child re-exec
  (`Tests/PlatformTestSupport.hpp`); do not use POSIX-only test APIs unguarded; MSVC
  benchmarks skipped; `no_crt_audit` skipped under sanitizer flags.
- Site: never add comments to `site/*.js`, `site/*.html`, `site/server.cpp`; no CDN;
  docs data lives in `site/docs-data.js`/`site/app.js`/`site/learn-data.js`; keep EN/RU
  pairs balanced. Do not touch `PROJECT.md`/`AGENTS.md` as tracked files (ignored, local).
- Benchmark reports: one noisy host; quote accepted/connected, RPS, p50/p99/p999, RSS,
  CPU for network; identify historical vs current suite cases; include fairness notes and
  honest parity/loss cases (`command_parse` vs Boost is parity/slight edge within ±5%
  noise, not 1.35x; mimalloc batch fluctuates 5.45–6.95; BenchAsio loopback is noisy
  parity; BenchNetScale target 1.5x over Asio NOT reached, max ~1.28x; Rust SipHash-1-3
  caveat; EASTL not measured), never claim universal wins.

## Links

- `README.md` — overview, build, API highlights, full benchmark tables, status/limits.
- `STRESS_REPORT.md` — core/SF/STL stress methodology, safety matrix, platform analysis
  (section 9), extreme suite fairness (section 10), external alternatives (section 11).
- `CRYPTO_AUDIT.md` — vector coverage, constant-time/wipe audit, reproduce commands,
  honest crypto limitations.
- `C-api/README.md` — C ABI layout, networking/crypto semantics, OSDev backend notes.
- `osdev/README.md` — freestanding toolkit modules, HAL tables, kernel flags.
- `site/` — bilingual EN/RU documentation site source (GitHub Pages
  `https://kaban24.github.io/FreellFTL/`), served by `site/server.cpp`.
- `Tests/Bench/` — `BenchHarness.hpp`/`BenchMain.cpp`, suite modules, `BenchAlloc.cpp`,
  `BenchAsio.cpp`, `BenchNetScale.cpp`, `BenchTiered.cpp`; `Tools/run_external_compare.sh`,
  `Tools/run_net_scale.sh`, `Tools/run_wine_bench.sh` and matrix scripts.
- `Examples/` — `QuickStart`, `Calculator`, `Battleship`, `MiniGame`, `LocalhostDemo`,
  `OopConcurrency`, `OopNetwork`, `Examples/C-api/demo.c`, `Examples/kernel/`
  (`ftl_kernel_demo.cpp`, `ftl_kernel_server.cpp`, `qemu_init.cpp`).
