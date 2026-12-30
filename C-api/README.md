# FTL C API (`C-api/`)

Stable C ABI for FTL: low-level runtime, containers, crypto, packet networking,
multithreading and OS development callbacks. The headers are C11-compatible,
the implementation is C++20 compiled without STL, CRT runtime constructors,
exceptions, RTTI or virtual dispatch, and the resulting static library is
`ftl_c`.

## Layout

| Header | Contents |
|---|---|
| `ftlC.h` | Umbrella header including every module. |
| `types.h` | `ftlStatus`, API version helpers, status names. |
| `memory.h` | Allocator entry points (`ftlAlloc`/`ftlFree`/`ftlRealloc`), stats, validation. |
| `buffer.h` | Owning byte buffer `ftlBuffer` and binary-safe `ftlString`. |
| `containers.h` | Generic `ftlVector`, string map `ftlHashMap`, byte ring `ftlRingBuffer`. |
| `crypto.h` | SHA-256, SHA-512, BLAKE3, CSPRNG, hex/Base64, AES-256-GCM, ChaCha20-Poly1305. |
| `net.h` | Packet-session `ftlNetServer`, endpoint `ftlNetConnect`, `ftlNetPacket`. |
| `mt.h` | Real worker pool `ftlWorkerPool` over `ftl::mt::ThreadPool`, plus `ftlMutex` and `ftlThread`. |
| `os.h` | OSDev callback tables (`ftlOsBackend`), platform object, time/console helpers. |
| `fs.h` | File read/write/append, stat, remove, rename, mkdir. |

All names use lowerCamelCase (`ftlNetServerStart`, `ftlCryptoAlgorithmSha256`).
Opaque handles are created and destroyed explicitly; no C++ types cross the
ABI. Errors are returned through `ftlStatus`, with `ftlStatusName()` for
diagnostics.

## Build

The library is built by the top-level CMake project when `FTL_BUILD_C_API=ON`
(default):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DFTL_BUILD_TESTS=ON
cmake --build build --target ftl_c c_api_test c_api_demo
ctest --test-dir build -R c_api --output-on-failure
```

Link a C application with `ftl_c` (and `Threads::Threads` / `${CMAKE_DL_LIBS}`
as provided by the CMake target; on Windows link `synchronization bcrypt ws2_32`).

## Networking

`ftlNetServer` is a real packet session endpoint:

- `ftlProtocolTcp`, `ftlProtocolUdp` and `ftlProtocolIpc` (Unix domain stream
  sockets on POSIX/Linux) are implemented.
- `ftlProtocolTls`, `ftlProtocolHttps`, `ftlProtocolHttp`, `ftlProtocolQuic`,
  `ftlProtocolWs`, `ftlProtocolWss` are reserved and return
  `ftlStatusNotSupported`.
- TCP/UDP/IPC payloads use the FTL frame format (16-byte header with CRC32).
- Optional packet crypto is self-describing: hash modes (`sha256`, `sha512`,
  `blake3`) append and verify a digest; AEAD modes (`aes256Gcm`,
  `chacha20Poly1305`) use a 32-byte key and 12-byte nonce (a random nonce is
  generated on send when none is supplied). The receiver must configure the
  same key on its packet handle before waiting.
- Accepted peers are returned by `ftlNetServerPeer()`; `ftlNetServerWaitAny()`
  fills the sender endpoint.

Example flow:

```c
ftlNetServer* server = ftlNetServerCreate();
ftlNetServerSetIp(server, "127.0.0.1");
ftlNetServerSetPort(server, 0);
ftlNetServerSetProtocol(server, ftlProtocolTcp);
ftlNetServerStart(server);

ftlNetConnect* target = ftlNetConnectCreate();
ftlNetConnectSetIp(target, "127.0.0.1");
ftlNetConnectSetPort(target, ftlNetServerBoundPort(server));
ftlNetConnectSetProtocol(target, ftlProtocolTcp);

ftlNetPacket* packet = ftlNetPacketCreate();
ftlNetPacketSetData(packet, "hello", 5);
ftlNetServerSend(client, target, packet);
```

## OSDev backend

`ftlOsBackend` mirrors the C++ `ftl::osdev::backend` callback tables:
allocation, synchronization, threads, time, console and network driver
callbacks (`tx`, `rx`, `poll`, `close`). `ftlOsPlatformUseHostBackend()` installs
the Linux/userspace default; `ftlOsPlatformUseFreestandingBackend()` installs
the zero-CRT freestanding default backed by a caller-supplied arena;
`ftlOsPlatformSetBackend()` accepts custom driver callbacks. The platform
helpers (`ftlOsPlatformAlloc/Free`, `ftlOsPlatformSync*`,
`ftlOsPlatformThread*`, `ftlOsPlatformNowNs/SleepNs`,
`ftlOsPlatformConsoleWrite`) dispatch through the installed table.
`ftlOsNetServer` wraps the driver-bound framed network server
(`ftl::osdev::netFacade`): set a driver binding, start, send typed packets and
wait/check packets with endpoint filtering. Payloads are bounded by `mtu` and
`maxFrame`; with a small output buffer, wait/check preserve the queued packet
and report its required size (`ftlStatusBufferTooSmall` / `outLength`). The
OSDev network server is single-threaded with a fixed 4-frame receive queue:
`ftlOsNetServerSetWorkers` and `SetBacklog` always return
`ftlStatusNotSupported` (fixed single-threaded 4-frame queue). FTL logic on
top of the network callbacks lives in `osdev/net_facade.hpp`.
