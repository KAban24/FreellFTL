# FTL for AI agents (compact contract)

FTL = **Freestanding Template Library**: C++20, header-first, Apache-2.0, beta `v0.6.1-beta`
(CMake project `VERSION 0.6.1`; C ABI version macros `0.7.0`). Read this first; do not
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
`server.set`, `ftl::hl::server`, `ftl::hf::pool`). Legacy PascalCase low-level APIs remain
available unless noted. Do not introduce new PascalCase names.

Random namespace migration: low-level `ftl::random::*` moved to `ftl::rng::*`
(`Random`, `ThreadRandom`, `TokenString`, `SecureBytes`, `FillRandom`, ...);
`ftl::random<T>` is the class template. No `ftl::random::` namespace exists.

## Hard rules (non-negotiable)

- C++20; `-fno-exceptions -fno-rtti` project-wide (MSVC `/EHs-c- /GR-`); no `virtual`,
  no RTTI, no exceptions in library/app code. Polymorphism is static/templates/switch.
- **Zero `std::` and zero C++ standard headers** outside `Tests/` and the opt-in boundary
  header `Bridge/StlBridge.hpp`. OS/POSIX headers are only allowed in hosted OS/socket
  paths; freestanding core paths must stay raw-syscall/guard clean. `Tests/audit_no_stl.sh`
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
| Core containers | `core/containers.hpp` umbrella; `core/vector.hpp`, `core/linear.hpp`, `core/string.hpp`, `core/deque.hpp`, `core/list.hpp`, `core/hash_map.hpp`, `core/optional.hpp`, `core/array.hpp`, `core/span.hpp`, `core/ring_buffer.hpp`, `core/ptr.hpp` | `ftl::vector<T>`, `ftl::linear<T,2|3>` (contiguous 2D/3D), `ftl::string` (16 B, 15-char SSO, inline byte 15 NUL invariant, embedded NUL forces heap, binary-safe), `deque`, `list`, `hashMap` (tombstone-free backward-shift, `Entry{key,value}`), `optional`, `array`, `span`, `ringBuffer`; `uniquePtr`/`sharedPtr`/`weakPtr`, `make_unique`/`make_unique_array`/`make_shared`; raw unchecked fast paths, bool/nullptr failures, OOM leaves destination unchanged |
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

## New OOP facades (v0.6.1)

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
- Backends: epoll (Linux primary), io_uring (Linux), kqueue (BSD/macOS guarded), poll/select
  fallback; `DetectBestBackend()`/`BestReactorBackend`; each worker owns its Reactor/eventfd/
  timer heap/slots/buffer pool/SO_REUSEPORT listener; built-in keep-alive, header/body/
  read/write/processing/idle/slowloris deadlines, backpressure, zero-copy `FrameDecoder`
  `FrameView` payloads. Never hand-roll epoll for app servers; keep pool caps bounded.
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
| `FTL_SAFETY_COMPILE` | `OFF` | Force SF HARD + `FTL_SAFETY_COMPILE=1` + nested memory/thread sanitizer test passes target `ftl_safety_compile` (also ALL) |
| `FTL_ENABLE_SANITIZERS` | `OFF` | ASan+UBSan for CMake test targets (`-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all`); TSan separate, never mixed with ASan |
| `FTL_OPTIMIZE_FOR_SIZE` | `OFF` | GCC `-Os` / Clang `-Oz` + LTO |
| `FTL_SIMD_LEVEL` | `AVX2` | `SCALAR` (defines FTL_SIMD_MAX_LEVEL=0 + disable macros), `SSE2` (level 1), `AVX2` (level 2); invalid rejected |
| `FTL_BUILD_TESTS` | `ON` | CMake tests/audits |
| `FTL_BUILD_EXAMPLES` | `ON` | `site_server`, `mini_game`, `localhost_demo`, `quickstart`, `calculator`, `battleship`, `battleship_stl`, `oop_concurrency`, `oop_network`, `c_api_demo` (as available) |
| `FTL_BUILD_BENCHMARKS` | `OFF` | Bench targets; skipped with status message on MSVC |
| `FTL_BUILD_C_API` | `ON` | Enables C language and builds `ftl_c`, `c_api_test`, `c_api_demo` |

- **CTest in Release Linux (default options): 55 targets** — includes core
  (`core_containers_test`, `linear_test`, `core_network_test`, `core_crypto_test`,
  `random_test`, `convert_test`, `time_sleep_test`, `concurrency_test`), new
  (`net_facade_test`, `mt_facade_test`, `osdev_backend_test`, `hl_hf_test`, `c_api_test`),
  legacy/SF (`allocator*`, `mt*`, `core_test`, `containers_test`, `string_test`,
  `safety_test`, `soft_contain_test`, `forensics_test`, `crypto_vector_test` 172,304 checks,
  `stl_bridge_test`, ...), and audits/probes (`freestanding_probe`, `platform_matrix_test`,
  `no_stl_audit`, `core_no_sf_audit`, `no_crt_audit`). Sanitizer/flag builds skip
  `no_crt_audit` (sanitizers inject init/fini arrays).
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

- **Linux x86-64 usermode: runtime-verified** (GCC 16.2, Clang 23.1; Debug/Release, strict
  `-Werror`, sanitizers, audits, SIMD/SF matrices, QEMU old-CPU fallback runs). Only host
  runtime fully verified.
- **Windows x86-64: compile-verified only** through full MinGW-w64 cross-build with GCC
  and Clang (all targets, zero errors/warnings; not in hosted CI); Windows runtime tests not
  run. **MSVC**: guarded and statically analyzed (limits/contract overflow fallback,
  mem/atomic helpers, Win32 clock/nanosleep, `__fastfail`, `FTL_OFFSETOF`, `NOMINMAX`/
  `_WIN32_WINNT`, CMake `/Zc:preprocessor /Zc:__cplusplus /utf-8`, `advapi32`, clang-cl
  syntax probes, ARM64 barriers), but native MSVC build/runtime is **not verified** and
  needs a fresh Windows build log. Benchmarks are skipped on MSVC.
- **Kernel modules**: x86-64 host kernel build + QEMU load/self-test/unload verified with
  GCC and Clang; no live-host `insmod`, no device/GKI tree test.
- **Cross-target static checks** (`Tools/platform_matrix.sh`): freestanding core syntax
  passes Linux aarch64/armv7/riscv64, Android aarch64/armv7, wasm32, Darwin x86-64/arm64,
  ARM64 kernel headers; no sysroot/runtime/device verification. macOS/BSD kqueue,
  Emscripten/lwIP, 32-bit, io_uring->epoll error-fallback branch and generic non-x86 SIMD
  are not runtime-verified. Crypto has no external audit.
- Linux `io_uring`/epoll are exercised in tests; `poll`/`select` fallbacks are
  capacity-limited (`PollBackend<1024>`, `FD_SETSIZE`).

## Benchmarks (one noisy host; indicative only)

Host for all reported numbers below: AMD Ryzen 9 7845HX (12C/24T, 24 logical CPUs),
Linux 7.3.4-300.fc45.x86_64, `powersave` governor, GCC 16.2.1 / Clang 23.1.6,
`-O3 -DNDEBUG`, 7 trials unless noted. Ratios are more reliable than absolute ns/op;
differences under ~5-8% are noise. Never present these as hardware limits.

### External STL alternatives (2026-12-30, `STRESS_REPORT.md` section 11)

7 trials pinned to CPU 2 for `StressCompare`/`BenchAlloc`; Rust `rustc 1.100.1`; Abseil
HEAD (`flat_hash_map`/`InlinedVector<T,8>`), Boost 1.88 (`unordered_flat_map`/
`container::vector<T>`, no inline buffer), mimalloc static, Boost.Asio 1.88. Identical
deterministic inputs/checksums (`0x5c5f339f720a7864`, `0x8066daf0abfd7fed`,
`0x175db760ea74ce03`, `0xf9f46d5419f065c0`); `StressCompare.rs` reuses line/token buffers
and writes integers without intermediate `String`s (`fmt::Write`).

| Workload (median ns/op) | FTL core | STL release | Abseil | Boost | Rust std | FTL vs STL / Abseil / Boost / Rust |
|---|---:|---:|---:|---:|---:|---|
| `entity_sim` | 35.76 | 85.70 | 41.55 | **34.92** | 116.19 | 2.40x / 1.16x / 0.98x / 3.25x |
| `command_parse` | 54.82 | 50.03 | 46.71 | **40.75** | 53.91 | 0.91x / 0.85x / 0.74x / 0.98x |
| `vector_churn` | **3.98** | 4.36 | 4.57 | 4.30 | 4.19 | 1.10x / 1.15x / 1.08x / 1.05x |
| `map_churn` | **9.74** | 19.06 | 13.49 | 10.86 | 22.16 | 1.96x / 1.39x / 1.12x / 2.28x |

Honest verdict: FTL wins `vector_churn` and `map_churn`; Boost beats FTL on `entity_sim`
(34.92 vs 35.76 = 1.02x) and `command_parse` (40.75 vs 54.82 = 1.35x); STL (50.03) and
Abseil (46.71) also beat FTL on `command_parse`, while Rust is near parity there
(53.91 vs 54.82 = 1.02x faster). FTL uses `ftl::string`/`ftl::conv::ToChars`/`TryParse`;
STL/Abseil/Boost use `std::string`/`std::to_chars`/`std::from_chars`. Geomean FTL ratio:
1.47x STL, 1.12x Abseil, 1.66x Rust, **0.97x Boost** (Boost ~1.03x faster overall). No
universal winner.

`BenchAlloc.cpp`/`BenchAsio.cpp` are standalone comparison sources compiled by
`Tools/run_external_compare.sh`, not CMake targets.

Allocator pair (`Tests/Bench/BenchAlloc.cpp`, median ns/op lower better, identical
checksums): `batch_churn` FTL `mt` 5.99, libc malloc 12.78, **mimalloc 4.54** (FTL 2.13x
faster than malloc; mimalloc 1.32x faster than FTL); `single_churn` FTL 6.30, **malloc
5.79**, mimalloc 5.81 (malloc 1.09x / mimalloc 1.08x faster than FTL).

Loopback HTTP keep-alive (`Tests/Bench/BenchAsio.cpp`, 1500 ms after 200 ms warmup, common
POSIX blocking client, 51-byte GET / 64-byte keep-alive response, 0 errors, checksum over
received bytes `0xd6ce69e12164b29d`, unpinned, median of 3 repeats per config): 4 clients/
2 workers FTL `HighloadServer` 182,856 RPS vs **Boost.Asio 286,082 RPS** (1.57x); 8
clients/4 workers FTL 323,833 vs **Asio 404,314** (1.25x). Asio uses epoll with
`tcp::no_delay(true)`, 5 s send/recv timeouts, `alignas(64)` per-client stats. Reproduce
all external comparisons with `Tools/run_external_compare.sh` (respects `CXX`, checks exit
codes/`errors=0`/all workloads/checksums, skips missing optional deps, no network, outputs
to `FTL_COMPARE_OUT` default `/tmp/ftl-compare`):

```sh
ABSL_PREFIX=/tmp/absl-install BOOST_ROOT=/path/boost_1_88_0 \
MIMALLOC_ROOT=/path/mimalloc FTL_COMPARE_TRIALS=7 FTL_COMPARE_CPU=2 \
CXX=g++ sh Tools/run_external_compare.sh
# Rust alone: rustc -O Tests/StressCompare.rs -o /tmp/stress_rust
# Script env: ABSL_PREFIX, BOOST_ROOT, MIMALLOC_ROOT, CXX (default g++), RUSTC,
# FTL_COMPARE_OUT (default /tmp/ftl-compare), FTL_COMPARE_TRIALS, FTL_COMPARE_CPU
# (optional taskset CPU). CI stays dependency-free.
# Direct variants: StressCompare.cpp -DSTRESS_VARIANT_CORE|SF|STL|ABSL|BOOST
# (+ -DSTRESS_LABEL='"..."'); BenchAlloc.cpp -DALLOC_VARIANT_FTL|MALLOC|MIMALLOC
# (+ ALLOC_LABEL); BenchAsio.cpp -DBENCH_HAVE_BOOST_ASIO=1 --impl ftl|asio
# [--ms 1500] [--clients 4] [--workers 2].
```

### Core/SF vs STL stress (`Tests/StressCompare.cpp`, 4 workloads, 7 trials, CPU-pinned)

2026-12-20 historical matrix (current external run above): FTL core medians: `entity_sim`
43.04, `command_parse` 49.38, `vector_churn` 4.143,
`map_churn` 10.75 ns/op. FTL core/SF LIGHT beat STL release on `entity_sim` (1.95x/1.92x)
and `map_churn` (1.73x/1.62x), parity on `vector_churn` and `command_parse`; SF LIGHT within
~1-7% of core; SF MEDIUM/HARD add ~1.9-2.6x on allocation/poisoning churn (~8-9% on
preallocated entity sim). SF HARD is faster than STL `_GLIBCXX_DEBUG` on 3/4 workloads but
slower on `vector_churn` (9.696 vs 7.652 ns/op). Release soft containment logs + safe
fallback; raw double-free/invalid-free detection is HARD-only; unchecked `find()->` still
segfaults everywhere; core FTL ASan misses custom allocator OOB.

### Extreme suite (`Tests/Bench/`, `extreme_bench` / `extreme_bench_core`)

Run with `sh Tools/run_extreme_matrix.sh [speed|lto|size|sf|sanitize|freestanding|all]`
(default 15 trials, JSON output, checksum/ops gate). `extreme_bench` CLI: `--trials N`,
`--suite <name>`, `--case <name>`, `--json out.json`, `--mode LABEL`, `--list`,
`--require-mean X`/`--require-min X`; `--allow-few-trials` is development-only. Pinned historical 33-case run (7
trials, CPU 23): GCC O3 30/33 wins, mean 1.579x / geomean 1.465x; Clang O3 29/33 wins,
mean 1.504x / geomean 1.426x; GCC LTO mean 1.590x; GCC `-Os` mean 1.507x, Clang `-Oz`
mean 1.667x; SF LIGHT/MEDIUM/HARD GCC means 1.557/1.547/1.560x, Clang HARD 1.468x (HARD
`torture_sf_matrix` 0.397x/0.429x is expected check overhead). Suite is now **34 cases**
(SPSC/MPSC ring split) with topology pinning/AffinityGuard; README table/summaries keep the
33-case historical record. Fairness: identical inputs/RNG/checksums/ops both sides, STL
idiomatic, FTL public API contributes integral `ftl::Sort` radix path, Gfx benchmark-local
hand-vectorized SIMD kernels (`HasAvx2()` dispatch + scalar fallback) are not public API,
shared JSON parser/slicing-by-8 CRC/bitmap/IRQ/ring `std::thread` harness; near-parity
controls (rings, mutex, bitmap, IRQ, cache chase, wire codec) land ~0.95-1.05x. Average
speedup is the target, not every-case wins. Full 33-case table: `README.md` / `STRESS_REPORT.md`
section 10; highload reactor benchmark (~0.95M RPS C1K/8 workers, ~0.73M RPS C10K/8 workers
loopback, same process) is indicative and capacity-limited for poll/select; crypto
throughput and size-build tables are in `README.md` / `CRYPTO_AUDIT.md` (crypto still
experimental; OpenSSL comparison honest: FTL behind on ChaCha20-Poly1305, AES-GCM, SHA-512,
SHA3).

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
  quarantine probes.
- Changing network/reactor/facades: run `reactor_test`, `highload_test`, `network_test`,
  `socket_test`, `net_facade_test`, `mt_facade_test`, `hl_hf_test`, `c_api_test`,
  site smoke workers=1/4, ASan/UBSan/TSan; cover half-close, partial-consume pipelining,
  timeouts, backpressure, fd cleanup, restart, concurrent send/stop.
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
  losses (command_parse, mimalloc batch, Asio loopback), never claim universal wins.

## Links

- `README.md` — overview, build, API highlights, full benchmark tables, status/limits.
- `STRESS_REPORT.md` — core/SF/STL stress methodology, safety matrix, platform analysis
  (section 9), extreme suite fairness (section 10), external alternatives (section 11).
- `CRYPTO_AUDIT.md` — vector coverage, constant-time/wipe audit, reproduce commands,
  honest crypto limitations.
- `C-api/README.md` — C ABI layout, networking/crypto semantics, OSDev backend notes.
- `osdev/README.md` — freestanding toolkit modules, HAL tables, kernel flags.
- `site/` — bilingual EN/RU documentation site source (GitHub Pages
  `https://kaban24.github.io/FTL/`), served by `site/server.cpp`.
- `Tests/Bench/` — `BenchHarness.hpp`/`BenchMain.cpp`, suite modules, `BenchAlloc.cpp`,
  `BenchAsio.cpp`, `BenchTiered.cpp`; `Tools/run_external_compare.sh` and matrix scripts.
- `Examples/` — `QuickStart`, `Calculator`, `Battleship`, `MiniGame`, `LocalhostDemo`,
  `OopConcurrency`, `OopNetwork`, `Examples/C-api/demo.c`, `Examples/kernel/`
  (`ftl_kernel_demo.cpp`, `ftl_kernel_server.cpp`, `qemu_init.cpp`).
