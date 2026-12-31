const TELEGRAM_URL = "https://t.me/kaban2402";
const STORAGE_LANG = "ftl.lang";
const STORAGE_THEME = "ftl.theme";
const STORAGE_LEARN = "ftl.learn.level";

const B = (en, ru) => ({ en, ru });
const N = (v, cls) => ({ v: v, cls: cls || "num" });
const T = (tag, text) => ({ tag: tag, text: text });
const HN = (en, ru) => ({ en: en, ru: ru, num: true });

const I18N = {
  en: {
    "meta.index.title": "FTL — Freestanding Template Library · v0.6.3-beta",
    "meta.docs.title": "FTL — Freestanding Template Library · docs",
    "meta.benchmarks.title": "FTL — Freestanding Template Library · benchmarks",
    "meta.lab.title": "FTL — Freestanding Template Library · 3D lab",
    "meta.roadmap.title": "FTL — Freestanding Template Library · roadmap",
    "meta.community.title": "FTL — Freestanding Template Library · test and report",
    "meta.learn.title": "FTL — Freestanding Template Library · learn",
    "a11y.skip": "Skip to content",
    "brand.sub": "Freestanding Template Library · v0.6.3-beta",
    "nav.index": "Overview",
    "nav.docs": "Docs",
    "nav.learn": "Learn",
    "nav.benchmarks": "Benchmarks",
    "nav.lab": "3D Lab",
    "nav.roadmap": "Roadmap",
    "nav.community": "Community",
    "ui.lang": "Switch language",
    "ui.theme": "Toggle theme",
    "ui.menu": "Menu",
    "ui.copy": "Copy",
    "ui.copied": "Copied",
    "crumbs.ftl": "FTL",
    "footer.about": "FTL — Freestanding Template Library (v0.6.3-beta): header-first C++20 runtime with two release paths — core ftl.hpp + ftl_core (ftl::vector, ftl::string, ftl::deque, ftl::list, ftl::hashMap, zero SF checks, contracts or logs) and optional ftl_sf.hpp + ftl SF layer (checked containers, smart pointers, bilingual EN/RU diagnostics, contracts, Scheduler/parallel; Debug fail-fast trap and layer/namespace advisor SF-LAYER-XX, Release SF holds bugs via soft containment for stability so the program stays alive). Includes print/input, conversion/random/time helpers, highload reactor server, algorithms, experimental crypto with 172304-check vector audit, native syscalls, OS wrappers, math and an integrated experimental protocol layer (HTTP/1.1, HTTP/2, HTTP/3/QUIC, TLS 1.3, WebSocket/WSS, DNS, Redis, MQTT; 14 POSIX protocol tests, experimental). Zero STL/CRT in library and app code (Tests and opt-in Bridge/StlBridge.hpp may use std). Verified on Linux x86-64 usermode. Repository references: README.md, FOR_LLM.md, CRYPTO_AUDIT.md and STRESS_REPORT.md.",
    "footer.manual": "Manual",
    "footer.project": "Project",
    "footer.telegram": "Telegram",
    "footer.status": "Status",
    "footer.st1": "Beta v0.6.3-beta · C++20 · -fno-exceptions -fno-rtti",
    "footer.st2": "Verified: Linux x86-64 usermode",
    "footer.st3": "Crypto: experimental, unaudited",
    "footer.copy": "FTL engineering manual",
    "footer.host": "Measurements: one noisy host · indicative only",
    "index.title": "FTL — Freestanding Template Library · v0.6.3-beta",
    "index.lead": "FTL — Freestanding Template Library (beta v0.6.3-beta): Python-like developer simplicity with two release paths. Core max-speed path: #include \"ftl.hpp\" and link ftl_core — pure ftl:: with lowercase-first containers ftl::vector, ftl::string, ftl::deque, ftl::list, ftl::hashMap, print/input, conv/random/time helpers, core ftl::net networking and ftl::crypto, zero SF checks, contracts or logs. Optional SF crutch: ftl_sf.hpp + ftl adds checked containers, contracts, bilingual EN/RU diagnostics and Scheduler/parallel for prototypes, debugging and stable Release builds — Debug fails fast with ftl::Trap() and installs the layer/namespace advisor (SF-LAYER-01..12); Release SF holds bugs via soft containment for stability with EN/RU logs, false returns, thread-local OOB sink and ignored double-free so the program stays alive. Strict compile-time profile: cmake -DFTL_SAFETY_COMPILE=ON forces SF_SAFETY_LEVEL_HARD, defines FTL_SAFETY_COMPILE=1 and runs two nested Debug HARD sanitizer passes (memory ASan+UBSan+LSan, threads TSan, 54 tests each; protocol tests off). Includes algorithms, experimental crypto with a 172304-check vector audit, native syscalls, OS wrappers and single-precision math. Zero STL/CRT in library and app code. v0.6.3-beta integrates an experimental protocol layer (HTTP/1.1, HTTP/2, HTTP/3/QUIC, TLS 1.3, WebSocket/WSS, DNS, Redis, MQTT; 14 POSIX protocol tests, 69 default CTest targets, lowercase-first APIs, honest limits). Engineering manual and status report, not a product landing page.",
    "index.meta.verified": "Linux x86-64 usermode verified",
    "index.meta.crypto": "Crypto + protocol TLS: experimental, unaudited",
    "index.meta.beta": "Beta v0.6.3-beta",
    "index.eyebrow.features": "Core advantages",
    "index.sec.features": "What FTL gives you",
    "index.note.features": "Concrete engineering properties with links to the detailed manual pages. No marketing claims.",
    "index.eyebrow.status": "Status",
    "index.sec.status": "Project status",
    "index.note.status": "What is in tree, what has been executed on the verification host, and what remains experimental or unverified.",
    "index.eyebrow.start": "Start here",
    "index.sec.quick": "Quick start",
    "index.note.quick": "Core quick start with one include: copy quickstart.cpp using ftl.hpp and link CMake target ftl_core (mirrors Examples/QuickStart.cpp; core ftl::vector, ftl::string, ftl::conv, ftl::random, ftl::time::sleep::nano). CMake builds both ftl_core (zero SF) and ftl (optional SF layer); add ftl_sf.hpp only when you want SF checks, contracts, diagnostics, layer advisor or Scheduler/parallel. SF Debug = auto HARD fail-fast, Release = auto MEDIUM soft containment stability (Release SF holds bugs and keeps the program alive); optional -DSF_SAFETY_LEVEL=LIGHT|MEDIUM|HARD. Strict compile-time profile: cmake -S . -B build-safety -DFTL_SAFETY_COMPILE=ON; cmake --build build-safety -j forces SF_SAFETY_LEVEL_HARD, defines FTL_SAFETY_COMPILE=1 on ftl_core/ftl and runs ftl_safety_compile (nested Debug HARD memory ASan+UBSan+LSan and threads TSan passes, 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF).",
    "index.cap.cmake": "Configure ftl_core + ftl, tests, or the FTL_SAFETY_COMPILE two-pass profile",
    "index.cap.program": "Core quick start (ftl.hpp + ftl_core): ftl::vector, ftl::string, print, conv, random, time",
    "index.eyebrow.arch": "Namespaces and headers",
    "index.sec.arch": "Architecture map",
    "index.note.arch": "Every row links to the matching chapter of the API reference.",
    "index.eyebrow.numbers": "One noisy host",
    "index.sec.numbers": "Latest measured numbers",
    "index.link.bench": "All measurements and charts",
    "index.eyebrow.explore": "Manual sections",
    "index.sec.explore": "Where to go next",
    "index.eyebrow.limits": "Known boundaries",
    "index.sec.limits": "Current limits",
    "index.note.limits": "Read these before treating any result or module as production-ready.",
    "docs.title": "API documentation",
    "docs.lead": "Reference for every public module family across both FTL release paths — core ftl.hpp + ftl_core and optional SF ftl_sf.hpp + ftl — including the integrated v0.6.3-beta protocol layer (HTTP/1.1, HTTP/2, HTTP/3/QUIC, TLS 1.3, WebSocket/WSS, DNS, Redis, MQTT), the SF layer/namespace advisor (sf.layers, SF-LAYER-01..12) and the FTL_SAFETY_COMPILE memory+thread safety profile: what each interface does, a usage snippet, caveats and performance or safety notes. Entries are grouped by chapter, filterable and collapsible. Examples are syntax-checked against the headers with g++ -std=c++20 -fsyntax-only; report mismatches through the Community page.",
    "docs.meta.verified": "Linux x86-64 usermode baseline",
    "docs.meta.exp": "Crypto marked experimental",
    "docs.searchLabel": "Filter",
    "docs.search": "Search API, header, caveat",
    "docs.chapters": "Chapters",
    "docs.expand": "Expand all",
    "docs.collapse": "Collapse all",
    "docs.hint": "Select an entry header to open details. Search expands matching entries.",
    "docs.searchStatus": "{n} of {total} pages match",
    "docs.searchNone": "No pages match",
    "docs.pager.prev": "Previous page",
    "docs.pager.next": "Next page",
    "docs.chapterLabel": "Chapter {num} · {title}",
    "docs.step.what": "What it is and why use it",
    "docs.step.usage": "How to use it",
    "docs.step.variants": "Variants, options and overloads",
    "docs.step.ref": "API reference, caveats and performance",
    "docs.step.next": "Related pages and plans",
    "docs.ref.sig": "Signature",
    "docs.ref.caveats": "Caveats and gotchas",
    "docs.ref.perf": "Performance / safety notes",
    "docs.related.links": "Project links",
    "docs.related.chapter": "Pages in this chapter",
    "docs.related.prev": "Previous",
    "docs.related.next": "Next",
    "docs.label.what": "What it does",
    "docs.label.example": "Example",
    "docs.label.caveats": "Caveats",
    "docs.label.notes": "Performance / safety",
    "docs.count": "Showing {n} of {total} entries",
    "docs.empty": "No entries match the current filter.",
    "docs.all": "All chapters",
    "docs.crypto.title": "Experimental crypto",
    "docs.crypto.body": "Every cryptography entry is experimental and not independently audited for production use. Tests/CryptoVectorTest.cpp (172304 checks), Tests/crypto_reference_check.py and CRYPTO_AUDIT.md document vectors and wipe/constant-time checks; they do not replace external audit or hardware side-channel evaluation. Do not use for production TLS, certificates or long-term secrets.",
    "docs.tag.class": "class",
    "docs.tag.function": "function",
    "docs.tag.macro": "macro",
    "docs.tag.header": "header",
    "docs.tag.module": "module",
    "docs.tag.config": "config",
    "bench.title": "Measured benchmarks",
    "bench.lead": "Current-run measurements and earlier ranges for memory, containers, parallel scheduling, highload reactor server (1 to 10K connections), separate-process BenchNetScale HTTP keep-alive (FTL epoll/io_uring vs pipeline-safe Boost.Asio), the native ftl::nt layer, crypto and the frame codec — plus external STL alternatives (Abseil, Boost, Rust 1.100.1, mimalloc, Boost.Asio). Numbers come from one noisy host and are reported as ranges, medians or single best-of-N outcomes, never as guarantees. External container/allocator rows are medians of 7 trials; BenchAsio and BenchNetScale use 3 repeats per configuration, separate server/client processes for BenchNetScale with byte-wise validation, checksum and idle checks. Where the current run differs from the previous range, both are shown.",
    "bench.meta.noisy": "Noisy host · best-of-N · indicative",
    "bench.eyebrow.table": "Raw data",
    "bench.sec.table": "Measurement tables",
    "bench.note.table": "Current run values first; earlier ranges or previous-run numbers in the next column. Speedups above 1.0× favor FTL/SF; throughput and latency rows state their direction.",
    "bench.notice.tag": "Read first",
    "bench.notice.p1": "Host: AMD Ryzen 9 7845HX (12C/24T), Linux x86-64, GCC 16.2 / Clang 23. Release builds use -O3 -DNDEBUG; framework benchmarks pin 12 CPUs. Best-of-N on a noisy machine, so drift between runs is expected.",
    "bench.notice.p2": "Final 2026-12-31 external run (same host, GCC 16.2.1 -O3 -DNDEBUG, 7 trials, CPU 2 pinned; Asio loopback unpinned, median of 3 repeats): FTL core 29.23/40.05/4.06/9.37 ns/op (entity_sim/command_parse/vector_churn/map_churn) vs STL 86.67/52.11/4.25/19.05, Abseil 41.31/47.10/4.59/13.28, Boost 35.07/41.31/4.38/10.96, Rust 118.07/54.27/4.14/22.03. FTL wins 4/4 vs STL/Abseil/Rust; vs Boost, command_parse (40.05 vs 41.31) is parity/slight edge within ±5% noise (previous clean run 42.13 vs 41.64; earlier A/B 38.86–39.68 vs 40.47–41.15), not 1.35×. Geomean FTL vs STL ~1.69×, Abseil ~1.28×, Boost ~1.12×, Rust ~1.90× (Rust std HashMap uses SipHash-1-3; tuned Rust not measured; EASTL not measured). Allocator: batch FTL 5.25 vs malloc 12.58 vs mimalloc 6.95 (mimalloc fluctuates 5.45–6.95); single FTL 5.87 vs malloc 5.70 vs mimalloc 6.52. BenchAsio 4c/2w FTL 253049 vs Asio 266620, 8c/4w FTL 406493 vs Asio 379488 (noisy parity). See STRESS_REPORT.md section 11 and README.md.",
    "bench.notice.p3": "Scalable network loopback (Tests/Bench/BenchNetScale.cpp + Tools/run_net_scale.sh, separate server/client processes, 3×1500 ms, errors=0, checksum 0x7a4f9eebdb6f59ef, idle 0%): 2w/4ct/128c/p8 epoll 2,957,301 vs Asio 2,522,912 RPS (1.17×), io_uring 3,231,995 RPS (1.28×, 3 trials min 3,221,403 max 3,338,235); 4w parity 1,979,216 vs 1,986,624; 8w parity 889,420 vs 878,046; 16w/p32 parity 21,022,656 vs 20,828,757 (io_uring 20,874,698, 2×1500 ms). The 1.5× over Asio target was NOT reached; 2.5–3.3M RPS target reached. Caveats: same-host loopback, client CPU ~230–560%, not hardware limit; core async io_uring completion is not mirrored in SF readiness reactor/network; Windows Select is single-worker and not comparable; core/reactor_iocp.hpp is experimental and unintegrated. The integrated experimental protocol layer is verified separately by 69 default CTest targets (55 base + 14 POSIX protocol tests) and interop/vector checks, not by throughput numbers in this table.",
    "bench.eyebrow.chart": "Interactive",
    "bench.sec.chart": "Compare current run and previous range",
    "bench.note.chart": "Pick a group and a row. Bars show the current run; brackets show the earlier range where one exists. Values are not interpolated.",
    "bench.tab.containers": "Containers & memory",
    "bench.tab.parallel": "Parallel scaling",
    "bench.tab.crypto": "Crypto & network",
    "bench.tab.libs": "STL alternatives",
    "bench.eyebrow.method": "How to read and reproduce",
    "bench.sec.method": "Methodology and caveats",
    "bench.method.p1": "All numbers are indicative measurements from a single machine. Speedups compare FTL/SF facilities against STL or single-thread baselines from the same source files; throughput and latency rows are absolute. Current-run and previous-range columns may come from different builds or host load states. Historical ReactorBench rows predate the core/SF split and came from the full SF build; BenchNetScale 2026-12-31 measures the core ftl::net server in a separate server/client process. Previous benchmark numbers are shown as historical where superseded.",
    "bench.method.p2": "Parallel results depend on workload shape, element count, executor mode and chunking. At 100M elements light-workload speedups fall below 1× (0.91–0.94×, memory-bound) and reduce drops to ~1.03×. Below the default minParallelCount of 4096 elements work runs inline (override supported; FTL-MT-06 warnings deduplicated per call site); 4096 elements is the dispatch cliff (~103× overhead from queue/wake), and pool start + stop is ~0.072 ms p50 / 0.094 ms p99 at 24 workers.",
    "bench.method.p3": "CryptoBench final run uses runtime SIMD/ISA dispatch: SHA-NI SHA-256, AES-NI + PCLMUL GHASH for AES-CTR/GCM, AVX2 ChaCha20/Poly1305/BLAKE2/BLAKE3/Argon2 with scalar fallback. Crypto is experimental and unaudited. Frame encode + decode timing covers the 256 B payload frame loop with checksum validation.",
    "bench.method.p4": "Native layer numbers come from Tests/NtBench.cpp on the same one noisy host: measured, not a guarantee. Bypassing libc is not generally faster — raw gettid is ~211 vs ~227 ns (~7%), raw clock_gettime is ~266.75 vs vDSO ~15.54 ns (~17.16× slower), mmap/munmap is within noise, and NativeAllocator is ~19.5–19.9 ns/small alloc vs ftl::mt::alloc 2.59–2.95 ns and malloc 4.54–11.49 ns (large blocks slower). Use ftl::nt for direct OS control and portability, and keep ftl::mt::alloc on hot allocation paths.",
    "bench.method.p5": "Historical highload reactor measurements (2026-12-30) use Tests/ReactorBench.cpp: 3 s per case, 24 hardware threads, all_workers = 8, client_threads = 8, same-process loopback client+server and native io_uring where available. C1K 8-worker throughput includes client/loopback contribution; poll fallback is limited to 1024 fds; numbers vary run-to-run on one noisy host (previous run C10K 8w epoll 755243 / io_uring 747718 RPS, C1K 8w 1002623 RPS) and are not a hardware limit or guarantee. Current scalable network measurements use Tests/Bench/BenchNetScale.cpp + Tools/run_net_scale.sh: separate server/client processes, loopback, 3×1500 ms, byte-wise validation, checksum, CPU and idle checks; 1.5× over Asio target not reached (max ~1.28× at 2w/p8 io_uring).",
    "bench.check.col": "Caveat",
    "bench.check.why": "Why it matters",
    "bench.eyebrow.protocol": "Functional verification",
    "bench.sec.protocol": "Protocol stack verification (v0.6.3-beta, 69 CTest targets)",
    "bench.note.protocol": "Interop and vector evidence for the experimental protocol/ layer. These are functional checks, not throughput measurements, and do not change any recorded benchmark number.",
    "bench.protocol.col1": "Area",
    "bench.protocol.col2": "Verified behavior",
    "bench.protocol.col3": "Honest limits",
    "lab.title": "3D scaling lab",
    "lab.lead": "A restrained WebGL2 field of worker columns with a Canvas 2D fallback. Threads, work volume, workload, executor mode and safety level drive the picture; safety levels apply to the optional SF layer, while core ftl.hpp + ftl_core has zero SF overhead. Numeric outputs are a projection calibrated to measured 4-worker points at 10M elements, not new measurements.",
    "lab.meta.backend": "WebGL2 · Canvas 2D fallback",
    "lab.meta.anchor": "Anchors: current run, 4 workers, 10M elements",
    "lab.hint": "Drag to orbit · wheel to zoom",
    "lab.threads": "Worker threads",
    "lab.elements": "Elements",
    "lab.workload": "Workload",
    "lab.mode": "Executor mode",
    "lab.safety": "Safety level",
    "lab.work.light": "Light",
    "lab.work.heavy": "Heavy",
    "lab.work.reduce": "Reduce",
    "lab.mode.static": "Static",
    "lab.mode.dynamic": "Dynamic",
    "lab.mode.guided": "Guided",
    "lab.safety.light": "LIGHT",
    "lab.safety.medium": "MEDIUM",
    "lab.safety.hard": "HARD",
    "lab.reset": "Reset view",
    "lab.note": "Projection calibrated to 4-worker current-run points at 10M; not a fresh benchmark. Safety metadata applies to the optional SF layer; core ftl.hpp + ftl_core has zero SF overhead.",
    "lab.eyebrow.outputs": "Projected outputs",
    "lab.sec.outputs": "Model outputs for the selected point",
    "lab.note.outputs": "Only the 4-worker 10M anchors are measured. Thread scaling, time index and footprints are computed from them.",
    "lab.disc.tag": "Model boundary",
    "lab.disc.p1": "Projected speedup for other thread counts follows a saturating curve through 1.0× at one worker and the measured 4-worker anchor. It does not model cache topology, thermal throttling or host noise.",
    "lab.disc.p2": "At 100M elements measured speedups fall below the 10M anchor for light work and reduce (see Benchmarks). The lab keeps the 10M anchor and prints the measured 100M saturation values when elements exceed 20M so the projection is not mistaken for a measurement.",
    "lab.m.speed": "Projected speedup",
    "lab.m.time": "Projected time index",
    "lab.m.buffer": "Buffer footprint",
    "lab.m.meta": "Safety allocator metadata",
    "lab.m.string": "ftl::string / ftl::sf::String object size",
    "lab.m.startup": "4-worker start + stop",
    "lab.note.light": "Optional SF layer — LIGHT: basic checks (bounds, null, overflow, failed allocation); base allocator path with +0 B metadata per allocation. Debug fails fast with ftl::Trap(); Release logs the bilingual EN/RU diagnostic and soft-contains while the program stays alive.",
    "lab.note.medium": "Optional SF layer — MEDIUM: additional Medium checks (double-free, alignment, poisoning, invariants, numeric guards for NaN/Inf/domain/range/overlap); allocator remains on the base path with +0 B metadata per allocation; Release logs EN/RU and contains softly.",
    "lab.note.hard": "Optional SF layer — HARD: adds threading, races, lock-order, concurrency, canaries, liveness and registry checks; each SF allocation uses the heavy allocator with a 64 B HeavyAllocHeader and a 32 B tail guard (+96 B) plus the live-pointer registry. Freed memory is filled with 0xDD; registry memory is extra and not included in the per-allocation figure.",
    "lab.note.saturation": "Elements exceed 20M: measured 100M results are lower than the 10M anchor — light 0.91–0.94× (Static/Dynamic/Guided), reduce 1.03×. The projection above does not model this saturation.",
    "lab.note.saturationOff": "Anchor at 10M elements is active. Raise elements above 20M to see the measured 100M saturation caveat.",
    "road.title": "Roadmap and plans",
    "road.lead": "A strict split between what exists in the tree today, what is being validated or hardened next, and what is planned only. Planned items are direction, not commitments; there are no dates or delivery promises here.",
    "road.meta.now": "Linux x86-64 usermode verified now",
    "road.meta.warn": "Plans are not code",
    "road.eyebrow.avail": "Present state",
    "road.sec.avail": "Available now in the tree",
    "road.note.avail": "Modules exist as headers and sources; status reflects what has actually been compiled and executed on the verification host, not what was merely written.",
    "road.legend.avail": "In tree and exercised on Linux x86-64 usermode",
    "road.legend.prog": "In tree, validation or hardening continues",
    "road.legend.plan": "Design direction only — no shipped implementation",
    "road.eyebrow.prog": "Next work",
    "road.sec.prog": "In progress and validation",
    "road.note.prog": "Concrete work items that follow from current limitations. Order may change based on reproduced failures and community demand.",
    "road.eyebrow.planned": "Direction",
    "road.sec.planned": "Planned work",
    "road.note.planned": "Architectural directions that are not implemented as finished subsystems today. Each card states what exists as a first step and what is still missing.",
    "road.warn.tag": "No schedule",
    "road.warn.body": "Nothing in this section is a release promise. Features enter the tree only when tests, failure paths and documentation exist; until then treat them as absent.",
    "road.eyebrow.only": "Explicit boundaries",
    "road.sec.only": "Only in plans",
    "road.note.only": "Two areas people ask about most. They are listed separately so nobody mistakes plans for available software.",
    "road.eyebrow.community": "Priorities",
    "road.sec.community": "Testing and community demands",
    "road.cta.title": "Reproduce first, then demand",
    "road.cta.body": "Roadmap order is driven by reproducible bug reports, sanitizer findings, benchmark reproductions and concrete API critiques. Send failing cases and measured numbers directly to @kaban2402 in Telegram; see the community page for the checklist.",
    "road.cta.btn": "Open test and report guide",
    "community.title": "Test it, then challenge the claims",
    "community.lead": "FTL is beta (v0.6.3-beta) and experimental in crypto. The site publishes what was measured and what is still unverified; the fastest way to improve it is a reproducible failure, a sanitizer report or a benchmark rerun. Use the checklist below and send evidence directly to @kaban2402 in Telegram.",
    "community.meta.alpha": "Beta v0.6.3-beta · API may change",
    "community.meta.crypto": "Crypto unaudited",
    "community.meta.repro": "Reproductions first",
    "community.eyebrow.steps": "Hands on",
    "community.sec.steps": "Test checklist",
    "community.note.steps": "Run as much as your machine allows. If a step fails, stop there and report the exact step, command and output.",
    "community.eyebrow.report": "Feedback",
    "community.sec.report": "Report bugs, roasts and benchmark disputes",
    "community.note.report": "Reports are welcome in any tone as long as they carry enough detail to reproduce the result or the disagreement.",
    "community.eyebrow.telegram": "Telegram",
    "community.telegram.title": "Direct bug reports in Telegram",
    "community.telegram.body": "Found a bug, sanitizer finding, disputed benchmark or docs error? Send a direct message to @kaban2402 on Telegram with host, compiler and exact reproduction details. No group chat or channel is required.",
    "community.telegram.btn": "Message @kaban2402",
    "community.telegram.note": "Direct messages only: include the failing command, full output, compiler/OS/host details and whether sanitizers were enabled.",
    "tg.notConfigured": "Telegram contact is unavailable in this build",
    "tg.notConfiguredShort": "Telegram unavailable",
    "tg.placeholder": "@kaban2402",
    "community.report.col": "Report type",
    "community.report.must": "What it must include",
    "community.report.note": "Expected behavior, actual behavior, exact command and full error text beat summaries. Never paste production secrets or private keys.",
    "community.eyebrow.status": "Honest labels",
    "community.sec.status": "Beta and experimental status",
    "community.alpha.tag": "Beta v0.6.3-beta",
    "community.alpha.p1": "FTL is beta (v0.6.3-beta): two release paths — core ftl.hpp + ftl_core with zero SF overhead and optional ftl_sf.hpp + ftl SF layer as a crutch for prototypes, debugging and stable Release builds where Release SF holds bugs via soft containment for stability — plus the Debug SF layer/namespace advisor and FTL_SAFETY_COMPILE two-pass safety profile. Public APIs may change without compatibility shims while parallel, math, highload/reactor, codec, OS, protocol layer and prototype APIs are stabilized. Functional style and surface are not frozen.",
    "community.alpha.p2": "Experimental crypto has RFC/NIST vector checks and CRYPTO_AUDIT.md but no independent external audit or hardware side-channel proof. The integrated protocol TLS layer (Ed25519/X25519/TLS 1.3, chain BasicConstraints/KeyUsage/EKU enforcement) and protocol modules are also experimental and POSIX-tested only. Neither may be treated as production TLS, certificate validation or long-term secret storage.",
    "community.eyebrow.claims": "Audit trail",
    "community.sec.claims": "Claims to challenge",
    "community.note.claims": "Every public statement on this site should be falsifiable. If a claim fails on your machine, that is a bug in the claim or in the code — report it.",
    "docs.learnTitle": "New to FTL?",
    "docs.learnBody": "Start with the 3-level Learn tab: Beginner, Intermediate and Advanced internals, bilingual EN/RU.",
    "docs.learnBtn": "Open Learn",
    "learn.title": "Learn FTL in three levels",
    "learn.lead": "A guided, bilingual path from the first include to reactor internals. Start as a beginner with core OOP primitives, continue to settings and tuning, then open the hood on frames, queues, SIMD dispatch and random sampling.",
    "learn.meta.levels": "3 levels · 22 chapters",
    "learn.meta.style": "Core ftl.hpp + ftl_core examples",
    "learn.meta.caveat": "Beta API · Linux x86-64 verified",
    "learn.tabsLabel": "Learning levels",
    "learn.tocLabel": "Chapters",
    "learn.stepsLabel": "Level path",
    "learn.progress": "Chapter {n} of {total}",
    "learn.progressLevel": "{label} · chapter {n} of {total}",
    "learn.prev": "Previous level",
    "learn.next": "Next level",
    "learn.callout.tip": "Tip",
    "learn.callout.why": "Why",
    "learn.callout.warn": "Caveat",
    "learn.callout.info": "Note",
    "learn.sideNote": "Use the arrow keys on the level tabs. The chosen level is stored locally and deep-linked as #beginner, #intermediate or #advanced.",
    "learn.w.random.title": "Live demo: random<T>",
    "learn.w.random.btn": "Roll again",
    "learn.w.random.roll": "Browser roll",
    "learn.w.random.note": "Illustrative browser values. In C++ the same calls use xoshiro256** and OS CSPRNG tokens; seed 42 makes gen() reproducible.",
    "learn.w.random.snippet": "C++ equivalent",
    "learn.w.server.title": "Live builder: server.set",
    "learn.w.server.note": "Change the fields and the generated C++ snippet updates immediately.",
    "learn.w.server.port": "Port",
    "learn.w.server.workers": "Workers",
    "learn.w.server.backlog": "Backlog",
    "learn.w.server.maxConn": "Max connections",
    "learn.w.server.idle": "Idle timeout, ms",
    "learn.w.server.frame": "Frame codec",
    "learn.w.server.maxPayload": "Max frame payload",
    "learn.w.server.nodelay": "TCP no delay",
    "learn.w.server.reuse": "Reuse port",
    "learn.w.server.reset": "Reset",
    "learn.w.server.snippet": "Generated C++",
    "learn.w.pool.title": "Live demo: ThreadPool tasks",
    "learn.w.pool.btn": "Run 8 tasks",
    "learn.w.pool.workers": "Worker {n}",
    "learn.w.pool.idle": "idle",
    "learn.w.pool.running": "running",
    "learn.w.pool.done": "done",
    "learn.w.pool.progress": "Tasks finished: {done} / {total}",
    "learn.w.pool.sum": "parallelReduce sum: {sum}",
    "learn.w.pool.note": "Browser animation of 8 tasks on 4 workers. C++ submits closures to ftl::mt::ThreadPool and waits with waitIdle().",
    "learn.w.pool.snippet": "C++ equivalent"
  },
  ru: {
    "meta.index.title": "FTL — Freestanding Template Library · v0.6.3-beta",
    "meta.docs.title": "FTL — Freestanding Template Library · документация",
    "meta.benchmarks.title": "FTL — Freestanding Template Library · бенчмарки",
    "meta.lab.title": "FTL — Freestanding Template Library · 3D-лаборатория",
    "meta.roadmap.title": "FTL — Freestanding Template Library · планы",
    "meta.community.title": "FTL — Freestanding Template Library · тестирование и отчёты",
    "meta.learn.title": "FTL — Freestanding Template Library · учебник",
    "a11y.skip": "Перейти к содержимому",
    "brand.sub": "Freestanding Template Library · v0.6.3-beta",
    "nav.index": "Обзор",
    "nav.docs": "Документация",
    "nav.learn": "Учебник",
    "nav.benchmarks": "Бенчмарки",
    "nav.lab": "3D-лаб",
    "nav.roadmap": "Планы",
    "nav.community": "Сообщество",
    "ui.lang": "Переключить язык",
    "ui.theme": "Переключить тему",
    "ui.menu": "Меню",
    "ui.copy": "Копировать",
    "ui.copied": "Скопировано",
    "crumbs.ftl": "FTL",
    "footer.about": "FTL — Freestanding Template Library (v0.6.3-beta): header-first рантайм C++20 с двумя релизными путями — core ftl.hpp + ftl_core (ftl::vector, ftl::string, ftl::deque, ftl::list, ftl::hashMap, ноль проверок/контрактов/логов SF) и опциональный SF-слой ftl_sf.hpp + ftl (проверяемые контейнеры, умные указатели, двуязычная диагностика EN/RU, контракты, Scheduler/parallel; Debug fail-fast trap и советчик слоёв/пространств имён SF-LAYER-XX, Release SF удерживает ошибки мягкой обработкой для стабильности, программа остаётся живой). Включает print/input, помощники conversion/random/time, highload-сервер-реактор, алгоритмы, экспериментальную криптографию с векторным аудитом на 172304 проверки, нативные системные вызовы, обёртки ОС, математику и интегрированный экспериментальный протокольный слой (HTTP/1.1, HTTP/2, HTTP/3/QUIC, TLS 1.3, WebSocket/WSS, DNS, Redis, MQTT; 14 POSIX-тестов протоколов, экспериментально). Ноль STL/CRT в библиотеке и коде приложений (Tests и опциональный Bridge/StlBridge.hpp могут использовать std). Проверено на Linux x86-64 usermode. Ссылки репозитория: README.md, FOR_LLM.md, CRYPTO_AUDIT.md и STRESS_REPORT.md.",
    "footer.manual": "Руководство",
    "footer.project": "Проект",
    "footer.telegram": "Telegram",
    "footer.status": "Статус",
    "footer.st1": "Бета v0.6.3-beta · C++20 · -fno-exceptions -fno-rtti",
    "footer.st2": "Проверено: Linux x86-64 usermode",
    "footer.st3": "Криптография: экспериментально, без аудита",
    "footer.copy": "Инженерное руководство FTL",
    "footer.host": "Замеры: один шумный хост · только ориентир",
    "index.title": "FTL — Freestanding Template Library · v0.6.3-beta",
    "index.lead": "FTL — Freestanding Template Library (бета v0.6.3-beta): питоновская простота разработки с двумя релизными путями. Core-путь максимальной скорости: #include \"ftl.hpp\" и линковка ftl_core — чистый ftl:: с контейнерами, где первая часть имени в нижнем регистре: ftl::vector, ftl::string, ftl::deque, ftl::list, ftl::hashMap, print/input, помощники conv/random/time, core-сеть ftl::net и ftl::crypto, ноль проверок, контрактов и логов SF. Опциональный SF-костыль: ftl_sf.hpp + ftl добавляет проверяемые контейнеры, контракты, двуязычную диагностику EN/RU и Scheduler/parallel для прототипов, отладки и стабильных Release-сборок — Debug падает сразу через ftl::Trap() и ставит советчик слоёв/пространств имён (SF-LAYER-01..12); Release SF удерживает ошибки мягкой обработкой для стабильности: логи EN/RU, возвраты false, thread-local OOB sink и игнор double-free, программа остаётся живой. Строгий compile-time профиль: cmake -DFTL_SAFETY_COMPILE=ON включает SF_SAFETY_LEVEL_HARD, определяет FTL_SAFETY_COMPILE=1 и запускает два вложенных Debug HARD санитайзер-прохода (memory ASan+UBSan+LSan, threads TSan, по 54 теста; протокольные тесты выключены). Включает алгоритмы, экспериментальную криптографию с векторным аудитом на 172304 проверки, нативные системные вызовы, обёртки ОС и математику одинарной точности. Ноль STL/CRT в библиотеке и коде приложений. v0.6.3-beta интегрирует экспериментальный протокольный слой (HTTP/1.1, HTTP/2, HTTP/3/QUIC, TLS 1.3, WebSocket/WSS, DNS, Redis, MQTT; 14 POSIX-тестов протоколов, 69 целей CTest по умолчанию, API с первой частью имени в нижнем регистре, честные ограничения). Инженерное руководство и отчёт о состоянии, а не продуктовая страница.",
    "index.meta.verified": "Проверено: Linux x86-64 usermode",
    "index.meta.crypto": "Криптография + TLS протоколов: экспериментально, без аудита",
    "index.meta.beta": "Бета v0.6.3-beta",
    "index.eyebrow.features": "Ключевые преимущества",
    "index.sec.features": "Что даёт FTL",
    "index.note.features": "Конкретные инженерные свойства со ссылками на подробные страницы руководства. Без рекламных заявлений.",
    "index.eyebrow.status": "Статус",
    "index.sec.status": "Состояние проекта",
    "index.note.status": "Что уже есть в дереве, что реально исполнялось на проверочном хосте и что остаётся экспериментальным или непроверенным.",
    "index.eyebrow.start": "С чего начать",
    "index.sec.quick": "Быстрый старт",
    "index.note.quick": "Core-быстрый старт с одним include: скопируйте quickstart.cpp с ftl.hpp и линкуйте цель CMake ftl_core (повторяет Examples/QuickStart.cpp; core ftl::vector, ftl::string, ftl::conv, ftl::random, ftl::time::sleep::nano). CMake собирает обе цели — ftl_core (без SF) и ftl (опциональный SF-слой); подключайте ftl_sf.hpp только когда нужны проверки SF, контракты, диагностика, советчик слоёв или Scheduler/parallel. SF Debug = автоматически HARD fail-fast, Release = автоматически MEDIUM мягкая стабильность (Release SF удерживает ошибки и оставляет программу живой); опционально -DSF_SAFETY_LEVEL=LIGHT|MEDIUM|HARD. Строгий compile-time профиль: cmake -S . -B build-safety -DFTL_SAFETY_COMPILE=ON; cmake --build build-safety -j включает SF_SAFETY_LEVEL_HARD, определяет FTL_SAFETY_COMPILE=1 на ftl_core/ftl и запускает ftl_safety_compile (вложенные Debug HARD проходы memory ASan+UBSan+LSan и threads TSan, по 54 теста с FTL_BUILD_PROTOCOL_TESTS=OFF).",
    "index.cap.cmake": "Настройка ftl_core + ftl, тестов или двухпроходного профиля FTL_SAFETY_COMPILE",
    "index.cap.program": "Core-быстрый старт (ftl.hpp + ftl_core): ftl::vector, ftl::string, print, conv, random, time",
    "index.eyebrow.arch": "Пространства имён и заголовки",
    "index.sec.arch": "Карта архитектуры",
    "index.note.arch": "Каждая строка ведёт в соответствующий раздел справочника API.",
    "index.eyebrow.numbers": "Один шумный хост",
    "index.sec.numbers": "Последние измеренные числа",
    "index.link.bench": "Все замеры и графики",
    "index.eyebrow.explore": "Разделы руководства",
    "index.sec.explore": "Куда двигаться дальше",
    "index.eyebrow.limits": "Известные границы",
    "index.sec.limits": "Текущие ограничения",
    "index.note.limits": "Прочитайте до того, как считать любой модуль или результат готовым к продакшену.",
    "docs.title": "Документация API",
    "docs.lead": "Справочник по всем публичным семействам модулей обоих релизных путей FTL — core ftl.hpp + ftl_core и опционального SF ftl_sf.hpp + ftl — включая интегрированный протокольный слой v0.6.3-beta (HTTP/1.1, HTTP/2, HTTP/3/QUIC, TLS 1.3, WebSocket/WSS, DNS, Redis, MQTT), советчик слоёв/пространств имён SF (sf.layers, SF-LAYER-01..12) и профиль FTL_SAFETY_COMPILE с memory+thread проходами: что делает интерфейс, пример использования, оговорки и заметки о производительности или безопасности. Записи сгруппированы по главам, фильтруются и сворачиваются. Примеры проверяются на синтаксис по заголовкам через g++ -std=c++20 -fsyntax-only; о расхождениях сообщайте через страницу «Сообщество».",
    "docs.meta.verified": "Базовая проверка: Linux x86-64 usermode",
    "docs.meta.exp": "Криптография помечена как экспериментальная",
    "docs.searchLabel": "Фильтр",
    "docs.search": "Поиск по API, заголовку, оговорке",
    "docs.chapters": "Главы",
    "docs.expand": "Раскрыть всё",
    "docs.collapse": "Свернуть всё",
    "docs.hint": "Нажмите на заголовок записи, чтобы раскрыть детали. Поиск автоматически раскрывает совпадения.",
    "docs.searchStatus": "Совпадений: {n} из {total} страниц",
    "docs.searchNone": "Нет подходящих страниц",
    "docs.pager.prev": "Предыдущая страница",
    "docs.pager.next": "Следующая страница",
    "docs.chapterLabel": "Глава {num} · {title}",
    "docs.step.what": "Что это и зачем использовать",
    "docs.step.usage": "Как использовать",
    "docs.step.variants": "Варианты, опции и перегрузки",
    "docs.step.ref": "Справочник API, оговорки и производительность",
    "docs.step.next": "Связанные страницы и планы",
    "docs.ref.sig": "Сигнатура",
    "docs.ref.caveats": "Оговорки и подводные камни",
    "docs.ref.perf": "Производительность / безопасность",
    "docs.related.links": "Ссылки проекта",
    "docs.related.chapter": "Страницы этой главы",
    "docs.related.prev": "Назад",
    "docs.related.next": "Далее",
    "docs.label.what": "Что делает",
    "docs.label.example": "Пример",
    "docs.label.caveats": "Осторожно",
    "docs.label.notes": "Производительность / безопасность",
    "docs.count": "Показано {n} из {total} записей",
    "docs.empty": "По текущему фильтру записей нет.",
    "docs.all": "Все главы",
    "docs.crypto.title": "Экспериментальная криптография",
    "docs.crypto.body": "Все разделы криптографии экспериментальны и не проходили независимый аудит для продуктивного использования. Tests/CryptoVectorTest.cpp (172304 проверки), Tests/crypto_reference_check.py и CRYPTO_AUDIT.md документируют векторы и проверки затирания/constant-time; они не заменяют внешний аудит и оценку аппаратных побочных каналов. Не используйте для продуктивного TLS, сертификатов или долгосрочных секретов.",
    "docs.tag.class": "класс",
    "docs.tag.function": "функция",
    "docs.tag.macro": "макрос",
    "docs.tag.header": "заголовок",
    "docs.tag.module": "модуль",
    "docs.tag.config": "конфиг",
    "bench.title": "Измеренные бенчмарки",
    "bench.lead": "Замеры текущего прогона и более ранние диапазоны для памяти, контейнеров, параллельного планирования, highload-сервера-реактора (от 1 до 10K соединений), separate-process HTTP keep-alive BenchNetScale (FTL epoll/io_uring против pipeline-safe Boost.Asio), нативного слоя ftl::nt, криптографии и кадрового кодека — плюс внешние альтернативы STL (Abseil, Boost, Rust 1.100.1, mimalloc, Boost.Asio). Числа сняты на одном шумном хосте и приводятся как диапазоны, медианы или отдельные результаты best-of-N, никогда как гарантии. Внешние строки контейнеров/аллокаторов — медианы 7 прогонов; BenchAsio и BenchNetScale — 3 повтора на конфигурацию, в BenchNetScale отдельные процессы сервера/клиента с побайтовой проверкой, контрольной суммой и проверкой idle. Если текущий прогон отличается от прежнего диапазона, показаны оба.",
    "bench.meta.noisy": "Шумный хост · best-of-N · ориентир",
    "bench.eyebrow.table": "Сырые данные",
    "bench.sec.table": "Таблицы замеров",
    "bench.note.table": "Сначала значения текущего прогона; в следующем столбце — прежние диапазоны или прошлый прогон. Ускорение выше 1.0× в пользу FTL/SF; для пропускной способности и задержки направление указано отдельно.",
    "bench.notice.tag": "Сначала прочитать",
    "bench.notice.p1": "Хост: AMD Ryzen 9 7845HX (12C/24T), Linux x86-64, GCC 16.2 / Clang 23. Release-сборки с -O3 -DNDEBUG; фреймворковые бенчмарки закреплены на 12 CPU. Best-of-N на шумной машине, поэтому разброс между прогонами ожидаем.",
    "bench.notice.p2": "Финальный внешний прогон 2026-12-31 (тот же хост, GCC 16.2.1 -O3 -DNDEBUG, 7 прогонов, CPU 2 закреплён; Asio loopback без закрепления, медиана 3 повторов): FTL core 29.23/40.05/4.06/9.37 нс/оп (entity_sim/command_parse/vector_churn/map_churn) против STL 86.67/52.11/4.25/19.05, Abseil 41.31/47.10/4.59/13.28, Boost 35.07/41.31/4.38/10.96, Rust 118.07/54.27/4.14/22.03. FTL выигрывает 4/4 у STL/Abseil/Rust; против Boost command_parse (40.05 против 41.31) — паритет/лёгкое преимущество в пределах шума ±5% (прошлый чистый прогон 42.13 против 41.64; ранее A/B 38.86–39.68 против 40.47–41.15), а не 1.35×. Geomean FTL против STL ~1.69×, Abseil ~1.28×, Boost ~1.12×, Rust ~1.90× (Rust std HashMap использует SipHash-1-3; tuned Rust не измерялся; EASTL не измерялся). Аллокатор: batch FTL 5.25 против malloc 12.58 и mimalloc 6.95 (mimalloc плавает 5.45–6.95); single FTL 5.87 против malloc 5.70 и mimalloc 6.52. BenchAsio 4c/2w FTL 253049 против Asio 266620, 8c/4w FTL 406493 против Asio 379488 (шумный паритет). Подробности в STRESS_REPORT.md раздел 11 и README.md.",
    "bench.notice.p3": "Масштабируемый loopback (Tests/Bench/BenchNetScale.cpp + Tools/run_net_scale.sh, отдельные процессы сервера/клиента, 3×1500 мс, errors=0, checksum 0x7a4f9eebdb6f59ef, idle 0%): 2w/4ct/128c/p8 epoll 2,957,301 против Asio 2,522,912 RPS (1.17×), io_uring 3,231,995 RPS (1.28×, 3 прогона min 3,221,403 max 3,338,235); 4w паритет 1,979,216 против 1,986,624; 8w паритет 889,420 против 878,046; 16w/p32 паритет 21,022,656 против 20,828,757 (io_uring 20,874,698, 2×1500 мс). Цель 1.5× над Asio НЕ достигнута; цель 2.5–3.3M RPS достигнута. Оговорки: loopback на том же хосте, CPU клиента ~230–560%, не предел железа; async io_uring completion в core не зеркалится в SF readiness reactor/network; Windows Select однопоточный и несопоставим; core/reactor_iocp.hpp экспериментален и не интегрирован. Интегрированный экспериментальный протокольный слой проверяется отдельно 69 целями CTest по умолчанию (55 базовых + 14 POSIX-тестов протоколов) и интероп/векторными проверками, а не пропускными числами в этой таблице.",
    "bench.eyebrow.chart": "Интерактив",
    "bench.sec.chart": "Сравнение текущего прогона с прежним диапазоном",
    "bench.note.chart": "Выберите группу и строку. Полосы показывают текущий прогон; скобки — прежний диапазон, где он есть. Значения не интерполируются.",
    "bench.tab.containers": "Контейнеры и память",
    "bench.tab.parallel": "Параллельное масштабирование",
    "bench.tab.crypto": "Криптография и сеть",
    "bench.tab.libs": "Альтернативы STL",
    "bench.eyebrow.method": "Как читать и воспроизводить",
    "bench.sec.method": "Методика и оговорки",
    "bench.method.p1": "Все числа — ориентировочные замеры с одной машины. Ускорения сравнивают средства FTL/SF с STL или однопоточным циклом из тех же исходников; строки пропускной способности и задержки абсолютные. Текущий прогон и прежний диапазон могут быть получены на разных сборках или при разной нагрузке хоста. Исторические строки ReactorBench сделаны до разделения на core/SF на полной SF-сборке; BenchNetScale 2026-12-31 измеряет core-сервер ftl::net в отдельных процессах сервера/клиента. Прежние числа бенчмарков показаны как исторические там, где заменены.",
    "bench.method.p2": "Параллельные результаты зависят от профиля нагрузки, числа элементов, режима исполнителя и нарезки на чанки. На 100M элементов ускорение лёгкой нагрузки падает ниже 1× (0.91–0.94×, упор в память), а reduce — до ~1.03×. При размере ниже minParallelCount по умолчанию (4096) работа идёт inline (переопределение поддерживается; предупреждения FTL-MT-06 дедуплицируются на место вызова); 4096 элементов — обрыв диспетчеризации (~103× накладных расходов очереди/пробуждения), а старт + стоп пула — ~0.072 мс p50 / 0.094 мс p99 на 24 воркерах.",
    "bench.method.p3": "Результаты AES-256-GCM используют программный путь GHASH в измеренном прогоне. Криптография экспериментальна и не проходила аудит. Замер кодирования и декодирования кадра охватывает цикл кадра с payload 256 Б и проверкой контрольной суммы.",
    "bench.method.p4": "Числа нативного слоя получены из Tests/NtBench.cpp на том же одном шумном хосте: измерено, не гарантия. Обход libc в целом не быстрее — сырой gettid ~211 против ~227 нс (~7%), сырой clock_gettime ~266.75 против vDSO ~15.54 нс (~17.16× медленнее), mmap/munmap в пределах шума, а NativeAllocator ~19.5–19.9 нс на малое выделение против 2.59–2.95 нс у ftl::mt::alloc и 4.54–11.49 нс у malloc (крупные блоки медленнее). Используйте ftl::nt для прямого контроля ОС и переносимости, а на горячих путях выделения оставляйте ftl::mt::alloc.",
    "bench.method.p5": "Исторические замеры highload-реактора (2026-12-30) используют Tests/ReactorBench.cpp: 3 с на кейс, 24 аппаратных потока, all_workers = 8, client_threads = 8, same-process loopback клиент+сервер и нативный io_uring там, где доступен. Пропускная способность C1K 8w включает вклад клиента/loopback; фолбэк poll ограничен 1024 дескрипторами; числа плавают от прогона к прогону на одном шумном хосте (прошлый прогон C10K 8w epoll 755243 / io_uring 747718 RPS, C1K 8w 1002623 RPS) и не являются пределом железа или гарантией. Текущие масштабируемые сетевые замеры используют Tests/Bench/BenchNetScale.cpp + Tools/run_net_scale.sh: отдельные процессы сервера/клиента, loopback, 3×1500 мс, побайтовая проверка, контрольная сумма, CPU и idle; цель 1.5× над Asio не достигнута (максимум ~1.28× на 2w/p8 io_uring).",
    "bench.check.col": "Оговорка",
    "bench.check.why": "Почему это важно",
    "bench.eyebrow.protocol": "Функциональная проверка",
    "bench.sec.protocol": "Проверка протокольного стека (v0.6.3-beta, 69 целей CTest)",
    "bench.note.protocol": "Интероп и векторы для экспериментального слоя protocol/. Это функциональные проверки, а не замеры пропускной способности; они не меняют записанные числа бенчмарков.",
    "bench.protocol.col1": "Область",
    "bench.protocol.col2": "Что проверено",
    "bench.protocol.col3": "Честные ограничения",
    "lab.title": "3D-лаборатория масштабирования",
    "lab.lead": "Сдержанное поле колонок-воркеров на WebGL2 с резервным вариантом на Canvas 2D. Потоки, объём работы, профиль нагрузки, режим исполнителя и уровень безопасности управляют картинкой; уровни безопасности относятся к опциональному SF-слою, а core ftl.hpp + ftl_core не несёт накладных расходов SF. Числовые выходы — проекция, откалиброванная по измеренным точкам для 4 воркеров на 10M элементов, а не новые замеры.",
    "lab.meta.backend": "WebGL2 · резерв Canvas 2D",
    "lab.meta.anchor": "Опоры: текущий прогон, 4 воркера, 10M элементов",
    "lab.hint": "Тяните для вращения · колесо для зума",
    "lab.threads": "Рабочие потоки",
    "lab.elements": "Элементы",
    "lab.workload": "Нагрузка",
    "lab.mode": "Режим исполнителя",
    "lab.safety": "Уровень безопасности",
    "lab.work.light": "Лёгкая",
    "lab.work.heavy": "Тяжёлая",
    "lab.work.reduce": "Reduce",
    "lab.mode.static": "Static",
    "lab.mode.dynamic": "Dynamic",
    "lab.mode.guided": "Guided",
    "lab.safety.light": "LIGHT",
    "lab.safety.medium": "MEDIUM",
    "lab.safety.hard": "HARD",
    "lab.reset": "Сбросить вид",
    "lab.note": "Проекция откалибрована по текущему прогону на 4 воркерах и 10M; это не новый бенчмарк. Метаданные безопасности относятся к опциональному SF-слою; core ftl.hpp + ftl_core не имеет накладных расходов SF.",
    "lab.eyebrow.outputs": "Проектируемые выходы",
    "lab.sec.outputs": "Выходы модели для выбранной точки",
    "lab.note.outputs": "Измерены только опоры для 4 воркеров на 10M. Масштаб по потокам, индекс времени и объёмы вычисляются из них.",
    "lab.disc.tag": "Граница модели",
    "lab.disc.p1": "Прогноз ускорения для другого числа потоков идёт по насыщающейся кривой через 1.0× на одном воркере и измеренную опору на 4 воркерах. Модель не учитывает топологию кэшей, троттлинг и шум хоста.",
    "lab.disc.p2": "На 100M элементов измеренные ускорения для лёгкой нагрузки и reduce ниже опоры 10M (см. Бенчмарки). Лаборатория сохраняет опору 10M и выводит измеренные значения насыщения на 100M, когда элементов больше 20M, чтобы проекцию не приняли за замер.",
    "lab.m.speed": "Прогноз ускорения",
    "lab.m.time": "Индекс времени",
    "lab.m.buffer": "Размер буфера",
    "lab.m.meta": "Метаданные аллокатора",
    "lab.m.string": "Размер объекта ftl::string / ftl::sf::String",
    "lab.m.startup": "Старт + стоп 4 воркеров",
    "lab.note.light": "Опциональный SF-слой — LIGHT: базовые проверки (границы, null, переполнение, сбой выделения); базовый путь аллокатора с +0 Б метаданных на выделение. Debug падает сразу через ftl::Trap(); Release пишет двуязычную диагностику EN/RU и мягко удерживает ошибку, программа остаётся живой.",
    "lab.note.medium": "Опциональный SF-слой — MEDIUM: дополнительные проверки Medium (double-free, выравнивание, poisoning, инварианты, числовые проверки NaN/Inf/домен/диапазон/перекрытие); аллокатор остаётся на базовом пути с +0 Б метаданных на выделение; Release пишет EN/RU и мягко удерживает ошибку.",
    "lab.note.hard": "Опциональный SF-слой — HARD: добавляет проверки потоков, гонок, порядка блокировок, конкурентности, канареек, liveness и реестра; каждое выделение SF использует тяжёлый аллокатор с 64 Б HeavyAllocHeader и 32 Б хвостовой канарейкой (+96 Б), плюс реестр живых указателей. Освобождённая память заполняется 0xDD; память реестра дополнительная и не входит в цифру на выделение.",
    "lab.note.saturation": "Элементов больше 20M: измеренные результаты на 100M ниже опоры 10M — лёгкая нагрузка 0.91–0.94× (Static/Dynamic/Guided), reduce 1.03×. Проекция выше не моделирует это насыщение.",
    "lab.note.saturationOff": "Активна опора на 10M элементов. Поднимите число элементов выше 20M, чтобы увидеть измеренную оговорку о насыщении на 100M.",
    "road.title": "Планы и дорожная карта",
    "road.lead": "Строгое разделение: что уже есть в дереве сегодня, что проверяется или усиливается дальше и что только планируется. Планы — направление, а не обязательства; дат и обещаний сроков здесь нет.",
    "road.meta.now": "Linux x86-64 usermode проверен сейчас",
    "road.meta.warn": "Планы — это не код",
    "road.eyebrow.avail": "Текущее состояние",
    "road.sec.avail": "Что уже доступно в дереве",
    "road.note.avail": "Модули существуют как заголовки и исходники; статус отражает то, что реально компилировалось и исполнялось на проверочном хосте, а не то, что просто написано.",
    "road.legend.avail": "В дереве и проверено на Linux x86-64 usermode",
    "road.legend.prog": "В дереве, проверка или усиление продолжаются",
    "road.legend.plan": "Только направление проектирования — реализации нет",
    "road.eyebrow.prog": "Следующая работа",
    "road.sec.prog": "В работе и на проверке",
    "road.note.prog": "Конкретные задачи, вытекающие из текущих ограничений. Порядок может меняться из-за воспроизводимых сбоев и запросов сообщества.",
    "road.eyebrow.planned": "Направление",
    "road.sec.planned": "Планируемая работа",
    "road.note.planned": "Архитектурные направления, которые сегодня не реализованы как готовые подсистемы. В каждой карточке указано, что есть как первый шаг и чего пока нет.",
    "road.warn.tag": "Без сроков",
    "road.warn.body": "Ничто в этом разделе не является обещанием релиза. Возможности попадают в дерево только вместе с тестами, путями ошибок и документацией; до этого считайте их отсутствующими.",
    "road.eyebrow.only": "Явные границы",
    "road.sec.only": "Только в планах",
    "road.note.only": "Две темы, о которых спрашивают чаще всего. Они вынесены отдельно, чтобы планы не приняли за доступное ПО.",
    "road.eyebrow.community": "Приоритеты",
    "road.sec.community": "Тестирование и запросы сообщества",
    "road.cta.title": "Сначала воспроизведение, потом требования",
    "road.cta.body": "Порядок планов определяют воспроизводимые баг-репорты, находки санитайзеров, повторные замеры бенчмарков и конкретная критика API. Присылайте падающие случаи и измеренные числа напрямую @kaban2402 в Telegram; чек-лист — на странице сообщества.",
    "road.cta.btn": "Открыть руководство по тестированию",
    "community.title": "Протестируй, затем оспаривай утверждения",
    "community.lead": "FTL — бета (v0.6.3-beta); криптография экспериментальна. Сайт публикует то, что измерено, и то, что ещё не проверено; быстрее всего проект улучшают воспроизводимый сбой, отчёт санитайзера или повторный замер бенчмарка. Используйте чек-лист ниже и присылайте доказательства напрямую @kaban2402 в Telegram.",
    "community.meta.alpha": "Бета v0.6.3-beta · API может меняться",
    "community.meta.crypto": "Криптография без аудита",
    "community.meta.repro": "Сначала воспроизведение",
    "community.eyebrow.steps": "Практика",
    "community.sec.steps": "Чек-лист тестирования",
    "community.note.steps": "Выполните столько, сколько позволяет машина. Если шаг падает, остановитесь на нём и сообщите точный шаг, команду и вывод.",
    "community.eyebrow.report": "Обратная связь",
    "community.sec.report": "Баг-репорты, разносы и споры о бенчмарках",
    "community.note.report": "Отчёты принимаются в любом тоне, если в них достаточно деталей, чтобы воспроизвести результат или разногласие.",
    "community.eyebrow.telegram": "Telegram",
    "community.telegram.title": "Баги и отчёты в личку Telegram",
    "community.telegram.body": "Нашли баг, находку санитайзера, спорный бенчмарк или ошибку в доках? Напишите в личные сообщения @kaban2402 в Telegram: приложите команду, полный вывод, компилятор/ОС/хост и данные о санитайзерах. Канал или групповой чат не нужны.",
    "community.telegram.btn": "Написать @kaban2402",
    "community.telegram.note": "Только личные сообщения: укажите падающую команду, полный вывод, компилятор/ОС/хост и были ли включены санитайзеры.",
    "tg.notConfigured": "Контакт Telegram недоступен в этой сборке",
    "tg.notConfiguredShort": "Telegram недоступен",
    "tg.placeholder": "@kaban2402",
    "community.report.col": "Тип отчёта",
    "community.report.must": "Что обязательно указать",
    "community.report.note": "Ожидаемое и фактическое поведение, точная команда и полный текст ошибки лучше пересказа. Никогда не вставляйте продуктивные секреты и приватные ключи.",
    "community.eyebrow.status": "Честные метки",
    "community.sec.status": "Статус беты и экспериментов",
    "community.alpha.tag": "Бета v0.6.3-beta",
    "community.alpha.p1": "FTL — бета (v0.6.3-beta): два релизных пути — core ftl.hpp + ftl_core без накладных расходов SF и опциональный SF-слой ftl_sf.hpp + ftl как страховка для прототипов, отладки и стабильных Release-сборок, где Release SF удерживает ошибки мягкой обработкой для стабильности — плюс Debug-советчик слоёв/пространств имён SF и двухпроходный профиль FTL_SAFETY_COMPILE. Публичные API могут меняться без слоёв совместимости, пока модули parallel, math, highload/reactor, codec, OS, протокольный слой и прототипные API стабилизируются. Функциональный стиль и поверхность не заморожены.",
    "community.alpha.p2": "У экспериментальной криптографии есть проверки векторов RFC/NIST и CRYPTO_AUDIT.md, но нет независимого внешнего аудита и доказательства аппаратных побочных каналов. Интегрированный протокольный TLS-слой (Ed25519/X25519/TLS 1.3, проверка цепочки BasicConstraints/KeyUsage/EKU) и протокольные модули тоже экспериментальны и проверены только на POSIX. Ни то, ни другое нельзя считать продуктивным TLS, проверкой сертификатов или долгосрочным хранением секретов.",
    "community.eyebrow.claims": "След аудита",
    "community.sec.claims": "Утверждения для проверки",
    "community.note.claims": "Каждое публичное утверждение на сайте должно быть опровержимым. Если утверждение не подтверждается на вашей машине — это баг в утверждении или в коде, сообщите о нём.",
    "docs.learnTitle": "Впервые в FTL?",
    "docs.learnBody": "Начните с трёхуровневого учебника: Beginner, Intermediate и Advanced internals, двуязычно EN/RU.",
    "docs.learnBtn": "Открыть учебник",
    "learn.title": "Учебник FTL в трёх уровнях",
    "learn.lead": "Пошаговый двуязычный путь от первого include до внутренностей реактора. Начните с базовых ООП-примитивов, перейдите к настройкам и тюнингу, затем загляните внутрь кадров, очередей, SIMD-диспетчера и генераторов случайных чисел.",
    "learn.meta.levels": "3 уровня · 22 главы",
    "learn.meta.style": "Примеры на core ftl.hpp + ftl_core",
    "learn.meta.caveat": "Бета-API · проверено на Linux x86-64",
    "learn.tabsLabel": "Уровни обучения",
    "learn.tocLabel": "Главы",
    "learn.stepsLabel": "Путь по уровням",
    "learn.progress": "Глава {n} из {total}",
    "learn.progressLevel": "{label} · глава {n} из {total}",
    "learn.prev": "Предыдущий уровень",
    "learn.next": "Следующий уровень",
    "learn.callout.tip": "Совет",
    "learn.callout.why": "Почему",
    "learn.callout.warn": "Осторожно",
    "learn.callout.info": "Заметка",
    "learn.sideNote": "Переключайте вкладки клавишами ← и →. Выбранный уровень запоминается локально и доступен по ссылкам #beginner, #intermediate и #advanced.",
    "learn.w.random.title": "Живая демонстрация: random<T>",
    "learn.w.random.btn": "Бросить ещё",
    "learn.w.random.roll": "Бросок в браузере",
    "learn.w.random.note": "Иллюстративные значения в браузере. В C++ те же вызовы используют xoshiro256** и токены CSPRNG ОС; seed 42 делает gen() воспроизводимым.",
    "learn.w.random.snippet": "Эквивалент на C++",
    "learn.w.server.title": "Живой конструктор: server.set",
    "learn.w.server.note": "Меняйте поля — сгенерированный фрагмент C++ обновляется сразу.",
    "learn.w.server.port": "Порт",
    "learn.w.server.workers": "Воркеры",
    "learn.w.server.backlog": "Backlog",
    "learn.w.server.maxConn": "Макс. соединений",
    "learn.w.server.idle": "Таймаут простоя, мс",
    "learn.w.server.frame": "Кадровый кодек",
    "learn.w.server.maxPayload": "Макс. payload кадра",
    "learn.w.server.nodelay": "TCP no delay",
    "learn.w.server.reuse": "Reuse port",
    "learn.w.server.reset": "Сбросить",
    "learn.w.server.snippet": "Сгенерированный C++",
    "learn.w.pool.title": "Живая демонстрация: задачи ThreadPool",
    "learn.w.pool.btn": "Запустить 8 задач",
    "learn.w.pool.workers": "Воркер {n}",
    "learn.w.pool.idle": "свободен",
    "learn.w.pool.running": "работает",
    "learn.w.pool.done": "готово",
    "learn.w.pool.progress": "Задач выполнено: {done} / {total}",
    "learn.w.pool.sum": "Сумма parallelReduce: {sum}",
    "learn.w.pool.note": "Браузерная анимация 8 задач на 4 воркерах. В C++ замыкания отправляются в ftl::mt::ThreadPool и ожидаются через waitIdle().",
    "learn.w.pool.snippet": "Эквивалент на C++"
  }
};

const INDEX_DATA = {
  status: [
    [B("Language and core", "Язык и ядро"), T("ok", B("C++20 · -fno-exceptions -fno-rtti · no virtual/RTTI · library/app STL/CRT-free (Bridge opt-in)", "C++20 · -fno-exceptions -fno-rtti · без virtual/RTTI · библиотека/приложения без STL/CRT (Bridge опционален)")), B("Header-first: hot paths live inline in headers; freestanding option under FTL_ALLOC_FREESTANDING; library, Examples and site/server.cpp use no STL or CRT formatting headers. Repository references: README.md, FOR_LLM.md, CRYPTO_AUDIT.md.", "Header-first: горячие пути inline в заголовках; freestanding-режим через FTL_ALLOC_FREESTANDING; библиотека, Examples и site/server.cpp не используют STL и CRT-заголовки форматирования. Ссылки репозитория: README.md, FOR_LLM.md, CRYPTO_AUDIT.md.")],
    [B("Beta release status", "Статус бета-релиза"), T("ok", B("v0.6.3-beta · FTL — Freestanding Template Library", "v0.6.3-beta · FTL — Freestanding Template Library")), B("Beta v0.6.3-beta: two release paths — core ftl.hpp + ftl_core with pure ftl:: containers (lowercase-first vector/string/deque/list/hashMap) and zero SF overhead; optional ftl_sf.hpp + ftl SF layer for prototypes, debugging and stable Release builds. Examples/QuickStart.cpp is core-only; highload reactor and crypto vector audit are in tree with honest limitations.", "Бета v0.6.3-beta: два релизных пути — core ftl.hpp + ftl_core с чистыми ftl:: контейнерами (vector/string/deque/list/hashMap, первая часть имени в нижнем регистре) и без накладных расходов SF; опциональный SF-слой ftl_sf.hpp + ftl для прототипов, отладки и стабильных Release-сборок. Examples/QuickStart.cpp использует только core; highload-реактор и векторный аудит криптографии есть в дереве с честными ограничениями.")],
    [B("Two release paths", "Два релизных пути"), T("ok", B("Core: ftl.hpp + ftl_core · SF: ftl_sf.hpp + ftl (optional)", "Core: ftl.hpp + ftl_core · SF: ftl_sf.hpp + ftl (опционально)")), B("Core path: pure ftl:: support/containers/network/crypto/random/convert/time/math/os, no SF headers, checks, contracts or logs; CMake target ftl_core without SF sources/defines; Tests/audit_core_no_sf.sh checks zero forbidden SF headers and zero SF symbols; CoreContainersTest, CoreNetworkTest, CoreCryptoTest cover it. SF path: optional crutch with LIGHT/MEDIUM/HARD checks, bilingual EN/RU diagnostics, contracts, Scheduler/parallel and checked containers; Debug fails fast with ftl::Trap(), stable Release soft-contains (logs, false, thread-local OOB sink, double-free ignored) and keeps the program alive. Site server uses core ftl::net::HighloadServer (zero SF checks).", "Core-путь: чистый ftl:: support/контейнеры/сеть/крипта/random/convert/time/math/os, без SF-заголовков, проверок, контрактов и логов; цель CMake ftl_core без SF-исходников/define; Tests/audit_core_no_sf.sh проверяет ноль запрещённых SF-заголовков и ноль SF-символов; CoreContainersTest, CoreNetworkTest, CoreCryptoTest покрывают его. SF-путь: опциональная страховка с проверками LIGHT/MEDIUM/HARD, двуязычной диагностикой EN/RU, контрактами, Scheduler/parallel и проверяемыми контейнерами; Debug падает сразу через ftl::Trap(), стабильный Release мягко удерживает ошибку (логи, false, thread-local OOB sink, игнор double-free) и оставляет программу живой. Сервер сайта использует core ftl::net::HighloadServer (без проверок SF).")],
    [B("STL/CRT-free support", "Поддержка без STL/CRT"), T("ok", B("Zero STL/C++ standard headers outside Tests and opt-in Bridge/StlBridge.hpp", "Ноль STL и стандартных заголовков C++ вне Tests и опционального Bridge/StlBridge.hpp")), B("traits/utility/limits/placement/atomic/source_location/concepts/cstr/fmt/sys headers replace STL outside Tests; Tests/NoStlTest.cpp and Tests/audit_no_stl.sh freestanding check reports zero undefined libc symbols. OS ABI calls (POSIX sockets/pthread/fork/exec/poll/ioctl/stat/mmap, guarded Win32/macOS) remain.", "Заголовки traits/utility/limits/placement/atomic/source_location/concepts/cstr/fmt/sys заменяют STL вне Tests; Tests/NoStlTest.cpp и freestanding-проверка Tests/audit_no_stl.sh сообщают ноль неопределённых символов libc. Вызовы ABI ОС (POSIX sockets/pthread/fork/exec/poll/ioctl/stat/mmap, закрытые guards Win32/macOS) остаются.")],
    [B("Prototype helpers and umbrella", "Помощники прототипов и зонтик"), T("ok", B("ftl.hpp (core) · ftl_sf.hpp (optional SF) · random.hpp · convert.hpp · time.hpp · Examples/QuickStart.cpp", "ftl.hpp (core) · ftl_sf.hpp (опциональный SF) · random.hpp · convert.hpp · time.hpp · Examples/QuickStart.cpp")), B("Core-only ftl.hpp + ftl_core quickstart for Python-like flow: ftl::vector, ftl::string, ftl::print/input, ftl::conv returning ftl::string, ftl::random<T> gen/real/chance/token (xoshiro256** + OS CSPRNG), ftl::time::sleep::nano(100) and pure/hybrid sleeps; all core utils return ftl::string and pull no SF headers. Add ftl_sf.hpp + ftl only when SF safety/stability is wanted.", "Core-быстрый старт только на ftl.hpp + ftl_core для питоновского потока: ftl::vector, ftl::string, ftl::print/input, ftl::conv с возвратом ftl::string, ftl::random<T> gen/real/chance/token (xoshiro256** + токены CSPRNG ОС), ftl::time::sleep::nano(100) и pure/hybrid-сон; все core-утилиты возвращают ftl::string и не тянут SF-заголовки. Подключайте ftl_sf.hpp + ftl только когда нужна безопасность/стабильность SF.")],
    [B("Projects and stress report", "Проекты и стресс-отчёт"), T("ok", B("In tree · Calculator 48 checks · Battleship STL baseline · STRESS_REPORT.md", "В дереве · Calculator 48 проверок · STL-база Battleship · STRESS_REPORT.md")), B("Core-only console examples: Examples/Calculator.cpp (CMake calculator → ftl_core, expression lexer/parser/eval, column errors, REPL/history, TTY ASCII panel, --smoke 48 checks, --eval, --bench N, ~499 ns/op GCC Release) and Examples/Battleship.cpp (CMake battleship → ftl_core, 10x10, fleet 5/4/3/3/2, rotation, hunt-target AI, --smoke/--bench N); zero std/CRT, strict GCC/Clang, ASan clean. Tests/BattleshipStl.cpp (battleship_stl) is the same headless STL baseline: 5×100k games FTL 2484 ns/game (20.1 ns/shot) vs STL 4435 ns/game (35.9 ns/shot) ≈1.79× mostly RNG; hot-loop alloc 0 both. STRESS_REPORT.md compares FTL core/SF tiers vs STL/hardened STL with safety probes, honest caveats and measured Rust std (rustc 1.100.1).", "Core-консольные примеры: Examples/Calculator.cpp (CMake calculator → ftl_core, лексер/парсер/вычислитель выражений, ошибки с колонкой, REPL/история, TTY ASCII-панель, --smoke 48 проверок, --eval, --bench N, ~499 нс/оп GCC Release) и Examples/Battleship.cpp (CMake battleship → ftl_core, 10x10, флот 5/4/3/3/2, поворот, hunt-target AI, --smoke/--bench N); ноль std/CRT, строгие GCC/Clang, ASan чистый. Tests/BattleshipStl.cpp (battleship_stl) — та же headless STL-база: 5×100k игр FTL 2484 нс/игру (20.1 нс/выстрел) против STL 4435 нс/игру (35.9 нс/выстрел) ≈1.79× в основном RNG; hot-loop аллокаций 0 в обоих. STRESS_REPORT.md сравнивает FTL core/SF-уровни против STL/усиленного STL с safety-пробами, честными оговорками и измеренным Rust std (rustc 1.100.1) и внешними альтернативами.")],
    [B("Verified target", "Проверенная цель"), T("ok", B("Linux x86-64 usermode · GCC 16.2 / Clang 23", "Linux x86-64 usermode · GCC 16.2 / Clang 23")), B("Tests and benchmarks were executed on this host. Windows, macOS, Emscripten and lwIP branches are written but not executed in CI here.", "Тесты и бенчмарки исполнялись на этом хосте. Ветки Windows, macOS, Emscripten и lwIP написаны, но в CI здесь не исполнялись.")],
    [B("SF safety framework and contracts", "Слой безопасности SF и контракты"), T("ok", B("Optional crutch · LIGHT / MEDIUM / HARD · stable Release soft containment", "Опциональный костыль · LIGHT / MEDIUM / HARD · мягкое удержание в Release")), B("SF is optional, not the release core: core ftl.hpp + ftl_core carries zero SF checks/contracts/logs. For the SF layer (ftl_sf.hpp + ftl), SF_SAFETY_LEVEL uses named SF_SAFETY_LEVEL_LIGHT/MEDIUM/HARD macros (default MEDIUM); CMake AUTO emits HARD for Debug fail-fast with bilingual diagnostics + ftl::Trap() and MEDIUM for Release soft containment stability with bilingual EN/RU logs never compiled out, bool false, thread-local OOB sink and double-free ignored while the program stays alive. Contract engine emits file:line:col: error: [FTL-CONT-XX] EN/RU ... | FIX, tested in SafetyTest.cpp and SoftContainTest.cpp. LIGHT/MEDIUM +0 B metadata; HARD +96 B (64 B header + 32 B guard) + live registry.", "SF опционален и не является релизным ядром: core ftl.hpp + ftl_core не несёт проверок/контрактов/логов SF. Для SF-слоя (ftl_sf.hpp + ftl) SF_SAFETY_LEVEL использует именованные макросы SF_SAFETY_LEVEL_LIGHT/MEDIUM/HARD (по умолчанию MEDIUM); CMake AUTO передаёт HARD для Debug fail-fast с двуязычной диагностикой + ftl::Trap() и MEDIUM для Release с мягким удержанием ошибок, двуязычными логами EN/RU, которые никогда не вырезаются, bool false, thread-local OOB sink и игнором double-free, пока программа остаётся живой. Движок контрактов печатает file:line:col: error: [FTL-CONT-XX] EN/RU ... | FIX, проверяется в SafetyTest.cpp и SoftContainTest.cpp. LIGHT/MEDIUM +0 Б метаданных; HARD +96 Б (64 Б заголовок + 32 Б канарейка) + реестр живых указателей.")],
    [B("SF layer/namespace advisor", "Советчик слоёв/пространств имён SF"), T("ok", B("Debug SF · 12 module categories · SF-LAYER-01..12", "Debug SF · 12 категорий модулей · SF-LAYER-01..12")), B("Debug SF plain core and checked SF containers track the owning thread and emit one-time bilingual warnings naming the exact namespace/type: core ftl::vector and checked ftl::sf::vector are not synchronized; use ftl::sf::mt::vector<T>, ftl::sf::Locked<T> (alias ftl::sf::mt::Locked<T>) or external synchronization. Covers core and SF Vector/Deque/List/HashMap/Optional; 16-byte String and pointer control blocks are not auto-guarded; mt::Vector/mt::HashMap/Locked bypass the guard; Release has no guard and no hint. AdviceFor(Module) covers all 12 categories (containers, strings, pointers, parallel, network, packet codec ftl::nw, crypto, OS/native, math SIMD, allocator, filesystem, core safety); Explain(\"layers\")/Explain(\"namespaces\") prints the table.", "Debug SF обычные core- и проверяемые SF-контейнеры отслеживают поток-владелец и печатают одноразовые двуязычные предупреждения с точным namespace/типом: core ftl::vector и проверяемый ftl::sf::vector не синхронизированы; используй ftl::sf::mt::vector<T>, ftl::sf::Locked<T> (псевдоним ftl::sf::mt::Locked<T>) или внешнюю синхронизацию. Покрыты core и SF Vector/Deque/List/HashMap/Optional; 16-байтная String и контрольные блоки указателей не охраняются автоматически; mt::Vector/mt::HashMap/Locked обходят сторож; в Release нет сторожа и подсказок. AdviceFor(Module) покрывает все 12 категорий (containers, strings, pointers, parallel, network, packet codec ftl::nw, crypto, OS/native, math SIMD, allocator, filesystem, core safety); Explain(\"layers\")/Explain(\"namespaces\") печатает таблицу.")],
    [B("FTL_SAFETY_COMPILE safety profile", "Профиль безопасности FTL_SAFETY_COMPILE"), T("ok", B("Debug HARD · memory + thread passes · 54 tests each (protocol tests off)", "Debug HARD · memory + thread проходы · по 54 теста (протоколы выкл.)")), B("cmake -S . -B build -DFTL_SAFETY_COMPILE=ON forces SF_SAFETY_LEVEL_HARD even when AUTO, defines FTL_SAFETY_COMPILE=1 on ftl_core/ftl (config.hpp rejects non-HARD levels), and adds ftl_safety_compile in ALL: Tools/SafetyCompile.cmake runs two nested Debug HARD builds with ctest — memory pass ASan+UBSan+LSan (-fsanitize=address,undefined -fno-sanitize-recover=all, ASAN_OPTIONS detect_leaks=1:abort_on_error=1, UBSAN_OPTIONS halt_on_error=1:print_stacktrace=1) and thread pass TSan (-fsanitize=thread, TSAN_OPTIONS halt_on_error=1:second_deadlock_stack=1), 54 tests per pass (FTL_BUILD_PROTOCOL_TESTS=OFF, no_crt_audit excluded; default Linux CTest has 69 = 55 base + 14 POSIX protocol tests). Compile-time warnings-as-errors/HARD/layer checks plus Debug SF contracts/advisor catch the rest; core release ftl_core stays zero-SF.", "cmake -S . -B build -DFTL_SAFETY_COMPILE=ON принудительно включает SF_SAFETY_LEVEL_HARD даже при AUTO, определяет FTL_SAFETY_COMPILE=1 на ftl_core/ftl (config.hpp отклоняет не-HARD уровни) и добавляет ftl_safety_compile в ALL: Tools/SafetyCompile.cmake запускает две вложенные Debug HARD сборки с ctest — memory-проход ASan+UBSan+LSan (-fsanitize=address,undefined -fno-sanitize-recover=all, ASAN_OPTIONS detect_leaks=1:abort_on_error=1, UBSAN_OPTIONS halt_on_error=1:print_stacktrace=1) и thread-проход TSan (-fsanitize=thread, TSAN_OPTIONS halt_on_error=1:second_deadlock_stack=1), по 54 теста на проход (FTL_BUILD_PROTOCOL_TESTS=OFF, no_crt_audit исключён; в Linux CTest по умолчанию 69 = 55 базовых + 14 POSIX-тестов протоколов). Compile-time предупреждения-как-ошибки/HARD/проверки слоёв плюс Debug SF контракты/советчик ловят остальное; core-релиз ftl_core остаётся zero-SF.")],
    [B("Containers and memory", "Контейнеры и память"), T("ok", B("Core ftl::vector/string/deque/list/hashMap + optional SF checked containers and pointers", "Core ftl::vector/string/deque/list/hashMap + опциональные проверяемые контейнеры и указатели SF")), B("Core release containers live in core/ with lowercase-first names: ftl::vector, ftl::string (16 B, 15-char SSO), ftl::deque, ftl::list, ftl::hashMap, ftl::optional, ftl::array, ftl::span, ftl::ringBuffer; no SF checks/contracts. Optional SF checked aliases use lowerCamel ftl::sf::vector/string/deque/list/hashMap/optional/array/span/ringBuffer/uniquePtr/sharedPtr/weakPtr plus mt::vector/string/hashMap; legacy Pascal names remain. ftl::sf::mt::String is 32 B alignas(32). Containers return bool/nullptr instead of throwing.", "Core-контейнеры релиза лежат в core/ с именами, где первая часть в нижнем регистре: ftl::vector, ftl::string (16 Б, SSO на 15 символов), ftl::deque, ftl::list, ftl::hashMap, ftl::optional, ftl::array, ftl::span, ftl::ringBuffer; без проверок/контрактов SF. Опциональные проверяемые псевдонимы SF — lowerCamel ftl::sf::vector/string/deque/list/hashMap/optional/array/span/ringBuffer/uniquePtr/sharedPtr/weakPtr плюс mt::vector/string/hashMap; старые Pascal-имена сохранены. ftl::sf::mt::String — 32 Б alignas(32). Контейнеры возвращают bool/nullptr вместо исключений.")],
    [B("Parallel and algorithms", "Параллелизм и алгоритмы"), T("ok", B("Scheduler + ftl::mt parallel layer + header algorithms", "Планировщик + параллельный слой ftl::mt + заголовочные алгоритмы")), B("Border in tree and covered by tests; API validation continues. Static/Dynamic/Guided chunking, reduce, transform, TaskGroup, Pipeline, ThreadLocal, pointer+count algorithms, vectorize macros.", "В дереве и покрыто тестами; проверка API продолжается. Чанки Static/Dynamic/Guided, reduce, transform, TaskGroup, Pipeline, ThreadLocal, алгоритмы по указателю и длине, макросы векторизации.")],
    [B("Network, reactor and codec", "Сеть, реактор и кодек"), T("ok", B("Core ftl::net in core/network.hpp + core/reactor.hpp · SF ftl::sf::net compatibility · ftl::nw codec experimental", "Core ftl::net в core/network.hpp + core/reactor.hpp · совместимость ftl::sf::net · кодек ftl::nw экспериментален")), B("POSIX loopback tests cover core ftl::net sockets/frames/BufferPool/FrameDecoder/Reactor/HighloadServer and SF ftl::sf::net checked layer. Current run C10K 8w epoll 734521 RPS / io_uring 726902 RPS (auto-best 722668), p99 17.1–17.4 µs in same-process loopback benchmark (one noisy host, run-to-run variance, not a guarantee; previous run 755243/747718). Site server uses core ftl::net::HighloadServer (zero SF); recorded benchmark numbers predate the two-path split and came from the full SF build. ftl::nw adds ChaCha20-Poly1305 + HKDF subkeys + 64-bit replay window; not TLS.", "Loopback-тесты POSIX покрывают core ftl::net сокеты/кадры/BufferPool/FrameDecoder/Reactor/HighloadServer и проверяемый слой ftl::sf::net. Текущий прогон C10K 8w epoll 734521 RPS / io_uring 726902 RPS (авто-best 722668), p99 17.1–17.4 µs в same-process loopback-бенчмарке (один шумный хост, разброс между прогонами, не гарантия; прошлый прогон 755243/747718). Сервер сайта использует core ftl::net::HighloadServer (без SF); записанные числа бенчмарков сделаны до разделения на два пути и сняты на полной SF-сборке. ftl::nw добавляет ChaCha20-Poly1305 + подключи HKDF + 64-битное окно replay; не TLS.")],
    [B("Protocol layer (v0.6.3-beta, experimental)", "Протокольный слой (v0.6.3-beta, экспериментально)"), T("prog", B("In tree · HTTP/1.1, HTTP/2 (h2c + TLS ALPN), HTTP/3/QUIC, TLS 1.3, WebSocket/WSS, DNS, Redis, MQTT · 14 POSIX protocol tests (69 default CTest targets) · experimental", "В дереве · HTTP/1.1, HTTP/2 (h2c + TLS ALPN), HTTP/3/QUIC, TLS 1.3, WebSocket/WSS, DNS, Redis, MQTT · 14 POSIX-тестов протоколов (69 целей CTest по умолчанию) · экспериментально")), B("Integrated experimental protocol/ stack with lowercase-first APIs: httpServer/httpsServer/http2Server/http3Server, wsServer/wssServer, tlsServerSession/tlsClientStream, httpClient/httpsClient, dnsResolver, redisClient, mqttClient; legacy PascalCase names remain aliases. Verified on Linux x86-64 (GCC 16.2.1/Clang 23.1.6 Release 69/69, 0 warnings; ASan+UBSan smoke over protocol tests; audits and freestanding probes PASS) with curl HTTP/1.1/HTTP2/h2 ALPN/HTTP3, OpenSSL and Node WebSocket/wss interop and RFC vectors. TLS chain validation enforces BasicConstraints CA/pathLen, KeyUsage keyCertSign/digitalSignature, EKU serverAuth/clientAuth/any on leaf/intermediate/trust anchor plus validity/hostname/SAN; readClosed rejects data after close_notify. HTTP/2 static responses are bounded (maxH2FileBytes=4 MiB, maxH2TotalBufferedBytes=16 MiB, maxH2ConcurrentLargeResponses=4, maxConcurrentStreams=16, 413/429/503, lease until send/reset); httpServer::stop() hard-closes active h2/TLS without graceful GOAWAY/close_notify drain. QUIC/HTTP3: single event loop (workers>1 rejected, start()==false), Initial>=1200 + 3x anti-amplification, callbacks/STREAM only after ClientFinished/1-RTT, 256 streams (100 bidi + 100 uni advertised), QPACK decoderMaxCapacity/base<=insertCount/post-base/0x1d errors. Limits: TLS 1.3 Ed25519/X25519/SHA-256 only, no RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR; HTTP chunked->501, no Range/Last-Modified, finite SSE; HTTP/2 no push/streaming response; QUIC no Retry/0-RTT/stateless reset/migration/key update/push/datagrams/trailers/CONNECT, no HTTP/3 client; Redis no TLS/cluster/Sentinel/RESP3 streamed; MQTT no 5/WS/TLS. Tests POSIX-only; FTL_SAFETY_COMPILE nested passes 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF; TSan full matrix has pre-existing core/network races; MinGW runtime for new modules unverified. Experimental, not externally audited, not a production security boundary; no protocol throughput claims.", "Интегрированный экспериментальный стек protocol/ с API, где первая часть имени в нижнем регистре: httpServer/httpsServer/http2Server/http3Server, wsServer/wssServer, tlsServerSession/tlsClientStream, httpClient/httpsClient, dnsResolver, redisClient, mqttClient; старые PascalCase-имена сохранены как псевдонимы. Проверено на Linux x86-64 (GCC 16.2.1/Clang 23.1.6 Release 69/69, 0 предупреждений; ASan+UBSan smoke по протокольным тестам; аудиты и freestanding-пробы PASS) с интеропом curl HTTP/1.1/HTTP2/h2 ALPN/HTTP3, OpenSSL и Node WebSocket/wss и векторами RFC. Проверка цепочки TLS требует BasicConstraints CA/pathLen, KeyUsage keyCertSign/digitalSignature, EKU serverAuth/clientAuth/any на листе/промежуточном/якоре, а также срок/hostname/SAN; readClosed отклоняет данные после close_notify. Статические ответы HTTP/2 ограничены (maxH2FileBytes=4 МиБ, maxH2TotalBufferedBytes=16 МиБ, maxH2ConcurrentLargeResponses=4, maxConcurrentStreams=16, 413/429/503, lease до отправки/сброса); httpServer::stop() жёстко закрывает активные h2/TLS без плавного GOAWAY/close_notify. QUIC/HTTP3: один event loop (workers>1 отклоняется, start()==false), Initial>=1200 + 3x anti-amplification, callback/STREAM только после ClientFinished/1-RTT, 256 потоков (заявлено 100 bidi + 100 uni), QPACK decoderMaxCapacity/base<=insertCount/post-base/ошибки 0x1d. Ограничения: TLS 1.3 только Ed25519/X25519/SHA-256, без RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR; HTTP chunked->501, нет Range/Last-Modified, конечный SSE; HTTP/2 без push/потокового ответа; QUIC без Retry/0-RTT/stateless reset/миграции/key update/push/datagrams/trailers/CONNECT, нет HTTP/3-клиента; Redis без TLS/cluster/Sentinel/RESP3 streamed; MQTT без 5/WS/TLS. Тесты только POSIX; вложенные проходы FTL_SAFETY_COMPILE по 54 теста с FTL_BUILD_PROTOCOL_TESTS=OFF; полная матрица TSan имеет известные старые гонки core/network; рантайм MinGW для новых модулей не проверен. Экспериментально, без внешнего аудита, не продуктивная граница безопасности; заявлений о пропускной способности протоколов нет.")],
    [B("Crypto", "Криптография"), T("prog", B("Experimental · core ftl::crypto facade · CryptoVectorTest 172304 checks · unaudited", "Экспериментально · фасад ftl::crypto · CryptoVectorTest 172304 проверки · без аудита")), B("Public core facade ftl::crypto::* is declared in core/crypto.hpp and aliases all public crypto; SF ftl::sf::* compatibility remains. Tests/CryptoVectorTest.cpp, Tests/crypto_reference_check.py and CRYPTO_AUDIT.md document RFC/NIST vectors, constant-time/wipe checks and limits; still no independent external audit, hardware side-channel proof or AES-NI register wipe guarantee. Not for production TLS or secrets.", "Публичный core-фасад ftl::crypto::* объявлен в core/crypto.hpp и псевдонимизирует всю публичную криптографию; совместимость ftl::sf::* сохранена. Tests/CryptoVectorTest.cpp, Tests/crypto_reference_check.py и CRYPTO_AUDIT.md документируют векторы RFC/NIST, constant-time/затирание и ограничения; независимого внешнего аудита, доказательства аппаратных побочных каналов и гарантии затирания регистров AES-NI всё ещё нет. Не для продуктивного TLS или секретов.")],
    [B("OS, native layer and I/O", "ОС, нативный слой и ввод-вывод"), T("ok", B("ftl::os POSIX verified · ftl::nt raw syscalls + guarded posix/win32 · console, filesystem, mmap", "ftl::os POSIX проверен · ftl::nt сырые системные вызовы + закрытые posix/win32 · консоль, ФС, mmap")), B("System, environment, process, dynamic library, pipe, terminal, virtual memory; ftl::nt exposes linux_sys raw wrappers, guarded posix/win32 backends and portable Mapping/Futex/Mutex/ConditionVariable/ClockId/random/NativeAllocator; bypassing libc is not generally faster (one noisy host, measured, not a guarantee), so keep ftl::mt::alloc on hot allocation paths. Fixed-buffer OsString/PathString; Windows/Emscripten branches guarded but unverified.", "Система, окружение, процессы, динамическая загрузка, каналы, терминал, виртуальная память; ftl::nt даёт сырые обёртки linux_sys, закрытые guards бэкенды posix/win32 и переносимые Mapping/Futex/Mutex/ConditionVariable/ClockId/random/NativeAllocator; обход libc в целом не быстрее (один шумный хост, измерено, не гарантия), поэтому на горячих путях выделения оставляйте ftl::mt::alloc. Строки фиксированного буфера OsString/PathString; ветки Windows/Emscripten закрыты guards, но не проверены.")],
    [B("Math", "Математика"), T("prog", B("In tree · ftl::ma SF-free core path · validation continues", "В дереве · ftl::ma SF-free core-путь · проверка продолжается")), B("core, geo, simd (explicit scalar/avx2 + runtime Simd), phys, render, noise, interp, rng. ftl::ma is SF-free in the core path; AVX2 is 256-bit maximum with mandatory scalar tails.", "core, geo, simd (явные scalar/avx2 + runtime Simd), phys, render, noise, interp, rng. ftl::ma не зависит от SF в core-пути; AVX2 не шире 256 бит с обязательными скалярными хвостами.")],
    [B("Entry and freestanding", "Точки входа и freestanding"), T("prog", B("Macros in tree · kernel/RTOS paths unverified in host CI", "Макросы в дереве · пути ядра/RTOS не проверены в CI хоста")), B("FTL_DEFINE_MAIN, FTL_ENTRY_FREESTANDING, FTL_ENTRY_KERNEL_MODULE, FTL_ENTRY_RTOS; Examples/kernel contains an out-of-tree module demo.", "FTL_DEFINE_MAIN, FTL_ENTRY_FREESTANDING, FTL_ENTRY_KERNEL_MODULE, FTL_ENTRY_RTOS; в Examples/kernel есть пример внешнего модуля ядра.")],
    [B("Graphics and game engine", "Графика и игровой движок"), T("plan", B("Only in plans / experiments", "Только в планах / эксперименты")), B("No graphics framework and no game engine exist in the tree. math/render.hpp holds BRDF/tonemap/SH helpers only; Examples/MiniGame.cpp is a small local demo experiment.", "Графического фреймворка и игрового движка в дереве нет. math/render.hpp содержит только помощники BRDF/tonemap/SH; Examples/MiniGame.cpp — небольшой локальный демо-эксперимент.")]
  ],
  arch: [
    [B("Base, memory, allocator", "База, память, аллокатор"), "ftl", "types.hpp, bit.hpp, memory.hpp, allocator.hpp", B("Fixed-width types, bit and memory helpers, single-thread Heap, PlatformHooks and error hooks.", "Типы фиксированной ширины, побитовые и memory-помощники, однопоточный Heap, PlatformHooks и хуки ошибок."), "base"],
    [B("STL-free support headers", "Опорные заголовки без STL"), "ftl", "traits.hpp, utility.hpp, limits.hpp, placement.hpp, atomic.hpp, source_location.hpp, concepts.hpp, cstr.hpp, fmt.hpp, sys.hpp", B("Self-contained replacements for STL/C++ standard headers outside Tests and opt-in Bridge/StlBridge.hpp; freestanding audit reports zero undefined libc symbols; OS ABI calls remain in platform layers.", "Самодостаточные замены STL/стандартных заголовков C++ вне Tests и опционального Bridge/StlBridge.hpp; freestanding-аудит сообщает ноль неопределённых символов libc; вызовы ABI ОС остаются в платформенном слое."), "support"],
    [B("Umbrella and prototype helpers", "Зонтик и помощники прототипов"), "ftl · ftl::random<T> · ftl::conv · ftl::time", "ftl.hpp (core), ftl_sf.hpp (optional SF), random.hpp, convert.hpp, time.hpp", B("Core-only ftl.hpp + ftl_core umbrella and Examples/QuickStart.cpp; lowercase core containers; ftl::random<T> gen/real/chance/token (xoshiro256** + OS CSPRNG tokens) and low-level ftl::rng; conv::ToString/TryParse/hex returning ftl::string; sleep::nano(100)/pure/hybrid monotonic time; no SF headers in core utils.", "Core-зонтик ftl.hpp + ftl_core и Examples/QuickStart.cpp; core-контейнеры с именем в нижнем регистре; ftl::random<T> gen/real/chance/token (xoshiro256** + токены CSPRNG ОС) и низкоуровневый ftl::rng; conv::ToString/TryParse/hex с возвратом ftl::string; sleep::nano(100)/pure/hybrid и монотонное время; без SF-заголовков в core-утилитах."), "ftl"],
    [B("Core release path", "Core-релизный путь"), "ftl", "ftl.hpp, core/containers.hpp, core/network.hpp, core/reactor.hpp, core/crypto.hpp, CMake ftl_core", B("Pure ftl:: release path with zero SF checks/contracts/logs and no SF sources or compile definitions; audited by Tests/audit_core_no_sf.sh; CoreContainersTest, CoreNetworkTest and CoreCryptoTest cover containers, network/reactor and crypto.", "Чистый релизный путь ftl:: без проверок/контрактов/логов SF и без SF-исходников/define; проверяется Tests/audit_core_no_sf.sh; CoreContainersTest, CoreNetworkTest и CoreCryptoTest покрывают контейнеры, сеть/реактор и криптографию."), "core_release"],
    [B("Thread primitives and MT allocator", "Примитивы потоков и MT-аллокатор"), "ftl::mt", "mt.hpp, allocator.cpp", B("Atomics, mutexes, condition variable, semaphore, latch, barrier, OnceFlag, Thread; synchronized allocator with per-thread caches.", "Атомики, мьютексы, condition variable, семафор, latch, barrier, OnceFlag, Thread; синхронизированный аллокатор с кэшами на поток."), "base"],
    [B("SF safety framework (optional crutch)", "Слой безопасности SF (опциональный костыль)"), "ftl::sf", "ftl_sf.hpp + config.hpp, checks.hpp, contract.hpp, diagnostics.hpp, alloc.hpp, ptr.hpp, clock.hpp, scheduler.hpp, parallel.hpp", B("Optional safety/stability crutch separate from ftl_core: named LIGHT/MEDIUM/HARD tiers, bilingual EN/RU diagnostics and contract engine; Debug fail-fast trap, Release soft containment keeps the program alive; checked allocation, smart pointers, calibrated clock, Scheduler/parallel. Legacy Pascal names and lowercase aliases remain.", "Опциональная страховка/стабильность отдельно от ftl_core: именованные уровни LIGHT/MEDIUM/HARD, двуязычная диагностика EN/RU и движок контрактов; Debug fail-fast trap, Release мягко удерживает ошибку и оставляет программу живой; проверяемое выделение, умные указатели, калиброванные часы, Scheduler/parallel. Старые Pascal-имена и lowerCamel-псевдонимы сохранены."), "sf"],
    [B("SF layer advisor and compile profile", "Советчик слоёв SF и compile-профиль"), "ftl::sf::advice", "advice.hpp · diagnostics.hpp · config.hpp · CMakeLists.txt · Tools/SafetyCompile.cmake", B("Debug SF cross-thread container guard emits one-time SF-LAYER-01..12 bilingual advice for 12 module categories; AdviceFor/LayerOf/Hint/DescribeLayerHints/Explain(\"layers\"/\"namespaces\"), SF_REQUIRE_*/SF_ADVISE_LAYER/SF_THREAD_SAFE; Release has no guard/hint. FTL_SAFETY_COMPILE=ON forces HARD, defines FTL_SAFETY_COMPILE=1 and runs ftl_safety_compile two nested Debug HARD sanitizer passes (memory ASan+UBSan+LSan, threads TSan, 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF); core ftl_core stays zero-SF.", "Debug SF сторож межпоточного доступа к контейнерам печатает одноразовые SF-LAYER-01..12 советы для 12 категорий модулей; AdviceFor/LayerOf/Hint/DescribeLayerHints/Explain(\"layers\"/\"namespaces\"), SF_REQUIRE_*/SF_ADVISE_LAYER/SF_THREAD_SAFE; в Release нет сторожа/подсказок. FTL_SAFETY_COMPILE=ON включает HARD, определяет FTL_SAFETY_COMPILE=1 и запускает ftl_safety_compile: два вложенных Debug HARD санитайзер-прохода (memory ASan+UBSan+LSan, threads TSan, по 54 теста с FTL_BUILD_PROTOCOL_TESTS=OFF); core ftl_core остаётся zero-SF."), "layers"],
    [B("Examples, projects and stress report", "Примеры, проекты и стресс-отчёт"), "ftl · ftl_core · tests baseline", "Examples/Calculator.cpp, Examples/Battleship.cpp, Tests/BattleshipStl.cpp, Tests/StressCompare.cpp, Tests/StressSafetyProbe.cpp, Tests/StressCompare.rs, STRESS_REPORT.md", B("Core-only Calculator (48 checks, --eval/--bench, ~499 ns/op GCC Release) and Battleship (--smoke/--bench, 2484 ns/game vs STL 4435 ns/game ≈1.79×) examples; STL baseline battleship_stl; stress/safety report STRESS_REPORT.md with 7-variant matrix, safety probes, honest caveats, measured Rust std (rustc 1.100.1) and external alternatives (Abseil/Boost/mimalloc/Boost.Asio).", "Core-примеры Calculator (48 проверок, --eval/--bench, ~499 нс/оп GCC Release) и Battleship (--smoke/--bench, 2484 нс/игру против STL 4435 нс/игру ≈1.79×); STL-база battleship_stl; stress/safety-отчёт STRESS_REPORT.md с матрицей из 7 вариантов, safety-пробами, честными оговорками и измеренным Rust std (rustc 1.100.1)."), "projects"],
    [B("Core containers", "Core-контейнеры"), "ftl", "core/containers.hpp: vector.hpp, string.hpp, deque.hpp, list.hpp, hash_map.hpp, optional.hpp, array.hpp, span.hpp, ring_buffer.hpp", B("Lowercase-first core containers: ftl::vector, 16-byte ftl::string with 15-char SSO, ftl::deque, ftl::list, ftl::hashMap, ftl::optional, ftl::array, ftl::span, ftl::ringBuffer; bool/nullptr failure, no SF checks or diagnostics.", "Core-контейнеры с первой частью имени в нижнем регистре: ftl::vector, 16-байтовый ftl::string с SSO на 15 символов, ftl::deque, ftl::list, ftl::hashMap, ftl::optional, ftl::array, ftl::span, ftl::ringBuffer; ошибки через bool/nullptr, без проверок и диагностики SF."), "core_containers"],
    [B("SF containers and aliases", "SF-контейнеры и псевдонимы"), "ftl::sf · ftl::sf::mt", "vector.hpp, string.hpp, deque.hpp, list.hpp, map.hpp, optional.hpp, array.hpp, span.hpp, ring_buffer.hpp, ptr.hpp", B("Optional checked SF containers, smart pointers, Locked and mt wrappers; lowerCamel aliases vector/string/deque/list/hashMap/optional/array/span/ringBuffer/uniquePtr/sharedPtr/weakPtr plus mt::vector/string/hashMap; legacy Pascal names remain.", "Опциональные проверяемые контейнеры SF, умные указатели, Locked и mt-обёртки; lowerCamel-псевдонимы vector/string/deque/list/hashMap/optional/array/span/ringBuffer/uniquePtr/sharedPtr/weakPtr плюс mt::vector/string/hashMap; старые Pascal-имена сохранены."), "containers"],
    [B("Parallel, algorithms, entry", "Параллелизм, алгоритмы, вход"), "ftl::mt · ftl::algo · ftl::sf", "parallel.hpp + scheduler.hpp (SF layer), algorithms.hpp, vectorize.hpp, entry.hpp", B("Parallel loops, deterministic reduce, transform, TaskGroup, Pipeline, ThreadLocal and Scheduler live in the optional SF layer (ftl_sf.hpp + ftl); pointer+count algorithms, vectorization macros and usermode/freestanding/kernel/RTOS entry wrappers are available to the core build.", "Параллельные циклы, детерминированный reduce, transform, TaskGroup, Pipeline, ThreadLocal и Scheduler живут в опциональном SF-слое (ftl_sf.hpp + ftl); алгоритмы по указателю и длине, макросы векторизации и обёртки входа usermode/freestanding/ядро/RTOS доступны core-сборке."), "parallel"],
    [B("Network, reactor and codec", "Сеть, реактор и кодек"), "ftl::net · ftl::sf::net · ftl::nw", "core/network.hpp, core/reactor.hpp, network.hpp, reactor.hpp, network_codec.hpp", B("Core release ftl::net: buffers, ByteReader/Writer, CRC32, frames, TCP/UDP/Poll sockets, static-dispatch Reactor (io_uring/epoll/kqueue/poll/select), HighloadServer and transport hooks without SF checks; SF ftl::sf::net checked compatibility layer and ftl::nw experimental packet codec remain.", "Core-релиз ftl::net: буферы, ByteReader/Writer, CRC32, кадры, сокеты TCP/UDP/Poll, Reactor со статической диспетчеризацией (io_uring/epoll/kqueue/poll/select), HighloadServer и хуки транспорта без проверок SF; проверяемый слой совместимости ftl::sf::net и экспериментальный пакетный кодек ftl::nw сохранены."), "network"],
    [B("Readiness reactor backends", "Бэкенды реактора готовности"), "ftl::net · ftl::sf::net", "core/reactor.hpp + core/network.hpp · SF reactor.hpp compatibility", B("Zero-cost static-dispatch Reactor in core ftl::net with fixed backend tables, caller-owned event buffers, DetectBestBackend/BestReactorBackend and no per-event heap; ftl::sf::net keeps the checked SF compatibility facade.", "Zero-cost Reactor со статической диспетчеризацией в core ftl::net с фиксированными таблицами бэкендов, буферами событий вызывающего, DetectBestBackend/BestReactorBackend и без выделений на событие; ftl::sf::net сохраняет проверяемый фасад совместимости SF."), "reactor"],
    [B("Highload reactor server", "Высоконагруженный сервер-реактор"), "ftl::net · ftl::sf::net", "core/network.hpp + core/reactor.hpp · SF network.hpp compatibility", B("Core release ftl::net::HighloadServer with per-worker SO_REUSEPORT/Reactor/eventfd/timers/slots/pools and zero-copy pooled Send/SendFrame/AcquireOutput/CommitOutput; SF ftl::sf::net checked compatibility facade remains; site/server.cpp uses core ftl::net::HighloadServer.", "Core-релиз ftl::net::HighloadServer с SO_REUSEPORT/Reactor/eventfd/таймерами/слотами/пулами на воркер и zero-copy pooled Send/SendFrame/AcquireOutput/CommitOutput; проверяемый фасад совместимости ftl::sf::net сохранён; site/server.cpp использует core ftl::net::HighloadServer."), "core_highload"],
    [B("Crypto (experimental)", "Криптография (эксперимент)"), "ftl::crypto · ftl::sf compatibility", "core/crypto.hpp + crypto headers", B("Core facade ftl::crypto aliases all public crypto (SHA-2/3, BLAKE2/3, HMAC/HKDF/PBKDF2, Argon2, ChaCha20/XChaCha20-Poly1305, AES/GCM/SIV, ASCON, SipHash, Threefish, Base64/Hex, SecureRandom); ftl::sf::* names remain for SF compatibility. Experimental and unaudited.", "Core-фасад ftl::crypto псевдонимизирует всю публичную криптографию (SHA-2/3, BLAKE2/3, HMAC/HKDF/PBKDF2, Argon2, ChaCha20/XChaCha20-Poly1305, AES/GCM/SIV, ASCON, SipHash, Threefish, Base64/Hex, SecureRandom); имена ftl::sf::* сохранены для совместимости SF. Экспериментально и без аудита."), "crypto_core"],
    [B("Protocol layer (v0.6.3-beta, experimental)", "Протокольный слой (v0.6.3-beta, экспериментально)"), "ftl::protocol · ftl::http · ftl::protocol::http3/tls/quic/qpack/x509", "protocol/http*.hpp, websocket.hpp, wss.hpp, tls.hpp, https.hpp, http2.hpp, hpack.hpp, quic*.hpp, qpack.hpp, http3.hpp, dns.hpp, redis.hpp, mqtt.hpp, x25519.hpp, ed25519.hpp, x509.hpp, sha1.hpp", B("Integrated experimental v0.6.3-beta stack: HTTP/1.1 server/client, HTTPS/TLS 1.3 with BasicConstraints/KeyUsage/EKU chain enforcement, HTTP/2 (h2c + h2 over TLS ALPN, bounded static buffers), HTTP/3/QUIC (single event loop, Initial/anti-amplification, 256 streams, QPACK hardening), WebSocket/WSS (strict host/handshake), DNS, Redis RESP2/RESP3 (parseDouble fixed), MQTT 3.1.1; lowercase-first entities with legacy Pascal aliases; zero-STL/CRT headers; 14 POSIX protocol tests (69 default CTest targets) with curl/OpenSSL/Node interop and RFC vectors; nested safety passes 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF.", "Интегрированный экспериментальный стек v0.6.3-beta: сервер/клиент HTTP/1.1, HTTPS/TLS 1.3 с проверкой цепочки BasicConstraints/KeyUsage/EKU, HTTP/2 (h2c + h2 поверх TLS ALPN, ограниченные статические буферы), HTTP/3/QUIC (один event loop, Initial/anti-amplification, 256 потоков, усиление QPACK), WebSocket/WSS (строгий host/handshake), DNS, Redis RESP2/RESP3 (исправлен parseDouble), MQTT 3.1.1; сущности с первой частью имени в нижнем регистре и старыми Pascal-псевдонимами; заголовки без STL/CRT; 14 POSIX-тестов протоколов (69 целей CTest по умолчанию) с интеропом curl/OpenSSL/Node и векторами RFC; вложенные safety-проходы по 54 теста с FTL_BUILD_PROTOCOL_TESTS=OFF."), "protocol"],
    [B("OS, console, files, mmap", "ОС, консоль, файлы, mmap"), "ftl::os · ftl::fs · ftl", "os headers (system, environment, process, dynamic_library, pipe, terminal, virtual_memory), nt.hpp, console.hpp, filesystem.hpp, mmap.hpp", B("System, environment, process, dynamic library, pipe, terminal and virtual memory; buffered print/input; filesystem ops; MappedFile over POSIX mmap.", "Система, окружение, процессы, динамическая загрузка, каналы, терминал и виртуальная память; буферизованные print/input; операции ФС; MappedFile поверх POSIX mmap."), "os"],
    [B("Native syscall layer", "Нативный слой системных вызовов"), "ftl::nt", "nt.hpp · linux_sys, guarded posix/win32, Mapping, Futex, Mutex, ConditionVariable, NativeAllocator", B("Raw Linux x86-64/aarch64 syscall wrappers, guarded POSIX/Win32 backends and portable facade with cross aliases ftl::nt::sf and ftl::sf::nt; use for direct OS control, keep ftl::mt::alloc on hot allocation paths.", "Сырые обёртки системных вызовов Linux x86-64/aarch64, закрытые guards бэкенды POSIX/Win32 и переносимый фасад с взаимными псевдонимами ftl::nt::sf и ftl::sf::nt; для прямого контроля ОС, на горячих путях выделения оставляйте ftl::mt::alloc."), "nt"],
    [B("Math", "Математика"), "ftl::ma", "math/math.hpp + core, geo, simd, phys, render, noise, interp, rng", B("Vec/Mat/Quat, geometry queries and AVX2 batches, scalar/AVX2 dispatch, physics integrators and rigid bodies, BRDF/tonemap, noise, interpolation, deterministic RNGs; SF-free in the core path.", "Vec/Mat/Quat, геометрические запросы и AVX2-пакеты, диспетчер scalar/AVX2, интеграторы физики и твёрдые тела, BRDF/tonemap, шум, интерполяция, детерминированные ГПСЧ; без SF в core-пути."), "math"],
  ],
  numbers: [
    [B("Allocator · 64 B allocation pair", "Аллокатор · пара выделений 64 Б"), N("1.87×", "num current"), B("vs new/delete (5.63 vs 10.56 ns) · earlier 1.8–2.1× · prior 1.8×", "против new/delete (5.63 против 10.56 нс) · ранее 1.8–2.1× · прошлый 1.8×")],
    [B("ftl::sf::Vector push_back · 300k int", "ftl::sf::Vector push_back · 300k int"), N("1.12×", "num current"), B("vs std::vector (5.13 vs 5.75 ns/elem) · earlier 6–8× · prior 11.36×", "против std::vector (5.13 против 5.75 нс/элем) · ранее 6–8× · прошлый 11.36×")],
    [B("ftl::sf::HashMap insert + find · 100k keys", "ftl::sf::HashMap insert + find · 100k ключей"), N("0.73×", "num current"), B("vs std::unordered_map (44.76 vs 32.58 ns/elem) · earlier 1.5–2.3× · prior 1.74×", "против std::unordered_map (44.76 против 32.58 нс/элем) · ранее 1.5–2.3× · прошлый 1.74×")],
    [B("ftl::sf::SharedPtr copy + destroy", "ftl::sf::SharedPtr copy + destroy"), N("1.67×", "num current"), B("vs std::shared_ptr (4.27 vs 7.15 ns) · earlier 1.4–1.6× · prior 1.52×", "против std::shared_ptr (4.27 против 7.15 нс) · ранее 1.4–1.6× · прошлый 1.52×")],
    [B("ParallelFor · heavy · 10M · 24 workers", "ParallelFor · тяжёлая · 10M · 24 воркера"), N("8.78× / 11.91× / 11.36×", "num current"), B("Static / Dynamic / Guided vs single thread · 24 workers final run · light 10M 1.97/2.32/2.26× · 100M light 0.92/0.94/0.91× (memory-bound) · earlier 4-worker run historical", "Static / Dynamic / Guided против одного потока · 24 воркера финальный прогон · лёгкая 10M 1.97/2.32/2.26× · 100M лёгкая 0.92/0.94/0.91× (упор в память) · прежний 4-воркерный прогон исторический")],
    [B("Crypto · 1 MiB buffers", "Криптография · буферы 1 MiB"), N("2470 / 1183 MB/s", "num current"), B("SHA-256 / BLAKE2b-512 · BLAKE3 3690 MB/s · ChaCha20-Poly1305 2225/2253 MB/s · AES-256-GCM 4059 MB/s (1 MiB, runtime SIMD; scalar fallbacks verified)", "SHA-256 / BLAKE2b-512 · BLAKE3 3690 МБ/с · ChaCha20-Poly1305 2225/2253 МБ/с · AES-256-GCM 4059 МБ/с (1 МиБ, runtime SIMD; скалярный fallback проверен)")],
    [B("Frame codec · 256 B encode + decode", "Кадровый кодек · 256 Б кодирование + декодирование"), N("1.455 µs", "num current"), B("1455.34 ns/op · ~0.35 GB/s · earlier ~1.45 µs · prior 1.76 µs", "1455.34 нс/оп · ~0.35 ГБ/с · ранее ~1.45 µs · прошлый 1.76 µs")],
    [B("Native ftl::nt · gettid / clock_gettime", "Нативный ftl::nt · gettid / clock_gettime"), N("~211 vs ~227 ns · ~266.75 vs ~15.54 ns", "num current"), B("raw vs glibc/vDSO · ~17.16× slower raw clock · bypassing libc is not generally faster · one noisy host, measured, not a guarantee", "сырой против glibc/vDSO · сырой clock ~17.16× медленнее · обход libc в целом не быстрее · один шумный хост, измерено, не гарантия")],
    [B("Scalable network · BenchNetScale 2w/p8 epoll / io_uring", "Масштабируемая сеть · BenchNetScale 2w/p8 epoll / io_uring"), N("2.96M / 3.23M RPS", "num current"), B("vs Asio 2.52M (1.17× / 1.28×) · separate server/client processes · 3×1500 ms · errors=0 · checksum 0x7a4f9eebdb6f59ef · 16w/p32 ~21.0M/20.87M parity · historical same-process 2026-12-30 C10K 734521/726902 RPS retained", "против Asio 2.52M (1.17× / 1.28×) · отдельные процессы сервер/клиент · 3×1500 мс · errors=0 · checksum 0x7a4f9eebdb6f59ef · 16w/p32 ~21.0M/20.87M паритет · исторические same-process 2026-12-30 C10K 734521/726902 RPS сохранены")],
    [B("AVX2 runtime · normalize / Perlin / AVX2 sum", "AVX2 runtime · normalize / Perlin / AVX2 sum"), N("9.12× / 13.04× / 8.03×", "num current"), B("MathBench final (Perlin/Fbm batch bit-exact scalar; Perlin 13.04×, Fbm 22.20×, dot 1.00× GCC) / AlgorithmsBench sort 1.73/3.89/3.44× at 1k/10k/100k · one noisy host, measured, not a guarantee", "MathBench финальный (Perlin/Fbm batch побитово равен скаляру; Perlin 13.04×, Fbm 22.20×, dot 1.00× GCC) / AlgorithmsBench сортировка 1.73/3.89/3.44× на 1k/10k/100k · один шумный хост, измерено, не гарантия")],
  ],
  explore: [
    { href: "learn.html", tag: B("Guide", "Учебник"), name: B("3-level Learn tab", "Трёхуровневый учебник"), desc: B("Beginner, Intermediate and Advanced internals with syntax-highlighted examples, settings tables and live widgets, bilingual EN/RU.", "Чайник, Средний и Advanced internals с подсвеченными примерами, таблицами настроек и живыми виджетами, EN/RU.") },
    { href: "docs.html", tag: B("Reference", "Справочник"), name: B("API documentation", "Документация API"), desc: B("Every public module family with signature, usage example, caveats and performance/safety notes. Searchable and collapsible, EN/RU.", "Все публичные семейства модулей: сигнатура, пример, оговорки и заметки о производительности/безопасности. Поиск и сворачивание, EN/RU.") },
    { href: "benchmarks.html", tag: B("Numbers", "Числа"), name: B("Benchmarks", "Бенчмарки"), desc: B("Current-run tables, earlier ranges, interactive comparisons and methodology caveats from one noisy host.", "Таблицы текущего прогона, прежние диапазоны, интерактивные сравнения и методика с оговорками для одного шумного хоста.") },
    { href: "lab.html", tag: B("Model", "Модель"), name: B("3D scaling lab", "3D-лаборатория"), desc: B("Strict WebGL2 field with Canvas 2D fallback; projection calibrated to measured 4-worker anchors at 10M elements.", "Сдержанное поле WebGL2 с резервом Canvas 2D; проекция по измеренным опорам для 4 воркеров на 10M элементов.") },
    { href: "roadmap.html", tag: B("Plans", "Планы"), name: B("Roadmap and plans", "Планы и дорожная карта"), desc: B("What is available now vs in validation vs planned only, including kernel, firmware, RTOS/WASM, TLS and the only-in-plans graphics/game-engine boundary.", "Что доступно сейчас, что проверяется и что только планируется: ядро, прошивки, RTOS/WASM, TLS и граница «только в планах» для графики и движка.") },
    { href: "community.html", tag: B("Feedback", "Обратная связь"), name: B("Test and report", "Тестирование и отчёты"), desc: B("Checklist for tests, sanitizers, benchmarks and driver build; how to send reproducible reports and roasts directly to @kaban2402 in Telegram.", "Чек-лист тестов, санитайзеров, бенчмарков и сборки модуля ядра; как присылать воспроизводимые отчёты и разносы напрямую @kaban2402 в Telegram.") }
  ],
  limits: [
    B("Linux x86-64 usermode is runtime-verified. Windows x86-64 is MinGW-w64 compile-verified (GCC/Clang, 0 warnings) and covered by a Wine 11.23 compatibility probe (13/13 key tests rc=0; math tests rc=3 on Wine libm sine tolerance; native Windows/MSVC, macOS and BSD runtime unverified). Emscripten/WASI and kernel/RTOS syntax probes exist; no device/runtime test.", "Linux x86-64 usermode проверен в рантайме. Windows x86-64 компилируется MinGW-w64 (GCC/Clang, 0 предупреждений) и покрыт compatibility-пробой Wine 11.23 (13/13 ключевых тестов rc=0; math-тесты rc=3 из-за точности синуса libm Wine; нативный Windows/MSVC, macOS и BSD рантайм не проверены). Синтаксические пробы Emscripten/WASI и ядра/RTOS есть; без проверки на устройстве/в рантайме."),
    B("Crypto is experimental and unaudited. Do not use it for production TLS, certificate validation or long-term secrets.", "Криптография экспериментальна и без аудита. Не используйте её для продуктивного TLS, проверки сертификатов или долгосрочных секретов."),
    B("Integrated v0.6.3-beta protocol layer (protocol/) is experimental and POSIX-tested only: HTTP/1.1, HTTP/2, HTTP/3/QUIC, TLS 1.3, WebSocket/WSS, DNS, Redis and MQTT. Protocol TLS supports only TLS 1.3 Ed25519/X25519/SHA-256 suites (no RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR; chain validation enforces BasicConstraints CA/pathLen, KeyUsage and EKU serverAuth/clientAuth/any on leaf/intermediate/trust anchor, validity/hostname/SAN); HTTP chunked requests return 501, no Range/Last-Modified, finite SSE, static maxStaticFileBytes=4 MiB (413 above); HTTP/2 has no push or streaming response API and static buffers are bounded (maxH2FileBytes=4 MiB, maxH2TotalBufferedBytes=16 MiB, maxH2ConcurrentLargeResponses=4, maxConcurrentStreams=16, 413/429/503); httpServer::stop() hard-closes active h2/TLS without graceful GOAWAY/close_notify drain; QUIC/HTTP3 is one event loop (workers>1 rejected) with Initial>=1200/anti-amplification, 256 streams (100 bidi + 100 uni advertised), no Retry/0-RTT/stateless reset/migration/key update/push/datagrams/trailers/CONNECT and no HTTP/3 client; Redis has no TLS/cluster/Sentinel/RESP3 streamed; MQTT has no 5/WS/TLS and synchronous keep-alive. 69 default Linux CTest targets (55 base + 14 POSIX protocol); nested safety passes 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF; TSan full matrix has pre-existing core/network races. MinGW runtime for the new modules is unverified; not a production security boundary.", "Интегрированный протокольный слой v0.6.3-beta (protocol/) экспериментален и проверен только на POSIX: HTTP/1.1, HTTP/2, HTTP/3/QUIC, TLS 1.3, WebSocket/WSS, DNS, Redis и MQTT. Протокольный TLS поддерживает только наборы TLS 1.3 Ed25519/X25519/SHA-256 (без RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR; проверка цепочки требует BasicConstraints CA/pathLen, KeyUsage и EKU serverAuth/clientAuth/any на листе/промежуточном/якоре, срок/hostname/SAN); chunked-запросы HTTP возвращают 501, нет Range/Last-Modified, SSE конечный, статика maxStaticFileBytes=4 МиБ (выше 413); в HTTP/2 нет push и потокового API ответа, статические буферы ограничены (maxH2FileBytes=4 МиБ, maxH2TotalBufferedBytes=16 МиБ, maxH2ConcurrentLargeResponses=4, maxConcurrentStreams=16, 413/429/503); httpServer::stop() жёстко закрывает активные h2/TLS без плавного GOAWAY/close_notify; QUIC/HTTP3 — один event loop (workers>1 отклоняется) с Initial>=1200/anti-amplification, 256 потоков (заявлено 100 bidi + 100 uni), без Retry/0-RTT/stateless reset/миграции/key update/push/datagrams/trailers/CONNECT и без HTTP/3-клиента; Redis без TLS/cluster/Sentinel/RESP3 streamed; MQTT без 5/WS/TLS и с синхронным keep-alive. 69 целей CTest в Linux по умолчанию (55 базовых + 14 POSIX-тестов протоколов); вложенные safety-проходы по 54 теста с FTL_BUILD_PROTOCOL_TESTS=OFF; полная матрица TSan имеет известные старые гонки core/network. Рантайм MinGW для новых модулей не проверялся; не продуктивная граница безопасности."),
    B("ftl::nw is an experimental packet codec with ChaCha20-Poly1305 and a replay window; it performs no key exchange and is not TLS. The integrated protocol/ layer is experimental and verified by 69 default Linux CTest targets (55 base + 14 POSIX protocol tests); recorded v0.6.2 benchmarks remain historical.", "ftl::nw — экспериментальный пакетный кодек с ChaCha20-Poly1305 и окном replay; он не выполняет обмен ключами и не является TLS. Интегрированный слой protocol/ экспериментален и проверяется 69 целями CTest в Linux по умолчанию (55 базовых + 14 POSIX-тестов протоколов); записанные бенчмарки v0.6.2 остаются историческими."),
    B("Kernel module entry macros and Examples/kernel are in tree, but module load and execution were not exercised by the host CI here.", "Макросы входа модуля ядра и Examples/kernel есть в дереве, но загрузка и исполнение модуля не проверялись CI хоста."),
    B("FTL is beta v0.6.3-beta: API surface may change while parallel, math, highload/reactor, codec, OS and prototype modules are stabilized. Expect churn without compatibility shims.", "FTL — бета v0.6.3-beta: поверхность API может меняться, пока стабилизируются parallel, math, highload/reactor, codec, OS и прототипные модули. Возможны изменения без слоёв совместимости."),
    B("Examples and stress comparison numbers are indicative one-host results, not new benchmark tables: Calculator ~499 ns/op is cold-start GCC Release; Battleship is a light game mostly RNG-driven (FTL 2484 vs STL 4435 ns/game, 0 hot-loop alloc; STL more compact, FTL freestanding/faster); stress comparison in STRESS_REPORT.md uses one noisy host; final 2026-12-31 Rust std (rustc 1.100.1, SipHash-1-3 caveat), Abseil, Boost, mimalloc and Boost.Asio are in section 11 (2026-12-30 matrix historical); ASan misses FTL core custom mmap allocator redzones, dangling find()-> segfaults non-sanitized variants; BenchNetScale 1.5× target over Asio not reached (max ~1.28×); historical 2026-12-20 7-variant matrix retained.", "Числа примеров и stress-сравнения — ориентировочные однохостовые результаты, а не новые таблицы бенчмарков: Calculator ~499 нс/оп — cold-start GCC Release; Battleship — лёгкая игра с разницей в основном из-за RNG (FTL 2484 против STL 4435 нс/игру, 0 hot-loop аллокаций; STL компактнее, FTL freestanding/быстрее); stress-сравнение в STRESS_REPORT.md снято на одном шумном хосте; финальные 2026-12-31 Rust std (rustc 1.100.1, оговорка SipHash-1-3), Abseil, Boost, mimalloc и Boost.Asio — в разделе 11 (матрица 2026-12-30 историческая); ASan пропускает redzones кастомного mmap-аллокатора FTL core, висячий find()-> даёт segfault в несанитизированных вариантах; цель BenchNetScale 1.5× над Asio не достигнута (максимум ~1.28×); историческая матрица 7 вариантов от 2026-12-20 сохранена."),
    B("SF layer advisor is Debug-only guidance, not a race detector or proof: 16-byte String and pointer control blocks are not auto-guarded, Release has no guard/hint, core ftl.hpp/ftl_core has no advisor code. FTL_SAFETY_COMPILE runs two nested Debug HARD sanitizer passes (memory ASan+UBSan+LSan and threads TSan, 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF) plus strict compile-time checks, but it is not formal verification, external crypto audit or a guarantee on every host.", "Советчик слоёв SF — только Debug-подсказка, а не детектор гонок и не доказательство: 16-байтная String и контрольные блоки указателей не охраняются автоматически, в Release нет сторожа/подсказок, в core ftl.hpp/ftl_core нет кода советчика. FTL_SAFETY_COMPILE запускает два вложенных Debug HARD санитайзер-прохода (memory ASan+UBSan+LSan и threads TSan, по 54 теста с FTL_BUILD_PROTOCOL_TESTS=OFF) плюс строгие compile-time проверки, но это не формальная верификация, не внешний криптоаудит и не гарантия на каждом хосте."),
    B("Core release has no SF safety net: bounds checks, contracts, diagnostics and heavy allocation are absent from ftl.hpp + ftl_core, so validate inputs and check bool/nullptr returns yourself. The optional SF layer is a crutch for prototypes, debugging and stable Release soft containment, not a proof of correctness.", "В core-релизе нет страховки SF: проверок границ, контрактов, диагностики и тяжёлого аллокатора в ftl.hpp + ftl_core нет, поэтому проверяйте входы и возвраты bool/nullptr сами. Опциональный SF-слой — костыль для прототипов, отладки и мягкого удержания в стабильном Release, а не доказательство корректности."),
    B("Benchmarks come from one noisy host and best-of-N runs; earlier rows predate the core/SF split and came from the full SF build. Current-run crypto and string numbers differ from earlier ranges; core size-mode and TortureCompare rows are in README.md; re-run locally before relying on them.", "Бенчмарки сняты на одном шумном хосте методом best-of-N; ранние строки сделаны до разделения на core/SF на полной SF-сборке. Текущие числа криптографии и строк отличаются от прежних диапазонов; core size-режим и TortureCompare — в README.md; перепроверяйте локально."),
    B("16 B ftl::string squeeze keeps the ABI/layout unchanged (single-ctz inline size, one-store <10000 decimal, single-multiply small-word hash, FingerprintByte bits 13..19, inline append 9..15 fast path restored; native CopyBench append_13B 1.57–1.66× vs std::string). Windows TLS/FLS use-after-free fixed in mt.cpp; Wine 11.23 compatibility probe: 13/13 key exe GCC/Clang rc=0, math_test/math_core_geo_test rc=3 on Wine libm sine tolerance (native Linux PASS), mt_bench pinned rc=0 (unpinned may exceed 120–150 s), reactor_bench Select is a compatibility probe not perf; Wine is not native Windows performance.", "Сжатие 16-байтного ftl::string не меняет ABI/layout (размер inline через один ctz, запись чисел <10000 одним 8-байтным store, хеш малого слова одним умножением, FingerprintByte биты 13..19, восстановлен inline append 9..15; нативный CopyBench append_13B 1.57–1.66× против std::string). Windows TLS/FLS use-after-free исправлен в mt.cpp; compatibility-проба Wine 11.23: 13/13 ключевых exe GCC/Clang rc=0, math_test/math_core_geo_test rc=3 из-за точности синуса libm Wine (нативный Linux PASS), mt_bench с pin rc=0 (без pin может превысить 120–150 с), reactor_bench Select — compatibility-проба, не perf; Wine не является нативной производительностью Windows."),
    B("Library, app code, Examples and site/server.cpp are STL/CRT-free (Tests and opt-in Bridge/StlBridge.hpp may use std); OS ABI calls (POSIX sockets/pthread/fork/exec/poll/ioctl/stat/mmap and guarded Win32/macOS branches) remain, and freestanding support is not a universally libc-free runtime.", "Библиотека, код приложений, Examples и site/server.cpp свободны от STL/CRT (std допускается в Tests и опциональном Bridge/StlBridge.hpp); вызовы ABI ОС (POSIX sockets/pthread/fork/exec/poll/ioctl/stat/mmap и закрытые guards ветки Win32/macOS) остаются, а freestanding-поддержка не делает среду универсально свободной от libc."),
    B("ftl::nt bypassing libc is not generally faster: raw clock_gettime is ~17.16× slower than vDSO, mmap is within noise and NativeAllocator is ~19.5–19.9 ns vs ftl::mt::alloc 2.59–2.95 ns on small blocks. Use ftl::nt for direct OS control/portability, keep ftl::mt::alloc on hot allocation paths; native numbers are one noisy host, measured, not a guarantee.", "Обход libc через ftl::nt в целом не быстрее: сырой clock_gettime ~17.16× медленнее vDSO, mmap в пределах шума, а NativeAllocator ~19.5–19.9 нс против 2.59–2.95 нс у ftl::mt::alloc на малых блоках. Используйте ftl::nt для прямого контроля ОС/переносимости, на горячих путях выделения оставляйте ftl::mt::alloc; нативные числа — один шумный хост, измерено, не гарантия."),
    B("Highload: historical 2026-12-30 ReactorBench numbers are same-process loopback (8 client threads, 3 s/case); current BenchNetScale uses separate server/client processes, loopback, 3×1500 ms, errors=0, checksum 0x7a4f9eebdb6f59ef, idle 0%, client CPU ~230–560%; 1.5× over Asio target not reached (max ~1.28× at 2w/p8 io_uring), 2.5–3.3M RPS target reached; core async io_uring completion not mirrored in SF readiness reactor/network; Windows Select single-worker compatibility only; core/reactor_iocp.hpp experimental/unintegrated; poll fallback 1024 fds; numbers are not hardware limits or guarantees.", "Highload: исторические числа ReactorBench 2026-12-30 — same-process loopback (8 клиентских потоков, 3 с/кейс); текущий BenchNetScale использует отдельные процессы сервер/клиент, loopback, 3×1500 мс, errors=0, checksum 0x7a4f9eebdb6f59ef, idle 0%, CPU клиента ~230–560%; цель 1.5× над Asio не достигнута (максимум ~1.28× на 2w/p8 io_uring), цель 2.5–3.3M RPS достигнута; async io_uring completion в core не зеркалится в SF readiness reactor/network; Windows Select — только однопоточная совместимость; core/reactor_iocp.hpp экспериментален/не интегрирован; фолбэк poll 1024 fd; числа не пределы железа и не гарантии."),
    B("Crypto vector audit (172304 checks, CRYPTO_AUDIT.md) is not an independent external audit and does not prove hardware side-channel resistance; AES-NI local vector registers are not claimed wiped. Production TLS, certificates and long-term secrets still require external review.", "Векторный аудит криптографии (172304 проверки, CRYPTO_AUDIT.md) не является независимым внешним аудитом и не доказывает стойкость к аппаратным побочным каналам; локальные векторные регистры AES-NI не заявляются затёртыми. Продуктивный TLS, сертификаты и долгосрочные секреты всё ещё требуют внешнего ревью.")
  ]
};

const BENCH = {
  tables: [
    {
      title: B("Containers, memory and strings", "Контейнеры, память и строки"),
      headers: [B("Benchmark", "Бенчмарк"), B("Metric", "Метрика"), B("Current run", "Текущий прогон"), B("Previous / range", "Прежний / диапазон"), B("Notes", "Примечания")],
      rows: [
        [B("Allocator · 64 B pair", "Аллокатор · пара 64 Б"), B("Speedup vs new/delete", "Ускорение против new/delete"), N("1.87×", "num current"), N("1.8–2.1× earlier · 1.8× prior"), B("Current: 5.63 ns vs new/delete 10.56 ns; earlier range 1.8–2.1×, prior run 1.8×.", "Текущий: 5.63 нс против new/delete 10.56 нс; прежний диапазон 1.8–2.1×, прошлый прогон 1.8×.")],
        [B("ftl::sf::Vector push_back · 300k int", "ftl::sf::Vector push_back · 300k int"), B("Speedup vs std::vector", "Ускорение против std::vector"), N("1.12×", "num current"), N("6–8× earlier · 11.36× prior"), B("Current: 5.13 vs 5.75 ns/elem (1.12×); earlier 6–8×, prior 11.36×. Much slower than earlier runs on this host; re-measure locally.", "Текущий: 5.13 против 5.75 нс/элем (1.12×); ранее 6–8×, прошлый 11.36×. Сильно медленнее прежних прогонов на этом хосте; перемеряйте локально.")],
        [B("ftl::sf::HashMap insert + find · 100k keys", "ftl::sf::HashMap insert + find · 100k ключей"), B("Speedup vs std::unordered_map", "Ускорение против std::unordered_map"), N("0.73×", "num current"), N("1.5–2.3× earlier · 1.74× prior"), B("Current: 44.76 vs 32.58 ns/elem (0.73×, slower than baseline this run); earlier 1.5–2.3×, prior 1.74×. Open-addressed map with allocator-backed storage; size-mode core hash benchmarks in README.md are faster than STL.", "Текущий: 44.76 против 32.58 нс/элем (0.73×, медленнее базы в этом прогоне); ранее 1.5–2.3×, прошлый 1.74×. Хеш-таблица с открытой адресацией и памятью через аллокатор; core hash-бенчмарки в size-режиме в README.md быстрее STL.")],
        [B("ftl::sf::SharedPtr copy + destroy", "ftl::sf::SharedPtr copy + destroy"), B("Speedup vs std::shared_ptr", "Ускорение против std::shared_ptr"), N("1.67×", "num current"), N("1.4–1.6× earlier · 1.52× prior"), B("Current: 4.27 vs 7.15 ns (1.67×); earlier 1.4–1.6×, prior 1.52×. Allocator-backed control block with atomic refcounts.", "Текущий: 4.27 против 7.15 нс (1.67×); ранее 1.4–1.6×, прошлый 1.52×. Блок управления через аллокатор с атомарным счётчиком.")],
        [B("String object size", "Размер объекта строки"), B("Bytes per object", "Байт на объект"), N("16 B ftl::sf::String · 32 B mt/std"), N("16 B / 32 B"), B("ftl::sf::mt::String is 32 B and 32-byte aligned; std::string is 32 B on this host. Size is not a speed claim.", "ftl::sf::mt::String — 32 Б с выравниванием 32; std::string на этом хосте — 32 Б. Размер — не заявление о скорости.")],
        [B("String SSO · 15-char ctor + copy + move", "Строки SSO · 15 символов ctor + copy + move"), B("Ratio vs std::string (1.00 = parity)", "Отношение к std::string (1.00 = паритет)"), N("3.60×", "num current"), N("0.67–0.88× earlier"), B("Current: 6.81 vs 24.53 ns (3.60×) — SSO path is faster than std::string in this harness; earlier 0.67–0.88×.", "Текущий: 6.81 против 24.53 нс (3.60×) — SSO-путь быстрее std::string в этом стенде; ранее 0.67–0.88×.")],
        [B("String SSO · 255 B ctor + destroy", "Строки SSO · 255 Б ctor + destroy"), B("Ratio vs std::string (1.00 = parity)", "Отношение к std::string (1.00 = паритет)"), N("0.43×", "num current"), N("0.49–0.96× earlier"), B("Current: 46.48 vs 19.76 ns (0.43×); earlier 0.49–0.96×. 255 B single-allocation heap fallback remains slower; reproduce locally.", "Текущий: 46.48 против 19.76 нс (0.43×); ранее 0.49–0.96×. 255-байтный heap-fallback остаётся медленнее; перепроверьте локально.")],
      ]
    },
    {
      title: B("External STL alternatives · final 2026-12-31 (2026-12-30 matrix historical) · GCC 16.2.1 · one noisy host", "Внешние альтернативы STL · финал 2026-12-31 (матрица 2026-12-30 историческая) · GCC 16.2.1 · один шумный хост"),
      headers: [B("Benchmark", "Бенчмарк"), B("Metric", "Метрика"), B("Current result", "Текущий результат"), B("Comparison", "Сравнение"), B("Notes", "Примечания")],
      rows: [
        [B("Stress entity_sim (ns/op)", "Стресс entity_sim (нс/оп)"), B("Median lower is better", "Медиана, меньше — лучше"), N("FTL 29.23 · STL 86.67 · Abseil 41.31 · Boost 35.07 · Rust 118.07", "num current"), N("FTL 2.97× STL · 1.41× Abseil · 1.20× Boost · 4.04× Rust", "num current"), B("Final 2026-12-31, 7 trials, CPU 2 pinned, identical checksum across all five variants.", "Финал 2026-12-31, 7 прогонов, CPU 2 закреплён, одинаковая контрольная сумма во всех пяти.")],
        [B("Stress command_parse (ns/op)", "Стресс command_parse (нс/оп)"), B("Median lower is better", "Медиана, меньше — лучше"), N("FTL 40.05 · STL 52.11 · Abseil 47.10 · Boost 41.31 · Rust 54.27", "num current"), N("FTL 1.30× STL · 1.18× Abseil · 1.03× Boost · 1.36× Rust", "num current"), B("vs Boost this is parity / slight edge within ±5% noise (previous clean run 42.13 vs 41.64; earlier A/B 38.86–39.68 vs 40.47–41.15), not a guaranteed 1.35× win.", "Против Boost это паритет / лёгкое преимущество в пределах шума ±5% (прошлый чистый прогон 42.13 против 41.64; ранее A/B 38.86–39.68 против 40.47–41.15), а не гарантированная победа 1.35×.")],
        [B("Stress vector_churn (ns/op)", "Стресс vector_churn (нс/оп)"), B("Median lower is better", "Медиана, меньше — лучше"), N("FTL 4.06 · STL 4.25 · Abseil 4.59 · Boost 4.38 · Rust 4.14", "num current"), N("FTL 1.05× STL · 1.13× Abseil · 1.08× Boost · 1.02× Rust", "num current"), B("FTL wins all four; margins 2–13% and near parity vs Rust Vec (4.14 vs 4.06).", "FTL выигрывает у всех четырёх; разрыв 2–13%, почти паритет с Rust Vec (4.14 против 4.06).")],
        [B("Stress map_churn (ns/op)", "Стресс map_churn (нс/оп)"), B("Median lower is better", "Медиана, меньше — лучше"), N("FTL 9.37 · STL 19.05 · Abseil 13.28 · Boost 10.96 · Rust 22.03", "num current"), N("FTL 2.03× STL · 1.42× Abseil · 1.17× Boost · 2.35× Rust", "num current"), B("Rust std HashMap uses randomized SipHash-1-3 (DoS-resistant) vs fast hashes; tuned Rust with fast hasher/itoa/SSO likely closer (not measured). EASTL not measured.", "Rust std HashMap использует рандомизированный SipHash-1-3 (DoS-стойкость) против быстрых хешей; tuned Rust с быстрым хешером/itoa/SSO вероятно ближе (не измерялся). EASTL не измерялся.")],
        [B("Geomean FTL speedup (4 workloads)", "Geomean ускорение FTL (4 нагрузки)"), B("Ratio higher is better", "Отношение, больше — лучше"), N("STL 1.69× · Abseil 1.28× · Boost 1.12× · Rust 1.90×", "num current"), N("FTL wins 4/4 vs STL/Abseil/Rust", "FTL выигрывает 4/4 у STL/Abseil/Rust"), B("Final 2026-12-31; FTL also faster on all four vs Boost, with command_parse in noise.", "Финал 2026-12-31; FTL также быстрее на всех четырёх против Boost, command_parse в пределах шума.")],
        [B("Historical 2026-12-30 matrix (superseded)", "Историческая матрица 2026-12-30 (заменена)"), B("Median ns/op", "Медиана нс/оп"), N("FTL 35.76/54.82/3.98/9.74 · STL 85.70/50.03/4.36/19.06 · Abseil 41.55/46.71/4.57/13.49 · Boost 34.92/40.75/4.30/10.86 · Rust 116.19/53.91/4.19/22.16", "num historical"), B("Historical record only; Boost led entity_sim/command_parse (1.35×) in that run; geomean vs STL/Abseil/Boost/Rust was 1.47×/1.12×/0.97×/1.66×.", "Только историческая запись; Boost вёл на entity_sim/command_parse (1.35×) в том прогоне; geomean против STL/Abseil/Boost/Rust был 1.47×/1.12×/0.97×/1.66×."), B("Order: entity_sim/command_parse/vector_churn/map_churn; 7 trials, CPU 2 pinned; retained as historical in STRESS_REPORT.md.", "Порядок: entity_sim/command_parse/vector_churn/map_churn; 7 прогонов, CPU 2 закреплён; сохранено как историческое в STRESS_REPORT.md.")],
        [B("Allocator batch_churn (ns/op)", "Аллокатор batch_churn (нс/оп)"), B("Lower is better", "Меньше — лучше"), N("FTL mt 5.25 · malloc 12.58 · mimalloc 6.95", "num current"), N("FTL 2.4× malloc · mimalloc 5.45–6.95 across runs", "num current"), B("Tests/Bench/BenchAlloc.cpp final 2026-12-31; identical checksums; mimalloc batch inconsistent (previous clean 5.45 vs FTL 5.57).", "Tests/Bench/BenchAlloc.cpp финал 2026-12-31; одинаковые контрольные суммы; batch mimalloc нестабилен (прошлый чистый 5.45 против FTL 5.57).")],
        [B("Allocator single_churn (ns/op)", "Аллокатор single_churn (нс/оп)"), B("Lower is better", "Меньше — лучше"), N("FTL mt 5.87 · malloc 5.70 · mimalloc 6.52", "num current"), N("FTL ~3% behind malloc · prior clean 6.26/6.10/6.08", "num current"), B("Immediate alloc+free loop; malloc edges out FTL by ~3%; mimalloc noisy.", "Цикл немедленного alloc+free; malloc опережает FTL на ~3%; mimalloc шумный.")],
        [B("Loopback HTTP keep-alive · 4 clients / 2 workers", "Loopback HTTP keep-alive · 4 клиента / 2 воркера"), B("Requests/sec higher is better", "Запросов/с, больше — лучше"), N("FTL HighloadServer 253,049 RPS", "num current"), N("Boost.Asio 266,620 RPS · Asio 1.05× FTL", "num current"), B("Tests/Bench/BenchAsio.cpp; median of 3 repeats, 0 errors, checksum 0xd6ce69e12164b29d; noisy parity, not the main scalable benchmark.", "Tests/Bench/BenchAsio.cpp; медиана 3 повторов, 0 ошибок, checksum 0xd6ce69e12164b29d; шумный паритет, не основной масштабируемый бенчмарк.")],
        [B("Loopback HTTP keep-alive · 8 clients / 4 workers", "Loopback HTTP keep-alive · 8 клиентов / 4 воркера"), B("Requests/sec higher is better", "Запросов/с, больше — лучше"), N("FTL HighloadServer 406,493 RPS", "num current"), N("Boost.Asio 379,488 RPS · FTL 1.07× Asio", "num current"), B("Median of 3 repeats; FTL leads at 8c/4w while Asio leads at 4c/2w — noisy parity; legacy 2026-12-30 numbers superseded.", "Медиана 3 повторов; FTL впереди на 8c/4w, Asio на 4c/2w — шумный паритет; старые числа 2026-12-30 заменены.")]
      ]
    },
    {
      title: B("Scalable network loopback · BenchNetScale · 2026-12-31 · separate server/client processes · 3×1500 ms", "Масштабируемый сетевой loopback · BenchNetScale · 2026-12-31 · отдельные процессы сервер/клиент · 3×1500 мс"),
      headers: [B("Config (workers/clients/connections/pipeline)", "Конфиг (воркеры/клиенты/соединения/pipeline)"), B("FTL epoll RPS", "FTL epoll RPS"), B("Boost.Asio RPS", "Boost.Asio RPS"), B("FTL io_uring RPS", "FTL io_uring RPS"), B("Comparison / notes", "Сравнение / примечания")],
      rows: [
        [B("2w / 4ct / 128c / p8", "2w / 4ct / 128c / p8"), N("2,957,301", "num current"), N("2,522,912", "num current"), N("3,231,995", "num current"), B("epoll 1.17× Asio; io_uring 1.28× (3 trials min 3,221,403 max 3,338,235); epoll p50/p99 305.67/669.74 µs; io_uring 287.87/524.03 µs; Asio 386.10/654.48 µs.", "epoll 1.17× Asio; io_uring 1.28× (3 прогона min 3,221,403 max 3,338,235); epoll p50/p99 305.67/669.74 µs; io_uring 287.87/524.03 µs; Asio 386.10/654.48 µs.")],
        [B("4w / 4ct / 128c / p4", "4w / 4ct / 128c / p4"), N("1,979,216", "num current"), N("1,986,624", "num current"), N("—", "num current"), B("Asio +0.4%, parity.", "Asio +0.4%, паритет.")],
        [B("8w / 8ct / 1024c / p1", "8w / 8ct / 1024c / p1"), N("889,420", "num current"), N("878,046", "num current"), N("—", "num current"), B("FTL +1.3%, parity.", "FTL +1.3%, паритет.")],
        [B("16w / 8ct / 512c / p32", "16w / 8ct / 512c / p32"), N("21,022,656", "num current"), N("20,828,757", "num current"), N("20,874,698", "num current"), B("FTL epoll +0.9%, parity; io_uring 2×1500 ms parity (~20.83M).", "FTL epoll +0.9%, паритет; io_uring 2×1500 мс паритет (~20.83M).")],
        [B("Caveats", "Оговорки"), N("errors=0 · checksum 0x7a4f9eebdb6f59ef · idle 0%", "num current"), N("client CPU ~230–560%", "num current"), N("target 1.5× NOT reached", "num current"), B("Max edge ~1.28× at 2w/p8 io_uring; 2.5–3.3M RPS target reached; loopback same-host not hardware limit; core async io_uring not mirrored in SF; Windows Select single-worker; IOCP experimental/unintegrated.", "Максимум ~1.28× на 2w/p8 io_uring; цель 2.5–3.3M RPS достигнута; loopback на том же хосте не предел железа; async io_uring в core не зеркалится в SF; Windows Select однопоточный; IOCP экспериментален/не интегрирован.")]
      ]
    },
    {
      title: B("Parallel layer · 24 workers vs single-thread loop · final 2026-12-31", "Параллельный слой · 24 воркера против одного потока · финал 2026-12-31"),
      headers: [B("Workload", "Нагрузка"), B("Size", "Размер"), B("Mode", "Режим"), B("Current run", "Текущий прогон"), HN("Previous / context", "Прежний / контекст"), B("Notes", "Примечания")],
      rows: [
        [B("Heavy", "Тяжёлая"), "10M", "Static", N("8.78×", "num current"), B("4-worker 2026-12-30 historical 8.88×", "4 воркера 2026-12-30 исторически 8.88×"), B("24 workers, final run.", "24 воркера, финальный прогон.")],
        [B("Heavy", "Тяжёлая"), "10M", "Dynamic", N("11.91×", "num current"), B("4-worker historical 11.90×", "4 воркера исторически 11.90×"), B("Best heavy 10M mode in final run.", "Лучший режим тяжёлой 10M в финальном прогоне.")],
        [B("Heavy", "Тяжёлая"), "10M", "Guided", N("11.36×", "num current"), B("4-worker historical 12.06×", "4 воркера исторически 12.06×"), B("24 workers, final run.", "24 воркера, финальный прогон.")],
        [B("Light", "Лёгкая"), "10M", "Static", N("1.97×", "num current"), B("4-worker historical 2.54×", "4 воркера исторически 2.54×"), B("24 workers, final run.", "24 воркера, финальный прогон.")],
        [B("Light", "Лёгкая"), "10M", "Dynamic", N("2.32×", "num current"), B("4-worker historical 2.55×", "4 воркера исторически 2.55×"), B("24 workers, final run.", "24 воркера, финальный прогон.")],
        [B("Light", "Лёгкая"), "10M", "Guided", N("2.26×", "num current"), B("4-worker historical 3.04×", "4 воркера исторически 3.04×"), B("24 workers, final run.", "24 воркера, финальный прогон.")],
        [B("Light", "Лёгкая"), "100M", "Static", N("0.92×", "num current"), B("4-worker historical 1.04×", "4 воркера исторически 1.04×"), B("Below 1.00× is an honest loss: memory-bandwidth bound.", "Ниже 1.00× — честное поражение: упор в пропускную способность памяти.")],
        [B("Light", "Лёгкая"), "100M", "Dynamic", N("0.94×", "num current"), B("4-worker historical 1.07×", "4 воркера исторически 1.07×"), B("Memory-bound honest loss.", "Честное поражение из-за памяти.")],
        [B("Light", "Лёгкая"), "100M", "Guided", N("0.91×", "num current"), B("4-worker historical 1.07×", "4 воркера исторически 1.07×"), B("Memory-bound honest loss.", "Честное поражение из-за памяти.")],
        [B("ParallelSum", "ParallelSum"), "10M", "—", N("1.60×", "num current"), B("4-worker historical 2.22×", "4 воркера исторически 2.22×"), B("ParallelSum 10M final; 100M 1.03× (historical 4-worker 1.07×).", "ParallelSum 10M финал; 100M 1.03× (4 воркера исторически 1.07×).")],
        [B("Start + stop", "Старт + стоп"), "24 workers", "—", N("0.072 ms p50 · 0.094 ms p99", "num current"), B("4-worker historical 0.079/0.099 ms", "4 воркера исторически 0.079/0.099 мс"), B("Executor lifecycle overhead, final run.", "Накладные расходы жизненного цикла executor, финальный прогон.")],
        [B("Small arrays", "Малые массивы"), B("1..4096", "1..4096"), "—", N("1..4095 inline ratios 1.50/1.50/1.50/1.20/1.11/1.07/1.04 · 4096 cliff ~103×", "num current"), B("default minParallelCount 4096 (override; FTL-MT-06 dedup per call site)", "minParallelCount по умолчанию 4096 (override; FTL-MT-06 dedup на место вызова)"), B("4096 elements hit queue/wake dispatch cliff (~103.49×); earlier default was 256 with ~751 ns overhead at 1..64 (historical).", "На 4096 элементах обрыв диспетчеризации очереди/пробуждения (~103.49×); раньше по умолчанию было 256 с ~751 нс на 1..64 (исторически).")]
      ]
    },
    {
      title: B("Crypto and network codec", "Криптография и сетевой кодек"),
      headers: [B("Benchmark", "Бенчмарк"), B("Metric", "Метрика"), B("Current run", "Текущий прогон"), B("Previous / range", "Прежний / диапазон"), B("Notes", "Примечания")],
      rows: [
        [B("SHA-256 · 1 MiB", "SHA-256 · 1 MiB"), B("Throughput", "Пропускная способность"), N("2470 MB/s", "num current"), N("SHA-NI · scalar 378 MB/s"), B("Final CryptoBench run: SHA-NI path 2470 MB/s, scalar 378 MB/s.", "Финальный прогон CryptoBench: путь SHA-NI 2470 МБ/с, скалярный 378 МБ/с.")],
        [B("BLAKE2b-512 · 1 MiB", "BLAKE2b-512 · 1 MiB"), B("Throughput", "Пропускная способность"), N("1183 MB/s", "num current"), N("AVX2 · scalar 870 MB/s"), B("Final CryptoBench run: AVX2 path 1183 MB/s, scalar 870 MB/s.", "Финальный прогон CryptoBench: путь AVX2 1183 МБ/с, скалярный 870 МБ/с.")],
        [B("ChaCha20-Poly1305 · 1 MiB", "ChaCha20-Poly1305 · 1 MiB"), B("Seal / open throughput", "Пропускная способность seal / open"), N("2225 / 2253 MB/s", "num current"), N("AVX2 · scalar 548 / 543 MB/s"), B("Final CryptoBench run: AVX2 seal/open 2225/2253 MB/s, scalar 548/543 MB/s.", "Финальный прогон CryptoBench: AVX2 seal/open 2225/2253 МБ/с, скалярный 548/543 МБ/с.")],
        [B("AES-256-GCM · 1 MiB", "AES-256-GCM · 1 MiB"), B("Throughput · AES-NI + PCLMUL GHASH", "Пропускная способность · AES-NI + PCLMUL GHASH"), N("4059 MB/s", "num current"), N("scalar fallback ~5 MB/s"), B("Final CryptoBench run: AES-NI + PCLMUL GHASH 4059 MB/s; scalar fallback ~5 MB/s.", "Финальный прогон CryptoBench: AES-NI + PCLMUL GHASH 4059 МБ/с; скалярный fallback ~5 МБ/с.")],
        [B("Frame encode + decode · 256 B", "Кодирование + декодирование кадра · 256 Б"), B("Latency per loop (lower is better)", "Задержка на цикл (меньше — лучше)"), N("1.455 µs", "num current"), N("~1.45 µs earlier · 1.76 µs prior"), B("Current 1455.34 ns/op (~0.35 GB/s); near earlier ~1.45 µs; previous run 1.76 µs.", "Текущий 1455.34 нс/оп (~0.35 ГБ/с); рядом с прежними ~1.45 µs; прошлый прогон 1.76 µs.")],
      ]
    },
    {
      title: B("Native layer ftl::nt · Linux x86-64", "Нативный слой ftl::nt · Linux x86-64"),
      headers: [B("Benchmark", "Бенчмарк"), B("Metric", "Метрика"), B("Current run", "Текущий прогон"), B("Context / range", "Контекст / диапазон"), B("Notes", "Примечания")],
      rows: [
        [B("Raw gettid vs glibc", "Сырой gettid против glibc"), B("Latency per call (lower is better)", "Задержка на вызов (меньше — лучше)"), N("~211 ns vs ~227 ns", "num current"), B("raw ~7% faster", "сырой ~7% быстрее"), B("Direct syscall wrapper beats glibc gettid by ~7% on this run; prior run ~212 vs ~228 ns.", "Прямая обёртка системного вызова опережает glibc gettid на ~7% в этом прогоне; прошлый ~212 против ~228 нс.")],
        [B("Raw mmap + munmap · 4K / 64K / 1M", "Сырой mmap + munmap · 4K / 64K / 1M"), B("Latency per pair (lower is better)", "Задержка на пару (меньше — лучше)"), N("libc/raw µs: 4.266/4.236 · 4.148/4.256 · 5.621/5.660", "num current"), B("within noise of libc", "в пределах шума libc"), B("libc/raw ns: 4266/4236 (4K), 4148/4256 (64K), 5621/5660 (1M); within noise.", "libc/raw нс: 4266/4236 (4K), 4148/4256 (64K), 5621/5660 (1M); в пределах шума.")],
        [B("Raw clock_gettime vs vDSO", "Сырой clock_gettime против vDSO"), B("Latency per call (lower is better)", "Задержка на вызов (меньше — лучше)"), N("~266.75 ns vs ~15.54 ns", "num current"), B("~17.16× slower raw", "сырой ~17.16× медленнее"), B("Raw syscall loses to the vDSO fast path (~17.16× slower); use libc/vDSO clocks for timing.", "Сырой системный вызов проигрывает быстрому пути vDSO (~17.16× медленнее); для замеров времени используйте часы libc/vDSO.")],
        [B("Raw-futex Mutex vs ftl::mt::Mutex", "Мьютекс на сыром futex против ftl::mt::Mutex"), B("Contended throughput", "Пропускная способность под конкуренцией"), N("wins 2T/4T · loses 8T", "num current"), B("roughly comparable", "примерно сопоставим"), B("ftl::nt::Mutex roughly comparable to ftl::mt::Mutex: uncontended 3.11/3.08/4.70 ns (nt/mt/std); contended Mops/s 2T 132.64/126.15/107.64, 4T 92.94/88.47/67.41, 8T 43.64/44.29/29.65.", "ftl::nt::Mutex примерно сопоставим с ftl::mt::Mutex: без конкуренции 3.11/3.08/4.70 нс (nt/mt/std); под конкуренцией Mops/s 2T 132.64/126.15/107.64, 4T 92.94/88.47/67.41, 8T 43.64/44.29/29.65.")],
        [B("NativeAllocator vs ftl::mt::alloc vs malloc", "NativeAllocator против ftl::mt::alloc и malloc"), B("Small allocation pair (ns, lower is better)", "Пара малых выделений (нс, меньше — лучше)"), N("~19.5–19.9 ns vs 2.59–2.95 ns vs 4.54–11.49 ns", "num current"), B("64K/1M: nt 4344/4071 ns vs mt 10.76/12.90 vs malloc 12.13/10.95", "64K/1M: nt 4344/4071 нс против mt 10.76/12.90 и malloc 12.13/10.95"), B("NativeAllocator slower on small and large blocks; 4T alloc 64B/1024B: nt 13.2/12.64 vs mt 1153/1086 vs malloc 823/807 Mops/s; keep ftl::mt::alloc on hot allocation paths.", "NativeAllocator медленнее на малых и крупных блоках; 4T alloc 64B/1024B: nt 13.2/12.64 против mt 1153/1086 и malloc 823/807 Mops/s; на горячих путях выделения оставляйте ftl::mt::alloc.")],
        [B("Verdict", "Вывод"), B("Direct OS control vs speed", "Прямой контроль ОС против скорости"), N("not generally faster", "num current"), B("measured, not a guarantee", "измерено, не гарантия"), B("Bypassing libc is not generally faster. Use ftl::nt for direct OS control/portability; keep ftl::mt::alloc on hot allocation paths. One noisy host, measured, not a guarantee.", "Обход libc в целом не быстрее. Используйте ftl::nt для прямого контроля ОС/переносимости; на горячих путях выделения оставляйте ftl::mt::alloc. Один шумный хост, измерено, не гарантия.")]
      ]
    },
    {
      title: B("Highload reactor server · historical 2026-12-30 · 3 s/case · same-process loopback · 24 HW / all_workers=8 / 8 client threads", "Highload-сервер-реактор · историческое 2026-12-30 · 3 с/кейс · same-process loopback · 24 HW / all_workers=8 / 8 клиентских потоков"),
      headers: [B("Case", "Кейс"), B("Connections", "Соединения"), B("Connect", "Connect"), B("RPS", "RPS"), B("p50 / p99 / p999 µs", "p50 / p99 / p999 µs"), B("RSS", "RSS"), B("CPU", "CPU"), B("Prev RPS", "Прошлый RPS"), B("Notes", "Примечания")],
      rows: [
        [B("C1K · 1 worker · epoll", "C1K · 1 воркер · epoll"), N("1024/1024"), N("65 ms"), N("140692", "num historical"), N("7117 / 9494 / 11139", "num historical"), N("13104 KB (Δ8860)"), N("160%"), N("160555", "num prev"), B("Single worker epoll baseline; previous run p50 6059 / p99 11077 µs; numbers vary run-to-run on the noisy host.", "Базовый однопоточный epoll; прошлый прогон p50 6059 / p99 11077 µs; числа плавают от прогона к прогону на шумном хосте.")],
        [B("C1K · 8 workers · epoll", "C1K · 8 воркеров · epoll"), N("1024/1024"), N("4 ms"), N("953955", "num historical"), N("1019 / 2335 / 3567", "num historical"), N("18108 KB (Δ5168)"), N("994%"), N("1002623", "num prev"), B("May include client/loopback contribution; previous run p50 961 / p99 2188 µs; run-to-run variance on the noisy host.", "Может включать вклад клиента/loopback; прошлый прогон p50 961 / p99 2188 µs; разброс между прогонами на шумном хосте.")],
        [B("C1K · 1 worker · poll", "C1K · 1 воркер · poll"), N("1024/1024"), N("3 ms"), N("150131", "num historical"), N("3337 / 4657 / 5162", "num historical"), N("18412 KB (Δ656)"), N("165%"), N("169337", "num prev"), B("Poll fallback; limited to 1024 fds; previous run p50 2961 / p99 3839 µs.", "Фолбэк poll; ограничен 1024 дескрипторами; прошлый прогон p50 2961 / p99 3839 µs.")],
        [B("C10K · 1 worker · epoll", "C10K · 1 воркер · epoll"), N("10000/10000"), N("1089 ms"), N("115964", "num historical"), N("84960 / 101248 / 109536", "num historical"), N("26792 KB (Δ8612)"), N("153%"), N("124470", "num prev"), B("Connect time 1089 ms for 10000 connections; previous run p50 79904 / p99 91936 µs.", "Время connect 1089 мс для 10000 соединений; прошлый прогон p50 79904 / p99 91936 µs.")],
        [B("C10K · 8 workers · epoll", "C10K · 8 воркеров · epoll"), N("10000/10000"), N("37 ms"), N("734521", "num historical"), N("13519 / 17378 / 19720", "num historical"), N("38876 KB (Δ12300)"), N("947%"), N("755243", "num prev"), B("SO_REUSEPORT 8-worker epoll scale-out; previous run p50 13151 / p99 16618 µs; run-to-run variance on the noisy host.", "Масштабирование 8 воркеров epoll через SO_REUSEPORT; прошлый прогон p50 13151 / p99 16618 µs; разброс между прогонами на шумном хосте.")],
        [B("C10K · 8 workers · best (native io_uring)", "C10K · 8 воркеров · best (нативный io_uring)"), N("10000/10000"), N("38 ms"), N("722668", "num historical"), N("13739 / 17265 / 20500", "num historical"), N("46012 KB (Δ8184)"), N("936%"), N("—"), B("DetectBestBackend selected native io_uring (fallback 0); no prior separate best row; noisy host.", "DetectBestBackend выбрал нативный io_uring (fallback 0); отдельной прошлой строки best нет; шумный хост.")],
        [B("C10K · 8 workers · io_uring", "C10K · 8 воркеров · io_uring"), N("10000/10000"), N("40 ms"), N("726902", "num historical"), N("13650 / 17139 / 19184", "num historical"), N("46060 KB (Δ1264)"), N("939%"), N("747718", "num prev"), B("Explicit native io_uring; comparable to epoll here; previous run p50 13282 / p99 16569 µs.", "Явный нативный io_uring; сопоставим с epoll здесь; прошлый прогон p50 13282 / p99 16569 µs.")],
      ]
    },
    {
      title: B("Math SIMD, algorithms and sleep · final 2026-12-31", "Математика SIMD, алгоритмы и сон · финал 2026-12-31"),
      headers: [B("Benchmark", "Бенчмарк"), B("Metric", "Метрика"), B("Value (current or marked historical)", "Значение (текущее или помеченное историческим)"), B("Comparison / context", "Сравнение / контекст"), B("Notes", "Примечания")],
      rows: [
        [B("HwClock TSC vs steady_clock", "HwClock TSC против steady_clock"), B("Latency per call (ns, lower better)", "Задержка на вызов (нс, меньше — лучше)"), N("28.28 ns vs 25.25 ns (0.89×)", "num current"), B("earlier ~17–28 vs ~17–40 ns", "ранее ~17–28 против ~17–40 нс"), B("Tests/FrameworkBench.cpp; TSC slightly slower than steady_clock on this run; calibration ~5 ms; one noisy host.", "Tests/FrameworkBench.cpp; TSC чуть медленнее steady_clock в этом прогоне; калибровка ~5 мс; один шумный хост.")],
        [B("Math AVX2 runtime · speedup vs scalar", "Math AVX2 runtime · ускорение против скаляра"), B("Ratio (higher better; dot 1.00× parity)", "Отношение (больше лучше; dot 1.00× паритет)"), N("dot 1.00× · cross 2.59× · normalize 9.12× · transform 1.36× · Mat4 2.02× · Ray-AABB 5.02× · Ray-Triangle 3.78× · Perlin 13.04× · Fbm 22.20× · PBR 2.94×", "num current"), B("GCC Release runtime AVX2; Clang earlier dot 3.58×", "GCC Release runtime AVX2; ранее Clang dot 3.58×"), B("Tests/MathBench.cpp final; Perlin/Fbm batch bit-exact with scalar incl. FMA contraction builds (-march=native/-mfma), scalar fallback; DotBlocks tests added.", "Tests/MathBench.cpp финал; Perlin/Fbm batch побитово равен скаляру включая FMA contraction сборки (-march=native/-mfma), скалярный fallback; добавлены тесты DotBlocks.")],
        [B("Algorithms · sort vs std::sort", "Алгоритмы · сортировка против std::sort"), B("Ratio 1k / 10k / 100k (higher better)", "Отношение 1k / 10k / 100k (больше лучше)"), N("1.73× / 3.89× / 3.44×", "num current"), B("stack-LSD radix for small integral Sort", "stack-LSD radix для малых целочисленных Sort"), B("Tests/AlgorithmsBench.cpp final; previous run 0.83/0.82/0.81× is historical.", "Tests/AlgorithmsBench.cpp финал; прошлый прогон 0.83/0.82/0.81× исторический.")],
        [B("Algorithms · AVX2 sum vs plain loop", "Алгоритмы · AVX2 сумма против обычного цикла"), B("Speedup", "Ускорение"), N("8.03×", "num current"), B("—", "—"), B("Tests/AlgorithmsBench.cpp final forced-vectorized sum; one noisy host, measured.", "Tests/AlgorithmsBench.cpp финальная принудительно векторизованная сумма; один шумный хост, измерено.")],
        [B("TimeSleep · nano(100) and overshoot", "TimeSleep · nano(100) и превышение"), B("Median and overshoot", "Медиана и превышение"), N("~221 ns fast-clock / ~591 ns external wall; 1 ms ~4.0 µs; 20 ms ~15 µs; 100 ms ~11.8 µs; 4 threads × 2 ms ~2.15 ms", "num current"), B("earlier ~221/591 ns · ~4/15/11.8 µs", "ранее ~221/591 нс · ~4/15/11.8 µs"), B("Tests/TimeSleepTest.cpp; 50 ms sleep ~5 µs CPU pure/hybrid; first HwClock calibration ~5 ms; one noisy host, measured.", "Tests/TimeSleepTest.cpp; сон 50 мс ~5 µs CPU pure/hybrid; первая калибровка HwClock ~5 мс; один шумный хост, измерено.")]
      ]
    },
    {
      title: B("Projects, STL baseline and stress comparison · final 2026-12-31 (2026-12-30 matrix historical) + historical 2026-12-20 tiers · GCC Release · one noisy host", "Проекты, STL-база и stress-сравнение · финал 2026-12-31 (матрица 2026-12-30 историческая) + исторические уровни 2026-12-20 · GCC Release · один шумный хост"),
      headers: [B("Benchmark", "Бенчмарк"), B("Metric", "Метрика"), B("Value (current or marked historical)", "Значение (текущее или помеченное историческим)"), B("Comparison / context", "Сравнение / контекст"), B("Notes", "Примечания")],
      rows: [
        [B("Examples/Calculator.cpp · core --bench 500000", "Examples/Calculator.cpp · core --bench 500000"), B("Latency per operation · GCC Release", "Задержка на операцию · GCC Release"), N("~499 ns/op", "num current"), B("48 smoke checks · zero std/CRT", "48 smoke-проверок · ноль std/CRT"), B("Cold-start core-only expression calculator: lexer/parser/eval + - * / % parens unary decimals variables pi/e sqrt/abs/min/max/sin/cos, column errors, REPL/history, TTY ASCII panel, --smoke/--eval/--bench; CMake calculator → ftl_core; one noisy host.", "Core-калькулятор выражений: лексер/парсер/вычислитель + - * / % скобки унарные десятичные переменные pi/e sqrt/abs/min/max/sin/cos, ошибки с колонкой, REPL/история, TTY ASCII-панель, --smoke/--eval/--bench; CMake calculator → ftl_core; один шумный хост.")],
        [B("Examples/Battleship.cpp · ftl_core (5×100k games)", "Examples/Battleship.cpp · ftl_core (5×100k игр)"), B("Game / shot latency", "Задержка игры / выстрела"), N("2484 ns/game · 20.1 ns/shot", "num current"), B("0 hot-loop allocations", "0 hot-loop аллокаций"), B("Playable 10x10 console Battleship on core ftl.hpp: fleet 5/4/3/3/2, rotation, hunt-target AI, hit/miss/sunk, show/fire/help/quit, --smoke/--bench N; CMake battleship → ftl_core; zero std/CRT, ASan clean.", "Играбельный консольный Battleship 10x10 на core ftl.hpp: флот 5/4/3/3/2, поворот, hunt-target AI, hit/miss/sunk, show/fire/help/quit, --smoke/--bench N; CMake battleship → ftl_core; ноль std/CRT, ASan чистый.")],
        [B("Tests/BattleshipStl.cpp · STL release (battleship_stl)", "Tests/BattleshipStl.cpp · STL release (battleship_stl)"), B("Game / shot latency", "Задержка игры / выстрела"), N("4435 ns/game · 35.9 ns/shot", "num current"), B("~1.79× slower than FTL core; mostly RNG", "~1.79× медленнее FTL core; в основном RNG"), B("Same headless engine/rules/AI with STL containers/mt19937_64; _GLIBCXX_ASSERTIONS 4566 ns/game (+3%), -fno-exceptions -fno-rtti 4435 ns; hot-loop alloc 0 both; code metrics FTL 929 lines/1 include/0 std:: vs STL 727 headless/8 includes/37 std::; compile 1.40s vs 0.95s; binary GC 88.8KB vs 30.4KB; STL more compact/idiomatic, FTL freestanding/zero-runtime/faster.", "Тот же headless-движок/правила/AI на STL-контейнерах/mt19937_64; _GLIBCXX_ASSERTIONS 4566 нс/игру (+3%), -fno-exceptions -fno-rtti 4435 нс; hot-loop аллокаций 0 в обоих; метрики кода FTL 929 строк/1 include/0 std:: против STL 727 headless/8 include/37 std::; компиляция 1.40 с против 0.95 с; бинарник GC 88.8 КБ против 30.4 КБ; STL компактнее/идиоматичнее, FTL freestanding/без рантайма/быстрее.")],
        [B("Stress · FTL core (2026-12-31)", "Stress · FTL core (2026-12-31)"), B("Median ns/op: entity_sim / command_parse / vector_churn / map_churn", "Медианные нс/оп: entity_sim / command_parse / vector_churn / map_churn"), N("29.23 / 40.05 / 4.06 / 9.37", "num current"), B("FTL wins 4/4 vs STL/Abseil/Rust; vs Boost command_parse parity/slight edge (±5% noise)", "FTL выигрывает 4/4 у STL/Abseil/Rust; против Boost command_parse паритет/лёгкое преимущество (±5% шум)"), B("STRESS_REPORT.md section 11 final 2026-12-31 · median ns/op; 7 trials, GCC 16.2.1 -O3 -DNDEBUG, CPU 2 pinned, one noisy host; checksums identical.", "STRESS_REPORT.md раздел 11 финал 2026-12-31 · медианные нс/оп; 7 прогонов, GCC 16.2.1 -O3 -DNDEBUG, CPU 2 закреплён, один шумный хост; контрольные суммы совпадают.")],
        [B("Stress · Abseil (2026-12-31)", "Stress · Abseil (2026-12-31)"), B("Median ns/op: entity_sim / command_parse / vector_churn / map_churn", "Медианные нс/оп: entity_sim / command_parse / vector_churn / map_churn"), N("41.31 / 47.10 / 4.59 / 13.28", "num current"), B("FTL faster on all four (1.41×/1.18×/1.13×/1.42×)", "FTL быстрее на всех четырёх (1.41×/1.18×/1.13×/1.42×)"), B("absl::flat_hash_map + absl::InlinedVector<T, 8>; 2026-12-31 final, 7 trials, checksum identical.", "absl::flat_hash_map + absl::InlinedVector<T, 8>; финал 2026-12-31, 7 прогонов, контрольная сумма совпадает.")],
        [B("Stress · Boost (2026-12-31)", "Stress · Boost (2026-12-31)"), B("Median ns/op: entity_sim / command_parse / vector_churn / map_churn", "Медианные нс/оп: entity_sim / command_parse / vector_churn / map_churn"), N("35.07 / 41.31 / 4.38 / 10.96", "num current"), B("FTL faster on all four; command_parse 1.03× is parity/slight edge within ±5% noise (prev clean 42.13 vs 41.64)", "FTL быстрее на всех четырёх; command_parse 1.03× — паритет/лёгкое преимущество в пределах шума ±5% (прошлый чистый 42.13 против 41.64)"), B("boost::unordered_flat_map + boost::container::vector<T> (no inline buffer); 2026-12-31 final, 7 trials, checksum identical.", "boost::unordered_flat_map + boost::container::vector<T> (без встроенного буфера); финал 2026-12-31, 7 прогонов, контрольная сумма совпадает.")],
        [B("Stress · Rust std (2026-12-31)", "Stress · Rust std (2026-12-31)"), B("Median ns/op: entity_sim / command_parse / vector_churn / map_churn", "Медианные нс/оп: entity_sim / command_parse / vector_churn / map_churn"), N("118.07 / 54.27 / 4.14 / 22.03", "num current"), B("FTL faster all four; Rust Vec near parity (4.14 vs 4.06); std HashMap uses SipHash-1-3 (tuned Rust not measured)", "FTL быстрее на всех четырёх; Rust Vec почти паритет (4.14 против 4.06); std HashMap использует SipHash-1-3 (tuned Rust не измерялся)"), B("rustc 1.100.1; harness reuses line/token buffers and writes integers without intermediate Strings; final 2026-12-31, 7 trials, checksum identical.", "rustc 1.100.1; стенд переиспользует буферы строки/токенов и пишет целые без промежуточных String; финал 2026-12-31, 7 прогонов, контрольная сумма совпадает.")],
        [B("Stress · STL release (2026-12-31)", "Stress · STL release (2026-12-31)"), B("Median ns/op: entity_sim / command_parse / vector_churn / map_churn", "Медианные нс/оп: entity_sim / command_parse / vector_churn / map_churn"), N("86.67 / 52.11 / 4.25 / 19.05", "num current"), B("FTL faster on all four (2.97×/1.30×/1.05×/2.03×)", "FTL быстрее на всех четырёх (2.97×/1.30×/1.05×/2.03×)"), B("std::vector/std::unordered_map/std::string + std::to_chars/from_chars; final 2026-12-31, 7 trials, checksum identical; both core and STL release are unchecked raw C++.", "std::vector/std::unordered_map/std::string + std::to_chars/from_chars; финал 2026-12-31, 7 прогонов, контрольная сумма совпадает; core и STL release — непроверяемый сырой C++.")],
        [B("Stress · 2026-12-30 matrix (historical, superseded)", "Stress · матрица 2026-12-30 (историческая, заменена)"), B("Median ns/op: entity_sim / command_parse / vector_churn / map_churn", "Медианные нс/оп: entity_sim / command_parse / vector_churn / map_churn"), N("FTL 35.76/54.82/3.98/9.74 · STL 85.70/50.03/4.36/19.06 · Abseil 41.55/46.71/4.57/13.49 · Boost 34.92/40.75/4.30/10.86 · Rust 116.19/53.91/4.19/22.16", "num historical"), B("Historical 2026-12-30: Boost led entity_sim/command_parse (1.35×); geomean FTL 1.47× STL, 1.12× Abseil, 0.97× Boost, 1.66× Rust", "Историческое 2026-12-30: Boost вёл entity_sim/command_parse (1.35×); geomean FTL 1.47× STL, 1.12× Abseil, 0.97× Boost, 1.66× Rust"), B("Retained for traceability only; superseded by final 2026-12-31 rows above.", "Сохранено только для истории; заменено финальными строками 2026-12-31 выше.")],
        [B("Stress · SF LIGHT (historical 2026-12-20)", "Stress · SF LIGHT (историческое 2026-12-20)"), B("Median ns/op: entity_sim / command_parse / vector_churn / map_churn", "Медианные нс/оп: entity_sim / command_parse / vector_churn / map_churn"), N("43.39 / 48.37 / 4.213 / 11.43", "num historical"), B("Historical 2026-12-20: at parity with then-core within noise (0–2%, one outlier)", "Историческое 2026-12-20: на уровне тогдашнего core в пределах шума (0–2%, один выброс)"), B("Not re-run in the 2026-12-31 external comparison; historical 7-variant matrix only. SF LIGHT adds basic checks with near-zero overhead on that matrix.", "Не перемерялось во внешнем сравнении 2026-12-31; только историческая матрица 7 вариантов. SF LIGHT добавляет базовые проверки с почти нулевой ценой на той матрице.")],
        [B("Stress · SF MEDIUM (historical 2026-12-20)", "Stress · SF MEDIUM (историческое 2026-12-20)"), B("Median ns/op: entity_sim / command_parse / vector_churn / map_churn", "Медианные нс/оп: entity_sim / command_parse / vector_churn / map_churn"), N("46.92 / 49.36 / 7.771 / 20.27", "num historical"), B("Historical 2026-12-20: churn cost 1.88× vector / 1.88× map vs then-core", "Историческое 2026-12-20: цена churn 1.88× vector / 1.88× map против тогдашнего core"), B("Not re-run in the 2026-12-31 external comparison; historical 7-variant matrix only. Poisoning/Medium checks cost is workload-dependent; soft containment logs EN/RU and stays alive.", "Не перемерялось во внешнем сравнении 2026-12-31; только историческая матрица 7 вариантов. Цена poisoning/Medium-проверок зависит от нагрузки; мягкое удержание пишет EN/RU и остаётся живым.")],
        [B("Stress · SF HARD (historical 2026-12-20)", "Stress · SF HARD (историческое 2026-12-20)"), B("Median ns/op: entity_sim / command_parse / vector_churn / map_churn", "Медианные нс/оп: entity_sim / command_parse / vector_churn / map_churn"), N("46.60 / 49.32 / 9.696 / 27.97", "num historical"), B("Historical 2026-12-20: churn cost 2.34× vector / 2.60× map vs then-core", "Историческое 2026-12-20: цена churn 2.34× vector / 2.60× map против тогдашнего core"), B("Not re-run in the 2026-12-31 external comparison; historical 7-variant matrix only. Faster than then-STL _GLIBCXX_DEBUG on 3/4 (slower vector_churn 1.27×); only HARD diagnoses raw double-free/invalid-free (Release log+ignore, Debug trap).", "Не перемерялось во внешнем сравнении 2026-12-31; только историческая матрица 7 вариантов. Быстрее тогдашнего STL _GLIBCXX_DEBUG на 3/4 (медленнее vector_churn 1.27×); только HARD диагностирует сырой double-free/invalid-free (Release лог+игнор, Debug trap).")],
        [B("Stress · STL _GLIBCXX_ASSERTIONS (historical 2026-12-20)", "Stress · STL _GLIBCXX_ASSERTIONS (историческое 2026-12-20)"), B("Median ns/op: entity_sim / command_parse / vector_churn / map_churn", "Медианные нс/оп: entity_sim / command_parse / vector_churn / map_churn"), N("88.65 / 50.07 / 4.155 / 18.72", "num historical"), B("Historical 2026-12-20: ~0.99–1.04× of then-STL release", "Историческое 2026-12-20: ~0.99–1.04× от тогдашнего STL release"), B("Not re-run in the 2026-12-31 external comparison; historical 7-variant matrix only. Nearly free; aborts on vector operator[] OOB but not raw double-free/invalid-free/signed overflow; no soft recovery.", "Не перемерялось во внешнем сравнении 2026-12-31; только историческая матрица 7 вариантов. Почти бесплатно; abort на vector operator[] OOB, но не на сырой double-free/invalid-free/signed overflow; мягкого восстановления нет.")],
        [B("Stress · STL _GLIBCXX_DEBUG (historical 2026-12-20)", "Stress · STL _GLIBCXX_DEBUG (историческое 2026-12-20)"), B("Median ns/op: entity_sim / command_parse / vector_churn / map_churn", "Медианные нс/оп: entity_sim / command_parse / vector_churn / map_churn"), N("543.31 / 96.79 / 7.652 / 57.15", "num historical"), B("Historical 2026-12-20: 1.84–6.46× slower than then-STL release; SF HARD faster on 3/4 (slower vector_churn 1.27×)", "Историческое 2026-12-20: 1.84–6.46× медленнее тогдашнего STL release; SF HARD быстрее на 3/4 (медленнее vector_churn 1.27×)"), B("Not re-run in the 2026-12-31 external comparison; historical 7-variant matrix only. Abort-based debug mode; comparison with SF HARD is historical 2026-12-20.", "Не перемерялось во внешнем сравнении 2026-12-31; только историческая матрица 7 вариантов. Abort-режим отладки; сравнение с SF HARD — историческое 2026-12-20.")],
      ]
    }
  ],
  caveats: [
    [B("Host noise", "Шум хоста"), B("Best-of-N/medians on one noisy machine; ranges drift between runs. Treat every number as indicative.", "Best-of-N/медианы на одной шумной машине; диапазоны плывут между прогонами. Любое число — ориентир.")],
    [B("Current vs historical", "Текущее и историческое"), B("Final 2026-12-31 external/network/parallel/math numbers are current; 2026-12-30 StressCompare, ReactorBench and BenchAsio numbers are marked historical where superseded.", "Финальные числа 2026-12-31 (внешние/сеть/parallel/math) текущие; числа StressCompare, ReactorBench и BenchAsio от 2026-12-30 помечены историческими там, где заменены.")],
    [B("Small arrays", "Малые массивы"), B("Below minParallelCount (default 4096) work runs inline; small arrays 1..4095 loop/parallel ratios 1.50/1.50/1.50/1.20/1.11/1.07/1.04; 4096 elements hit the dispatch cliff (~103× queue/wake). Executor start+stop 0.072 ms p50 / 0.094 ms p99 (24 workers); FTL-MT-06 warning dedup per call site.", "Ниже minParallelCount (по умолчанию 4096) работа идёт inline; малые массивы 1..4095 — отношения loop/parallel 1.50/1.50/1.50/1.20/1.11/1.07/1.04; на 4096 элементах обрыв диспетчеризации (~103× очередь/пробуждение). Старт+стоп executor 0.072 мс p50 / 0.094 мс p99 (24 воркера); предупреждение FTL-MT-06 дедуплицируется на место вызова.")],
    [B("100M elements", "100M элементов"), B("Light parallel speedups are below 1.0× (0.91–0.94×, memory-bound honest loss); reduce ~1.03×. Do not extrapolate 10M results.", "Ускорение лёгкой нагрузки ниже 1.0× (0.91–0.94×, честное поражение из-за памяти); reduce ~1.03×. Не экстраполируйте результаты 10M.")],
    [B("String SSO and 16 B squeeze", "SSO строк и сжатие 16 Б"), B("Object is 16 B, layout/ABI unchanged after the squeeze (single-ctz inline size, one-store <10000 decimal, single-multiply small-word hash, FingerprintByte bits 13..19, append 9..15 fast path restored). FrameworkBench SSO 15-char 3.60× and heap 0.43× rows are older single-host runs; native CopyBench append_13B is 1.57–1.66× vs std::string.", "Объект 16 Б, layout/ABI не изменился после сжатия (inline size через один ctz, запись <10000 одним store, хеш малого слова одним умножением, FingerprintByte биты 13..19, восстановлен append 9..15). Строки FrameworkBench SSO 15 символов 3.60× и heap 0.43× — прежние однохостовые прогоны; нативный CopyBench append_13B — 1.57–1.66× против std::string.")],
    [B("Crypto status", "Статус криптографии"), B("Experimental and unaudited; CryptoBench final run uses runtime SHA-NI/AES-NI/PCLMUL/AVX2 paths with scalar fallback. Not production TLS.", "Экспериментально и без аудита; финальный CryptoBench использует runtime-пути SHA-NI/AES-NI/PCLMUL/AVX2 со скалярным fallback. Не продуктивный TLS.")],
    [B("Native layer", "Нативный слой"), B("Tests/NtBench.cpp numbers come from the same one-host setup and are measured, not a guarantee. Current: gettid ~211 vs ~227 ns (~7%), raw clock_gettime ~266.75 vs vDSO ~15.54 ns (~17.16× slower), mmap within noise, NativeAllocator ~19.5–19.9 ns vs ftl::mt::alloc 2.59–2.95 ns (large blocks slower). Use ftl::nt for direct OS control/portability and keep ftl::mt::alloc on hot allocation paths.", "Числа Tests/NtBench.cpp получены в той же однохостовой схеме: измерено, не гарантия. Текущее: gettid ~211 против ~227 нс (~7%), сырой clock_gettime ~266.75 против vDSO ~15.54 нс (~17.16× медленнее), mmap в пределах шума, NativeAllocator ~19.5–19.9 нс против 2.59–2.95 нс у ftl::mt::alloc (крупные блоки медленнее). Используйте ftl::nt для прямого контроля ОС/переносимости, а на горячих путях выделения оставляйте ftl::mt::alloc.")],
    [B("Highload reactor and BenchNetScale", "Highload-реактор и BenchNetScale"), B("Historical 2026-12-30 ReactorBench (C10K 8w epoll 734521 / io_uring 726902 RPS) is same-process loopback; current BenchNetScale uses separate server/client processes, 3×1500 ms, errors=0, checksum 0x7a4f9eebdb6f59ef, idle 0%, client CPU ~230–560%. 1.5× over Asio target NOT reached (max ~1.28× at 2w/p8 io_uring), 2.5–3.3M RPS target reached; 4/8/16-worker configs are parity. Core async io_uring completion is not mirrored in SF readiness reactor/network; Windows Select is single-worker; core/reactor_iocp.hpp is experimental/unintegrated; poll fallback 1024 fds.", "Исторический ReactorBench 2026-12-30 (C10K 8w epoll 734521 / io_uring 726902 RPS) — same-process loopback; текущий BenchNetScale использует отдельные процессы сервер/клиент, 3×1500 мс, errors=0, checksum 0x7a4f9eebdb6f59ef, idle 0%, CPU клиента ~230–560%. Цель 1.5× над Asio НЕ достигнута (максимум ~1.28× на 2w/p8 io_uring), цель 2.5–3.3M RPS достигнута; конфигурации 4/8/16w — паритет. Async io_uring completion в core не зеркалится в SF readiness reactor/network; Windows Select однопоточный; core/reactor_iocp.hpp экспериментален/не интегрирован; фолбэк poll 1024 fd.")],
    [B("Math, algorithms and time", "Математика, алгоритмы и время"), B("Final MathBench (GCC runtime AVX2): dot 1.00× (L2-bound; Clang earlier 3.58×), cross 2.59×, normalize 9.12×, transform 1.36×, Mat4 2.02×, Ray-AABB 5.02×, Ray-Triangle 3.78×, Perlin 13.04×, Fbm 22.20×, PBR 2.94×; Perlin/Fbm batch bit-exact scalar incl. FMA contraction. AlgorithmsBench sort 1.73/3.89/3.44× at 1k/10k/100k, AVX2 sum 8.03×. TSC 0.89× vs steady_clock; sleep overshoots ~4/15/11.8 µs. Measured, not guarantees.", "Финальный MathBench (GCC runtime AVX2): dot 1.00× (упор в L2; Clang ранее 3.58×), cross 2.59×, normalize 9.12×, transform 1.36×, Mat4 2.02×, Ray-AABB 5.02×, Ray-Triangle 3.78×, Perlin 13.04×, Fbm 22.20×, PBR 2.94×; Perlin/Fbm batch побитово равен скаляру включая FMA contraction. AlgorithmsBench сортировка 1.73/3.89/3.44× на 1k/10k/100k, AVX2 сумма 8.03×. TSC 0.89× против steady_clock; превышение сна ~4/15/11.8 µs. Измерено, не гарантия.")],
    [B("Projects and stress comparison", "Проекты и stress-сравнение"), B("Calculator ~499 ns/op and Battleship FTL 2484 vs STL 4435 ns/game (~1.79×, mostly RNG, 0 hot-loop alloc) remain one-host examples. Final 2026-12-31 stress: FTL 29.23/40.05/4.06/9.37, geomean 1.69× STL / 1.28× Abseil / 1.12× Boost / 1.90× Rust; Rust SipHash-1-3 caveat and EASTL not measured. SF soft containment logs EN/RU+sink/false and stays alive; only HARD diagnoses raw double-free/invalid-free; core/STL release UB; ASan misses FTL core custom mmap redzones; dangling find()-> segfaults non-sanitized variants. Historical 2026-12-30 matrix retained with date.", "Calculator ~499 нс/оп и Battleship FTL 2484 против STL 4435 нс/игру (~1.79×, в основном RNG, 0 hot-loop аллокаций) — прежние однохостовые примеры. Финал stress 2026-12-31: FTL 29.23/40.05/4.06/9.37, geomean 1.69× STL / 1.28× Abseil / 1.12× Boost / 1.90× Rust; оговорка SipHash-1-3 для Rust, EASTL не измерялся. Мягкое удержание SF пишет EN/RU+sink/false и остаётся живым; только HARD диагностирует сырой double-free/invalid-free; core/STL release — UB; ASan пропускает кастомные mmap-redzones FTL core; висячий find()-> даёт segfault в несанитизированных вариантах. Историческая матрица 2026-12-30 сохранена с датой.")],
    [B("Windows / Wine / platform", "Windows / Wine / платформа"), B("Windows x86-64 is MinGW-w64 compile-verified (GCC/Clang 0 warnings) + Wine 11.23 compatibility probe only: 13/13 key exe rc=0, math_test/math_core_geo_test rc=3 on Wine libm sine tolerance (Linux native PASS), mt_bench pinned rc=0 (unpinned may exceed 120–150 s, FLS UAF fixed), reactor_bench Select is a compatibility probe not perf. Wine is not native Windows performance; native MSVC/Windows runtime and macOS/BSD runtime unverified. Core async io_uring completion not in SF mirror; core/reactor_iocp.hpp experimental.", "Windows x86-64 компилируется MinGW-w64 (GCC/Clang 0 предупреждений) + только compatibility-проба Wine 11.23: 13/13 ключевых exe rc=0, math_test/math_core_geo_test rc=3 из-за точности синуса libm Wine (нативный Linux PASS), mt_bench с pin rc=0 (без pin может превысить 120–150 с, FLS UAF исправлен), reactor_bench Select — compatibility-проба, не perf. Wine не является нативной производительностью Windows; нативный MSVC/Windows рантайм и macOS/BSD рантайм не проверены. Async io_uring completion в core не в SF-зеркале; core/reactor_iocp.hpp экспериментален.")]
  ],
  charts: {
    containers: {
      title: B("Speedup vs STL baseline · current run and earlier bracket", "Ускорение против базы STL · текущий прогон и прежняя скобка"),
      unit: "×",
      max: 12,
      grid: [0, 3, 6, 9, 12],
      rows: [
        { id: "alloc", label: B("Allocator · 64 B pair", "Аллокатор · пара 64 Б"), sub: B("ftl::sf::AllocBytes(64) + FreeBytes vs new/delete (5.63 vs 10.56 ns)", "ftl::sf::AllocBytes(64) + FreeBytes против new/delete (5.63 против 10.56 нс)"), cur: 1.87, prev: [1.8, 2.1], curText: "1.87×", prevText: "1.8–2.1× earlier · 1.8× prior", metric: B("Speedup vs new/delete", "Ускорение против new/delete"), desc: B("Single 64 B allocation/free pair current 5.63 ns vs new/delete 10.56 ns (1.87×); earlier range 1.8–2.1×, prior 1.8×.", "Пара выделения/освобождения 64 Б: текущие 5.63 нс против new/delete 10.56 нс (1.87×); ранее 1.8–2.1×, прошлый 1.8×."), src: "Tests/FrameworkBench.cpp" },
        { id: "vector", label: B("ftl::sf::Vector push_back · 300k int", "ftl::sf::Vector push_back · 300k int"), sub: B("vs std::vector (5.13 vs 5.75 ns/elem)", "против std::vector (5.13 против 5.75 нс/элем)"), cur: 1.12, prev: [6, 8], curText: "1.12×", prevText: "6–8× earlier · 11.36× prior", metric: B("Speedup vs std::vector", "Ускорение против std::vector"), desc: B("Current run 5.13 vs 5.75 ns/elem (1.12×), much slower than earlier 6–8× and prior 11.36×; re-measure locally.", "Текущий прогон 5.13 против 5.75 нс/элем (1.12×), сильно медленнее прежних 6–8× и прошлых 11.36×; перемеряйте локально."), src: "Tests/FrameworkBench.cpp" },
        { id: "hashmap", label: B("ftl::sf::HashMap insert + find · 100k keys", "ftl::sf::HashMap insert + find · 100k ключей"), sub: B("vs std::unordered_map (44.76 vs 32.58 ns/elem)", "против std::unordered_map (44.76 против 32.58 нс/элем)"), cur: 0.73, prev: [1.5, 2.3], curText: "0.73×", prevText: "1.5–2.3× earlier · 1.74× prior", metric: B("Speedup vs std::unordered_map", "Ускорение против std::unordered_map"), desc: B("Current run 44.76 vs 32.58 ns/elem (0.73×, slower than baseline); earlier 1.5–2.3×, prior 1.74×.", "Текущий прогон 44.76 против 32.58 нс/элем (0.73×, медленнее базы); ранее 1.5–2.3×, прошлый 1.74×."), src: "Tests/FrameworkBench.cpp" },
        { id: "shared", label: B("ftl::sf::SharedPtr copy + destroy", "ftl::sf::SharedPtr copy + destroy"), sub: B("vs std::shared_ptr (4.27 vs 7.15 ns)", "против std::shared_ptr (4.27 против 7.15 нс)"), cur: 1.67, prev: [1.4, 1.6], curText: "1.67×", prevText: "1.4–1.6× earlier · 1.52× prior", metric: B("Speedup vs std::shared_ptr", "Ускорение против std::shared_ptr"), desc: B("Current run 4.27 vs 7.15 ns (1.67×); earlier 1.4–1.6×, prior 1.52×.", "Текущий прогон 4.27 против 7.15 нс (1.67×); ранее 1.4–1.6×, прошлый 1.52×."), src: "Tests/FrameworkBench.cpp" },
      ],
      extra: {
        title: B("String ratio vs std::string · 1.00 = parity, above is faster", "Отношение строк к std::string · 1.00 = паритет, выше — быстрее"),
        unit: "×",
        max: 4,
        ref: 1.0,
        grid: [0, 1, 2, 3, 4],
        rows: [
          { id: "sso15", label: B("15-char ctor + copy + move", "15 символов: ctor + copy + move"), sub: B("ftl::sf::String vs std::string (6.81 vs 24.53 ns)", "ftl::sf::String против std::string (6.81 против 24.53 нс)"), cur: 3.60, prev: [0.67, 0.88], curText: "3.60×", prevText: "0.67–0.88× earlier", metric: B("Ratio vs std::string", "Отношение к std::string"), desc: B("Current 6.81 vs 24.53 ns (3.60×): above 1.00× means ftl::sf::String is faster here; earlier 0.67–0.88×.", "Текущий 6.81 против 24.53 нс (3.60×): выше 1.00× означает, что ftl::sf::String здесь быстрее; ранее 0.67–0.88×."), src: "Tests/FrameworkBench.cpp" },
          { id: "sso255", label: B("255 B ctor + destroy", "255 Б: ctor + destroy"), sub: B("ftl::sf::String vs std::string (46.48 vs 19.76 ns)", "ftl::sf::String против std::string (46.48 против 19.76 нс)"), cur: 0.43, prev: [0.49, 0.96], curText: "0.43×", prevText: "0.49–0.96× earlier", metric: B("Ratio vs std::string", "Отношение к std::string"), desc: B("Heap fallback path: current 46.48 vs 19.76 ns (0.43×), remains slower than the reference; earlier 0.49–0.96×; reproduce locally.", "Путь heap-fallback: текущий 46.48 против 19.76 нс (0.43×), остаётся медленнее эталона; ранее 0.49–0.96×; перепроверьте локально."), src: "Tests/FrameworkBench.cpp" },
        ],
        foot: B("Object sizes: ftl::sf::String 16 B · ftl::sf::mt::String 32 B (alignas 32) · std::string 32 B on this host. Smaller object; SSO 15-char is faster in this harness, 255 B heap path remains slower.", "Размеры объектов: ftl::sf::String 16 Б · ftl::sf::mt::String 32 Б (alignas 32) · std::string 32 Б на этом хосте. Меньший объект; SSO на 15 символах быстрее в этом стенде, 255-байтный heap-путь медленнее.")
      }
    },
    parallel: {
      title: B("Speedup vs single-thread loop · 24 workers · final 2026-12-31", "Ускорение против одного потока · 24 воркера · финал 2026-12-31"),
      unit: "×",
      defaultScenario: "heavy10",
      scenarios: [
        { id: "heavy10", label: B("Heavy · 10M", "Тяжёлая · 10M"), title: B("Heavy workload · 10M elements · 24 workers", "Тяжёлая нагрузка · 10M элементов · 24 воркера"), max: 16, grid: [0, 4, 8, 12, 16], prevRange: null, prevText: "", prevNote: B("Final 2026-12-31 at 24 workers; previous 4-worker run (2026-12-30) was 8.88/11.90/12.06× (historical).", "Финал 2026-12-31 на 24 воркерах; прежний 4-воркерный прогон (2026-12-30) был 8.88/11.90/12.06× (исторически)."), rows: [
          { id: "heavy10-static", mode: B("Static", "Static"), cur: 8.78, curText: "8.78×", desc: B("Static chunking, heavy 10M tasks, 24 workers, final run; historical 4-worker 8.88×.", "Статическая нарезка, тяжёлые задачи 10M, 24 воркера, финальный прогон; исторически 4 воркера 8.88×.") },
          { id: "heavy10-dynamic", mode: B("Dynamic", "Dynamic"), cur: 11.91, curText: "11.91×", desc: B("Dynamic chunking, heavy 10M tasks, 24 workers, final run; best heavy mode; historical 4-worker 11.90×.", "Динамическая нарезка, тяжёлые задачи 10M, 24 воркера, финальный прогон; лучший тяжёлый режим; исторически 4 воркера 11.90×.") },
          { id: "heavy10-guided", mode: B("Guided", "Guided"), cur: 11.36, curText: "11.36×", desc: B("Guided chunking, heavy 10M tasks, 24 workers, final run; historical 4-worker 12.06×.", "Guided-нарезка, тяжёлые задачи 10M, 24 воркера, финальный прогон; исторически 4 воркера 12.06×.") }
        ] },
        { id: "light10", label: B("Light · 10M", "Лёгкая · 10M"), title: B("Light workload · 10M elements · 24 workers", "Лёгкая нагрузка · 10M элементов · 24 воркера"), max: 4, grid: [0, 1, 2, 3, 4], prevRange: null, prevText: "", prevNote: B("Final 2026-12-31 at 24 workers: Static 1.97× / Dynamic 2.32× / Guided 2.26×; previous 4-worker run 2.54/2.55/3.04× historical.", "Финал 2026-12-31 на 24 воркерах: Static 1.97× / Dynamic 2.32× / Guided 2.26×; прежний 4-воркерный прогон 2.54/2.55/3.04× исторически."), rows: [
          { id: "light10-static", mode: B("Static", "Static"), cur: 1.97, curText: "1.97×", desc: B("Static chunking, light 10M tasks, 24 workers, final run; historical 4-worker 2.54×.", "Статическая нарезка, лёгкие задачи 10M, 24 воркера, финальный прогон; исторически 4 воркера 2.54×.") },
          { id: "light10-dynamic", mode: B("Dynamic", "Dynamic"), cur: 2.32, curText: "2.32×", desc: B("Dynamic chunking, light 10M tasks, 24 workers, final run; historical 4-worker 2.55×.", "Динамическая нарезка, лёгкие задачи 10M, 24 воркера, финальный прогон; исторически 4 воркера 2.55×.") },
          { id: "light10-guided", mode: B("Guided", "Guided"), cur: 2.26, curText: "2.26×", desc: B("Guided chunking, light 10M tasks, 24 workers, final run; historical 4-worker 3.04×.", "Guided-нарезка, лёгкие задачи 10M, 24 воркера, финальный прогон; исторически 4 воркера 3.04×.") }
        ] },
        { id: "light100", label: B("Light · 100M", "Лёгкая · 100M"), title: B("Light workload · 100M elements · 24 workers", "Лёгкая нагрузка · 100M элементов · 24 воркера"), max: 1.5, grid: [0, 0.5, 1, 1.5], prevRange: null, prevText: "", prevNote: B("Final 2026-12-31: 0.92/0.94/0.91× — below 1.0× (honest memory-bandwidth loss); previous 4-worker run 1.04/1.07/1.07× historical.", "Финал 2026-12-31: 0.92/0.94/0.91× — ниже 1.0× (честное поражение из-за пропускной способности памяти); прежний 4-воркерный прогон 1.04/1.07/1.07× исторически."), rows: [
          { id: "light100-static", mode: B("Static", "Static"), cur: 0.92, curText: "0.92×", desc: B("Static chunking, light 100M tasks, 24 workers, final run (memory-bound loss); historical 4-worker 1.04×.", "Статическая нарезка, лёгкие задачи 100M, 24 воркера, финальный прогон (упор в память); исторически 4 воркера 1.04×.") },
          { id: "light100-dynamic", mode: B("Dynamic", "Dynamic"), cur: 0.94, curText: "0.94×", desc: B("Dynamic chunking, light 100M tasks, 24 workers, final run (memory-bound loss); historical 4-worker 1.07×.", "Динамическая нарезка, лёгкие задачи 100M, 24 воркера, финальный прогон (упор в память); исторически 4 воркера 1.07×.") },
          { id: "light100-guided", mode: B("Guided", "Guided"), cur: 0.91, curText: "0.91×", desc: B("Guided chunking, light 100M tasks, 24 workers, final run (memory-bound loss); historical 4-worker 1.07×.", "Guided-нарезка, лёгкие задачи 100M, 24 воркера, финальный прогон (упор в память); исторически 4 воркера 1.07×.") }
        ] },
        { id: "reduce10", label: B("Reduce · 10M", "Reduce · 10M"), title: B("ParallelReduce · 10M elements · 24 workers", "ParallelReduce · 10M элементов · 24 воркера"), max: 2, grid: [0, 0.5, 1, 1.5, 2], prevRange: null, prevText: "", prevNote: B("Ordered deterministic reduce final 2026-12-31: 1.60×; previous 4-worker run 2.22× historical.", "Упорядоченный детерминированный reduce финал 2026-12-31: 1.60×; прежний 4-воркерный прогон 2.22× исторически."), rows: [
          { id: "reduce10-row", mode: B("Ordered reduce", "Упорядоченный reduce"), cur: 1.60, curText: "1.60×", desc: B("Ordered partial merge at 10M elements, 24 workers, final run; historical 4-worker 2.22×.", "Упорядоченное слияние частичных результатов на 10M элементов, 24 воркера, финальный прогон; исторически 4 воркера 2.22×.") }
        ] },
        { id: "reduce100", label: B("Reduce · 100M", "Reduce · 100M"), title: B("ParallelReduce · 100M elements · 24 workers", "ParallelReduce · 100M элементов · 24 воркера"), max: 1.5, grid: [0, 0.5, 1, 1.5], prevRange: null, prevText: "", prevNote: B("Final 2026-12-31: 1.03×; merge and memory traffic dominate at 100M; historical 4-worker 1.07×.", "Финал 2026-12-31: 1.03×; на 100M доминируют слияние и трафик памяти; исторически 4 воркера 1.07×."), rows: [
          { id: "reduce100-row", mode: B("Ordered reduce", "Упорядоченный reduce"), cur: 1.03, curText: "1.03×", desc: B("Ordered partial merge at 100M elements, 24 workers, final run; historical 4-worker 1.07×.", "Упорядоченное слияние частичных результатов на 100M элементов, 24 воркера, финальный прогон; исторически 4 воркера 1.07×.") }
        ] }
      ],
      extra: {
        title: B("24-worker pool start + stop · milliseconds, lower is better", "Старт + стоп пула из 24 воркеров · миллисекунды, меньше — лучше"),
        unit: "ms",
        max: 0.15,
        grid: [0, 0.05, 0.1, 0.15],
        rows: [
          { id: "start-p50", label: B("p50 latency", "Медиана p50"), sub: B("final 0.072 ms · historical 4-worker 0.079 ms", "финал 0.072 мс · исторически 4 воркера 0.079 мс"), cur: 0.072, prev: [0.079, 0.079], curText: "0.072 ms", prevText: "4-worker 0.079 ms historical", metric: B("Start + stop p50", "Старт + стоп p50"), desc: B("Pool start + stop with 24 workers, p50 0.072 ms; previous 4-worker 0.079 ms historical.", "Старт + стоп пула из 24 воркеров, p50 0.072 мс; прежний 4-воркерный 0.079 мс исторически."), src: "Tests/ParallelBench.cpp" },
          { id: "start-p99", label: B("p99 latency", "99-й процентиль p99"), sub: B("final 0.094 ms · historical 4-worker 0.099 ms", "финал 0.094 мс · исторически 4 воркера 0.099 мс"), cur: 0.094, prev: [0.099, 0.099], curText: "0.094 ms", prevText: "4-worker 0.099 ms historical", metric: B("Start + stop p99", "Старт + стоп p99"), desc: B("Pool start + stop with 24 workers, p99 0.094 ms; previous 4-worker 0.099 ms historical.", "Старт + стоп пула из 24 воркеров, p99 0.094 мс; прежний 4-воркерный 0.099 мс исторически."), src: "Tests/ParallelBench.cpp" }
        ],
        foot: B("Small arrays: below minParallelCount (default 4096, override) work runs inline; 1..4095 ratios 1.50/1.50/1.50/1.20/1.11/1.07/1.04, 4096 dispatch cliff ~103× queue/wake; FTL-MT-06 warning dedup per call site.", "Малые массивы: ниже minParallelCount (по умолчанию 4096, override) работа идёт inline; отношения 1..4095 1.50/1.50/1.50/1.20/1.11/1.07/1.04, обрыв диспетчеризации на 4096 ~103× очередь/пробуждение; FTL-MT-06 дедуплицируется на место вызова.")
      }
    },
    libs: {
      title: B("FTL speedup vs external STL alternatives · final 2026-12-31 · ratio >1 = FTL faster", "Ускорение FTL против внешних альтернатив STL · финал 2026-12-31 · отношение >1 = FTL быстрее"),
      unit: "×",
      max: 4.5,
      ref: 1.0,
      grid: [0, 1, 2, 3, 4],
      rows: [
        { id: "map-stl", label: B("Map churn · FTL vs STL", "Map churn · FTL против STL"), sub: B("9.37 vs 19.05 ns/op", "9.37 против 19.05 нс/оп"), cur: 2.03, curText: "2.03×", metric: B("Speedup vs STL", "Ускорение против STL"), desc: B("FTL core 2.03× faster than STL on hash-map churn; identical checksum.", "FTL core в 2.03× быстрее STL на hash-map churn; одинаковая контрольная сумма."), src: "Tests/StressCompare.cpp" },
        { id: "map-rust", label: B("Map churn · FTL vs Rust std", "Map churn · FTL против Rust std"), sub: B("9.37 vs 22.03 ns/op", "9.37 против 22.03 нс/оп"), cur: 2.35, curText: "2.35×", metric: B("Speedup vs Rust std", "Ускорение против Rust std"), desc: B("Rust 1.100.1 std::collections::HashMap is 2.35× slower here; Rust std uses SipHash-1-3 (DoS-resistant), tuned Rust not measured.", "std::collections::HashMap из Rust 1.100.1 в 2.35× медленнее здесь; Rust std использует SipHash-1-3 (DoS-стойкость), tuned Rust не измерялся."), src: "Tests/StressCompare.rs" },
        { id: "map-boost", label: B("Map churn · FTL vs Boost", "Map churn · FTL против Boost"), sub: B("9.37 vs 10.96 ns/op", "9.37 против 10.96 нс/оп"), cur: 1.17, curText: "1.17×", metric: B("Speedup vs Boost.Unordered", "Ускорение против Boost.Unordered"), desc: B("FTL 1.17× faster than boost::unordered_flat_map.", "FTL в 1.17× быстрее boost::unordered_flat_map."), src: "Tests/StressCompare.cpp" },
        { id: "entity-stl", label: B("Entity sim · FTL vs STL", "Entity sim · FTL против STL"), sub: B("29.23 vs 86.67 ns/op", "29.23 против 86.67 нс/оп"), cur: 2.97, curText: "2.97×", metric: B("Speedup vs STL", "Ускорение против STL"), desc: B("Map-heavy spatial simulation: FTL 2.97× faster than std::unordered_map.", "Map-нагрузка пространственной симуляции: FTL в 2.97× быстрее std::unordered_map."), src: "Tests/StressCompare.cpp" },
        { id: "entity-boost", label: B("Entity sim · FTL vs Boost", "Entity sim · FTL против Boost"), sub: B("29.23 vs 35.07 ns/op", "29.23 против 35.07 нс/оп"), cur: 1.20, curText: "1.20×", metric: B("Ratio vs Boost.Unordered/Container", "Отношение к Boost.Unordered/Container"), desc: B("FTL 1.20× faster on entity_sim in the final run.", "FTL в 1.20× быстрее на entity_sim в финальном прогоне."), src: "Tests/StressCompare.cpp" },
        { id: "vector-boost", label: B("Vector churn · FTL vs Boost", "Vector churn · FTL против Boost"), sub: B("4.06 vs 4.38 ns/op", "4.06 против 4.38 нс/оп"), cur: 1.08, curText: "1.08×", metric: B("Speedup vs Boost.Container", "Ускорение против Boost.Container"), desc: B("FTL 1.08× faster than boost::container::vector<T> on push/insert/erase churn.", "FTL в 1.08× быстрее boost::container::vector<T> на push/insert/erase churn."), src: "Tests/StressCompare.cpp" },
        { id: "command-boost", label: B("Command parse · FTL vs Boost (parity / noise)", "Command parse · FTL против Boost (паритет / шум)"), sub: B("40.05 vs 41.31 ns/op · ±5% noise", "40.05 против 41.31 нс/оп · шум ±5%"), cur: 1.03, curText: "1.03×", metric: B("Ratio vs Boost.Unordered/std strings", "Отношение к Boost.Unordered/std строкам"), desc: B("Parity / slight edge within ±5% noise (previous clean 42.13 vs 41.64; earlier A/B 38.86–39.68 vs 40.47–41.15), not a guaranteed 1.35× lead.", "Паритет / лёгкое преимущество в пределах шума ±5% (прошлый чистый 42.13 против 41.64; ранее A/B 38.86–39.68 против 40.47–41.15), а не гарантированное лидерство 1.35×."), src: "Tests/StressCompare.cpp" },
        { id: "command-rust", label: B("Command parse · FTL vs Rust", "Command parse · FTL против Rust"), sub: B("40.05 vs 54.27 ns/op", "40.05 против 54.27 нс/оп"), cur: 1.36, curText: "1.36×", metric: B("Speedup vs Rust std", "Ускорение против Rust std"), desc: B("FTL 1.36× faster in the final run; historical near-parity 2026-12-30 was 53.91 vs 54.82.", "FTL в 1.36× быстрее в финальном прогоне; исторический почти паритет 2026-12-30 был 53.91 против 54.82."), src: "Tests/StressCompare.rs" }
      ],
      extra: {
        title: B("Loopback HTTP keep-alive · requests/sec · BenchAsio median of 3 (noisy parity)", "Loopback HTTP keep-alive · запросов/с · BenchAsio медиана 3 (шумный паритет)"),
        unit: "RPS",
        max: 450000,
        grid: [0, 150000, 300000, 450000],
        rows: [
          { id: "asio-ftl-4", label: B("FTL HighloadServer · 4 clients / 2 workers", "FTL HighloadServer · 4 клиента / 2 воркера"), sub: B("Tests/Bench/BenchAsio.cpp", "Tests/Bench/BenchAsio.cpp"), cur: 253049, curText: "253,049 RPS" },
          { id: "asio-asio-4", label: B("Boost.Asio · 4 clients / 2 workers", "Boost.Asio · 4 клиента / 2 воркера"), sub: B("1.05× faster than FTL", "1.05× быстрее FTL"), cur: 266620, curText: "266,620 RPS" },
          { id: "asio-ftl-8", label: B("FTL HighloadServer · 8 clients / 4 workers", "FTL HighloadServer · 8 клиентов / 4 воркера"), sub: B("Tests/Bench/BenchAsio.cpp", "Tests/Bench/BenchAsio.cpp"), cur: 406493, curText: "406,493 RPS" },
          { id: "asio-asio-8", label: B("Boost.Asio · 8 clients / 4 workers", "Boost.Asio · 8 клиентов / 4 воркера"), sub: B("FTL 1.07× faster", "FTL 1.07× быстрее"), cur: 379488, curText: "379,488 RPS" }
        ],
        foot: B("Unpinned noisy host, median of 3 repeats per config, 0 errors, response checksum 0xd6ce69e12164b29d. BenchNetScale separate-process 2w/p8 reaches 2.96M epoll / 3.23M io_uring vs Asio 2.52M (1.17×/1.28×); 4/8/16-worker configs parity; target 1.5× not reached; core async io_uring not mirrored in SF; Windows Select single-worker; IOCP experimental/unintegrated.", "Шумный хост без закрепления, медиана 3 повторов на конфигурацию, 0 ошибок, checksum ответа 0xd6ce69e12164b29d. Separate-process BenchNetScale 2w/p8 достигает 2.96M epoll / 3.23M io_uring против Asio 2.52M (1.17×/1.28×); конфигурации 4/8/16w — паритет; цель 1.5× не достигнута; async io_uring в core не зеркалится в SF; Windows Select однопоточный; IOCP экспериментален/не интегрирован.")
      }
    },
    crypto: {
      title: B("Throughput on 1 MiB buffers · MB/s · current run and earlier range", "Пропускная способность на буферах 1 MiB · МБ/с · текущий прогон и прежний диапазон"),
      unit: "MB/s",
      max: 1000,
      grid: [0, 250, 500, 750, 1000],
      rows: [
        { id: "sha256", label: B("SHA-256", "SHA-256"), sub: B("1 MiB buffer · runtime SHA-NI", "буфер 1 MiB · runtime SHA-NI"), cur: 2470, prev: [378, 2470], curText: "2470 MB/s", prevText: "scalar 378 MB/s", metric: B("Hashing throughput", "Пропускная способность хеширования"), desc: B("Final CryptoBench run: SHA-NI path 2470 MB/s; scalar fallback 378 MB/s.", "Финальный прогон CryptoBench: путь SHA-NI 2470 МБ/с; скалярный fallback 378 МБ/с."), src: "Tests/CryptoBench.cpp" },
        { id: "blake2b", label: B("BLAKE2b-512", "BLAKE2b-512"), sub: B("1 MiB buffer · runtime AVX2", "буфер 1 MiB · runtime AVX2"), cur: 1183, prev: [870, 1183], curText: "1183 MB/s", prevText: "scalar 870 MB/s", metric: B("Hashing throughput", "Пропускная способность хеширования"), desc: B("Final CryptoBench run: AVX2 path 1183 MB/s; scalar fallback 870 MB/s.", "Финальный прогон CryptoBench: путь AVX2 1183 МБ/с; скалярный fallback 870 МБ/с."), src: "Tests/CryptoBench.cpp" },
        { id: "chacha", label: B("ChaCha20-Poly1305", "ChaCha20-Poly1305"), sub: B("seal / open, 1 MiB buffer · runtime AVX2", "seal / open, буфер 1 MiB · runtime AVX2"), cur: 2239, prev: [545, 2239], curText: "2225 / 2253 MB/s", prevText: "scalar 548 / 543 MB/s", metric: B("AEAD seal/open throughput", "Пропускная способность AEAD seal/open"), desc: B("Final CryptoBench run: AVX2 seal/open 2225/2253 MB/s; scalar fallback 548/543 MB/s.", "Финальный прогон CryptoBench: AVX2 seal/open 2225/2253 МБ/с; скалярный fallback 548/543 МБ/с."), src: "Tests/CryptoBench.cpp" },
        { id: "aesgcm", label: B("AES-256-GCM", "AES-256-GCM"), sub: B("1 MiB buffer · AES-NI + PCLMUL GHASH", "буфер 1 MiB · AES-NI + PCLMUL GHASH"), cur: 4059, prev: [5, 4059], curText: "4059 MB/s", prevText: "scalar fallback ~5 MB/s", metric: B("AEAD throughput", "Пропускная способность AEAD"), desc: B("Final CryptoBench run: AES-NI + PCLMUL GHASH 4059 MB/s; forced scalar ~5 MB/s.", "Финальный прогон CryptoBench: AES-NI + PCLMUL GHASH 4059 МБ/с; forced scalar ~5 МБ/с."), src: "Tests/CryptoBench.cpp" },
      ],
      extra: {
        title: B("Frame codec latency · 256 B payload encode + decode · µs, lower is better", "Задержка кадрового кодека · 256 Б payload кодирование + декодирование · µs, меньше — лучше"),
        unit: "µs",
        max: 2.0,
        grid: [0, 0.5, 1.0, 1.5, 2.0],
        rows: [
          { id: "frame", label: B("Encode + decode loop · 256 B", "Цикл кодирования + декодирования · 256 Б"), sub: B("16 B header + checksum validation", "16 Б заголовок + проверка контрольной суммы"), cur: 1.455, prev: [1.45, 1.76], curText: "1.455 µs", prevText: "~1.45 µs earlier · 1.76 µs prior", metric: B("Latency per loop", "Задержка на цикл"), desc: B("Current 1455.34 ns/op (1.455 µs, ~0.35 GB/s); near earlier ~1.45 µs; prior 1.76 µs.", "Текущие 1455.34 нс/оп (1.455 µs, ~0.35 ГБ/с); рядом с прежними ~1.45 µs; прошлый 1.76 µs."), src: "Tests/FrameworkBench.cpp" }
        ],
        foot: B("Crypto and codec stay experimental and unaudited. Current CryptoBench uses runtime SHA-NI/AES-NI/PCLMUL/AVX2 paths with verified scalar fallbacks; reproduce on your host before drawing conclusions.", "Криптография и кодек остаются экспериментальными и без аудита. Текущий CryptoBench использует runtime-пути SHA-NI/AES-NI/PCLMUL/AVX2 с проверенным скалярным fallback; воспроизведите на своём хосте перед выводами.")
      }
    }
  },
  protocol: {
    rows: [
      [B("HTTP/1.1 server + client + DNS", "Сервер + клиент HTTP/1.1 и DNS"), B("curl HTTP/1.1 routes, static ETag/304/HEAD, SSE, limits, keep-alive/pipelining; curl/client redirects, chunked, 1xx, downgrade reject, sensitive-header stripping, userAgent validation, non-idempotent retry safety; fake DNS A/AAAA/CNAME UDP+TCP tests.", "curl HTTP/1.1 маршруты, статические ETag/304/HEAD, SSE, лимиты, keep-alive/pipelining; редиректы клиента/curl, chunked, 1xx, отклонение downgrade, удаление чувствительных заголовков, валидация userAgent, безопасность повторов неидемпотентных запросов; фейковый DNS A/AAAA/CNAME UDP+TCP."), B("Chunked request -> 501; no Range/Last-Modified; finite handler-scoped SSE; metadata ETag; static maxStaticFileBytes=4 MiB (413 above) with openat/O_NOFOLLOW + openBeneath; DNS instance not thread-safe, no EDNS.", "Chunked-запрос -> 501; нет Range/Last-Modified; конечный SSE в рамках обработчика; метаданный ETag; статика maxStaticFileBytes=4 МиБ (выше 413) с openat/O_NOFOLLOW + openBeneath; экземпляр DNS не потокобезопасен, без EDNS.")],
      [B("TLS 1.3 + HTTPS + WSS", "TLS 1.3 + HTTPS + WSS"), B("curl HTTPS (Ed25519) and h2 ALPN; openssl s_client/s_server; Node WebSocket/wss and curl ws/wss; wrong-CA/host, mTLS, KeyUpdate, close_notify/readClosed; X25519/Ed25519/X.509 vectors; chain enforces BasicConstraints CA/pathLen, KeyUsage keyCertSign/digitalSignature, EKU serverAuth/clientAuth/any on leaf/intermediate/anchor, validity/hostname/SAN; WS strict host/handshake, WSS strict 101/Upgrade/Connection/subprotocol/unmasked server frames.", "curl HTTPS (Ed25519) и h2 ALPN; openssl s_client/s_server; Node WebSocket/wss и curl ws/wss; неверный CA/хост, mTLS, KeyUpdate, close_notify/readClosed; векторы X25519/Ed25519/X.509; цепочка требует BasicConstraints CA/pathLen, KeyUsage keyCertSign/digitalSignature, EKU serverAuth/clientAuth/any на листе/промежуточном/якоре, срок/hostname/SAN; строгие host/handshake WS, WSS строгие 101/Upgrade/Connection/subprotocol и незамаскированные серверные кадры."), B("TLS 1.3 Ed25519/X25519/SHA-256 only; no RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR; not audited.", "Только TLS 1.3 Ed25519/X25519/SHA-256; без RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR; без аудита.")],
      [B("HTTP/2 + HPACK", "HTTP/2 + HPACK"), B("curl --http2-prior-knowledge and h2 over TLS ALPN; HPACK RFC 7541 C.1-C.6 vectors, Huffman/dynamic table, flow control, parallel requests, 404/405/413/HEAD, Content-Length validation/rewrite, header validation (internal HTAB allowed; CR/LF/CTL/edge spaces rejected).", "curl --http2-prior-knowledge и h2 поверх TLS ALPN; векторы HPACK RFC 7541 C.1-C.6, Huffman/динамическая таблица, flow control, параллельные запросы, 404/405/413/HEAD, проверка/перезапись Content-Length, валидация заголовков (внутренний HTAB разрешён; CR/LF/CTL/крайние пробелы отклоняются)."), B("No server push; PRIORITY without scheduler; no streaming response-body API; static buffers bounded by maxH2FileBytes=4 MiB, maxH2TotalBufferedBytes=16 MiB, maxH2ConcurrentLargeResponses=4, maxConcurrentStreams=16, 413/429/503, lease until send/reset; keepAlive via GOAWAY/RST REFUSED_STREAM/close; http2Server is h2c, h2-over-TLS via httpsServer ALPN; stop() hard-closes active h2/TLS without graceful drain.", "Нет server push; PRIORITY без планировщика; нет потокового API тела ответа; статические буферы ограничены maxH2FileBytes=4 МиБ, maxH2TotalBufferedBytes=16 МиБ, maxH2ConcurrentLargeResponses=4, maxConcurrentStreams=16, 413/429/503, lease до отправки/сброса; keepAlive через GOAWAY/RST REFUSED_STREAM/close; http2Server — h2c, h2 поверх TLS через ALPN httpsServer; stop() жёстко закрывает активные h2/TLS без плавного слива.")],
      [B("HTTP/3 + QUIC + QPACK", "HTTP/3 + QUIC + QPACK"), B("curl --http3-only (ngtcp2/nghttp3) GET/POST/150-200 KB/parallel/headers/authority; RFC 9001 Initial keys, varint/PN, TLS-in-CRYPTO, QPACK vectors; single event loop (workers>1 rejected, start()==false); Initial>=1200 + 3x anti-amplification; onConnected/STREAM only after ClientFinished/1-RTT; unique flow control; 256 streams (100 bidi + 100 uni advertised); HTTP/3 stream table 256 with unknown-uni cleanup; QPACK decoderMaxCapacity/base<=insertCount/post-base literals/delta base; control/QPACK stream uniqueness, SETTINGS-first, decoded MAX_FIELD_SECTION_SIZE, app errors 0x1d; PTO repeats original datagram.", "curl --http3-only (ngtcp2/nghttp3) GET/POST/150–200 КБ/parallel/заголовки/authority; ключи RFC 9001 Initial, varint/PN, TLS-in-CRYPTO, векторы QPACK; один event loop (workers>1 отклоняется, start()==false); Initial>=1200 + 3x anti-amplification; onConnected/STREAM только после ClientFinished/1-RTT; уникальный flow control; 256 потоков (заявлено 100 bidi + 100 uni); таблица потоков HTTP/3 256 с очисткой unknown-uni; QPACK decoderMaxCapacity/base<=insertCount/post-base literals/delta base; уникальность control/QPACK потоков, SETTINGS-first, декодированный MAX_FIELD_SECTION_SIZE, коды ошибок приложения 0x1d; PTO повторяет исходную датаграмму."), B("No Retry/0-RTT/stateless reset/migration/key update/push/datagrams/trailers/CONNECT; no HTTP/3 client; same TLS limits.", "Без Retry/0-RTT/stateless reset/миграции/key update/push/datagrams/trailers/CONNECT; без HTTP/3-клиента; те же лимиты TLS.")],
      [B("WebSocket RFC 6455", "WebSocket RFC 6455"), B("Strict host validation and handshake vectors, masking, 7/16/64-bit lengths, fragmentation/continuation, ping/pong, close/UTF-8, limits; WSS strict 101/Upgrade/Connection/subprotocol and unmasked server frames; Node and curl ws/wss interop.", "Строгая проверка host и векторов handshake, маскирование, 7/16/64-битные длины, фрагментация/continuation, ping/pong, close/UTF-8, лимиты; WSS строгие 101/Upgrade/Connection/subprotocol и незамаскированные серверные кадры; интероп Node и curl ws/wss."), B("WSS via TLS hooks; send from worker callback context; no extensions (permessage-deflate); one configured subprotocol.", "WSS через TLS-хуки; отправка из контекста worker callback; нет расширений (permessage-deflate); один настроенный subprotocol.")],
      [B("Redis RESP2/RESP3 + MQTT 3.1.1", "Redis RESP2/RESP3 + MQTT 3.1.1"), B("Fake-server/fake-broker tests: commands, binary/large values, limits, auth/select, pipeline, pub/sub; Redis RESP2/RESP3 with parseDouble fixed; MQTT 3.1.1 QoS 0/1/2, will, keepalive, wildcards, malformed/timeout cases.", "Тесты с фейковым сервером/брокером: команды, бинарные/крупные значения, лимиты, auth/select, pipeline, pub/sub; Redis RESP2/RESP3 с исправленным parseDouble; MQTT 3.1.1 QoS 0/1/2, will, keepalive, wildcards, невалидные/таймауты."), B("Redis no TLS/cluster/Sentinel/RESP3 streamed; MQTT no MQTT5/WS/TLS and synchronous keep-alive; not production audited.", "Redis без TLS/cluster/Sentinel/RESP3 streamed; MQTT без MQTT5/WS/TLS и синхронным keep-alive; без продуктивного аудита.")],
      [B("Build, sanitizers and audits", "Сборка, санитайзеры и аудиты"), B("GCC 16.2.1/Clang 23.1.6 Release 69/69 with 0 warnings (55 base + 14 POSIX protocol tests; FTL_BUILD_PROTOCOL_TESTS=ON default); ASan+UBSan smoke over protocol tests; no-STL/core-no-SF/no-CRT audits and freestanding syntax probes PASS; nested FTL_SAFETY_COMPILE memory/thread passes 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF; interop curl/OpenSSL/Node and RFC vectors.", "GCC 16.2.1/Clang 23.1.6 Release 69/69 с 0 предупреждений (55 базовых + 14 POSIX-тестов протоколов; FTL_BUILD_PROTOCOL_TESTS=ON по умолчанию); ASan+UBSan smoke по протокольным тестам; аудиты no-STL/core-no-SF/no-CRT и freestanding-синтаксис PASS; вложенные проходы FTL_SAFETY_COMPILE memory/thread по 54 теста с FTL_BUILD_PROTOCOL_TESTS=OFF; интероп curl/OpenSSL/Node и векторы RFC."), B("MinGW runtime for new protocol modules unverified; TSan full matrix has pre-existing core/network races documented honestly; functional evidence only, no protocol throughput claims.", "Рантайм MinGW для новых протокольных модулей не проверен; полная матрица TSan имеет известные старые гонки core/network; только функциональные доказательства, без замеров пропускной способности протоколов.")]
    ]
  }
};

const ROADMAP = {
  available: [
    [B("Base types, bit/memory helpers, ftl::Heap, PlatformHooks", "Базовые типы, bit/memory, ftl::Heap, PlatformHooks"), T("ok", B("In tree · allocator tests pass on Linux", "В дереве · тесты аллокатора проходят на Linux")), B("Freestanding platform hooks exist; kernel/RTOS paths are not executed in host CI.", "Хуки платформы для freestanding есть; пути ядра/RTOS не исполняются в CI хоста.")],
    [B("Beta v0.6.3-beta: two release paths — core ftl.hpp + ftl_core and optional ftl_sf.hpp + ftl", "Бета v0.6.3-beta: два релизных пути — core ftl.hpp + ftl_core и опциональный ftl_sf.hpp + ftl"), T("ok", B("In tree · beta v0.6.3-beta", "В дереве · бета v0.6.3-beta")), B("FTL — Freestanding Template Library umbrella with Python-like print/input/containers and lowercase-first core names; Examples/QuickStart.cpp is core-only. Core utils: ftl::random<T> gen/real/chance/token (xoshiro256** + OS CSPRNG tokens) and low-level ftl::rng, ftl::conv checked formatting/parsing/hex returning ftl::string, ftl::time sleep::nano/pure/hybrid. Optional SF header ftl_sf.hpp adds checked containers, contracts, diagnostics, Scheduler/parallel. Header-only outside Tests; repository refs README.md, FOR_LLM.md, CRYPTO_AUDIT.md.", "Зонтик FTL — Freestanding Template Library с питоновскими print/input/контейнерами и именами core с первой частью в нижнем регистре; Examples/QuickStart.cpp использует только core. Core-утилиты: ftl::random<T> gen/real/chance/token (xoshiro256** + токены CSPRNG ОС) и низкоуровневый ftl::rng, ftl::conv проверяемое форматирование/разбор/hex с возвратом ftl::string, ftl::time sleep::nano/pure/hybrid. Опциональный SF-заголовок ftl_sf.hpp добавляет проверяемые контейнеры, контракты, диагностику, Scheduler/parallel. Header-only вне Tests; ссылки репозитория README.md, FOR_LLM.md, CRYPTO_AUDIT.md.")],
    [B("Core release path: ftl.hpp + ftl_core (zero SF)", "Core-релизный путь: ftl.hpp + ftl_core (без SF)"), T("ok", B("In tree · core release + audit_core_no_sf.sh", "В дереве · core-релиз + audit_core_no_sf.sh")), B("Pure ftl:: release path with core support headers, lowercase-first containers (ftl::vector/string/deque/list/hashMap/optional/array/span/ringBuffer), core network/reactor (core/network.hpp, core/reactor.hpp), crypto facade ftl::crypto (core/crypto.hpp), random/convert/time, algorithms, ftl::ma math, os/nt/console/fs/mmap; CMake ftl_core has no SF sources or compile definitions. CoreContainersTest, CoreNetworkTest, CoreCryptoTest and audit_core_no_sf.sh verify zero forbidden SF headers and zero SF symbols.", "Чистый релизный путь ftl:: с core-заголовками поддержки, контейнерами с первой частью имени в нижнем регистре (ftl::vector/string/deque/list/hashMap/optional/array/span/ringBuffer), core-сетью/реактором (core/network.hpp, core/reactor.hpp), фасадом криптографии ftl::crypto (core/crypto.hpp), random/convert/time, алгоритмами, математикой ftl::ma, os/nt/console/fs/mmap; у CMake-цели ftl_core нет SF-исходников и define. CoreContainersTest, CoreNetworkTest, CoreCryptoTest и audit_core_no_sf.sh проверяют ноль запрещённых SF-заголовков и ноль SF-символов.")],
    [B("Core containers lowercase-first names", "Core-контейнеры с именами в нижнем регистре"), T("ok", B("In tree · CoreContainersTest.cpp", "В дереве · CoreContainersTest.cpp")), B("ftl::vector, ftl::string (16 B, 15-char SSO), ftl::deque, ftl::list, ftl::hashMap, ftl::optional, ftl::array, ftl::span, ftl::ringBuffer in core/; bool/nullptr failure, no SF checks. SF aliases are lowerCamel checked classes and legacy Pascal names remain.", "ftl::vector, ftl::string (16 Б, SSO 15 символов), ftl::deque, ftl::list, ftl::hashMap, ftl::optional, ftl::array, ftl::span, ftl::ringBuffer в core/; ошибки через bool/nullptr, без проверок SF. Псевдонимы SF — проверяемые классы lowerCamel, старые Pascal-имена сохранены.")],
    [B("Optional SF crutch: ftl_sf.hpp + ftl (prototypes, debug, stable Release)", "Опциональный SF-костыль: ftl_sf.hpp + ftl (прототипы, отладка, стабильный Release)"), T("ok", B("In tree · fail-fast Debug / soft containment Release", "В дереве · fail-fast Debug / мягкое удержание Release")), B("Optional safety/stability layer: checked containers, smart pointers, contracts, bilingual EN/RU diagnostics, Scheduler/parallel; named LIGHT/MEDIUM/HARD tiers; Debug fail-fast trap; Release soft containment logs EN/RU, returns false, redirects OOB to thread-local sink and ignores double-free so the program stays alive. LowerCamel aliases vector/string/deque/list/hashMap/optional/array/span/ringBuffer/uniquePtr/sharedPtr/weakPtr (+ mt::vector/string/hashMap) alongside legacy Pascal names. Site server uses core ftl::net::HighloadServer (zero SF checks).", "Опциональный слой безопасности/стабильности: проверяемые контейнеры, умные указатели, контракты, двуязычная диагностика EN/RU, Scheduler/parallel; именованные уровни LIGHT/MEDIUM/HARD; Debug fail-fast trap; Release мягко удерживает ошибку: логи EN/RU, false, OOB в thread-local sink, double-free игнорируется, программа остаётся живой. LowerCamel-псевдонимы vector/string/deque/list/hashMap/optional/array/span/ringBuffer/uniquePtr/sharedPtr/weakPtr (+ mt::vector/string/hashMap) рядом со старыми Pascal-именами. Сервер сайта использует core ftl::net::HighloadServer (без проверок SF).")],
    [B("SF layer/namespace advisor: Debug SF-LAYER-XX for 12 categories", "Советчик слоёв/пространств имён SF: Debug SF-LAYER-XX для 12 категорий"), T("ok", B("In tree · LayerAdviceTest.cpp · Release compiles guard/hint out", "В дереве · LayerAdviceTest.cpp · Release вырезает сторож/подсказки")), B("advice.hpp teaches exact ftl:: / ftl_sf::mt/nw/ma/os/nt choices across 12 Module categories; Debug owner guard catches plain core/checked SF Vector/Deque/List/HashMap/Optional cross-thread use with one-time bilingual SF-LAYER-XX warnings (core ftl::vector/ftl::sf::vector not synchronized; use ftl::sf::mt::vector<T>, ftl::sf::Locked<T> or external sync); 16-byte String and pointer control blocks are not auto-guarded; mt::Vector/mt::HashMap/Locked bypass guard. AdviceFor/LayerOf/Hint/DescribeLayerHints; Explain(\"layers\"/\"namespaces\"); SF_REQUIRE_*/SF_ADVISE_LAYER/SF_THREAD_SAFE.", "advice.hpp учит точным выборам ftl:: / ftl_sf::mt/nw/ma/os/nt для 12 категорий Module; Debug-сторож владельца ловит межпоточное использование обычных core/проверяемых SF Vector/Deque/List/HashMap/Optional одноразовыми двуязычными предупреждениями SF-LAYER-XX (core ftl::vector/ftl::sf::vector не синхронизированы; используй ftl::sf::mt::vector<T>, ftl::sf::Locked<T> или внешнюю синхронизацию); 16-байтная String и контрольные блоки указателей не охраняются автоматически; mt::Vector/mt::HashMap/Locked обходят сторож. AdviceFor/LayerOf/Hint/DescribeLayerHints; Explain(\"layers\"/\"namespaces\"); SF_REQUIRE_*/SF_ADVISE_LAYER/SF_THREAD_SAFE.")],
    [B("FTL_SAFETY_COMPILE: Rust-like compile-time profile + two sanitizer passes", "FTL_SAFETY_COMPILE: Rust-подобный compile-time профиль + два санитайзер-прохода"), T("ok", B("In tree · memory ASan+UBSan+LSan and threads TSan · 54 tests each (protocol tests off)", "В дереве · memory ASan+UBSan+LSan и threads TSan · по 54 теста (протоколы выкл.)")), B("cmake -S . -B build -DFTL_SAFETY_COMPILE=ON forces SF_SAFETY_LEVEL_HARD even with AUTO, defines FTL_SAFETY_COMPILE=1 on ftl_core/ftl (config.hpp rejects non-HARD), and adds ftl_safety_compile in ALL; Tools/SafetyCompile.cmake runs two nested Debug HARD builds with ctest (54 tests each; FTL_BUILD_PROTOCOL_TESTS=OFF, no_crt_audit excluded; default Linux CTest 69 = 55 base + 14 protocol): memory pass -fsanitize=address,undefined -fno-sanitize-recover=all with leak/abort/halt options; thread pass -fsanitize=thread with halt_on_error/second_deadlock_stack. Strict warnings-as-errors/HARD/layer checks + Debug SF contracts/advisor; ftl_core release stays zero-SF.", "cmake -S . -B build -DFTL_SAFETY_COMPILE=ON принудительно включает SF_SAFETY_LEVEL_HARD даже при AUTO, определяет FTL_SAFETY_COMPILE=1 на ftl_core/ftl (config.hpp отклоняет не-HARD) и добавляет ftl_safety_compile в ALL; Tools/SafetyCompile.cmake запускает две вложенные Debug HARD сборки с ctest (по 54 теста; FTL_BUILD_PROTOCOL_TESTS=OFF, no_crt_audit исключён; Linux CTest по умолчанию 69 = 55 базовых + 14 протокольных): memory-проход -fsanitize=address,undefined -fno-sanitize-recover=all с опциями leak/abort/halt; thread-проход -fsanitize=thread с halt_on_error/second_deadlock_stack. Строгие предупреждения-как-ошибки/HARD/проверки слоёв + Debug SF контракты/советчик; релиз ftl_core остаётся zero-SF.")],
    [B("Core console projects: Calculator and Battleship examples", "Core-консольные проекты: примеры Calculator и Battleship"), T("ok", B("In tree · Calculator 48 smoke checks · Battleship --smoke/--bench · CMake ftl_core", "В дереве · Calculator 48 smoke-проверок · Battleship --smoke/--bench · CMake ftl_core")), B("Examples/Calculator.cpp (CMake calculator → ftl_core): cold-start core-only expression calc with lexer/parser/eval + - * / % parens unary decimals variables pi/e sqrt/abs/min/max/sin/cos, column errors, REPL/history, TTY ASCII panel, --smoke 48 checks, --eval, --bench N; ~499 ns/op GCC Release; zero std/CRT, strict GCC/Clang, ASan clean. Examples/Battleship.cpp (CMake battleship → ftl_core): playable 10x10 console Battleship, fleet 5/4/3/3/2, rotation, hunt-target AI, hit/miss/sunk, show/fire/help/quit, --smoke/--bench N; zero std/CRT, ASan clean. Tests/BattleshipStl.cpp (battleship_stl) STL baseline: 5×100k games FTL 2484 ns/game (20.1 ns/shot) vs STL 4435 ns/game (35.9 ns/shot) ≈1.79×, mostly RNG; 0 hot-loop alloc both; STL assertions 4566 ns/game (+3%); code metrics FTL 929 lines/1 include/0 std:: vs STL 727 headless/8 includes/37 std::; compile 1.40s vs 0.95s; binary GC 88.8KB vs 30.4KB; honest verdict STL more compact/convenient, FTL freestanding/zero-runtime/faster.", "Examples/Calculator.cpp (CMake calculator → ftl_core): cold-start core-only калькулятор выражений с лексером/парсером/вычислителем + - * / % скобками унарными десятичными переменными pi/e sqrt/abs/min/max/sin/cos, ошибками с колонкой, REPL/историей, TTY ASCII-панелью, --smoke 48 проверок, --eval, --bench N; ~499 нс/оп GCC Release; ноль std/CRT, строгие GCC/Clang, ASan чистый. Examples/Battleship.cpp (CMake battleship → ftl_core): играбельный консольный Battleship 10x10, флот 5/4/3/3/2, поворот, hunt-target AI, hit/miss/sunk, show/fire/help/quit, --smoke/--bench N; ноль std/CRT, ASan чистый. Tests/BattleshipStl.cpp (battleship_stl) STL-база: 5×100k игр FTL 2484 нс/игру (20.1 нс/выстрел) против STL 4435 нс/игру (35.9 нс/выстрел) ≈1.79×, в основном RNG; 0 hot-loop аллокаций в обоих; STL assertions 4566 нс/игру (+3%); метрики кода FTL 929 строк/1 include/0 std:: против STL 727 headless/8 include/37 std::; компиляция 1.40 с против 0.95 с; бинарник GC 88.8 КБ против 30.4 КБ; честный вывод: STL компактнее/удобнее, FTL freestanding/без рантайма/быстрее.")],
    [B("Stress and safety comparison report: STRESS_REPORT.md", "Отчёт стресс- и safety-сравнения: STRESS_REPORT.md"), T("ok", B("In tree · final 2026-12-31 matrix · safety probe · Rust 1.100.1", "В дереве · финальная матрица 2026-12-31 · safety-проба · Rust 1.100.1")), B("STRESS_REPORT.md final 2026-12-31: FTL core 29.23/40.05/4.06/9.37 ns/op vs STL 86.67/52.11/4.25/19.05, Abseil 41.31/47.10/4.59/13.28, Boost 35.07/41.31/4.38/10.96, Rust 118.07/54.27/4.14/22.03; FTL wins 4/4 vs STL/Abseil/Rust, command_parse vs Boost is parity/slight edge within ±5% noise; geomean vs STL/Abseil/Boost/Rust 1.69×/1.28×/1.12×/1.90×; Rust std HashMap SipHash-1-3 caveat, EASTL not measured; 2026-12-30 rerun retained as historical. BenchNetScale 2026-12-31: 2.96M epoll / 3.23M io_uring vs Asio 2.52M at 2w/p8 (1.17×/1.28×), parity at 4/8/16w; 1.5× target over Asio not reached. Safety matrix: SF Release soft containment logs EN/RU+sink/false and stays alive for OOB/overflow/OOM; only SF Hard diagnoses raw double-free/invalid-free (Release log+ignore, Debug trap); core/STL release UB; STL assertions/debug abort; ASan catches STL OOB but misses FTL core mmap redzones; dangling find()-> segfaults non-sanitized variants. Asio legacy 2026-12-30 numbers 286k/183k and 404k/324k are historical; current BenchAsio 4c/2w 266,620 vs 253,049 and 8c/4w 379,488 vs 406,493 (noisy parity). Wine compatibility: 13/13 key exe rc=0 both GCC and Clang; math tests rc=3 on Wine libm sine tolerance.", "STRESS_REPORT.md финал 2026-12-31: FTL core 29.23/40.05/4.06/9.37 нс/оп против STL 86.67/52.11/4.25/19.05, Abseil 41.31/47.10/4.59/13.28, Boost 35.07/41.31/4.38/10.96, Rust 118.07/54.27/4.14/22.03; FTL выигрывает 4/4 у STL/Abseil/Rust, command_parse против Boost — паритет/лёгкое преимущество в пределах шума ±5%; geomean против STL/Abseil/Boost/Rust 1.69×/1.28×/1.12×/1.90×; оговорка SipHash-1-3 для Rust std HashMap, EASTL не измерялся; перезамер 2026-12-30 сохранён как исторический. BenchNetScale 2026-12-31: 2.96M epoll / 3.23M io_uring против Asio 2.52M на 2w/p8 (1.17×/1.28×), паритет на 4/8/16w; цель 1.5× над Asio не достигнута. Матрица безопасности: SF Release мягкое удержание пишет EN/RU+sink/false и остаётся живым для OOB/overflow/OOM; только SF Hard диагностирует сырой double-free/invalid-free (Release лог+игнор, Debug trap); core/STL release — UB; STL assertions/debug делают abort; ASan ловит STL OOB, но пропускает mmap-redzones FTL core; висячий find()-> даёт segfault в несанитизированных вариантах. Старые числа Asio 2026-12-30 286k/183k и 404k/324k исторические; текущий BenchAsio 4c/2w 266,620 против 253,049 и 8c/4w 379,488 против 406,493 (шумный паритет). Совместимость Wine: 13/13 ключевых exe rc=0 у GCC и Clang; math-тесты rc=3 из-за точности синуса libm Wine.")],
    [B("STL/CRT-free library, Examples and site server", "Библиотека, Examples и сервер сайта без STL/CRT"), T("ok", B("In tree · NoStlTest and audit_no_stl.sh jobs", "В дереве · тесты NoStlTest и audit_no_stl.sh")), B("Zero STL types and zero C++ standard headers outside Tests and opt-in Bridge/StlBridge.hpp; support headers traits/utility/limits/placement/atomic/source_location/concepts/cstr/fmt/sys; freestanding check reports zero undefined libc symbols; OS ABI calls (POSIX sockets/pthread/fork/exec/poll/ioctl/stat/mmap, guarded Win32/macOS) remain.", "Ноль STL-типов и стандартных заголовков C++ вне Tests и опционального Bridge/StlBridge.hpp; опорные заголовки traits/utility/limits/placement/atomic/source_location/concepts/cstr/fmt/sys; freestanding-проверка сообщает ноль неопределённых символов libc; вызовы ABI ОС (POSIX sockets/pthread/fork/exec/poll/ioctl/stat/mmap, закрытые guards Win32/macOS) остаются.")],
    [B("ftl::mt primitives + synchronized allocator", "Примитивы ftl::mt + синхронизированный аллокатор"), T("ok", B("In tree · tested", "В дереве · протестировано")), B("Atomics, mutexes, condition variable, semaphore, latch, barrier, OnceFlag, Thread; per-thread caches over shared slab arena.", "Атомики, мьютексы, condition variable, семафор, latch, barrier, OnceFlag, Thread; кэши на поток поверх общей арены.")],
    [B("Optional SF layer: tiers, contract engine, diagnostics, alloc, smart pointers, clock, Scheduler", "Опциональный SF-слой: уровни, движок контрактов, диагностика, alloc, умные указатели, часы, Scheduler"), T("ok", B("In tree · covered by CTest, SafetyTest, SoftContainTest and sanitizer runs", "В дереве · покрыто CTest, SafetyTest, SoftContainTest и прогонами санитайзеров")), B("SF is a crutch for prototypes, debugging and stable Release builds, separate from ftl_core: named LIGHT/MEDIUM/HARD tiers; CMake AUTO = HARD fail-fast with ftl::Trap() in Debug and MEDIUM soft containment stability in Release with EN/RU logs never compiled out, bool false, thread-local OOB sink and double-free ignored while the program stays alive; contract format [FTL-CONT-XX] tested in SafetyTest.cpp and SoftContainTest.cpp; HARD +96 B (64 B header + 32 B guard) + live registry, LIGHT/MEDIUM +0 B.", "SF — костыль для прототипов, отладки и стабильных Release-сборок, отдельно от ftl_core: именованные уровни LIGHT/MEDIUM/HARD; CMake AUTO = HARD fail-fast с ftl::Trap() в Debug и MEDIUM мягкое удержание в Release с двуязычными логами EN/RU, которые никогда не вырезаются, bool false, thread-local OOB sink и игнором double-free, пока программа остаётся живой; формат контрактов [FTL-CONT-XX] проверяется в SafetyTest.cpp и SoftContainTest.cpp; HARD +96 Б (64 Б заголовок + 32 Б канарейка) + реестр живых указателей, LIGHT/MEDIUM +0 Б.")],
    [B("Containers: core ftl:: lowercase names and optional SF checked aliases", "Контейнеры: core ftl:: с именами в нижнем регистре и опциональные проверяемые псевдонимы SF"), T("ok", B("In tree · tested", "В дереве · протестировано")), B("Core release in core/: ftl::vector, ftl::string (16 B SSO), ftl::deque, ftl::list, ftl::hashMap, ftl::optional, ftl::array, ftl::span, ftl::ringBuffer. Optional SF checked containers keep legacy Pascal names and add lowerCamel aliases vector/string/deque/list/hashMap/optional/array/span/ringBuffer/uniquePtr/sharedPtr/weakPtr plus mt::vector/string/hashMap; mt::String is 32 B.", "Core-релиз в core/: ftl::vector, ftl::string (16 Б SSO), ftl::deque, ftl::list, ftl::hashMap, ftl::optional, ftl::array, ftl::span, ftl::ringBuffer. Опциональные проверяемые контейнеры SF сохраняют старые Pascal-имена и добавляют lowerCamel-псевдонимы vector/string/deque/list/hashMap/optional/array/span/ringBuffer/uniquePtr/sharedPtr/weakPtr плюс mt::vector/string/hashMap; mt::String — 32 Б.")],
    [B("Parallel layer (parallel.hpp), basic algorithms, vectorize, entry", "Параллельный слой (parallel.hpp), базовые алгоритмы, vectorize, entry"), T("prog", B("In tree · SF layer validation continues", "В дереве · проверка SF-слоя продолжается")), B("Scheduler/parallel (ParallelFor modes, ParallelReduce, ParallelTransform, TaskGroup, Pipeline, ThreadLocal) live in the optional SF layer (ftl_sf.hpp + ftl); algorithms.hpp/vectorize.hpp/entry.hpp and basic pointer+count algorithms are core-accessible. API validation continues.", "Scheduler/parallel (режимы ParallelFor, ParallelReduce, ParallelTransform, TaskGroup, Pipeline, ThreadLocal) живут в опциональном SF-слое (ftl_sf.hpp + ftl); algorithms.hpp/vectorize.hpp/entry.hpp и базовые алгоритмы по указателю и длине доступны core. Проверка API продолжается.")],
    [B("Math modules (core, geo, simd, phys, render, noise, interp, rng)", "Модули математики (core, geo, simd, phys, render, noise, interp, rng)"), T("prog", B("In tree · tests exist, validation continues", "В дереве · тесты есть, проверка продолжается")), B("Scalar reference, explicit AVX2, runtime Simd dispatch with scalar tails; physics integrators/rigid bodies; BRDF/tonemap/SH; deterministic noise and RNG.", "Скалярный эталон, явный AVX2, runtime-диспетчер Simd со скалярными хвостами; интеграторы физики и твёрдые тела; BRDF/tonemap/SH; детерминированный шум и ГПСЧ.")],
    [B("Network foundation and sockets (core ftl::net, SF ftl::sf::net compatible)", "Сетевой фундамент и сокеты (core ftl::net, совместимость ftl::sf::net)"), T("ok", B("In tree · core ftl::net and SF layer verified on POSIX Linux", "В дереве · core ftl::net и SF-слой проверены на POSIX Linux")), B("Core ftl::net in core/network.hpp + core/reactor.hpp: buffers, ByteReader/Writer, CRC32, frames, TCP/UDP/Poll sockets, Reactor and HighloadServer without SF checks; SF ftl::sf::net compatibility layer remains; ftl::nw codec experimental. WinSock/Emscripten/lwIP branches are written but unverified here.", "Core ftl::net в core/network.hpp + core/reactor.hpp: буферы, ByteReader/Writer, CRC32, кадры, сокеты TCP/UDP/Poll, Reactor и HighloadServer без проверок SF; слой совместимости ftl::sf::net сохранён; кодек ftl::nw экспериментален. Ветки WinSock/Emscripten/lwIP написаны, но здесь не проверены.")],
    [B("Core Reactor/HighloadServer (core/reactor.hpp + core/network.hpp) and SF ftl::sf::net compatibility", "Core Reactor/HighloadServer (core/reactor.hpp + core/network.hpp) и совместимость ftl::sf::net"), T("ok", B("In tree · core ftl::net Linux epoll/io_uring/poll/select verified · Windows Select MinGW/Wine compat", "В дереве · core ftl::net Linux epoll/io_uring/poll/select проверены · Windows Select совместимость MinGW/Wine")), B("Core ftl::net::Reactor/HighloadServer use zero-cost static dispatch, per-worker SO_REUSEPORT/Reactor/eventfd/timers/pools, zero-copy OnData/OnFrame, pooled Send/SendFrame/AcquireOutput/CommitOutput, backpressure and stats without SF checks; SF ftl::sf::net keeps the checked compatibility facade and site server uses core ftl::net::HighloadServer. BenchNetScale 2026-12-31 (separate server/client processes, 3×1500 ms, errors=0, checksum 0x7a4f9eebdb6f59ef, idle 0%): 2w/p8 epoll 2,957,301 vs Asio 2,522,912 RPS (1.17×), io_uring 3,231,995 (1.28×); 4w 1,979,216 vs 1,986,624 parity; 8w 889,420 vs 878,046 parity; 16w/p32 21,022,656 vs 20,828,757 parity (io_uring 20,874,698). Target 1.5× over Asio NOT reached (max ~1.28×); 2.5–3.3M RPS target reached. Historical same-process 2026-12-30 ReactorBench C10K 8w epoll 734521 / io_uring 726902 RPS (prior 755243/747718) retained as historical; kqueue/BSD compile-guarded; Windows Select single-worker max 2046 conns/worker and wake UDP pair, functional under MinGW/Wine; core/reactor_iocp.hpp experimental/unintegrated; root SF async completion not mirrored; core hot/cold Connection ≤256 B, sendmsg/writev batching, cached FastNowNs, async io_uring kAsyncIo/RunAsync.", "Core ftl::net::Reactor/HighloadServer используют zero-cost статическую диспетчеризацию, SO_REUSEPORT/Reactor/eventfd/таймеры/пулы на воркер, zero-copy OnData/OnFrame, pooled Send/SendFrame/AcquireOutput/CommitOutput, backpressure и статистику без проверок SF; ftl::sf::net сохраняет проверяемый фасад совместимости, а сервер сайта использует core ftl::net::HighloadServer. BenchNetScale 2026-12-31 (отдельные процессы сервер/клиент, 3×1500 мс, errors=0, checksum 0x7a4f9eebdb6f59ef, idle 0%): 2w/p8 epoll 2,957,301 против Asio 2,522,912 RPS (1.17×), io_uring 3,231,995 (1.28×); 4w 1,979,216 против 1,986,624 паритет; 8w 889,420 против 878,046 паритет; 16w/p32 21,022,656 против 20,828,757 паритет (io_uring 20,874,698). Цель 1.5× над Asio НЕ достигнута (максимум ~1.28×); цель 2.5–3.3M RPS достигнута. Исторический same-process ReactorBench 2026-12-30 C10K 8w epoll 734521 / io_uring 726902 RPS (прошлый 755243/747718) сохранён как исторический; kqueue/BSD закрыты compile guards; Windows Select однопоточный, максимум 2046 соединений/воркер и wake UDP pair, работает под MinGW/Wine; core/reactor_iocp.hpp экспериментален/не интегрирован; root SF async completion не зеркалится; горячий путь core: hot/cold Connection ≤256 Б, sendmsg/writev батчинг, кэш FastNowNs, async io_uring kAsyncIo/RunAsync.")],
    [B("Packet codec (ftl::nw, network_codec.hpp)", "Пакетный кодек (ftl::nw, network_codec.hpp)"), T("prog", B("In tree · experimental packet codec (not the protocol/ stack)", "В дереве · экспериментальный пакетный кодек (не стек protocol/)")), B("WirePacket pipeline, PlainCodec, EncryptedCodec with HKDF-SHA256 directional subkeys, ChaCha20-Poly1305, sequence counter and 64-bit replay window. Not TLS; no key exchange. The separate protocol/ layer below adds TLS 1.3 and application protocols.", "Конвейер WirePacket, PlainCodec, EncryptedCodec с направленными подключами HKDF-SHA256, ChaCha20-Poly1305, счётчиком последовательности и 64-битным окном replay. Не TLS; без обмена ключами. Отдельный слой protocol/ ниже добавляет TLS 1.3 и прикладные протоколы.")],
    [B("Protocol layer (protocol/, integrated in v0.6.3-beta, experimental)", "Протокольный слой (protocol/, интегрирован в v0.6.3-beta, экспериментально)"), T("prog", B("In tree · HTTP/1.1, HTTP/2 (h2c + h2 over ALPN), HTTP/3/QUIC, TLS 1.3, WebSocket/WSS, DNS, Redis, MQTT · 69 default CTest targets (14 POSIX protocol) · experimental", "В дереве · HTTP/1.1, HTTP/2 (h2c + h2 через ALPN), HTTP/3/QUIC, TLS 1.3, WebSocket/WSS, DNS, Redis, MQTT · 69 целей CTest по умолчанию (14 POSIX-протокольных) · экспериментально")), B("Lowercase-first APIs: httpServer/httpsServer/http2Server/http3Server, wsServer/wssServer, tlsServerSession/tlsClientStream, httpClient/httpsClient, dnsResolver, redisClient, mqttClient; legacy Pascal aliases remain and core adds ftl::mt::mutex/lockGuard/thread, ftl::atomic<T>, ftl::memoryOrder, ftl::crypto::sha256/aes128Gcm. Verified on Linux GCC 16.2.1/Clang 23.1.6 Release 69/69 with 0 warnings; ASan+UBSan smoke over protocol tests; audits/freestanding PASS; interop with curl HTTP/1.1/HTTP2/h2 ALPN/HTTP3, OpenSSL and Node WebSocket/wss; RFC vectors X25519/Ed25519/HPACK/QUIC Initial. TLS chain validation enforces BasicConstraints CA/pathLen, KeyUsage keyCertSign/digitalSignature, EKU serverAuth/clientAuth/any on leaf/intermediate/anchor plus validity/hostname/SAN; readClosed rejects data after close_notify. HTTP/2 static buffers bounded (4 MiB file, 16 MiB buffered, 4 large responses, 16 streams, 413/429/503, lease until send/reset); httpServer::stop() hard-closes active h2/TLS without graceful GOAWAY/close_notify drain. QUIC/HTTP3 single event loop (workers>1 rejected, start()==false), Initial>=1200 + 3x anti-amplification, callbacks/STREAM only after ClientFinished/1-RTT, 256 streams (100 bidi + 100 uni advertised), QPACK decoderMaxCapacity/base<=insertCount/post-base/0x1d errors. Tests POSIX-only (FTL_BUILD_PROTOCOL_TESTS=ON default); FTL_SAFETY_COMPILE nested passes 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF; TSan full matrix has pre-existing core/network races. Limits: TLS 1.3 Ed25519/X25519/SHA-256 only (no RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR); HTTP chunked->501, no Range/Last-Modified, finite SSE; HTTP/2 no push/streaming response; QUIC no Retry/0-RTT/stateless reset/migration/key update/push/datagrams/trailers/CONNECT, no HTTP/3 client; Redis no TLS/cluster/Sentinel/RESP3 streamed; MQTT no 5/WS/TLS, synchronous keep-alive; MinGW runtime for new modules unverified. Not externally audited; not a production security boundary; no protocol throughput claims.", "API с первой частью имени в нижнем регистре: httpServer/httpsServer/http2Server/http3Server, wsServer/wssServer, tlsServerSession/tlsClientStream, httpClient/httpsClient, dnsResolver, redisClient, mqttClient; старые Pascal-псевдонимы сохранены, core добавляет ftl::mt::mutex/lockGuard/thread, ftl::atomic<T>, ftl::memoryOrder, ftl::crypto::sha256/aes128Gcm. Проверено на Linux GCC 16.2.1/Clang 23.1.6 Release 69/69 с 0 предупреждений; ASan+UBSan smoke по протокольным тестам; аудиты/freestanding PASS; интероп curl HTTP/1.1/HTTP2/h2 ALPN/HTTP3, OpenSSL и Node WebSocket/wss; векторы RFC X25519/Ed25519/HPACK/QUIC Initial. Проверка цепочки TLS требует BasicConstraints CA/pathLen, KeyUsage keyCertSign/digitalSignature, EKU serverAuth/clientAuth/any на листе/промежуточном/якоре, срок/hostname/SAN; readClosed отклоняет данные после close_notify. Статические буферы HTTP/2 ограничены (4 МиБ файл, 16 МиБ буфер, 4 крупных ответа, 16 потоков, 413/429/503, lease до отправки/сброса); httpServer::stop() жёстко закрывает активные h2/TLS без плавного GOAWAY/close_notify. QUIC/HTTP3 один event loop (workers>1 отклоняется, start()==false), Initial>=1200 + 3x anti-amplification, callback/STREAM только после ClientFinished/1-RTT, 256 потоков (заявлено 100 bidi + 100 uni), QPACK decoderMaxCapacity/base<=insertCount/post-base/ошибки 0x1d. Тесты только POSIX (FTL_BUILD_PROTOCOL_TESTS=ON по умолчанию); вложенные проходы FTL_SAFETY_COMPILE по 54 теста с FTL_BUILD_PROTOCOL_TESTS=OFF; полная матрица TSan имеет известные старые гонки core/network. Ограничения: TLS 1.3 только Ed25519/X25519/SHA-256 (без RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR); chunked HTTP->501, нет Range/Last-Modified, конечный SSE; HTTP/2 без push/потокового ответа; QUIC без Retry/0-RTT/stateless reset/миграции/key update/push/datagrams/trailers/CONNECT, без HTTP/3-клиента; Redis без TLS/cluster/Sentinel/RESP3 streamed; MQTT без 5/WS/TLS, синхронный keep-alive; рантайм MinGW для новых модулей не проверен. Без внешнего аудита; не продуктивная граница безопасности; заявлений о пропускной способности протоколов нет.")],
    [B("Crypto headers and vector audit (experimental, core ftl::crypto facade)", "Заголовки криптографии и векторный аудит (экспериментально, core-фасад ftl::crypto)"), T("prog", B("In tree · core ftl::crypto facade · CryptoVectorTest 172304 checks · not independently audited", "В дереве · core-фасад ftl::crypto · CryptoVectorTest 172304 проверки · без независимого аудита")), B("core/crypto.hpp declares ftl::crypto aliases for every public primitive (SHA-2/3, BLAKE2/3, HMAC/HKDF/PBKDF2, Argon2i/d/id, ChaCha20/XChaCha20-Poly1305, AES/CTR/GCM/SIV, ASCON, SipHash, Threefish, Base64/Hex, SecureRandom); ftl::sf::* compatibility remains. Tests/CryptoVectorTest.cpp (172304 checks), Tests/crypto_reference_check.py and CRYPTO_AUDIT.md; constant-time/wipe audit does not replace external audit or hardware side-channel proof; AES-NI local registers not claimed wiped.", "core/crypto.hpp объявляет псевдонимы ftl::crypto для каждого публичного примитива (SHA-2/3, BLAKE2/3, HMAC/HKDF/PBKDF2, Argon2i/d/id, ChaCha20/XChaCha20-Poly1305, AES/CTR/GCM/SIV, ASCON, SipHash, Threefish, Base64/Hex, SecureRandom); совместимость ftl::sf::* сохранена. Tests/CryptoVectorTest.cpp (172304 проверки), Tests/crypto_reference_check.py и CRYPTO_AUDIT.md; аудит constant-time/затирания не заменяет внешний аудит и доказательство аппаратных побочных каналов; локальные регистры AES-NI не заявляются затёртыми.")],
    [B("OS abstraction, native layer ftl::nt, console, filesystem, mmap", "Абстракция ОС, нативный слой ftl::nt, консоль, ФС, mmap"), T("ok", B("In tree · POSIX Linux verified; other ports guarded", "В дереве · POSIX Linux проверен; другие порты закрыты guards")), B("ftl::os system/environment/process/dynamic_library/pipe/terminal/virtual_memory; ftl::nt raw linux_sys x86-64/aarch64 wrappers, guarded posix/win32 and portable facade Mapping/Futex/Mutex/ConditionVariable/NativeAllocator with ftl::nt::sf and ftl::sf::nt aliases; bypassing libc is not generally faster (one noisy host, measured, not a guarantee), keep ftl::mt::alloc on hot allocation paths; ftl::print/output; FileSystem/Path/File; MappedFile over POSIX mmap / Windows mapping guards.", "ftl::os system/environment/process/dynamic_library/pipe/terminal/virtual_memory; ftl::nt сырые обёртки linux_sys x86-64/aarch64, закрытые guards posix/win32 и переносимый фасад Mapping/Futex/Mutex/ConditionVariable/NativeAllocator с псевдонимами ftl::nt::sf и ftl::sf::nt; обход libc в целом не быстрее (один шумный хост, измерено, не гарантия), на горячих путях выделения оставляйте ftl::mt::alloc; ftl::print/output; FileSystem/Path/File; MappedFile поверх POSIX mmap / guards Windows.")],
    [B("Kernel/freestanding entry demo", "Демо входа ядра/freestanding"), T("prog", B("Examples/kernel + entry.hpp macros · not verified in CI", "Examples/kernel + макросы entry.hpp · не проверено в CI")), B("Standalone C++ kernel module path emits init_module/cleanup_module; loading requires matching kernel headers and a disposable test machine.", "Автономный путь C++-модуля ядра создаёт init_module/cleanup_module; для загрузки нужны подходящие заголовки ядра и одноразовая тестовая машина.")],
    [B("Graphics framework and game engine", "Графический фреймворк и игровой движок"), T("plan", B("Only in plans / experiments", "Только в планах / эксперименты")), B("No graphics framework or engine exists. Examples/MiniGame.cpp is a small experiment demo using scheduler/network/math. math/render.hpp is math helpers only.", "Графического фреймворка и движка нет. Examples/MiniGame.cpp — небольшой демо-эксперимент на scheduler/network/math. math/render.hpp — только математические помощники.")]
  ],
  progress: [
    { title: B("C++20 integration and API stabilization", "Интеграция C++20 и стабилизация API"), body: B("Validate parallel, math, network codec and OS APIs under C++20 builds, tighten contracts and error paths, then freeze surfaces where possible. Functional style and signatures may still change.", "Проверить API parallel, math, сетевого кодека и OS в сборках C++20, ужесточить контракты и пути ошибок, затем по возможности заморозить поверхности. Функциональный стиль и сигнатуры ещё могут меняться."), tags: ["parallel.hpp", "math", "network_codec.hpp", "os"] },
    { title: B("Allocator hardening and PGO", "Усиление аллокатора и PGO"), body: B("Harden the Heap and ftl::mt allocator invariants, quarantine and double-free detection; add profile-guided optimization (PGO) builds and regression thresholds for hot paths. The current allocator is tested but not yet hardened for hostile use.", "Усилить инварианты Heap и ftl::mt, карантин и обнаружение двойного освобождения; добавить сборки с профильно-управляемой оптимизацией (PGO) и пороги регрессий для горячих путей. Текущий аллокатор протестирован, но не усилен для враждебной среды."), tags: ["allocator.hpp", "mt.hpp", "PGO"] },
    { title: B("Crypto audit preparation and new primitives", "Подготовка аудита криптографии и новые примитивы"), body: B("Pursue independent review of existing primitives and add new algorithms only with vectors, constant-time review and documented limitations. No production security claims until an external audit exists.", "Добиваться независимого ревью существующих примитивов и добавлять новые алгоритмы только с векторами, проверкой constant-time и документированными ограничениями. Никаких заявлений о продуктивной безопасности до внешнего аудита."), tags: ["crypto/", "audit", "vectors"] },
    { title: B("Protocol layer audit and remaining hardening", "Аудит протокольного слоя и оставшееся усиление"), body: B("Integration is done for v0.6.3-beta: 14 POSIX protocol tests are in the 69 default CTest targets, TLS chain validation enforces BasicConstraints/KeyUsage/EKU, and HTTP/2 static buffers are bounded. Remaining: independent TLS/protocol audit, MinGW runtime qualification, review of TLS/QUIC/WebSocket resource limits, and worker parallelism for QUIC/HTTP3. Until reviewed, protocol TLS and services stay experimental and POSIX-tested only.", "Интеграция в v0.6.3-beta выполнена: 14 POSIX-тестов протоколов входят в 69 целей CTest по умолчанию, проверка цепочки TLS требует BasicConstraints/KeyUsage/EKU, статические буферы HTTP/2 ограничены. Остаются: независимый аудит TLS/протоколов, проверка рантайма под MinGW, пересмотр лимитов ресурсов TLS/QUIC/WebSocket и параллелизм воркеров для QUIC/HTTP3. До ревью протокольный TLS и сервисы остаются экспериментальными и проверенными только на POSIX."), tags: ["protocol/", "TLS audit", "QUIC workers", "MinGW", "POSIX"] },
    { title: B("Deeper RTOS and WASM validation", "Углублённая проверка RTOS и WASM"), body: B("Exercise FTL_ENTRY_RTOS on real RTOS toolchains, and validate Emscripten/WASM branches: socket behavior, threading constraints and a real randomness hook (SF_CRYPTO_EMSCRIPTEN_RANDOM). lwIP socket branches also need hardware validation.", "Проверить FTL_ENTRY_RTOS на реальных тулчейнах RTOS и валидировать ветки Emscripten/WASM: поведение сокетов, ограничения потоков и реальный хук случайности (SF_CRYPTO_EMSCRIPTEN_RANDOM). Ветки сокетов lwIP также нуждаются в проверке на железе."), tags: ["entry.hpp", "Emscripten", "lwIP", "RTOS"] },
    { title: B("OS port validation", "Проверка портов ОС"), body: B("Run Windows/WinSock and macOS builds, Emscripten sockets and lwIP on real targets. Today these branches are guarded and documented but not executed by CI on the Linux host.", "Проверить сборки Windows/WinSock и macOS, сокеты Emscripten и lwIP на реальных целях. Сегодня эти ветки закрыты guards и документированы, но не исполняются в CI на Linux-хосте."), tags: ["os/", "network.hpp"] },
    { title: B("Kernel and driver validation", "Проверка ядра и драйверов"), body: B("Test Examples/kernel and entry.hpp module paths against real kernel headers in a disposable VM; define validation rules for driver-facing allocation and synchronization before expanding kernel support.", "Проверить Examples/kernel и пути модуля entry.hpp с реальными заголовками ядра в одноразовой ВМ; определить правила проверки для драйверного выделения памяти и синхронизации до расширения поддержки ядра."), tags: ["Examples/kernel", "entry.hpp", "VM only"] }
  ],
  planned: [
    { title: B("Advanced algorithms", "Продвинутые алгоритмы"), body: B("Beyond the current pointer + count basic algorithms (sort, select, search, sequence transforms) toward parallel and specialized numeric/algorithm families on top of algorithms.hpp and parallel.hpp. No advanced algorithm families exist yet.", "За пределами текущих базовых алгоритмов по указателю и длине (сортировка, select, поиск, последовательные трансформации) — к параллельным и специализированным численным/алгоритмическим семействам поверх algorithms.hpp и parallel.hpp. Продвинутых семейств алгоритмов пока нет."), tags: ["algorithms.hpp", "parallel.hpp"] },
    { title: B("Hypervisors", "Гипервизоры"), body: B("Research direction only: type-1/type-2 hypervisor ideas built on the freestanding base and entry macros. There is no hypervisor code in the tree.", "Только исследовательское направление: идеи гипервизоров type-1/type-2 на freestanding-базе и макросах входа. Кода гипервизора в дереве нет."), tags: ["research", "freestanding"] },
    { title: B("Motherboard, BIOS, UEFI firmware and embedded", "Материнские платы, BIOS, UEFI-прошивки и embedded"), body: B("Firmware and embedded direction: no-CRT entry, PlatformHooks and freestanding headers are first steps. No UEFI/BIOS/board ports, boot services or firmware drivers exist yet.", "Направление прошивок и embedded: вход без CRT, PlatformHooks и freestanding-заголовки — первые шаги. Портов UEFI/BIOS/плат, загрузочных сервисов и прошивочных драйверов пока нет."), tags: ["UEFI", "BIOS", "embedded"] },
    { title: B("Kernel and driver expansion", "Расширение ядра и драйверов"), body: B("Current state is kernel module entry macros plus a demo in Examples/kernel. Planned: driver-facing framework, kernel allocation and synchronization integration, and a validation matrix. Not present yet.", "Текущее состояние — макросы входа модуля ядра и демо в Examples/kernel. В планах: драйверный фреймворк, интеграция выделения памяти и синхронизации в ядре, матрица проверки. Пока отсутствует."), tags: ["kernel", "drivers"] },
    { title: B("Protocol hardening and remaining transports", "Усиление протоколов и оставшиеся транспорты"), body: B("Integrated v0.6.3-beta protocol/ has TLS 1.3 (Ed25519/X25519) with BasicConstraints/KeyUsage/EKU chain checks, HTTP/1.1, HTTP/2, HTTP/3/QUIC, WebSocket/WSS, DNS, Redis and MQTT, but stays experimental and POSIX-tested. Planned only: independent audit, RSA/ECDSA/TLS 1.2, OCSP/CRL/HRR, HTTP/2 push/streaming response, QUIC multi-worker/Retry/0-RTT/migration/push/trailers, an HTTP/3 client, MQTT 5/TLS and Redis TLS/cluster/Sentinel.", "В интегрированном protocol/ v0.6.3-beta уже есть TLS 1.3 (Ed25519/X25519) с проверкой цепочки BasicConstraints/KeyUsage/EKU, HTTP/1.1, HTTP/2, HTTP/3/QUIC, WebSocket/WSS, DNS, Redis и MQTT, но слой остаётся экспериментальным и проверенным только на POSIX. Только в планах: независимый аудит, RSA/ECDSA/TLS 1.2, OCSP/CRL/HRR, HTTP/2 push/потоковый ответ, QUIC multi-worker/Retry/0-RTT/миграция/push/trailers, HTTP/3-клиент, MQTT 5/TLS и Redis TLS/cluster/Sentinel."), tags: ["protocol/", "TLS audit", "QUIC workers", "HTTP/3 client"] },
    { title: B("OS ports", "Порты ОС"), body: B("Planned: validate and finish Windows, macOS, Emscripten and lwIP backends, plus additional POSIX targets. Implementations are guarded in headers today but unverified outside Linux x86-64 usermode.", "В планах: проверить и довести бэкенды Windows, macOS, Emscripten и lwIP, а также дополнительные POSIX-цели. Реализации сегодня закрыты guards в заголовках, но не проверены вне Linux x86-64 usermode."), tags: ["Windows", "macOS", "Emscripten", "lwIP"] }
  ],
  only: [
    { title: B("Graphics framework — only in plans", "Графический фреймворк — только в планах"), body: B("Only in plans / только в планах. There is no graphics framework, renderer, scene graph, material system or shader pipeline in the tree. math/render.hpp provides BRDF, tonemapping, sRGB, spherical harmonics and sampling math helpers only; that is not a graphics engine.", "Только в планах. В дереве нет графического фреймворка, рендерера, графа сцены, системы материалов или шейдерного конвейера. math/render.hpp содержит только математические помощники BRDF, тонамаппинга, sRGB, сферических гармоник и сэмплинга — это не графический движок."), tags: ["only in plans", "gfx"] },
    { title: B("Game engine on FTL — experiments and plans", "Игровой движок на FTL — эксперименты и планы"), body: B("Experiments / plans only. Examples/MiniGame.cpp is a small local multiplayer demo that uses ftl::sf::Scheduler, network, clock and math; it is not an engine. A game engine (scenes, assets, scripting, editor, physics pipeline) is a future experiment, not a shipped subsystem.", "Только эксперименты и планы. Examples/MiniGame.cpp — небольшое локальное демо с мультиплеером на ftl::sf::Scheduler, сети, часах и математике; это не движок. Игровой движок (сцены, ассеты, скриптинг, редактор, физический конвейер) — будущий эксперимент, а не готовая подсистема."), tags: ["experiment", "Examples/MiniGame.cpp"] }
  ],
  community: [
    { title: B("Reproducible failures shape order", "Воспроизводимые сбои определяют порядок"), body: B("A failing test with exact flags, host and output moves work ahead of untested wish-list items. Reports without reproduction steps are still read but cannot be prioritized.", "Падающий тест с точными флагами, хостом и выводом продвигает работу вперёд списка непроверенных пожеланий. Отчёты без шагов воспроизведения тоже читаются, но не могут быть приоритетными.") },
    { title: B("Benchmark claims must survive reruns", "Заявления о бенчмарках должны переживать перезапуск"), body: B("Any speed claim can be challenged with a reproducible run on another host. Current-run drift in crypto, SSO and pool startup is treated as data, not silenced.", "Любое заявление о скорости можно оспорить воспроизводимым прогоном на другом хосте. Расхождение текущего прогона в криптографии, SSO и старте пула считается данными, а не замалчивается.") },
    { title: B("Crypto skepticism is expected", "Скепсис к криптографии ожидаем"), body: B("Reports about missing audit, constant-time concerns or protocol gaps are prioritized before adding new crypto features. Protocol TLS stays experimental until audited foundations exist.", "Сообщения об отсутствии аудита, вопросах constant-time или пробелах протокола приоритетнее добавления новых крипто-возможностей. Протокольный TLS остаётся экспериментальным до появления проверенных основ.") }
  ]
};

const COMMUNITY = {
  steps: [
    {
      title: B("Configure core (ftl_core) and optional SF (ftl) targets for Debug or Release", "Настройте core (ftl_core) и опциональный SF (ftl) для Debug или Release"),
      text: B("CMake builds ftl_core (core release: ftl.hpp, no SF sources or SF compile definitions) and ftl (optional SF layer: ftl_sf.hpp; AUTO selects HARD fail-fast with bilingual diagnostics + ftl::Trap() in Debug and MEDIUM soft containment stability in Release — EN/RU logs, bool false, thread-local OOB sink, double-free ignored, program stays alive). Optional override: -DSF_SAFETY_LEVEL=LIGHT|MEDIUM|HARD (HIGH alias HARD); invalid values fail configure. SF is a crutch for prototypes, debugging and stable Release builds, not part of ftl_core.", "CMake собирает ftl_core (core-релиз: ftl.hpp, без SF-исходников и SF-define) и ftl (опциональный SF-слой: ftl_sf.hpp; AUTO выбирает HARD fail-fast с двуязычной диагностикой + ftl::Trap() в Debug и MEDIUM мягкое удержание в Release — логи EN/RU, bool false, thread-local OOB sink, double-free игнорируется, программа остаётся живой). Необязательное переопределение: -DSF_SAFETY_LEVEL=LIGHT|MEDIUM|HARD (HIGH псевдоним HARD); неверные значения роняют конфигурацию. SF — костыль для прототипов, отладки и стабильных Release-сборок, а не часть ftl_core."),
      code: "cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug \\\n    -DFTL_BUILD_TESTS=ON -DFTL_BUILD_EXAMPLES=ON\ncmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release \\\n    -DFTL_BUILD_TESTS=ON -DFTL_BUILD_BENCHMARKS=ON -DFTL_BUILD_EXAMPLES=ON"
    },
    {
      title: B("Build and run CTest", "Соберите и запустите CTest"),
      text: B("Report the first failing target with the exact command and full output; later failures may be cascades. The suite includes Tests/NoStlTest.cpp, Tests/audit_no_stl.sh, core_containers_test/core_network_test/core_crypto_test, core_no_sf_audit (Tests/audit_core_no_sf.sh) and the SF SafetyTest/SoftContainTest checks.", "Сообщите первую падающую цель с точной командой и полным выводом; последующие падения могут быть следствием. Набор включает Tests/NoStlTest.cpp, Tests/audit_no_stl.sh, core_containers_test/core_network_test/core_crypto_test, core_no_sf_audit (Tests/audit_core_no_sf.sh) и проверки SF SafetyTest/SoftContainTest."),
      code: "cmake --build build -j\nctest --test-dir build --output-on-failure\ncmake --build build-release -j\nctest --test-dir build-release --output-on-failure"
    },
    {
      title: B("Run sanitizers or FTL_SAFETY_COMPILE memory+thread passes", "Запустите санитайзеры или FTL_SAFETY_COMPILE memory+thread проходы"),
      text: B("Preferred strict profile: -DFTL_SAFETY_COMPILE=ON forces SF_SAFETY_LEVEL_HARD even with AUTO, defines FTL_SAFETY_COMPILE=1 on ftl_core/ftl, and adds ftl_safety_compile in ALL. Tools/SafetyCompile.cmake runs two nested Debug HARD builds with ctest (54 tests each; FTL_BUILD_PROTOCOL_TESTS=OFF, no_crt_audit excluded): memory pass ASan+UBSan+LSan (-fsanitize=address,undefined -fno-sanitize-recover=all, ASAN_OPTIONS detect_leaks=1:abort_on_error=1, UBSAN_OPTIONS halt_on_error=1:print_stacktrace=1) and threads pass TSan (-fsanitize=thread, TSAN_OPTIONS halt_on_error=1:second_deadlock_stack=1). Compile-time -Werror/HARD/layer checks plus Debug SF contracts/advisor catch the rest; core ftl_core release stays zero-SF. Manual ASan and TSan builds remain available below.", "Предпочтительный строгий профиль: -DFTL_SAFETY_COMPILE=ON включает SF_SAFETY_LEVEL_HARD даже при AUTO, определяет FTL_SAFETY_COMPILE=1 на ftl_core/ftl и добавляет ftl_safety_compile в ALL. Tools/SafetyCompile.cmake запускает две вложенные Debug HARD сборки с ctest (по 54 теста; FTL_BUILD_PROTOCOL_TESTS=OFF, no_crt_audit исключён): memory-проход ASan+UBSan+LSan (-fsanitize=address,undefined -fno-sanitize-recover=all, ASAN_OPTIONS detect_leaks=1:abort_on_error=1, UBSAN_OPTIONS halt_on_error=1:print_stacktrace=1) и thread-проход TSan (-fsanitize=thread, TSAN_OPTIONS halt_on_error=1:second_deadlock_stack=1). Compile-time -Werror/HARD/проверки слоёв плюс Debug SF контракты/советчик ловят остальное; релиз ftl_core остаётся zero-SF. Ручные ASan и TSan сборки ниже также доступны."),
      code: "cmake -S . -B build-safety -DFTL_SAFETY_COMPILE=ON\ncmake --build build-safety -j\ncmake --build build-safety --target ftl_safety_compile\n\ncmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug \\\n    -DFTL_ENABLE_SANITIZERS=ON -DFTL_BUILD_TESTS=ON\ncmake --build build-asan -j\nctest --test-dir build-asan --output-on-failure\n\ncmake -S . -B build-tsan -DCMAKE_BUILD_TYPE=Debug \\\n    -DFTL_BUILD_TESTS=ON \\\n    -DCMAKE_CXX_FLAGS=\"-fsanitize=thread -O1 -g -fno-omit-frame-pointer\" \\\n    -DCMAKE_EXE_LINKER_FLAGS=\"-fsanitize=thread\"\ncmake --build build-tsan -j\nctest --test-dir build-tsan --output-on-failure"
    },
    {
      title: B("Run benchmarks, Calculator/Battleship smoke checks and optional stress harness", "Запустите бенчмарки, smoke-проверки Calculator/Battleship и опциональный stress-стенд"),
      text: B("Close background load, note CPU model, core count, compiler and flags. Run several times and report best-of-N and spread. Binary paths are ./build-release/<target> for single-config generators; nt_bench measures the native layer, reactor_bench measures historical same-process highload reactor cases (2026-12-30 record, one noisy host, not a guarantee), BenchNetScale measures separate-process scalable HTTP keep-alive (3×1500 ms, errors=0, checksum 0x7a4f9eebdb6f59ef) and Tools/run_net_scale.sh builds/runs it; calculator/battleship are core-only examples (--smoke/--eval/--bench) and battleship_stl is the STL baseline for the 5×100k-game comparison; STRESS_REPORT.md documents the 7-variant stress/safety matrix with honest caveats, final 2026-12-31 external numbers (median of 7 trials; Rust 1.100.1; SipHash-1-3 caveat; EASTL not measured) and historical 2026-12-30 matrix. Wine 11.23 probe is compatibility only (13/13 key tests rc=0 GCC/Clang; math tests rc=3 on Wine libm sine tolerance; not native Windows performance).", "Закройте фоновую нагрузку, зафиксируйте модель CPU, число ядер, компилятор и флаги. Запустите несколько раз и сообщите best-of-N и разброс. Пути бинарников — ./build-release/<target> для одноконфигурационных генераторов; nt_bench измеряет нативный слой, reactor_bench — исторические same-process кейсы highload-реактора (запись 2026-12-30, один шумный хост, не гарантия), BenchNetScale измеряет separate-process масштабируемый HTTP keep-alive (3×1500 мс, errors=0, checksum 0x7a4f9eebdb6f59ef), а Tools/run_net_scale.sh собирает и запускает его; calculator/battleship — core-примеры (--smoke/--eval/--bench), battleship_stl — STL-база для сравнения 5×100k игр; STRESS_REPORT.md документирует матрицу stress/safety из 7 вариантов с честными оговорками, финальные внешние числа 2026-12-31 (медиана 7 прогонов; Rust 1.100.1; оговорка SipHash-1-3; EASTL не измерялся) и историческую матрицу 2026-12-30. Проба Wine 11.23 — только совместимость (13/13 ключевых тестов rc=0 GCC/Clang; math-тесты rc=3 из-за точности синуса libm Wine; не нативная производительность Windows)."),
      code: "./build-release/parallel_bench\n./build-release/framework_bench\n./build-release/math_bench\n./build-release/algorithms_bench\n./build-release/nt_bench\n./build-release/reactor_bench\n./build-release/calculator --smoke\n./build-release/calculator --eval \"2 + 3 * sqrt(16)\"\n./build-release/calculator --bench 500000\n./build-release/battleship --smoke\n./build-release/battleship --bench 100000\n./build-release/battleship_stl --bench 100000"
    },
    {
      title: B("Build the kernel module demo", "Соберите демо-модуль ядра"),
      text: B("Examples/kernel builds a freestanding C++ kernel module via entry.hpp and needs kernel headers for the running kernel. Load only in a disposable VM; loading is not covered by host CI.", "Examples/kernel собирает freestanding C++ модуль ядра через entry.hpp и требует заголовки ядра текущей системы. Загружайте только в одноразовой ВМ; загрузка не покрыта CI хоста."),
      code: "make -C Examples/kernel\nmake -C Examples/kernel clean"
    },
    {
      title: B("Core-only direct compile or CMake targets ftl_core / ftl", "Прямая core-компиляция или цели CMake ftl_core / ftl"),
      text: B("Core release apps include ftl.hpp and link ftl_core: the minimal core probe in Tests/audit_core_no_sf.sh compiles only allocator.cpp and mt.cpp; add needed core OS/console/filesystem/mmap sources as the app requires. CMake target ftl_core carries no SF compile definitions or sources; target ftl adds the optional SF layer (ftl_sf.hpp) for checked containers, contracts, diagnostics and Scheduler/parallel. Run sh Tests/audit_core_no_sf.sh to verify zero forbidden SF headers in the core dependency graph and zero SF symbols.", "Core-приложения включают ftl.hpp и линкуют ftl_core: минимальная core-проба в Tests/audit_core_no_sf.sh компилирует только allocator.cpp и mt.cpp; добавляйте нужные core-исходники OS/console/filesystem/mmap по потребности. Цель CMake ftl_core не несёт SF-define и SF-исходников; цель ftl добавляет опциональный SF-слой (ftl_sf.hpp) для проверяемых контейнеров, контрактов, диагностики и Scheduler/parallel. Запустите sh Tests/audit_core_no_sf.sh, чтобы проверить ноль запрещённых SF-заголовков в графе зависимостей core и ноль SF-символов."),
      code: "cmake --build build-release --target ftl_core\ncmake --build build-release --target ftl\nsh Tests/audit_core_no_sf.sh\ng++ -std=c++20 -O2 -DNDEBUG -fno-exceptions -fno-rtti \\\n  -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow \\\n  -Wcast-align -Wdouble-promotion -Wformat=2 -Werror -I. \\\n  allocator.cpp mt.cpp your_core_app.cpp -pthread -ldl"
    }
  ],
  report: [
    [B("Build failure", "Падение сборки"), B("Compiler and version, OS, full CMake/compile flags, safety level, complete error output.", "Компилятор и версия, ОС, полные флаги CMake/компиляции, уровень безопасности, полный текст ошибки.")],
    [B("Test failure", "Падение теста"), B("Test name, build type and safety tier (LIGHT/MEDIUM/HARD), sanitizer, exact command and output.", "Имя теста, тип сборки и уровень безопасности (LIGHT/MEDIUM/HARD), санитайзер, точная команда и вывод.")],
    [B("Sanitizer report", "Отчёт санитайзера"), B("Full ASan/UBSan/TSan stack trace, build flags, minimal reproduction snippet if possible.", "Полная трасса ASan/UBSan/TSan, флаги сборки, минимальный воспроизводящий сниппет, если возможно.")],
    [B("Benchmark dispute", "Спор о бенчмарке"), B("CPU model, cores/threads, pinning, compiler, build flags, number of runs, best-of-N and spread.", "Модель CPU, ядра/потоки, закрепление, компилятор, флаги сборки, число прогонов, best-of-N и разброс.")],
    [B("API roast or docs error", "Критика API или ошибка в доках"), B("Header or page, what is wrong or risky, expected vs actual, suggested fix.", "Заголовок или страница, что не так или рискованно, ожидаемое и фактическое, предложение исправления.")],
    [B("Crypto or protocol concern", "Замечание по криптографии или протоколу"), B("The gap or failing vector. Never paste real secrets, private keys or production traffic.", "Пробел или падающий вектор. Никогда не вставляйте реальные секреты, приватные ключи или продуктивный трафик.")]
  ],
  status: [
    [B("Verification host", "Проверочный хост"), T("ok", B("Linux x86-64 usermode · Windows MinGW+Wine compat probe", "Linux x86-64 usermode · Windows MinGW+Wine compatibility-проба")), B("Tests and benchmarks executed here with GCC 16.2.1 / Clang 23.1.6: Linux Release 69/69 (55 base + 14 POSIX protocol tests, 0 warnings), ASan+UBSan smoke over protocol tests, audits/freestanding PASS, recorded v0.6.2 baseline ASan/TSan 12/12 smoke; nested FTL_SAFETY_COMPILE passes 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF; MinGW GCC/Clang base cross-build 0 warnings. Windows runs under Wine 11.23 as a compatibility probe only (13/13 key exe rc=0; math tests rc=3 on Wine libm sine tolerance; native Windows/MSVC and macOS/BSD runtime unverified; MinGW runtime for new protocol modules unverified).", "Тесты и бенчмарки исполнялись здесь с GCC 16.2.1 / Clang 23.1.6: Linux Release 69/69 (55 базовых + 14 POSIX-тестов протоколов, 0 предупреждений), ASan+UBSan smoke по протокольным тестам, аудиты/freestanding PASS, записанная база v0.6.2 ASan/TSan 12/12 smoke; вложенные проходы FTL_SAFETY_COMPILE по 54 теста с FTL_BUILD_PROTOCOL_TESTS=OFF; базовая кросс-сборка MinGW GCC/Clang 0 предупреждений. Windows запускается под Wine 11.23 только как compatibility-проба (13/13 ключевых exe rc=0; math-тесты rc=3 из-за точности синуса libm Wine; нативный Windows/MSVC и macOS/BSD рантайм не проверены; рантайм MinGW для новых протокольных модулей не проверен).")],
    [B("Safety levels", "Уровни безопасности"), T("ok", B("Named LIGHT / MEDIUM / HARD tiers (optional SF layer)", "Именованные уровни LIGHT / MEDIUM / HARD (опциональный SF-слой)")), B("SF is an optional crutch (ftl_sf.hpp + ftl), not ftl_core: core ftl.hpp + ftl_core has zero SF checks/contracts/logs. CMake AUTO = HARD fail-fast in Debug and MEDIUM soft containment stability in Release; contract diagnostics/logs are bilingual EN/RU and never compiled out for active tiers; Release keeps the program alive with bool false, thread-local OOB sink and ignored double-free. Debug and sanitizer builds are recommended before reporting memory bugs.", "SF — опциональный костыль (ftl_sf.hpp + ftl), а не ftl_core: core ftl.hpp + ftl_core не содержит проверок/контрактов/логов SF. CMake AUTO = HARD fail-fast в Debug и MEDIUM мягкое удержание в Release; диагностика/логи контрактов двуязычны EN/RU и никогда не вырезаются для активных уровней; Release оставляет программу живой через bool false, thread-local OOB sink и игнор double-free. Перед отчётами о памяти рекомендуются debug- и sanitizer-сборки.")],
    [B("Core release", "Core-релиз"), T("ok", B("ftl.hpp + ftl_core · zero SF headers/checks/logs", "ftl.hpp + ftl_core · ноль SF-заголовков/проверок/логов")), B("Pure ftl:: release path with lowercase-first containers (ftl::vector/string/deque/list/hashMap), core ftl::net network/reactor, ftl::crypto facade, conv/random/time returning ftl::string, algorithms, math and OS; CMake ftl_core has no SF sources or compile definitions. Tests/CoreContainersTest.cpp, CoreNetworkTest.cpp, CoreCryptoTest.cpp and Tests/audit_core_no_sf.sh check the boundary (zero forbidden SF headers, probe links only allocator.cpp/mt.cpp with zero SF symbols).", "Чистый релизный путь ftl:: с контейнерами в нижнем регистре (ftl::vector/string/deque/list/hashMap), core-сетью/реактором ftl::net, фасадом ftl::crypto, conv/random/time с возвратом ftl::string, алгоритмами, математикой и ОС; у CMake-цели ftl_core нет SF-исходников и define. Tests/CoreContainersTest.cpp, CoreNetworkTest.cpp, CoreCryptoTest.cpp и Tests/audit_core_no_sf.sh проверяют границу (ноль запрещённых SF-заголовков, проба линкует только allocator.cpp/mt.cpp с нулём SF-символов).")],
    [B("SF layer and build profile", "Слои SF и профиль сборки"), T("ok", B("Debug SF · SF-LAYER-01..12 · 12 module categories · FTL_SAFETY_COMPILE ON", "Debug SF · SF-LAYER-01..12 · 12 категорий модулей · FTL_SAFETY_COMPILE ON")), B("advice.hpp catches wrong plain/checked container usage across threads with one-time bilingual SF-LAYER-XX guidance and exposes AdviceFor/LayerOf/Hint/DescribeLayerHints for all 12 categories; 16-byte String and pointer control blocks are not auto-guarded and Release compiles guard/hint out. FTL_SAFETY_COMPILE=ON forces SF_SAFETY_LEVEL_HARD, defines FTL_SAFETY_COMPILE=1 on ftl_core/ftl and adds ftl_safety_compile (ALL) running nested Debug HARD memory ASan+UBSan+LSan and threads TSan builds, 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF; core ftl_core stays zero-SF.", "advice.hpp ловит неверное использование обычных/проверяемых контейнеров между потоками одноразовыми двуязычными подсказками SF-LAYER-XX и даёт AdviceFor/LayerOf/Hint/DescribeLayerHints для всех 12 категорий; 16-байтная String и контрольные блоки указателей не охраняются автоматически, а Release вырезает сторож/подсказки. FTL_SAFETY_COMPILE=ON включает SF_SAFETY_LEVEL_HARD, определяет FTL_SAFETY_COMPILE=1 на ftl_core/ftl и добавляет ftl_safety_compile (ALL) с вложенными Debug HARD memory ASan+UBSan+LSan и threads TSan сборками, по 54 теста с FTL_BUILD_PROTOCOL_TESTS=OFF; core ftl_core остаётся zero-SF.")],
    [B("Projects and stress report", "Проекты и стресс-отчёт"), T("ok", B("Calculator/Battleship core-only · battleship_stl baseline · STRESS_REPORT.md", "Calculator/Battleship только core · база battleship_stl · STRESS_REPORT.md")), B("Examples/Calculator.cpp and Examples/Battleship.cpp are core-only zero-std/CRT examples (CMake targets calculator/battleship → ftl_core); Calculator --smoke 48 checks, ~499 ns/op GCC Release; Battleship --smoke/--bench N, FTL 2484 ns/game vs STL 4435 ns/game ≈1.79× (mostly RNG), 0 hot-loop allocations both; STL 727 headless lines/8 includes/37 std:: vs FTL 929 lines/1 include/0 std::, compile 1.40s vs 0.95s, binary GC 88.8KB vs 30.4KB. STRESS_REPORT.md final 2026-12-31: FTL 29.23/40.05/4.06/9.37 ns/op vs STL 86.67/52.11/4.25/19.05, Abseil 41.31/47.10/4.59/13.28, Boost 35.07/41.31/4.38/10.96, Rust 118.07/54.27/4.14/22.03; FTL wins 4/4 vs STL/Abseil/Rust, command_parse vs Boost parity/slight edge ±5% noise; geomean 1.69×/1.28×/1.12×/1.90×; historical 2026-12-30 matrix retained. BenchNetScale 2.96M/3.23M vs Asio 2.52M at 2w/p8 (1.17×/1.28×), parity at 4/8/16w, 1.5× target not reached.", "Examples/Calculator.cpp и Examples/Battleship.cpp — core-примеры без std/CRT (CMake цели calculator/battleship → ftl_core); Calculator --smoke 48 проверок, ~499 нс/оп GCC Release; Battleship --smoke/--bench N, FTL 2484 нс/игру против STL 4435 нс/игру ≈1.79× (в основном RNG), 0 hot-loop аллокаций в обоих; STL 727 headless строк/8 include/37 std:: против FTL 929 строк/1 include/0 std::, компиляция 1.40 с против 0.95 с, бинарник GC 88.8 КБ против 30.4 КБ. STRESS_REPORT.md финал 2026-12-31: FTL 29.23/40.05/4.06/9.37 нс/оп против STL 86.67/52.11/4.25/19.05, Abseil 41.31/47.10/4.59/13.28, Boost 35.07/41.31/4.38/10.96, Rust 118.07/54.27/4.14/22.03; FTL выигрывает 4/4 у STL/Abseil/Rust, command_parse против Boost паритет/лёгкое преимущество ±5% шум; geomean 1.69×/1.28×/1.12×/1.90×; историческая матрица 2026-12-30 сохранена. BenchNetScale 2.96M/3.23M против Asio 2.52M на 2w/p8 (1.17×/1.28×), паритет на 4/8/16w, цель 1.5× не достигнута.")],
    [B("Crypto", "Криптография"), T("prog", B("Experimental · core ftl::crypto facade · unaudited", "Экспериментально · core-фасад ftl::crypto · без аудита")), B("core/crypto.hpp declares ftl::crypto aliases for all public primitives while ftl::sf::* compatibility remains. Vectors and tamper tests exist (CryptoVectorTest 172304 checks, CRYPTO_AUDIT.md); no independent audit, hardware side-channel proof or AES-NI register wipe guarantee. Not for production TLS, certificates or long-term secrets.", "core/crypto.hpp объявляет псевдонимы ftl::crypto для всей публичной криптографии, совместимость ftl::sf::* сохранена. Векторы и тесты подмены есть (CryptoVectorTest 172304 проверки, CRYPTO_AUDIT.md); независимого аудита, доказательства аппаратных побочных каналов и гарантии затирания регистров AES-NI нет. Не для продуктивного TLS, сертификатов или долгосрочных секретов.")],
    [B("Network codec", "Сетевой кодек"), T("prog", B("Experimental ftl::nw packet codec · separate integrated protocol/ stack", "Экспериментальный пакетный кодек ftl::nw · отдельный интегрированный стек protocol/")), B("ChaCha20-Poly1305 with HKDF directional subkeys and 64-bit replay window; no key exchange or certificates, not TLS. Integrated v0.6.3-beta protocol/ adds HTTP/1.1, HTTP/2, HTTP/3/QUIC, TLS 1.3 (Ed25519/X25519) with BasicConstraints/KeyUsage/EKU chain checks, WebSocket/WSS, DNS, Redis and MQTT with 14 POSIX protocol tests in 69 default CTest targets, curl/OpenSSL/Node interop and RFC vectors; new entities are lowercase-first with legacy aliases. Protocol layer is experimental and not externally audited; limits include TLS 1.3-only suites (no RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR), HTTP chunked->501, HTTP/2 no push/streaming with bounded static buffers, QUIC single event loop and no HTTP/3 client, Redis no TLS/cluster, MQTT no 5/WS/TLS. Nested FTL_SAFETY_COMPILE passes run 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF; TSan full matrix has pre-existing core/network races; MinGW runtime for new modules unverified.", "ChaCha20-Poly1305 с направленными подключами HKDF и 64-битным окном replay; без обмена ключами и сертификатов, не TLS. Интегрированный protocol/ v0.6.3-beta добавляет HTTP/1.1, HTTP/2, HTTP/3/QUIC, TLS 1.3 (Ed25519/X25519) с проверкой цепочки BasicConstraints/KeyUsage/EKU, WebSocket/WSS, DNS, Redis и MQTT с 14 POSIX-тестами протоколов в 69 целях CTest по умолчанию, интеропом curl/OpenSSL/Node и векторами RFC; новые сущности — с первой частью имени в нижнем регистре и старыми псевдонимами. Протокольный слой экспериментален и без внешнего аудита; ограничения: только наборы TLS 1.3 (без RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR), chunked HTTP->501, HTTP/2 без push/потокового ответа с ограниченными статическими буферами, QUIC один event loop и без HTTP/3-клиента, Redis без TLS/cluster, MQTT без 5/WS/TLS. Вложенные проходы FTL_SAFETY_COMPILE по 54 теста с FTL_BUILD_PROTOCOL_TESTS=OFF; полная матрица TSan имеет известные старые гонки core/network; рантайм MinGW для новых модулей не проверен.")],
    [B("Reactor and HighloadServer", "Реактор и HighloadServer"), T("ok", B("Core ftl::net (core/reactor.hpp + core/network.hpp) · SF ftl::sf::net compatibility · Windows Select MinGW/Wine compat", "Core ftl::net (core/reactor.hpp + core/network.hpp) · совместимость ftl::sf::net · Windows Select совместимость MinGW/Wine")), B("Core release ftl::net::Reactor/HighloadServer use zero-cost static dispatch, per-worker SO_REUSEPORT/Reactor/eventfd/timers/pools, zero-copy OnData/OnFrame and pooled Send/SendFrame without SF checks; SF ftl::sf::net compatibility remains. BenchNetScale 2026-12-31: 2w/p8 epoll 2,957,301 vs Asio 2,522,912 (1.17×), io_uring 3,231,995 (1.28×); 4w/8w/16w parity; 1.5× target not reached (max ~1.28×), 2.5–3.3M RPS target reached; same-host loopback not hardware limit. Historical 2026-12-30 same-process C10K 8w epoll 734521 / io_uring 726902 RPS (prior 755243/747718) retained as historical. Core async io_uring completion not mirrored in SF; Windows Select single-worker functional under MinGW/Wine; core/reactor_iocp.hpp experimental/unintegrated; kqueue/BSD compile-guarded.", "Core-релиз ftl::net::Reactor/HighloadServer использует zero-cost статическую диспетчеризацию, SO_REUSEPORT/Reactor/eventfd/таймеры/пулы на воркер, zero-copy OnData/OnFrame и pooled Send/SendFrame без проверок SF; совместимость ftl::sf::net сохранена. BenchNetScale 2026-12-31: 2w/p8 epoll 2,957,301 против Asio 2,522,912 (1.17×), io_uring 3,231,995 (1.28×); 4w/8w/16w паритет; цель 1.5× не достигнута (максимум ~1.28×), цель 2.5–3.3M RPS достигнута; loopback на том же хосте не предел железа. Исторический same-process 2026-12-30 C10K 8w epoll 734521 / io_uring 726902 RPS (прошлый 755243/747718) сохранён как исторический. Async io_uring completion в core не зеркалится в SF; Windows Select однопоточный, работает под MinGW/Wine; core/reactor_iocp.hpp экспериментален/не интегрирован; kqueue/BSD закрыты compile guards.")],
    [B("Kernel / RTOS entry", "Вход ядра / RTOS"), T("prog", B("In tree · not verified in CI", "В дереве · не проверено в CI")), B("entry.hpp macros and Examples/kernel exist; module loading and RTOS startup require dedicated hardware or a disposable VM.", "Макросы entry.hpp и Examples/kernel есть; загрузка модуля и старт RTOS требуют отдельного железа или одноразовой ВМ.")],
    [B("API stability", "Стабильность API"), T("prog", B("Beta v0.6.3-beta", "Бета v0.6.3-beta")), B("Parallel, math, highload/reactor, codec, OS, crypto, protocol and prototype APIs may change without compatibility shims while validation continues.", "Поверхности parallel, math, highload/reactor, codec, OS, crypto, протокольного слоя и прототипных API могут меняться без слоёв совместимости, пока идёт проверка.")],
  ],
  claims: [
    [B("ftl::string and ftl::sf::String are 16 bytes; ftl::sf::mt::String is 32 bytes", "ftl::string и ftl::sf::String — 16 байт; ftl::sf::mt::String — 32 байта"), B("Static assertions in core/string.hpp and string.hpp; Containers chapter of Docs.", "Статические проверки в core/string.hpp и string.hpp; глава «Контейнеры» в Документации."), B("Compile a core or SF program that prints sizeof/alignof for ftl::string, ftl::sf::String and ftl::sf::mt::String.", "Скомпилируйте core- или SF-программу, печатающую sizeof/alignof для ftl::string, ftl::sf::String и ftl::sf::mt::String.")],
    [B("Core release path excludes SF headers, contracts and logs", "Core-релизный путь не содержит SF-заголовков, контрактов и логов"), B("ftl.hpp core umbrella, core/containers.hpp, core/network.hpp, core/reactor.hpp, core/crypto.hpp, CMake target ftl_core without SF sources/defines; Tests/audit_core_no_sf.sh checks forbidden SF headers in -M output and zero SF symbols in a probe linked only with allocator.cpp/mt.cpp; CoreContainersTest, CoreNetworkTest, CoreCryptoTest cover the core path.", "Core-зонтик ftl.hpp, core/containers.hpp, core/network.hpp, core/reactor.hpp, core/crypto.hpp, цель CMake ftl_core без SF-исходников/define; Tests/audit_core_no_sf.sh проверяет запрещённые SF-заголовки в выводе -M и ноль SF-символов в пробе, слинкованной только с allocator.cpp/mt.cpp; CoreContainersTest, CoreNetworkTest, CoreCryptoTest покрывают core-путь."), B("Run sh Tests/audit_core_no_sf.sh and ctest -R core; report any SF header in the core dependency graph or SF symbol in the probe.", "Запустите sh Tests/audit_core_no_sf.sh и ctest -R core; сообщите о любом SF-заголовке в графе зависимостей core или SF-символе в пробе.")],    [B("Release SF soft containment keeps the program alive", "Мягкое удержание Release SF оставляет программу живой"), B("config.hpp, contract.hpp, alloc.hpp, container headers and Tests/SoftContainTest.cpp; Release logs EN/RU and returns false, routes operator[] OOB to thread-local sink and ignores double-free without crashing.", "config.hpp, contract.hpp, alloc.hpp, заголовки контейнеров и Tests/SoftContainTest.cpp; Release пишет EN/RU и возвращает false, уводит OOB operator[] в thread-local sink и игнорирует double-free без падения."), B("Build Release with NDEBUG, run soft_contain_test and inspect tests for OOB sink, failed bool ops and double-free; report any crash or silent success.", "Соберите Release с NDEBUG, запустите soft_contain_test и проверьте тесты OOB sink, неуспешных bool-операций и double-free; сообщите о падении или молчаливом успехе.")],
    [B("HARD allocator adds 64 B header + 32 B guard (+96 B) + live registry", "HARD-аллокатор добавляет 64 Б заголовок + 32 Б канарейку (+96 Б) и реестр живых указателей"), B("alloc.hpp HeavyAllocHeader, kHeavyGuardBytes; LIGHT/MEDIUM +0 B metadata; SF chapter of Docs.", "alloc.hpp HeavyAllocHeader, kHeavyGuardBytes; LIGHT/MEDIUM +0 Б метаданных; глава SF в Документации."), B("Build at HARD and inspect source or measure per-allocation footprint.", "Соберите на HARD и проверьте исходники или замерьте размер выделения.")],
    [B("Parallel layer is bounded and returns backpressure", "Параллельный слой ограничен и возвращает backpressure"), B("Scheduler queue, TaskGroup, Pipeline and internal bounded queues in parallel.hpp / scheduler.hpp.", "Очередь Scheduler, TaskGroup, Pipeline и внутренние ограниченные очереди в parallel.hpp / scheduler.hpp."), B("Run saturation cases from Tests/ParallelTest.cpp and send failing traces.", "Запустите случаи насыщения из Tests/ParallelTest.cpp и пришлите падающие трассы.")],
    [B("Crypto and protocol TLS are experimental and unaudited", "Криптография и протокольный TLS экспериментальны и без аудита"), B("crypto headers, CRYPTO_AUDIT.md, protocol/tls.hpp + protocol/https.hpp, protocol docs pages and community beta notice; ftl::nw remains a separate packet codec without key exchange.", "Заголовки crypto, CRYPTO_AUDIT.md, protocol/tls.hpp + protocol/https.hpp, страницы protocol в документации и уведомление о бете здесь; ftl::nw остаётся отдельным пакетным кодеком без обмена ключами."), B("Read the headers and protocol docs; report any claim that suggests production TLS/security safety or hides documented protocol limits.", "Прочитайте заголовки и доки protocol; сообщите об утверждении, намекающем на продуктивную безопасность TLS или скрывающем задокументированные лимиты протоколов.")],
    [B("Protocol layer interop and limits are documented for v0.6.3-beta", "Интероп и ограничения протокольного слоя задокументированы для v0.6.3-beta"), B("protocol/ headers, Tests/HttpServerTest.cpp, HttpClientTest.cpp, DnsTest.cpp, WebSocketTest.cpp, WssTest.cpp, TlsCryptoTest.cpp, TlsTest.cpp, HttpsTest.cpp, Https2Test.cpp, Http2Test.cpp, QuicTest.cpp, Http3Test.cpp, RedisTest.cpp, MqttTest.cpp; STRESS_REPORT.md section 13; protocol.* docs pages; curl/OpenSSL/Node interop and RFC vectors (no protocol throughput claims).", "Заголовки protocol/, Tests/HttpServerTest.cpp, HttpClientTest.cpp, DnsTest.cpp, WebSocketTest.cpp, WssTest.cpp, TlsCryptoTest.cpp, TlsTest.cpp, HttpsTest.cpp, Https2Test.cpp, Http2Test.cpp, QuicTest.cpp, Http3Test.cpp, RedisTest.cpp, MqttTest.cpp; STRESS_REPORT.md раздел 13; страницы protocol.* в документации; интероп curl/OpenSSL/Node и векторы RFC (без заявлений о пропускной способности протоколов)."), B("Build POSIX protocol tests and run ctest: 69 default targets (55 base + 14 protocol); nested FTL_SAFETY_COMPILE passes run 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF. Report failing interop cases or undocumented claims. MinGW runtime for new modules is unverified; TSan full matrix has pre-existing core/network races.", "Соберите POSIX-тесты протоколов и запустите ctest: 69 целей по умолчанию (55 базовых + 14 протокольных); вложенные проходы FTL_SAFETY_COMPILE — по 54 теста с FTL_BUILD_PROTOCOL_TESTS=OFF. Сообщите о падающих кейсах интеропа или недокументированных заявлениях. Рантайм MinGW для новых модулей не проверен; полная матрица TSan имеет известные старые гонки core/network.")],
    [B("Benchmarks are one-host, noisy, best-of-N", "Бенчмарки — один хост, шум, best-of-N"), B("Benchmarks tables, current vs previous drift, methodology section.", "Таблицы бенчмарков, расхождение текущего и прежнего, раздел методики."), B("Rebuild with -DFTL_BUILD_BENCHMARKS=ON and rerun on your machine; send the numbers.", "Пересоберите с -DFTL_BUILD_BENCHMARKS=ON и перезапустите на своей машине; пришлите числа.")],
    [B("Graphics framework and game engine are not shipped", "Графический фреймворк и игровой движок не выпущены"), B("Roadmap only-in-plans section and module status table.", "Раздел «Только в планах» и таблица статуса модулей."), B("Search the tree: only math/render.hpp helpers and Examples/MiniGame.cpp exist.", "Проверьте дерево: есть только помощники math/render.hpp и Examples/MiniGame.cpp.")],
    [B("Optional SF contract engine logs bilingual EN/RU in Debug and Release and soft-contains in Release", "Опциональный SF-движок контрактов пишет двуязычный EN/RU в Debug и Release и мягко удерживает ошибку в Release"), B("contract.hpp, Tests/SafetyTest.cpp, Tests/SoftContainTest.cpp, sf.contract docs page; format file:line:col: error: [FTL-CONT-XX] EN: ... | RU: ... | expr: ... | FIX: ...; core ftl.hpp + ftl_core excludes the contract engine. Release keeps the process alive with EN/RU logs and soft returns.", "contract.hpp, Tests/SafetyTest.cpp, Tests/SoftContainTest.cpp, страница sf.contract; формат file:line:col: error: [FTL-CONT-XX] EN: ... | RU: ... | expr: ... | FIX: ...; core ftl.hpp + ftl_core исключает движок контрактов. Release оставляет процесс живым через логи EN/RU и мягкие возвраты."), B("Build debug and release SF targets, run safety_test and soft_contain_test; inspect captured diagnostics and child trap/containment results.", "Соберите debug- и release-цели SF, запустите safety_test и soft_contain_test; проверьте перехваченную диагностику и результаты trap/удержания в дочерних процессах.")],
    [B("Debug SF layer advisor warns once per category and Release compiles it out", "Debug SF советчик слоёв предупреждает один раз на категорию, а Release вырезает его"), B("advice.hpp, checks.hpp, Tests/LayerAdviceTest.cpp, sf.layers docs page: SF-LAYER-01..12 tables; Debug owner field detects cross-thread plain/checked Vector/Deque/List/HashMap/Optional; 16-byte String and pointer control blocks exempt; mt::Vector/mt::HashMap/Locked bypass; Release no guard/hint.", "advice.hpp, checks.hpp, Tests/LayerAdviceTest.cpp, страница sf.layers: таблицы SF-LAYER-01..12; Debug-поле владельца ловит межпоточный доступ к обычным/проверяемым Vector/Deque/List/HashMap/Optional; 16-байтная String и контрольные блоки указателей исключены; mt::Vector/mt::HashMap/Locked обходят; в Release нет сторожа/подсказок."), B("Run layer_advice_test in Debug and Release (ctest -R layer_advice_test); inspect one-time SF-LAYER warning and Explain(\"layers\"/\"namespaces\").", "Запустите layer_advice_test в Debug и Release (ctest -R layer_advice_test); проверьте одноразовое предупреждение SF-LAYER и Explain(\"layers\"/\"namespaces\").")],
    [B("FTL_SAFETY_COMPILE runs two nested Debug HARD sanitizer passes with 54 tests each (protocol tests off)", "FTL_SAFETY_COMPILE запускает два вложенных Debug HARD санитайзер-прохода по 54 теста (протокольные тесты выключены)"), B("CMakeLists.txt FTL_SAFETY_COMPILE option; config.hpp errors if SF level != HARD; Tools/SafetyCompile.cmake memory ASan+UBSan+LSan and threads TSan nested builds with ASAN_OPTIONS/UBSAN_OPTIONS/TSAN_OPTIONS; README.md build section; base.core_release/sf.config docs pages.", "Опция CMakeLists.txt FTL_SAFETY_COMPILE; config.hpp даёт ошибку при SF level != HARD; Tools/SafetyCompile.cmake вложенные memory ASan+UBSan+LSan и threads TSan сборки с ASAN_OPTIONS/UBSAN_OPTIONS/TSAN_OPTIONS; раздел сборки README.md; страницы base.core_release/sf.config."), B("Configure with -DFTL_SAFETY_COMPILE=ON, build ftl_safety_compile and report any failed pass/test output or sanitizer trace.", "Настройте с -DFTL_SAFETY_COMPILE=ON, соберите ftl_safety_compile и сообщите о падении прохода/теста или трассе санитайзера.")],
    [B("Core examples and STRESS_REPORT.md are reproducible with honest caveats", "Core-примеры и STRESS_REPORT.md воспроизводимы с честными оговорками"), B("Examples/Calculator.cpp, Examples/Battleship.cpp, Tests/BattleshipStl.cpp, Tests/StressCompare.cpp, Tests/StressSafetyProbe.cpp, Tests/StressCompare.rs, Tests/Bench/BenchNetScale.cpp, Tools/run_net_scale.sh, Tools/run_wine_bench.sh, STRESS_REPORT.md; CMake targets calculator/battleship/battleship_stl; 55 CTest targets.", "Examples/Calculator.cpp, Examples/Battleship.cpp, Tests/BattleshipStl.cpp, Tests/StressCompare.cpp, Tests/StressSafetyProbe.cpp, Tests/StressCompare.rs, Tests/Bench/BenchNetScale.cpp, Tools/run_net_scale.sh, Tools/run_wine_bench.sh, STRESS_REPORT.md; цели CMake calculator/battleship/battleship_stl; 55 CTest-целей."), B("Build targets calculator/battleship/battleship_stl, run --smoke and --bench, rerun stress variants and BenchNetScale on your host and report discrepancies; final external numbers are 2026-12-31 (median 7 trials; Rust 1.100.1 with SipHash-1-3 caveat; EASTL not measured; command_parse vs Boost parity/slight edge within ±5% noise), while the historical 2026-12-30 matrix and 2026-12-20 7-variant matrix are retained with dates. Wine 11.23 probe is compatibility only.", "Соберите цели calculator/battleship/battleship_stl, запустите --smoke и --bench, перемерьте stress-варианты и BenchNetScale на своём хосте и сообщите о расхождениях; финальные внешние числа — 2026-12-31 (медиана 7 прогонов; Rust 1.100.1 с оговоркой SipHash-1-3; EASTL не измерялся; command_parse против Boost — паритет/лёгкое преимущество в пределах шума ±5%), а исторические матрицы 2026-12-30 и 7 вариантов 2026-12-20 сохранены с датами. Проба Wine 11.23 — только совместимость.")],
    [B("Library and apps outside Tests and Bridge are STL/CRT-free", "Библиотека и приложения вне Tests и Bridge свободны от STL/CRT"), B("Tests/NoStlTest.cpp and Tests/audit_no_stl.sh; zero undefined libc symbols in the freestanding core object; library, Examples and site/server.cpp use no STL/C++ standard headers (only Tests and opt-in Bridge/StlBridge.hpp may use std); OS ABI calls remain POSIX/Win32/macOS.", "Tests/NoStlTest.cpp и Tests/audit_no_stl.sh; ноль неопределённых символов libc во freestanding-объекте ядра; библиотека, Examples и site/server.cpp не используют STL/стандартные заголовки C++ (std допускается только в Tests и опциональном Bridge/StlBridge.hpp); вызовы ABI ОС остаются POSIX/Win32/macOS."), B("Run ctest -R no_stl and sh Tests/audit_no_stl.sh; inspect headers and sources.", "Запустите ctest -R no_stl и sh Tests/audit_no_stl.sh; проверьте заголовки и исходники.")],
    [B("ftl::nt bypassing libc is not generally faster", "Обход libc через ftl::nt в целом не быстрее"), B("Tests/NtBench.cpp, os.nt docs page and the native benchmark table: gettid ~211 vs ~227 ns (~7% faster raw), clock_gettime ~266.75 vs ~15.54 ns (~17.16× slower raw), mmap within noise, NativeAllocator ~19.5–19.9 ns vs ftl::mt::alloc 2.59–2.95 ns on small blocks; one noisy host, measured, not a guarantee.", "Tests/NtBench.cpp, страница os.nt и таблица нативного бенчмарка: gettid ~211 против ~227 нс (~7% быстрее сырой), clock_gettime ~266.75 против ~15.54 нс (~17.16× медленнее сырой), mmap в пределах шума, NativeAllocator ~19.5–19.9 нс против 2.59–2.95 нс у ftl::mt::alloc на малых блоках; один шумный хост, измерено, не гарантия."), B("Rebuild with -DFTL_BUILD_BENCHMARKS=ON and run ./build-release/nt_bench on your host.", "Пересоберите с -DFTL_BUILD_BENCHMARKS=ON и запустите ./build-release/nt_bench на своём хосте.")],
    [B("Beta v0.6.3-beta core quickstart compiles from ftl.hpp and links ftl_core", "Бета v0.6.3-beta: core-быстрый старт компилируется из ftl.hpp и линкуется с ftl_core"), B("ftl.hpp, ftl_sf.hpp, Examples/QuickStart.cpp, base.ftl/base.core_release/base.core_containers/base.random/base.convert/base.time docs pages and syntax-checked snippets; optional SF layer uses ftl_sf.hpp + ftl.", "ftl.hpp, ftl_sf.hpp, Examples/QuickStart.cpp, страницы base.ftl/base.core_release/base.core_containers/base.random/base.convert/base.time и проверенные на синтаксис сниппеты; опциональный SF-слой использует ftl_sf.hpp + ftl."), B("Compile Examples/QuickStart.cpp or a QuickStart-style program with g++ -std=c++20 -fno-exceptions -fno-rtti -fsyntax-only -I. and inspect docs.", "Скомпилируйте Examples/QuickStart.cpp или программу в стиле QuickStart через g++ -std=c++20 -fno-exceptions -fno-rtti -fsyntax-only -I. и проверьте документацию.")],
    [B("Scalable network reaches 2.96M RPS epoll / 3.23M io_uring at 2w/p8; 1.5× over Asio target not reached", "Масштабируемая сеть достигает 2.96M RPS epoll / 3.23M io_uring на 2w/p8; цель 1.5× над Asio не достигнута"), B("Tests/Bench/BenchNetScale.cpp, Tools/run_net_scale.sh, net.core_highload/net.highload docs pages, benchmark tables and /api/benchmarks JSON; core ftl::net::HighloadServer is the release facade and ftl::sf::net compatibility remains; site server uses core ftl::net::HighloadServer. Separate server/client processes, loopback, 3×1500 ms, errors=0, checksum 0x7a4f9eebdb6f59ef, idle 0%: 2w/p8 epoll 2,957,301 vs Asio 2,522,912 (1.17×), io_uring 3,231,995 (1.28×); 4w/8w/16w parity (16w ~21.0M); max edge ~1.28×, 1.5× target not reached; historical same-process 2026-12-30 C10K 8w epoll 734521 / io_uring 726902 RPS retained as historical; client CPU ~230–560%, loopback not hardware limit; core async io_uring not mirrored in SF; Windows Select single-worker compatible under MinGW/Wine; core/reactor_iocp.hpp experimental.", "Tests/Bench/BenchNetScale.cpp, Tools/run_net_scale.sh, страницы net.core_highload/net.highload, таблицы бенчмарков и JSON /api/benchmarks; core ftl::net::HighloadServer — релизный фасад, совместимость ftl::sf::net сохранена; сервер сайта использует core ftl::net::HighloadServer. Отдельные процессы сервер/клиент, loopback, 3×1500 мс, errors=0, checksum 0x7a4f9eebdb6f59ef, idle 0%: 2w/p8 epoll 2,957,301 против Asio 2,522,912 (1.17×), io_uring 3,231,995 (1.28×); 4w/8w/16w паритет (16w ~21.0M); максимум ~1.28×, цель 1.5× не достигнута; исторический same-process 2026-12-30 C10K 8w epoll 734521 / io_uring 726902 RPS сохранён как исторический; CPU клиента ~230–560%, loopback не предел железа; async io_uring в core не зеркалится в SF; Windows Select однопоточный, совместим под MinGW/Wine; core/reactor_iocp.hpp экспериментален."), B("Rebuild with -DFTL_BUILD_BENCHMARKS=ON and run ./build-release/reactor_bench for historical same-process cases, or sh Tools/run_net_scale.sh for BenchNetScale; numbers are measured, not a guarantee. Wine bench probe is compatibility only (13/13 key tests rc=0; math tests rc=3 on Wine libm sine tolerance).", "Пересоберите с -DFTL_BUILD_BENCHMARKS=ON и запустите ./build-release/reactor_bench для исторических same-process кейсов или sh Tools/run_net_scale.sh для BenchNetScale; числа измерены, не гарантия. Wine-проба — только совместимость (13/13 ключевых тестов rc=0; math-тесты rc=3 из-за точности синуса libm Wine).")],
    [B("CryptoVectorTest passes 172304 checks and CRYPTO_AUDIT.md documents limits", "CryptoVectorTest проходит 172304 проверки, а CRYPTO_AUDIT.md фиксирует границы"), B("Tests/CryptoVectorTest.cpp, Tests/crypto_reference_check.py, CRYPTO_AUDIT.md and crypto.vectors docs page; no external audit, no hardware side-channel proof, AES-NI local registers not claimed wiped.", "Tests/CryptoVectorTest.cpp, Tests/crypto_reference_check.py, CRYPTO_AUDIT.md и страница crypto.vectors; нет внешнего аудита, доказательства аппаратных побочных каналов и гарантии затирания локальных регистров AES-NI."), B("Run python3 Tests/crypto_reference_check.py and build/run Tests/CryptoVectorTest.cpp with strict flags; report mismatches or side-channel concerns.", "Запустите python3 Tests/crypto_reference_check.py и соберите/запустите Tests/CryptoVectorTest.cpp со строгими флагами; сообщайте о расхождениях или проблемах побочных каналов.")]
  ]
};

const DOC_BUNDLE = window.FTL_DOCS || { DOC_GROUPS: [], DOCS: [], GROUP_WHY: {}, GROUP_FUTURE: {}, DOC_ADVANTAGES: {}, DOC_VARIANTS: {} };
const DOC_GROUPS = DOC_BUNDLE.DOC_GROUPS;
const DOCS = DOC_BUNDLE.DOCS;
const GROUP_WHY = DOC_BUNDLE.GROUP_WHY;
const GROUP_FUTURE = DOC_BUNDLE.GROUP_FUTURE;
const DOC_ADVANTAGES = DOC_BUNDLE.DOC_ADVANTAGES;
const DOC_VARIANTS = DOC_BUNDLE.DOC_VARIANTS;

const INDEX_FEATURES = [
  { metric: "ftl_core · 0 SF checks · ftl_sf optional", title: B("Two release paths", "Два релизных пути"), desc: B("Core release path: #include ftl.hpp and link ftl_core — pure ftl:: containers (ftl::vector, 16 B ftl::string SSO, ftl::deque, ftl::list, ftl::hashMap), core ftl::net network/reactor, ftl::crypto facade, conv/random/time, algorithms, math and OS with zero SF checks, contracts or logs; audited by Tests/audit_core_no_sf.sh. Optional SF path: ftl_sf.hpp + ftl is a crutch for prototypes, debugging and stable Release builds — LIGHT/MEDIUM/HARD checks, contracts, EN/RU diagnostics, Scheduler/parallel; Debug fails fast with ftl::Trap(), Release soft containment keeps the program alive.", "Core-релизный путь: #include ftl.hpp и линковка ftl_core — чистые ftl:: контейнеры (ftl::vector, 16-байтовый ftl::string с SSO, ftl::deque, ftl::list, ftl::hashMap), core-сеть/реактор ftl::net, фасад ftl::crypto, conv/random/time, алгоритмы, математика и ОС без единой проверки, контракта или лога SF; проверяется Tests/audit_core_no_sf.sh. Опциональный SF-путь: ftl_sf.hpp + ftl — костыль для прототипов, отладки и стабильных Release-сборок: проверки LIGHT/MEDIUM/HARD, контракты, диагностика EN/RU, Scheduler/parallel; Debug падает сразу через ftl::Trap(), Release мягко удерживает ошибку и оставляет программу живой."), href: "docs.html#base.core_release", link: B("Core release manual page", "Страница core-релиза") },
  { metric: "C++20 · -fno-exceptions -fno-rtti", title: B("Header-first core and SF layer", "Header-first ядро и слой SF"), desc: B("Core and SF compile without exceptions or RTTI; hot paths live inline in headers. CMake builds ftl_core without SF sources/defines and optional ftl on top; single-thread Heap and PlatformHooks cover freestanding targets.", "Ядро и SF собираются без исключений и RTTI; горячие пути inline в заголовках. CMake собирает ftl_core без SF-исходников/define и опциональный ftl поверх; однопоточный Heap и PlatformHooks закрывают freestanding-цели."), href: "docs.html#base.heap", link: B("Allocator manual page", "Страница аллокатора") },
  { metric: "8.78–11.91× heavy 10M · 24 workers", title: B("Bounded parallelism", "Ограниченный параллелизм"), desc: B("One reusable Scheduler/Executor for ParallelFor modes, deterministic reduction, transforms, TaskGroup, Pipeline and ThreadLocal in the optional SF layer (ftl_sf.hpp + ftl); saturation is explicit backpressure. Core path keeps algorithms/vectorize. Final run at 24 workers: heavy 10M 8.78×/11.91×/11.36×, light 10M 1.97×/2.32×/2.26× (Static/Dynamic/Guided); light 100M 0.92×/0.94×/0.91× (memory-bound honest loss), reduce 10M 1.60× / 100M 1.03×; default minParallelCount 4096 with override, FTL-MT-06 dedup per call site; earlier 4-worker run historical.", "Один переиспользуемый Scheduler/Executor для режимов ParallelFor, детерминированной редукции, преобразований, TaskGroup, Pipeline и ThreadLocal в опциональном SF-слое (ftl_sf.hpp + ftl); насыщение — явный backpressure. Core-путь сохраняет алгоритмы/vectorize. Финальный прогон на 24 воркерах: тяжёлая 10M 8.78×/11.91×/11.36×, лёгкая 10M 1.97×/2.32×/2.26× (Static/Dynamic/Guided); лёгкая 100M 0.92×/0.94×/0.91× (честное поражение из-за памяти), reduce 10M 1.60× / 100M 1.03×; minParallelCount по умолчанию 4096 с override, FTL-MT-06 dedup на место вызова; прежний 4-воркерный прогон исторический."), href: "docs.html#par.for", link: B("ParallelFor manual page", "Страница ParallelFor") },
  { metric: "16 B ftl::string / ftl::sf::String · 15-char SSO", title: B("Core and SF containers", "Core- и SF-контейнеры"), desc: B("Core release containers in core/: lowercase-first ftl::vector, ftl::string (16 B, 15-char SSO), ftl::deque, ftl::list, ftl::hashMap, ftl::optional, ftl::array, ftl::span, ftl::ringBuffer with bool/nullptr failure and no SF checks. Optional SF layer adds checked lowerCamel aliases vector/string/deque/list/hashMap/optional/array/span/ringBuffer/uniquePtr/sharedPtr/weakPtr plus mt::vector/string/hashMap; legacy Pascal names remain.", "Core-контейнеры релиза в core/: ftl::vector, ftl::string (16 Б, SSO 15 символов), ftl::deque, ftl::list, ftl::hashMap, ftl::optional, ftl::array, ftl::span, ftl::ringBuffer с первой частью имени в нижнем регистре, ошибками через bool/nullptr и без проверок SF. Опциональный SF-слой добавляет проверяемые lowerCamel-псевдонимы vector/string/deque/list/hashMap/optional/array/span/ringBuffer/uniquePtr/sharedPtr/weakPtr и mt::vector/string/hashMap; старые Pascal-имена сохранены."), href: "docs.html#base.core_containers", link: B("Core and SF containers page", "Страница core- и SF-контейнеров") },
  { metric: "+96 B per HARD allocation · +0 B LIGHT/MEDIUM", title: B("Optional SF layer: safety and stability", "Опциональный SF-слой: безопасность и стабильность"), desc: B("SF is an optional crutch in ftl_sf.hpp + ftl, not the release core: core ftl.hpp + ftl_core has zero SF checks/contracts/logs. LIGHT/MEDIUM/HARD named tiers: Debug fails fast with bilingual EN/RU diagnostic + ftl::Trap() and runs the layer/namespace advisor; Release SF holds bugs via soft containment for stability with EN/RU logs never compiled out, bool false, thread-local OOB sink and ignored double-free so the program stays alive. Contract engine emits [FTL-CONT-XX] with expr/FIX; HARD adds 64 B header + 32 B guard (+96 B) + live registry; LIGHT/MEDIUM +0 B metadata. Tests: SafetyTest.cpp, SoftContainTest.cpp, LayerAdviceTest.cpp.", "SF — опциональный костыль в ftl_sf.hpp + ftl, а не релизное ядро: core ftl.hpp + ftl_core не содержит проверок/контрактов/логов SF. Именованные уровни LIGHT/MEDIUM/HARD: Debug падает сразу с двуязычной диагностикой EN/RU + ftl::Trap() и запускает советчик слоёв/пространств имён; Release SF удерживает ошибки мягкой обработкой для стабильности: логи EN/RU никогда не вырезаются, bool false, thread-local OOB sink, double-free игнорируется, программа остаётся живой. Движок контрактов печатает [FTL-CONT-XX] с expr/FIX; HARD добавляет 64 Б заголовок + 32 Б канарейку (+96 Б) + реестр живых указателей; LIGHT/MEDIUM +0 Б метаданных. Тесты: SafetyTest.cpp, SoftContainTest.cpp, LayerAdviceTest.cpp."), href: "docs.html#sf.contract", link: B("Contract engine manual page", "Страница движка контрактов") },
  { metric: "12 SF-LAYER categories · FTL_SAFETY_COMPILE 2 passes", title: B("Layer advisor and strict safety profile", "Советчик слоёв и строгий профиль безопасности"), desc: B("Debug SF detects cross-thread plain/SF container use and emits one-time bilingual SF-LAYER-XX guidance: use ftl::sf::mt::vector<T>, ftl::sf::Locked<T> or external synchronization; 16-byte String and pointer control blocks are not auto-guarded, Release compiles guard/hint out. AdviceFor(Module) covers 12 categories and Explain(\"layers\"/\"namespaces\") prints the table. CMake -DFTL_SAFETY_COMPILE=ON forces SF_SAFETY_LEVEL_HARD, defines FTL_SAFETY_COMPILE=1 and runs two nested Debug HARD sanitizer passes with 54 tests each (protocol tests off): memory ASan+UBSan+LSan and threads TSan. Core release stays zero-SF.", "Debug SF ловит межпоточное использование обычных core/SF-контейнеров и печатает одноразовые двуязычные подсказки SF-LAYER-XX: используй ftl::sf::mt::vector<T>, ftl::sf::Locked<T> или внешнюю синхронизацию; 16-байтная String и контрольные блоки указателей не охраняются автоматически, Release вырезает сторож/подсказки. AdviceFor(Module) покрывает 12 категорий, Explain(\"layers\"/\"namespaces\") печатает таблицу. CMake -DFTL_SAFETY_COMPILE=ON включает SF_SAFETY_LEVEL_HARD, определяет FTL_SAFETY_COMPILE=1 и запускает два вложенных Debug HARD санитайзер-прохода по 54 теста (протокольные тесты выключены): memory ASan+UBSan+LSan и threads TSan. Core-релиз остаётся zero-SF."), href: "docs.html#sf.layers", link: B("Layer advisor manual page", "Страница советчика слоёв") },
  { metric: "Calculator 48 checks · Battleship 2484 vs 4435 ns/game · stress report", title: B("Core console projects and stress report", "Core-консольные проекты и стресс-отчёт"), desc: B("Examples/Calculator.cpp is a cold-start core-only expression calculator (--smoke 48 checks, --eval, --bench N, ~499 ns/op GCC Release; CMake calculator → ftl_core). Examples/Battleship.cpp is a playable 10x10 console Battleship on core ftl.hpp (--smoke/--bench N; CMake battleship → ftl_core). Tests/BattleshipStl.cpp baseline: 5×100k games FTL 2484 ns/game vs STL 4435 ns/game ≈1.79×, mostly RNG, 0 hot-loop alloc. STRESS_REPORT.md final 2026-12-31: FTL core 29.23/40.05/4.06/9.37 ns/op vs STL 86.67/52.11/4.25/19.05, Abseil 41.31/47.10/4.59/13.28, Boost 35.07/41.31/4.38/10.96, Rust 118.07/54.27/4.14/22.03; FTL wins 4/4 vs STL/Abseil/Rust, command_parse vs Boost parity/slight edge within ±5% noise; geomean 1.69× STL / 1.28× Abseil / 1.12× Boost / 1.90× Rust; Rust SipHash-1-3 caveat, EASTL not measured; 2026-12-30 matrix historical.", "Examples/Calculator.cpp — core-калькулятор выражений (--smoke 48 проверок, --eval, --bench N, ~499 нс/оп GCC Release; CMake calculator → ftl_core). Examples/Battleship.cpp — играбельный консольный Battleship 10x10 на core ftl.hpp (--smoke/--bench N; CMake battleship → ftl_core). База Tests/BattleshipStl.cpp: 5×100k игр FTL 2484 нс/игру против STL 4435 нс/игру ≈1.79×, в основном RNG, 0 hot-loop аллокаций. STRESS_REPORT.md финал 2026-12-31: FTL core 29.23/40.05/4.06/9.37 нс/оп против STL 86.67/52.11/4.25/19.05, Abseil 41.31/47.10/4.59/13.28, Boost 35.07/41.31/4.38/10.96, Rust 118.07/54.27/4.14/22.03; FTL выигрывает 4/4 у STL/Abseil/Rust, command_parse против Boost паритет/лёгкое преимущество в пределах шума ±5%; geomean 1.69× STL / 1.28× Abseil / 1.12× Boost / 1.90× Rust; оговорка SipHash-1-3 для Rust, EASTL не измерялся; матрица 2026-12-30 историческая."), href: "docs.html#base.projects", link: B("Projects and stress report page", "Страница проектов и стресс-отчёта") },
  { metric: "ChaCha20-Poly1305 · replay window 64", title: B("Framed network codec", "Кадровый сетевой кодек"), desc: B("Core ftl::net (core/network.hpp) provides buffers, CRC32 frames, TCP/UDP/Poll sockets, Reactor and HighloadServer without SF checks; optional SF ftl::sf::net compatibility remains. Experimental encrypted packet layer ftl::nw adds HKDF directional subkeys and 64-bit replay window. Not TLS; no key exchange.", "Core ftl::net (core/network.hpp) даёт буферы, кадры CRC32, сокеты TCP/UDP/Poll, Reactor и HighloadServer без проверок SF; совместимость ftl::sf::net сохранена. Экспериментальный шифрованный пакетный слой ftl::nw добавляет направленные подключи HKDF и 64-битное окно replay. Не TLS; без обмена ключами."), href: "docs.html#nw.codec", link: B("Packet codec page", "Страница пакетного кодека") },
  { metric: "HTTP/1.1 · HTTP/2 · HTTP/3/QUIC · TLS 1.3 · WS/WSS · DNS · Redis · MQTT", title: B("Protocol layer (v0.6.3-beta, experimental)", "Протокольный слой (v0.6.3-beta, экспериментально)"), desc: B("Integrated experimental protocol/ stack with lowercase-first APIs: httpServer/httpsServer/http2Server/http3Server, wsServer/wssServer, tlsServerSession/tlsClientStream, httpClient/httpsClient, dnsResolver, redisClient, mqttClient; legacy PascalCase names remain aliases. Tests are POSIX-only (FTL_BUILD_PROTOCOL_TESTS=ON default): 14 protocol targets in 69 default Linux CTest targets; GCC 16.2.1/Clang 23.1.6 Release 69/69 with 0 warnings, ASan+UBSan smoke, audits/freestanding PASS; nested FTL_SAFETY_COMPILE passes 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF. Interop with curl HTTP/1.1/HTTP2/h2 ALPN/HTTP3, OpenSSL and Node WebSocket/wss plus X25519/Ed25519/HPACK/QUIC Initial RFC vectors. TLS chain validates BasicConstraints CA/pathLen, KeyUsage, EKU serverAuth/clientAuth/any on leaf/intermediate/anchor, validity/hostname/SAN; readClosed rejects data after close_notify. HTTP/2 static buffers bounded (4 MiB file, 16 MiB buffered, 4 large responses, 16 streams, 413/429/503, lease until send/reset); stop() hard-closes active h2/TLS without graceful drain. QUIC/HTTP3 single event loop (workers>1 rejected), Initial>=1200 + 3x anti-amplification, ClientFinished/1-RTT gate, 256 streams, QPACK hardening. Limits: TLS 1.3 Ed25519/X25519/SHA-256 only (no RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR), HTTP chunked->501/no Range/finite SSE, HTTP/2 no push/streaming response, QUIC no Retry/0-RTT/stateless reset/migration/key update/push/datagrams/trailers/CONNECT and no HTTP/3 client, Redis no TLS/cluster/Sentinel/RESP3 streamed, MQTT no 5/WS/TLS. MinGW runtime for new modules unverified; TSan full matrix has pre-existing core/network races. Experimental, not audited and not a production security boundary; no protocol throughput claims.", "Интегрированный экспериментальный стек protocol/ с API, где первая часть имени в нижнем регистре: httpServer/httpsServer/http2Server/http3Server, wsServer/wssServer, tlsServerSession/tlsClientStream, httpClient/httpsClient, dnsResolver, redisClient, mqttClient; старые PascalCase-имена сохранены как псевдонимы. Тесты только POSIX (FTL_BUILD_PROTOCOL_TESTS=ON по умолчанию): 14 протокольных целей в 69 целях CTest в Linux по умолчанию; GCC 16.2.1/Clang 23.1.6 Release 69/69 с 0 предупреждений, ASan+UBSan smoke, аудиты/freestanding PASS; вложенные проходы FTL_SAFETY_COMPILE по 54 теста с FTL_BUILD_PROTOCOL_TESTS=OFF. Интероп с curl HTTP/1.1/HTTP2/h2 ALPN/HTTP3, OpenSSL и Node WebSocket/wss плюс векторы RFC X25519/Ed25519/HPACK/QUIC Initial. Проверка цепочки TLS требует BasicConstraints CA/pathLen, KeyUsage, EKU serverAuth/clientAuth/any на листе/промежуточном/якоре, срок/hostname/SAN; readClosed отклоняет данные после close_notify. Статические буферы HTTP/2 ограничены (4 МиБ файл, 16 МиБ буфер, 4 крупных ответа, 16 потоков, 413/429/503, lease до отправки/сброса); stop() жёстко закрывает активные h2/TLS без плавного слива. QUIC/HTTP3 один event loop (workers>1 отклоняется), Initial>=1200 + 3x anti-amplification, гейт ClientFinished/1-RTT, 256 потоков, усиление QPACK. Ограничения: TLS 1.3 только Ed25519/X25519/SHA-256 (без RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR), HTTP chunked->501/нет Range/конечный SSE, HTTP/2 без push/потокового ответа, QUIC без Retry/0-RTT/stateless reset/миграции/key update/push/datagrams/trailers/CONNECT и без HTTP/3-клиента, Redis без TLS/cluster/Sentinel/RESP3 streamed, MQTT без 5/WS/TLS. Рантайм MinGW для новых модулей не проверен; полная матрица TSan имеет известные старые гонки core/network. Экспериментально, без аудита и не продуктивная граница безопасности; заявлений о пропускной способности протоколов нет."), href: "docs.html#protocol.overview", link: B("Protocol layer manual", "Справочник протокольного слоя") },
  { metric: "Scalar reference + runtime AVX2 (256-bit)", title: B("Math and OS without exceptions", "Математика и ОС без исключений"), desc: B("Single-precision math ftl::ma is SF-free in the core path with explicit conventions, physics, noise and RNG; Result/Error OS wrappers, filesystem and mmap are core too. Crypto is experimental and unaudited; graphics exists only in plans.", "Математика одинарной точности ftl::ma не зависит от SF в core-пути и имеет явные соглашения, физику, шум и ГПСЧ; обёртки ОС с Result/Error, файловая система и mmap тоже core. Криптография экспериментальна и без аудита; графика только в планах."), href: "docs.html#math.core", link: B("Math core manual page", "Страница ядра математики") },
  { metric: "0 STL headers · 0 undefined libc symbols", title: B("STL/CRT-free core outside Tests and Bridge", "Ядро без STL/CRT вне Tests и Bridge"), desc: B("traits, utility, limits, placement, atomic, source_location, concepts, cstr, fmt and sys replace standard headers across the library, Examples and site/server.cpp (std usage is confined to Tests and opt-in Bridge/StlBridge.hpp); Tests/NoStlTest.cpp + audit_no_stl.sh check a freestanding object, and Tests/audit_core_no_sf.sh checks the core dependency graph has zero forbidden SF headers and zero SF symbols in the probe linked only with allocator.cpp/mt.cpp.", "traits, utility, limits, placement, atomic, source_location, concepts, cstr, fmt и sys заменяют стандартные заголовки в библиотеке, Examples и site/server.cpp (std допускается только в Tests и опциональном Bridge/StlBridge.hpp); Tests/NoStlTest.cpp + audit_no_stl.sh проверяют freestanding-объект, а Tests/audit_core_no_sf.sh проверяет, что граф зависимостей core не содержит запрещённых SF-заголовков, а проба, слинкованная только с allocator.cpp/mt.cpp, не содержит SF-символов."), href: "docs.html#base.ftl_support", link: B("Support headers manual page", "Страница опорных заголовков") },
  { metric: "~211 vs ~227 ns gettid · not generally faster", title: B("Native syscall layer ftl::nt", "Нативный слой системных вызовов ftl::nt"), desc: B("Raw Linux x86-64/aarch64 syscall wrappers, guarded POSIX/Win32 backends and a portable facade (Mapping, Futex, Mutex/ConditionVariable, NativeAllocator). Measured current: gettid ~211 vs ~227 ns (~7% faster), clock_gettime ~266.75 vs ~15.54 ns (~17.16× slower raw), NativeAllocator ~19.5–19.9 ns vs ftl::mt::alloc 2.59–2.95 ns; bypassing libc is not generally faster. One noisy host, measured, not a guarantee.", "Сырые обёртки системных вызовов Linux x86-64/aarch64, закрытые guards бэкенды POSIX/Win32 и переносимый фасад (Mapping, Futex, Mutex/ConditionVariable, NativeAllocator). Измерено: gettid ~211 против ~227 нс (~7% быстрее), clock_gettime ~266.75 против ~15.54 нс (~17.16× медленнее сырой), NativeAllocator ~19.5–19.9 нс против 2.59–2.95 нс у ftl::mt::alloc; обход libc в целом не быстрее. Один шумный хост, измерено, не гарантия."), href: "docs.html#os.nt", link: B("Native layer manual page", "Страница нативного слоя") },
  { metric: "v0.6.3-beta · ftl.hpp core · ftl_sf.hpp optional", title: B("Python-like prototypes at C++20 speed", "Питоновские прототипы на скорости C++20"), desc: B("FTL — Freestanding Template Library: core release starts with #include ftl.hpp + ftl_core — ftl::vector, ftl::string, ftl::print/input and conv/random/time helpers cut boilerplate while keeping zero SF checks, contracts or logs; Examples/QuickStart.cpp is core-only. Add optional ftl_sf.hpp + ftl only when you want SF checked containers, diagnostics, contracts, Debug trap and stable Release soft containment. Lowercase-first naming: vector/string/deque/list/hashMap.", "FTL — Freestanding Template Library: core-релиз начинается с #include ftl.hpp + ftl_core — ftl::vector, ftl::string, ftl::print/input и помощники conv/random/time сокращают шаблонный код при нуле проверок, контрактов и логов SF; Examples/QuickStart.cpp использует только core. Подключайте опциональный ftl_sf.hpp + ftl только когда нужны проверяемые контейнеры SF, диагностика, контракты, trap в Debug и мягкое удержание в стабильном Release. Имена с первой частью в нижнем регистре: vector/string/deque/list/hashMap."), href: "docs.html#base.ftl", link: B("Umbrella and QuickStart page", "Страница зонтика и QuickStart") },
  { metric: "BenchNetScale 2.96M epoll / 3.23M io_uring at 2w/p8 · 1.5× target not reached", title: B("Highload reactor server", "Высоконагруженный сервер-реактор"), desc: B("Core release ftl::net::HighloadServer in core/network.hpp + core/reactor.hpp keeps zero-cost static Reactor<Backend> (io_uring/epoll/kqueue/poll/select), per-worker SO_REUSEPORT/Reactor/timers/pools, zero-copy OnData/OnFrame, pooled Send/SendFrame, backpressure and stats without SF checks; ftl::sf::net remains checked compatibility; site server uses core ftl::net::HighloadServer. BenchNetScale 2026-12-31 separate server/client processes, loopback, 3×1500 ms, errors=0, checksum 0x7a4f9eebdb6f59ef, idle 0%: 2w/p8 epoll 2,957,301 vs Asio 2,522,912 (1.17×), io_uring 3,231,995 (1.28×); 4w/8w/16w parity (16w ~21.0M); target 1.5× over Asio NOT reached (max ~1.28×), 2.5–3.3M RPS target reached. Core async io_uring completion is not mirrored in SF readiness reactor/network; Windows Select single-worker functional under MinGW/Wine; core/reactor_iocp.hpp experimental/unintegrated; kqueue/BSD compile-guarded; historical 2026-12-30 same-process C10K 8w epoll 734521 / io_uring 726902 RPS retained as historical.", "Core-релиз ftl::net::HighloadServer в core/network.hpp + core/reactor.hpp сохраняет zero-cost статический Reactor<Backend> (io_uring/epoll/kqueue/poll/select), SO_REUSEPORT/Reactor/таймеры/пулы на воркер, zero-copy OnData/OnFrame, pooled Send/SendFrame, backpressure и статистику без проверок SF; ftl::sf::net остаётся проверяемой совместимостью; сервер сайта использует core ftl::net::HighloadServer. BenchNetScale 2026-12-31 отдельные процессы сервер/клиент, loopback, 3×1500 мс, errors=0, checksum 0x7a4f9eebdb6f59ef, idle 0%: 2w/p8 epoll 2,957,301 против Asio 2,522,912 (1.17×), io_uring 3,231,995 (1.28×); 4w/8w/16w паритет (16w ~21.0M); цель 1.5× над Asio НЕ достигнута (максимум ~1.28×), цель 2.5–3.3M RPS достигнута. Async io_uring completion в core не зеркалится в SF readiness reactor/network; Windows Select однопоточный, работает под MinGW/Wine; core/reactor_iocp.hpp экспериментален/не интегрирован; kqueue/BSD compile-guarded; исторический same-process 2026-12-30 C10K 8w epoll 734521 / io_uring 726902 RPS сохранён как исторический."), href: "docs.html#net.core_highload", link: B("Core highload server page", "Страница core highload-сервера") },
];

const PAGE = document.body.dataset.page || "index";
let lang = "en";
let theme = "dark";
let docsActive = "base.types";
let docsQuery = "";
const docOpenGroups = new Set(["base"]);
let benchGroup = "containers";
let benchScenario = "heavy10";
const benchSelected = { containers: "alloc", parallel: "heavy10-static", crypto: "sha256", libs: "map-stl" };
const COPY_ICON = '<svg viewBox="0 0 24 24" width="13" height="13" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round" aria-hidden="true"><rect x="9" y="9" width="11" height="11" rx="1.5"/><path d="M5 15V5a1 1 0 0 1 1-1h10"/></svg>';
let learnLevel = "beginner";
let learnChapter = "";
let poolRunTimer = null;
let learnScrollRaf = 0;
let revealObserver = null;

function readStore(key) {
  try {
    return window.localStorage.getItem(key);
  } catch (error) {
    return null;
  }
}

function writeStore(key, value) {
  try {
    window.localStorage.setItem(key, value);
  } catch (error) {
    return;
  }
}

function t(key) {
  const table = I18N[lang] || I18N.en;
  if (Object.prototype.hasOwnProperty.call(table, key)) return table[key];
  if (Object.prototype.hasOwnProperty.call(I18N.en, key)) return I18N.en[key];
  return key;
}

function L(pair) {
  if (pair == null) return "";
  if (typeof pair === "string") return pair;
  return lang === "ru" ? pair.ru : pair.en;
}

function esc(value) {
  return String(value)
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;")
    .replace(/'/g, "&#39;");
}

const CODE_KEYWORDS = new Set(["alignas", "alignof", "auto", "bool", "break", "case", "catch", "char", "class", "concept", "const", "consteval", "constexpr", "constinit", "const_cast", "continue", "co_await", "co_return", "co_yield", "decltype", "default", "delete", "do", "double", "dynamic_cast", "else", "enum", "explicit", "extern", "false", "float", "for", "friend", "goto", "if", "inline", "int", "long", "mutable", "namespace", "new", "noexcept", "nullptr", "operator", "private", "protected", "public", "register", "reinterpret_cast", "requires", "return", "short", "signed", "sizeof", "static", "static_assert", "static_cast", "struct", "switch", "template", "this", "thread_local", "throw", "true", "try", "typedef", "typeid", "typename", "union", "unsigned", "using", "virtual", "void", "volatile", "while"]);
const CODE_TYPES = new Set(["Uint8", "Uint16", "Uint32", "Uint64", "Int8", "Int16", "Int32", "Int64", "u8", "u16", "u32", "u64", "i16", "i32", "i64", "usize", "Size", "Byte", "vector", "string", "deque", "list", "hashMap", "optional", "array", "span", "ringBuffer", "random", "ThreadPool", "Counter", "Flag", "Channel", "Atomic", "Mutex", "Thread", "Server", "PacketBuilder", "Connection", "WorkerContext", "FrameView", "ByteSpan", "MutableByteSpan", "ServerStats", "WorkerStats", "ReactorError", "NetError", "Endian", "Address", "CloseReason", "ServerConfig", "ServerSettings", "HighloadServer", "Reactor", "BufferPool", "SecureRandom", "Sha256Digest", "EchoHandler", "MyHandler", "MetricsHandler"]);
const SHELL_COMMANDS = new Set(["cmake", "ctest", "cpack", "make", "g++", "clang++", "gcc", "clang", "sh", "bash", "python3", "git", "mkdir", "echo", "cd"]);
const SHELL_KEYWORDS = new Set(["if", "then", "else", "fi", "for", "do", "done", "while", "set", "option", "project", "add_executable", "target_link_libraries", "true", "false", "include", "function", "endfunction"]);

function isAlpha(ch) {
  return (ch >= 65 && ch <= 90) || (ch >= 97 && ch <= 122) || ch === 95;
}

function isDigit(ch) {
  return ch >= 48 && ch <= 57;
}

function isIdent(ch) {
  return isAlpha(ch) || isDigit(ch);
}

function highlightCpp(code) {
  const out = [];
  const text = String(code == null ? "" : code);
  const n = text.length;
  const slash = 47;
  const star = 42;
  const quote = 34;
  const apos = 39;
  const backslash = 92;
  const hash = 35;
  const lt = 60;
  const gt = 62;
  const nl = 10;
  const opChars = "+-*/%=<>!&|^~?";
  const puncChars = "{}()[];,:.";
  const push = (cls, value) => {
    if (cls) out.push('<span class="' + cls + '">' + esc(value) + "</span>");
    else out.push(esc(value));
  };
  let i = 0;
  while (i < n) {
    const ch = text.charCodeAt(i);
    const next = i + 1 < n ? text.charCodeAt(i + 1) : 0;
    if (ch === nl) {
      out.push("\n");
      i++;
      continue;
    }
    if (ch === slash && next === slash) {
      let j = i + 2;
      while (j < n && text.charCodeAt(j) !== nl) j++;
      push("tok-com", text.slice(i, j));
      i = j;
      continue;
    }
    if (ch === slash && next === star) {
      let j = i + 2;
      while (j + 1 < n && !(text.charCodeAt(j) === star && text.charCodeAt(j + 1) === slash)) j++;
      j = j + 2 <= n ? j + 2 : n;
      push("tok-com", text.slice(i, j));
      i = j;
      continue;
    }
    if (ch === 32 || ch === 9 || ch === 13) {
      let j = i;
      while (j < n) {
        const cj = text.charCodeAt(j);
        if (cj !== 32 && cj !== 9 && cj !== 13) break;
        j++;
      }
      push(null, text.slice(i, j));
      i = j;
      continue;
    }
    if (ch === quote || ch === apos) {
      let j = i + 1;
      while (j < n) {
        const cj = text.charCodeAt(j);
        if (cj === backslash) {
          j += 2;
          continue;
        }
        if (cj === ch) {
          j++;
          break;
        }
        if (cj === nl) break;
        j++;
      }
      if (j > n) j = n;
      push("tok-str", text.slice(i, j));
      i = j;
      continue;
    }
    if (ch === hash && (i === 0 || text.charCodeAt(i - 1) === nl)) {
      let j = i + 1;
      while (j < n && isIdent(text.charCodeAt(j))) j++;
      const directive = text.slice(i, j);
      push("tok-pre", directive);
      i = j;
      if (directive === "#include") {
        let k = i;
        while (k < n && (text.charCodeAt(k) === 32 || text.charCodeAt(k) === 9)) k++;
        if (k < n && text.charCodeAt(k) === lt) {
          const start = k;
          while (k < n && text.charCodeAt(k) !== gt && text.charCodeAt(k) !== nl) k++;
          if (k < n && text.charCodeAt(k) === gt) k++;
          push(null, text.slice(i, start));
          push("tok-str", text.slice(start, k));
          i = k;
        }
      }
      continue;
    }
    if (isDigit(ch)) {
      let j = i;
      while (j < n && (isIdent(text.charCodeAt(j)) || text.charCodeAt(j) === apos)) j++;
      if (j < n && text.charCodeAt(j) === 46) {
        j++;
        while (j < n && isDigit(text.charCodeAt(j))) j++;
      }
      push("tok-num", text.slice(i, j));
      i = j;
      continue;
    }
    if (isAlpha(ch)) {
      let j = i + 1;
      while (j < n && isIdent(text.charCodeAt(j))) j++;
      const word = text.slice(i, j);
      let k = j;
      while (k < n && (text.charCodeAt(k) === 32 || text.charCodeAt(k) === 9)) k++;
      const after = k < n ? text.charCodeAt(k) : 0;
      let cls = "";
      if (CODE_KEYWORDS.has(word)) cls = "tok-kw";
      else if (word === "ftl" || word === "std") cls = "tok-ns";
      else if (CODE_TYPES.has(word)) cls = "tok-type";
      else if (after === 40) cls = "tok-fn";
      else if (word.charCodeAt(0) >= 65 && word.charCodeAt(0) <= 90) cls = "tok-type";
      push(cls, word);
      i = j;
      continue;
    }
    if (ch === 46 && next === 46 && i + 2 < n && text.charCodeAt(i + 2) === 46) {
      push("tok-op", "...");
      i += 3;
      continue;
    }
    const two = text.slice(i, i + 2);
    if (["::", "->", "==", "!=", "<=", ">=", "&&", "||", "<<", ">>", "++", "--", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^="].indexOf(two) !== -1) {
      push("tok-op", two);
      i += 2;
      continue;
    }
    if (opChars.indexOf(text[i]) !== -1) {
      push("tok-op", text[i]);
      i++;
      continue;
    }
    if (puncChars.indexOf(text[i]) !== -1) {
      push("tok-punc", text[i]);
      i++;
      continue;
    }
    push(null, text[i]);
    i++;
  }
  return out.join("");
}

function highlightShell(code) {
  const out = [];
  const text = String(code == null ? "" : code);
  const n = text.length;
  const hash = 35;
  const quote = 34;
  const apos = 39;
  const backslash = 92;
  const dollar = 36;
  const nl = 10;
  const push = (cls, value) => {
    if (cls) out.push('<span class="' + cls + '">' + esc(value) + "</span>");
    else out.push(esc(value));
  };
  const atCommand = (pos) => {
    let k = pos - 1;
    while (k >= 0) {
      const ck = text.charCodeAt(k);
      if (ck === nl) return true;
      if (ck !== 32 && ck !== 9 && ck !== 13) return false;
      k--;
    }
    return true;
  };
  let i = 0;
  while (i < n) {
    const ch = text.charCodeAt(i);
    const next = i + 1 < n ? text.charCodeAt(i + 1) : 0;
    if (ch === nl) {
      out.push("\n");
      i++;
      continue;
    }
    if (ch === 32 || ch === 9 || ch === 13) {
      let j = i;
      while (j < n) {
        const cj = text.charCodeAt(j);
        if (cj !== 32 && cj !== 9 && cj !== 13) break;
        j++;
      }
      push(null, text.slice(i, j));
      i = j;
      continue;
    }
    if (ch === hash) {
      let j = i;
      while (j < n && text.charCodeAt(j) !== nl) j++;
      push("tok-com", text.slice(i, j));
      i = j;
      continue;
    }
    if (ch === quote || ch === apos) {
      let j = i + 1;
      while (j < n) {
        const cj = text.charCodeAt(j);
        if (cj === backslash) {
          j += 2;
          continue;
        }
        if (cj === ch) {
          j++;
          break;
        }
        if (cj === nl) break;
        j++;
      }
      if (j > n) j = n;
      push("tok-str", text.slice(i, j));
      i = j;
      continue;
    }
    if (ch === dollar) {
      let j = i + 1;
      if (j < n && text.charCodeAt(j) === 123) {
        while (j < n && text.charCodeAt(j) !== 125 && text.charCodeAt(j) !== nl) j++;
        if (j < n && text.charCodeAt(j) === 125) j++;
      } else {
        while (j < n && isIdent(text.charCodeAt(j))) j++;
      }
      push("tok-num", text.slice(i, j));
      i = j;
      continue;
    }
    if (ch === 46 && next === 47 && atCommand(i)) {
      let j = i;
      while (j < n) {
        const cj = text.charCodeAt(j);
        if (cj === 32 || cj === 9 || cj === 10 || cj === 13) break;
        j++;
      }
      push("tok-fn", text.slice(i, j));
      i = j;
      continue;
    }
    if (ch === 45 && (isAlpha(next) || isDigit(next) || next === 45)) {
      let j = i + 1;
      while (j < n && (isIdent(text.charCodeAt(j)) || text.charCodeAt(j) === 45 || text.charCodeAt(j) === 46)) j++;
      push("tok-pre", text.slice(i, j));
      i = j;
      continue;
    }
    if (isDigit(ch)) {
      let j = i;
      while (j < n && (isDigit(text.charCodeAt(j)) || text.charCodeAt(j) === 46)) j++;
      push("tok-num", text.slice(i, j));
      i = j;
      continue;
    }
    if (isAlpha(ch)) {
      let j = i + 1;
      while (j < n && (isIdent(text.charCodeAt(j)) || text.charCodeAt(j) === 43 || (text.charCodeAt(j) === 43 && next === 43))) j++;
      const word = text.slice(i, j);
      let cls = "";
      if (atCommand(i) && SHELL_COMMANDS.has(word)) cls = "tok-fn";
      else if (SHELL_KEYWORDS.has(word)) cls = "tok-kw";
      else if (word.indexOf("=") !== -1) cls = "tok-attr";
      push(cls, word);
      i = j;
      continue;
    }
    if ("|&;<>=".indexOf(text[i]) !== -1) {
      push("tok-op", text[i]);
      i++;
      continue;
    }
    push(null, text[i]);
    i++;
  }
  return out.join("");
}

function normalizeLang(value) {
  const raw = String(value || "").trim().toLowerCase();
  if (!raw) return "";
  if (raw === "sh" || raw === "bash" || raw === "shell" || raw === "cmake" || raw.endsWith(".sh") || raw.endsWith(".cmake")) return "sh";
  if (raw === "cpp" || raw === "c++" || raw === "cxx" || raw === "hpp" || raw.endsWith(".cpp") || raw.endsWith(".hpp")) return "cpp";
  return "";
}

function detectLang(code, hint) {
  const hintLang = normalizeLang(hint);
  if (hintLang) return hintLang;
  const text = String(code || "").trim();
  if (text.indexOf("#include") === 0 || text.indexOf("#pragma") === 0 || text.indexOf("ftl::") !== -1 || text.indexOf("int main(") !== -1) return "cpp";
  if (/^(cmake|ctest|g\+\+|clang\+\+|gcc|clang|make|sh |bash |python3 |\.\/)/m.test(text)) return "sh";
  return "cpp";
}

function highlightCode(code, lang) {
  return lang === "sh" ? highlightShell(code) : highlightCpp(code);
}

function codeCardHtml(code, file, lang) {
  const raw = String(code == null ? "" : code);
  const resolved = normalizeLang(lang) || detectLang(raw, file);
  const label = file || (resolved === "sh" ? "shell" : "example.cpp");
  return '<div class="code-card" data-lang="' + resolved + '">' +
    '<div class="code-head"><span class="code-file">' + esc(label) + '</span>' +
    '<button class="copy-btn" type="button" data-copy>' + COPY_ICON + "<span>" + esc(t("ui.copy")) + "</span></button></div>" +
    '<pre><code data-lang="' + resolved + '" data-hl="1">' + highlightCode(raw, resolved) + "</code></pre></div>";
}

function applyHighlight(root) {
  const scope = root || document;
  scope.querySelectorAll("pre code").forEach((code) => {
    if (code.getAttribute("data-hl") === "1") return;
    const raw = code.textContent || "";
    const card = code.closest(".code-card");
    const fileEl = card ? card.querySelector(".code-file") : null;
    const hint = code.getAttribute("data-lang") || (card && card.getAttribute("data-lang")) || (fileEl ? fileEl.textContent : "");
    const lang = normalizeLang(hint) || detectLang(raw, hint);
    code.innerHTML = highlightCode(raw, lang);
    code.setAttribute("data-hl", "1");
    code.setAttribute("data-lang", lang);
    if (card) card.setAttribute("data-lang", lang);
  });
}

function prefersReducedMotion() {
  return !!(window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches);
}

function initReveal() {
  if (prefersReducedMotion() || typeof IntersectionObserver === "undefined") return;
  document.documentElement.classList.add("js-reveal");
  revealObserver = new IntersectionObserver((entries) => {
    entries.forEach((entry) => {
      if (!entry.isIntersecting) return;
      entry.target.classList.add("in");
      if (revealObserver) revealObserver.unobserve(entry.target);
    });
  }, { rootMargin: "0px 0px -6% 0px", threshold: 0.04 });
}

function observeReveal(root) {
  if (!revealObserver) return;
  const scope = root || document;
  scope.querySelectorAll(".reveal:not(.in)").forEach((node, index) => {
    if (node.getAttribute("data-reveal-bound") === "1") return;
    node.setAttribute("data-reveal-bound", "1");
    if (!node.style.getPropertyValue("--reveal-delay") && index < 8) {
      node.style.setProperty("--reveal-delay", String(Math.min(index, 6) * 45) + "ms");
    }
    revealObserver.observe(node);
  });
}

function markReveal(root) {
  const scope = root || document;
  scope.querySelectorAll(".section, .feature, .explore-item, .learn-chapter, .learn-level-head, .learn-level-nav, .road-item, .info-item, .step, .bench-block, .panel, .cta-box, .doc-step, .doc-page-head").forEach((node) => {
    if (!node.classList.contains("reveal")) node.classList.add("reveal");
  });
  observeReveal(scope);
}

function fmtNum(value) {
  return Number(value).toFixed(2).replace(/\.?0+$/, "");
}

function renderCell(cell) {
  if (cell == null) return "<td></td>";
  if (typeof cell === "string") return "<td>" + esc(cell) + "</td>";
  if (cell.tag) return '<td><span class="status-tag ' + cell.tag + '">' + esc(L(cell.text)) + "</span></td>";
  if (cell.v !== undefined) return "<td" + (cell.cls ? ' class="' + cell.cls + '"' : "") + ">" + esc(cell.v) + "</td>";
  return "<td>" + esc(L(cell)) + "</td>";
}

function renderHeadCell(head) {
  if (typeof head === "string") return "<th>" + esc(head) + "</th>";
  return "<th" + (head.num ? ' class="num"' : "") + ">" + esc(L(head)) + "</th>";
}

function tableHtml(headers, rows) {
  return '<div class="table-wrap"><table class="data-table"><thead><tr>' +
    headers.map(renderHeadCell).join("") +
    "</tr></thead><tbody>" +
    rows.map((row) => "<tr>" + row.map(renderCell).join("") + "</tr>").join("") +
    "</tbody></table></div>";
}

function applyTheme() {
  document.documentElement.setAttribute("data-theme", theme);
  const meta = document.querySelector('meta[name="theme-color"]');
  if (meta) meta.setAttribute("content", theme === "light" ? "#f4f5f3" : "#101214");
}

function renderIndex() {
  if (PAGE !== "index") return;
  const features = document.getElementById("index-features");
  if (features) {
    features.innerHTML = INDEX_FEATURES.map((item) =>
      '<article class="feature"><span class="feature-metric">' + esc(item.metric) + "</span>" +
      "<h3>" + esc(L(item.title)) + "</h3><p>" + esc(L(item.desc)) + "</p>" +
      '<a href="' + item.href + '">' + esc(L(item.link)) + ' <span aria-hidden="true">→</span></a></article>'
    ).join("");
  }
  const status = document.getElementById("index-status");
  if (status) {
    status.innerHTML = tableHtml(
      [B("Area", "Область"), B("State", "Состояние"), B("Notes", "Примечания")],
      INDEX_DATA.status
    );
  }
  const arch = document.getElementById("index-arch");
  if (arch) {
    const targets = {
      base: "base.heap", support: "base.ftl_support", ftl: "base.ftl", core_release: "base.core_release", core_containers: "base.core_containers", random: "base.random", convert: "base.convert", time: "base.time", sf: "sf.scheduler", containers: "cont.vector", parallel: "par.for",
      network: "nw.codec", reactor: "net.reactor", highload: "net.highload", core_highload: "net.core_highload", crypto: "crypto.overview", crypto_core: "crypto.core", crypto_audit: "crypto.vectors", layers: "sf.layers", projects: "base.projects", os: "os.error", nt: "os.nt", math: "math.core", protocol: "protocol.overview"
    };
    const head = [B("Area", "Область"), B("Namespace", "Пространство имён"), B("Key headers", "Ключевые заголовки"), B("Responsibility", "Ответственность"), B("Manual", "Руководство")];
    arch.innerHTML = '<div class="table-wrap"><table class="data-table"><thead><tr>' +
      head.map(renderHeadCell).join("") + "</tr></thead><tbody>" +
      INDEX_DATA.arch.map((row) =>
        "<tr><td><strong>" + esc(L(row[0])) + "</strong></td><td><code>" + esc(row[1]) + "</code></td><td><code>" + esc(row[2]) + "</code></td><td>" + esc(L(row[3])) + '</td><td><a href="docs.html#' + targets[row[4]] + '">' + esc(lang === "ru" ? "Открыть" : "Open") + "</a></td></tr>"
      ).join("") + "</tbody></table></div>";
  }
  const numbers = document.getElementById("index-numbers");
  if (numbers) {
    numbers.innerHTML = tableHtml(
      [B("Benchmark", "Бенчмарк"), HN("Current run", "Текущий прогон"), B("Context and previous range", "Контекст и прежний диапазон")],
      INDEX_DATA.numbers
    );
  }
  const explore = document.getElementById("index-explore");
  if (explore) {
    explore.innerHTML = INDEX_DATA.explore.map((item) =>
      '<a class="explore-item" href="' + item.href + '"><span class="explore-tag">' + esc(L(item.tag)) + '</span><span><span class="explore-name">' + esc(L(item.name)) + '</span><span class="explore-desc">' + esc(L(item.desc)) + '</span></span><span class="explore-arrow" aria-hidden="true">→</span></a>'
    ).join("");
  }
  const limits = document.getElementById("index-limits");
  if (limits) {
    limits.innerHTML = '<ul class="check-list">' + INDEX_DATA.limits.map((item) => "<li>" + esc(L(item)) + "</li>").join("") + "</ul>";
  }
}

function docHay(entry) {
  return [
    entry.id, L(entry.title), entry.sig, entry.tag, L(entry.what), entry.code,
    L(entry.caveats), L(entry.notes),
    L(DOC_ADVANTAGES[entry.id] || B("", "")),
    L(DOC_VARIANTS[entry.id] || B("", "")),
    L(GROUP_WHY[entry.group]), L(GROUP_FUTURE[entry.group])
  ].join(" ").toLowerCase();
}

function docsTargetFromLocation() {
  const params = new URLSearchParams(window.location.search);
  let hash = "";
  try {
    hash = decodeURIComponent(window.location.hash.replace(/^#/, ""));
  } catch (error) {
    hash = "";
  }
  if (hash.indexOf("entry=") === 0) hash = hash.slice(6);
  if (hash && DOCS.some((entry) => entry.id === hash)) return hash;
  const queryEntry = params.get("entry");
  if (queryEntry && DOCS.some((entry) => entry.id === queryEntry)) return queryEntry;
  const group = params.get("group");
  if (group) {
    const first = DOCS.find((entry) => entry.group === group);
    if (first) return first.id;
  }
  return "base.types";
}

function renderDocPage(entry) {
  const content = document.getElementById("docs-content");
  if (!content || !entry) return;
  const group = DOC_GROUPS.find((g) => g.id === entry.group) || DOC_GROUPS[0];
  const index = DOCS.indexOf(entry);
  const prev = index > 0 ? DOCS[index - 1] : null;
  const next = index < DOCS.length - 1 ? DOCS[index + 1] : null;
  const tag = t("docs.tag." + entry.tag);
  const why = L(DOC_ADVANTAGES[entry.id] || GROUP_WHY[entry.group]);
  const variants = L(DOC_VARIANTS[entry.id] || entry.sig).split(" | ");
  const siblings = DOCS.filter((item) => item.group === entry.group);
  const future = L(GROUP_FUTURE[entry.group]);
  const pager = '<div class="doc-pager">' +
    '<button type="button" class="pager-btn" data-pager="prev"' + (prev ? "" : " disabled") + '><span>' + esc(t("docs.pager.prev")) + "</span><strong>" + esc(prev ? L(prev.title) : "—") + "</strong></button>" +
    '<button type="button" class="pager-btn next" data-pager="next"' + (next ? "" : " disabled") + '><span>' + esc(t("docs.pager.next")) + "</span><strong>" + esc(next ? L(next.title) : "—") + "</strong></button>" +
    "</div>";
  const related = [
    ['learn.html', t("nav.learn")],
    ['benchmarks.html', t("nav.benchmarks")],
    ['lab.html', t("nav.lab")],
    ['roadmap.html', t("nav.roadmap")],
    ['community.html', t("nav.community")]
  ].map((pair) => '<a href="' + pair[0] + '">' + esc(pair[1]) + "</a>").join("");
  content.innerHTML =
    '<header class="doc-page-head">' +
      '<p class="doc-crumb">' + esc(t("docs.chapterLabel").replace("{num}", group.num).replace("{title}", L(group.title))) + "</p>" +
      '<h1 class="doc-page-title">' + esc(L(entry.title)) + "</h1>" +
      '<div class="doc-page-tags"><span class="entry-tag' + (entry.group === "crypto" ? " exp" : "") + '">' + esc(tag) + '</span><span class="micro">' + esc(entry.id) + "</span></div>" +
      pager +
    "</header>" +
    '<section class="doc-step"><div class="doc-step-head"><span class="doc-step-num">01</span><h2>' + esc(t("docs.step.what")) + "</h2></div>" +
      '<p class="doc-text">' + esc(L(entry.what)) + "</p>" +
      '<p class="doc-why">' + esc(why) + "</p></section>" +
    '<section class="doc-step"><div class="doc-step-head"><span class="doc-step-num">02</span><h2>' + esc(t("docs.step.usage")) + "</h2></div>" +
      codeCardHtml(entry.code, entry.id + ".cpp", "cpp") + "</section>" +
    '<section class="doc-step"><div class="doc-step-head"><span class="doc-step-num">03</span><h2>' + esc(t("docs.step.variants")) + "</h2></div>" +
      '<ul class="doc-variants">' + variants.map((line) => "<li>" + esc(line) + "</li>").join("") + "</ul></section>" +
    '<section class="doc-step"><div class="doc-step-head"><span class="doc-step-num">04</span><h2>' + esc(t("docs.step.ref")) + "</h2></div>" +
      '<div class="doc-ref">' +
        '<div class="doc-ref-row"><span class="doc-ref-label">' + esc(t("docs.ref.sig")) + '</span><div class="doc-ref-body"><code class="doc-signature">' + esc(entry.sig) + "</code></div></div>" +
        '<div class="doc-ref-row"><span class="doc-ref-label">' + esc(t("docs.ref.caveats")) + '</span><div class="doc-ref-body">' + esc(L(entry.caveats)) + "</div></div>" +
        '<div class="doc-ref-row"><span class="doc-ref-label">' + esc(t("docs.ref.perf")) + '</span><div class="doc-ref-body">' + esc(L(entry.notes)) + "</div></div>" +
      "</div></section>" +
    '<section class="doc-step"><div class="doc-step-head"><span class="doc-step-num">05</span><h2>' + esc(t("docs.step.next")) + "</h2></div>" +
      '<p class="doc-text">' + esc(future) + "</p>" +
      '<p class="related-title">' + esc(t("docs.related.links")) + '</p><div class="related-links">' + related + "</div>" +
      '<p class="related-title">' + esc(t("docs.related.chapter")) + '</p><div class="chip-row">' +
      siblings.map((item) => '<button type="button" class="page-chip' + (item.id === entry.id ? " active" : "") + '" data-doc-id="' + item.id + '">' + esc(L(item.title)) + "</button>").join("") +
      "</div></section>";
}

function renderDocs() {
  if (PAGE !== "docs") return;
  const groupsEl = document.getElementById("docs-groups");
  const content = document.getElementById("docs-content");
  const statusEl = document.getElementById("docs-search-status");
  const noteEl = document.getElementById("docs-crypto-note");
  if (!groupsEl || !content) return;
  const q = docsQuery.trim().toLowerCase();
  const matches = q ? DOCS.filter((entry) => docHay(entry).includes(q)) : DOCS;
  const matchIds = new Set(matches.map((entry) => entry.id));
  if (q && matches.length > 0 && !matchIds.has(docsActive)) docsActive = matches[0].id;
  const activeEntry = DOCS.find((entry) => entry.id === docsActive) || DOCS[0];
  const activeGroupId = activeEntry ? activeEntry.group : DOC_GROUPS[0].id;
  if (statusEl) {
    statusEl.textContent = q
      ? (matches.length > 0 ? t("docs.searchStatus").replace("{n}", String(matches.length)).replace("{total}", String(DOCS.length)) : t("docs.searchNone"))
      : t("docs.searchStatus").replace("{n}", String(DOCS.length)).replace("{total}", String(DOCS.length));
  }
  if (noteEl) noteEl.innerHTML = "<strong>" + esc(t("docs.crypto.title")) + "</strong>" + esc(t("docs.crypto.body"));
  groupsEl.innerHTML = DOC_GROUPS.map((group) => {
    const items = DOCS.filter((entry) => entry.group === group.id);
    const visible = q ? items.filter((entry) => matchIds.has(entry.id)) : items;
    if (q && visible.length === 0) return "";
    const open = q ? true : docOpenGroups.has(group.id);
    const count = q ? String(visible.length) + "/" + String(items.length) : String(items.length);
    return '<div class="tree-group' + (open ? " open" : "") + '" data-group="' + group.id + '">' +
      '<button type="button" class="tree-group-btn' + (group.id === activeGroupId ? " active" : "") + '" data-group-toggle="' + group.id + '" aria-expanded="' + (open ? "true" : "false") + '">' +
      '<span class="tree-num">' + group.num + '</span><span class="tree-title">' + esc(L(group.title)) + '</span><span class="tree-count">' + count + "</span>" +
      '<svg class="tree-caret" viewBox="0 0 24 24" width="13" height="13" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M9 6l6 6-6 6"/></svg></button>' +
      '<div class="tree-items">' + items.map((entry) => {
        const hidden = q && !matchIds.has(entry.id);
        return '<button type="button" class="tree-item' + (entry.id === docsActive ? " active" : "") + (hidden ? " hidden" : "") + '" data-doc-id="' + entry.id + '"' + (entry.id === docsActive ? ' aria-current="page"' : "") + ">" + esc(L(entry.title)) + "</button>";
      }).join("") + "</div></div>";
  }).join("");
  if (q && matches.length === 0) {
    content.innerHTML = '<div class="docs-empty">' + esc(t("docs.empty")) + "</div>";
    return;
  }
  renderDocPage(activeEntry);
}

function scrollDocsToTop() {
  const content = document.getElementById("docs-content");
  if (!content) return;
  const top = content.getBoundingClientRect().top + window.scrollY - 68;
  if (window.scrollY > top + 4) {
    const reduce = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
    window.scrollTo({ top: Math.max(0, top), behavior: reduce ? "auto" : "smooth" });
  }
}

function setDocsActive(id, updateHash) {
  const entry = DOCS.find((item) => item.id === id);
  if (!entry) return;
  docsActive = id;
  docOpenGroups.add(entry.group);
  if (updateHash !== false) {
    try {
      window.history.replaceState(null, "", window.location.pathname + "#" + id);
    } catch (error) {
      return;
    }
  }
  renderDocs();
  scrollDocsToTop();
}

function initDocs() {
  if (PAGE !== "docs") return;
  docsActive = docsTargetFromLocation();
  const initial = DOCS.find((entry) => entry.id === docsActive);
  if (initial) docOpenGroups.add(initial.group);
  const search = document.getElementById("docs-search");
  const layout = document.querySelector(".docs-layout");
  if (search) {
    search.addEventListener("input", () => {
      docsQuery = search.value;
      const q = docsQuery.trim().toLowerCase();
      if (q) {
        const first = DOCS.find((entry) => docHay(entry).includes(q));
        const current = DOCS.find((entry) => entry.id === docsActive);
        if (first && (!current || !docHay(current).includes(q))) docsActive = first.id;
      }
      renderDocs();
    });
  }
  if (layout) {
    layout.addEventListener("click", (event) => {
      const toggle = event.target.closest("[data-group-toggle]");
      if (toggle) {
        const groupId = toggle.getAttribute("data-group-toggle");
        const groupEl = toggle.closest(".tree-group");
        if (!groupEl) return;
        if (docsQuery.trim()) {
          const open = !groupEl.classList.contains("open");
          groupEl.classList.toggle("open", open);
          toggle.setAttribute("aria-expanded", open ? "true" : "false");
          return;
        }
        if (docOpenGroups.has(groupId)) docOpenGroups.delete(groupId);
        else docOpenGroups.add(groupId);
        groupEl.classList.toggle("open", docOpenGroups.has(groupId));
        toggle.setAttribute("aria-expanded", docOpenGroups.has(groupId) ? "true" : "false");
        return;
      }
      const docBtn = event.target.closest("[data-doc-id]");
      if (docBtn) {
        const id = docBtn.getAttribute("data-doc-id");
        const entry = DOCS.find((item) => item.id === id);
        if (entry && docsQuery.trim() && !docHay(entry).includes(docsQuery.trim().toLowerCase())) {
          docsQuery = "";
          if (search) search.value = "";
        }
        setDocsActive(id, true);
        return;
      }
      const pager = event.target.closest("[data-pager]");
      if (pager) {
        const index = DOCS.findIndex((entry) => entry.id === docsActive);
        const targetIndex = pager.getAttribute("data-pager") === "prev" ? index - 1 : index + 1;
        if (targetIndex >= 0 && targetIndex < DOCS.length) setDocsActive(DOCS[targetIndex].id, true);
      }
    });
  }
  window.addEventListener("hashchange", () => {
    const id = docsTargetFromLocation();
    if (id !== docsActive) setDocsActive(id, false);
  });
}

function benchChartData() {
  if (benchGroup === "parallel") {
    const group = BENCH.charts.parallel;
    const scenario = group.scenarios.find((item) => item.id === benchScenario) || group.scenarios[0];
    return {
      groupType: "parallel",
      scenario: scenario,
      title: L(scenario.title),
      unit: "×",
      max: scenario.max,
      grid: scenario.grid,
      prevRange: scenario.prevRange,
      ref: null,
      rows: scenario.rows.map((row) => ({
        id: row.id, label: row.mode, sub: B("vs single-thread loop", "против одного потока"),
        cur: row.cur, curText: row.curText, prev: null, prevText: "", refValue: null
      })),
      foot: L(scenario.prevNote)
    };
  }
  const group = BENCH.charts[benchGroup];
  return {
    groupType: benchGroup,
    title: L(group.title),
    unit: group.unit,
    max: group.max,
    grid: group.grid,
    prevRange: null,
    ref: group.ref !== undefined ? group.ref : null,
    rows: group.rows.map((row) => ({
      id: row.id, label: row.label, sub: row.sub, cur: row.cur, curText: row.curText,
      prev: row.prev || null, prevText: row.prevText || ""
    })),
    foot: benchGroup === "containers"
      ? L(B("Current-run bars; brackets mark earlier ranges where recorded. SSO rows relative to std::string are shown in the panel below.", "Полосы текущего прогона; скобки отмечают прежние диапазоны, где они записаны. Строки SSO относительно std::string — в панели ниже."))
      : benchGroup === "libs"
      ? L(B("1.00× = parity vs alternative; >1× favors FTL, <1× means FTL is slower (e.g. command_parse vs Boost, entity_sim vs Boost).", "1.00× = паритет с альтернативой; >1× в пользу FTL, <1× — FTL медленнее (например, command_parse против Boost, entity_sim против Boost)."))
      : L(B("Bars show current-run throughput; brackets show earlier ranges. ChaCha20-Poly1305 and AES-256-GCM bars use midpoints of their measured ranges.", "Полосы показывают пропускную способность текущего прогона; скобки — прежние диапазоны. Полосы ChaCha20-Poly1305 и AES-256-GCM используют середины измеренных диапазонов."))
  };
}

function axisText(grid, unit) {
  return grid.map((value) => esc(fmtNum(value)) + (unit === "×" || unit === "µs" || unit === "ms" ? " " + unit : " " + unit)).join(" · ");
}

function renderChartRowsHtml(cfg, interactive) {
  const max = cfg.max;
  const selectedId = interactive ? benchSelected[benchGroup] : null;
  return cfg.rows.map((row) => {
    const active = interactive && row.id === selectedId;
    const pct = Math.max(1.5, Math.min(100, (row.cur / max) * 100));
    let overlay = "";
    const prev = row.prev || cfg.prevRange;
    if (prev) {
      const lo = Math.max(0, (prev[0] / max) * 100);
      const hi = Math.min(100, (prev[1] / max) * 100);
      overlay += '<span class="chart-prev" style="left:' + lo + "%;width:" + Math.max(hi - lo, 0.7) + '%"></span>';
    }
    if (cfg.ref != null) {
      overlay += '<span class="chart-ref" style="left:' + Math.min(100, (cfg.ref / max) * 100) + '%"></span>';
    }
    const prevText = row.prevText || (cfg.groupType === "parallel" ? cfg.scenario.prevText : "");
    const tag = interactive ? "button" : "div";
    const attrs = interactive ? ' type="button" data-chart-row="' + row.id + '" aria-pressed="' + (active ? "true" : "false") + '"' : "";
    return "<" + tag + ' class="chart-row' + (active ? " active" : "") + (interactive ? "" : " static") + '"' + attrs + ">" +
      '<span class="chart-label"><span class="chart-name">' + esc(L(row.label)) + '</span><span class="chart-sub">' + esc(L(row.sub)) + "</span></span>" +
      '<span class="chart-track"><span class="chart-fill" style="width:' + pct + '%"></span>' + overlay + "</span>" +
      '<span class="chart-value">' + esc(row.curText) + (prevText ? "<small>prev " + esc(prevText) + "</small>" : "") + "</span>" +
      "</" + tag + ">";
  }).join("");
}

function renderBenchDetail() {
  const el = document.getElementById("bench-detail");
  if (!el) return;
  let item = null;
  if (benchGroup === "parallel") {
    const group = BENCH.charts.parallel;
    const scenario = group.scenarios.find((entry) => entry.id === benchScenario) || group.scenarios[0];
    const row = scenario.rows.find((entry) => entry.id === benchSelected.parallel) || scenario.rows[0];
    item = {
      kicker: L(scenario.label) + " · Tests/ParallelBench.cpp",
      title: L(row.mode),
      big: row.curText,
      sub: scenario.prevText ? (lang === "ru" ? "Ранее в целом: " : "Earlier overall: ") + scenario.prevText : L(B("No earlier value recorded", "Прежнее значение не записано")),
      range: scenario.prevText || "—",
      metric: L(B("Speedup vs single-thread loop, 4 workers", "Ускорение против одного потока, 4 воркера")),
      src: "Tests/ParallelBench.cpp",
      desc: L(row.desc),
      note: L(B("Current run; single host, noisy. See table for startup overhead and small-array notes.", "Текущий прогон; один хост, шумно. Старт/стоп и о малых массивах — в таблице."))
    };
  } else {
    const group = BENCH.charts[benchGroup];
    const row = group.rows.find((entry) => entry.id === benchSelected[benchGroup]) || group.rows[0];
    item = {
      kicker: (lang === "ru" ? "Текущий прогон" : "Current run") + " · " + row.src,
      title: L(row.label),
      big: row.curText,
      sub: L(row.sub),
      range: row.prevText || "—",
      metric: L(row.metric),
      src: row.src,
      desc: L(row.desc),
      note: L(B("Current-run value shown as measured; bracket in the chart marks the earlier range where one exists.", "Значение текущего прогона показано как измерено; скобка на графике отмечает прежний диапазон, где он есть."))
    };
  }
  el.innerHTML =
    '<span class="detail-kicker">' + esc(item.kicker) + "</span>" +
    '<h3 class="detail-title">' + esc(item.title) + "</h3>" +
    '<div class="detail-big">' + esc(item.big) + "</div>" +
    '<div class="detail-sub">' + esc(item.sub) + "</div>" +
    '<div class="detail-rows">' +
      '<div class="detail-row"><span>' + esc(lang === "ru" ? "Прежний диапазон" : "Previous / range") + "</span><span>" + esc(item.range) + "</span></div>" +
      '<div class="detail-row"><span>' + esc(lang === "ru" ? "Метрика" : "Metric") + "</span><span>" + esc(item.metric) + "</span></div>" +
      '<div class="detail-row"><span>' + esc(lang === "ru" ? "Источник" : "Source") + "</span><span>" + esc(item.src) + "</span></div>" +
    "</div>" +
    '<p class="detail-desc">' + esc(item.desc) + "</p>" +
    '<div class="detail-src">' + esc(item.note) + "</div>";
}

function renderBenchCharts() {
  if (PAGE !== "benchmarks") return;
  const tabs = document.getElementById("bench-tabs");
  if (tabs) {
    tabs.querySelectorAll("[data-bench]").forEach((btn) => {
      const active = btn.getAttribute("data-bench") === benchGroup;
      btn.classList.toggle("active", active);
      btn.setAttribute("aria-selected", active ? "true" : "false");
    });
  }
  const controls = document.getElementById("bench-controls-slot");
  if (controls) {
    controls.innerHTML = benchGroup === "parallel"
      ? '<div class="chart-scenario">' + BENCH.charts.parallel.scenarios.map((sc) =>
          '<button type="button" class="btn btn-sm' + (sc.id === benchScenario ? " active" : "") + '" data-scenario="' + sc.id + '">' + esc(L(sc.label)) + "</button>"
        ).join("") + "</div>"
      : "";
  }
  const cfg = benchChartData();
  if (benchGroup === "parallel") {
    const scenario = cfg.scenario;
    if (!scenario.rows.some((row) => row.id === benchSelected.parallel)) benchSelected.parallel = scenario.rows[0].id;
    cfg.rows.forEach((row) => { row.prev = scenario.prevRange || null; });
  }
  const titleEl = document.getElementById("bench-chart-title");
  if (titleEl) titleEl.textContent = cfg.title;
  const legendEl = document.getElementById("bench-legend");
  if (legendEl) {
    let legend = '<span class="legend-item"><span class="legend-swatch cur"></span>' + esc(lang === "ru" ? "Текущий прогон" : "Current run") + "</span>";
    if (benchGroup !== "parallel" || cfg.prevRange) legend += '<span class="legend-item"><span class="legend-swatch prev"></span>' + esc(lang === "ru" ? "Прежний диапазон" : "Earlier range") + "</span>";
    if (cfg.ref != null) {
      const refLabel = benchGroup === "libs"
        ? (lang === "ru" ? "1.00× = паритет с альтернативой" : "1.00× = parity vs alternative")
        : (lang === "ru" ? "1.00× = std::string" : "1.00× = std::string");
      legend += '<span class="legend-item">' + esc(refLabel) + "</span>";
    }
    legendEl.innerHTML = legend;
  }
  const chartEl = document.getElementById("bench-chart");
  if (chartEl) chartEl.innerHTML = renderChartRowsHtml(cfg, true);
  const axisEl = document.getElementById("bench-axis");
  if (axisEl) axisEl.innerHTML = cfg.grid.map((value) => "<span>" + esc(fmtNum(value)) + (cfg.unit === "×" ? "×" : " " + cfg.unit) + "</span>").join("");
  const footEl = document.getElementById("bench-chart-foot");
  if (footEl) {
    const extra = benchGroup === "parallel"
      ? L(B("Note: earlier overall range across modes; per-mode split was not recorded then. Current-run pool start + stop and small-array overhead are shown below.", "Примечание: прежний общий диапазон по режимам; разбивка по режимам тогда не записывалась. Старт + стоп пула и накладные расходы на малых массивах — ниже."))
      : cfg.foot;
    footEl.textContent = (benchGroup === "parallel" && cfg.prevRange ? cfg.foot + " " : "") + (benchGroup === "parallel" ? extra : cfg.foot);
  }
  const extra = benchGroup === "parallel" ? BENCH.charts.parallel.extra : BENCH.charts[benchGroup].extra;
  const extraTitle = document.getElementById("bench-extra-title");
  if (extraTitle) extraTitle.textContent = L(extra.title);
  const extraLegend = document.getElementById("bench-extra-legend");
  if (extraLegend) extraLegend.innerHTML = '<span class="legend-item"><span class="legend-swatch cur"></span>' + esc(lang === "ru" ? "Текущий прогон" : "Current run") + '</span><span class="legend-item"><span class="legend-swatch prev"></span>' + esc(lang === "ru" ? "Прежний диапазон" : "Earlier range") + "</span>";
  const extraEl = document.getElementById("bench-extra");
  if (extraEl) {
    const extraCfg = { max: extra.max, grid: extra.grid, ref: extra.ref !== undefined ? extra.ref : null, rows: extra.rows, groupType: benchGroup, prevRange: null, scenario: {} };
    extraEl.innerHTML = renderChartRowsHtml(extraCfg, false);
  }
  const extraFoot = document.getElementById("bench-extra-foot");
  if (extraFoot) extraFoot.textContent = L(extra.foot);
  renderBenchDetail();
}

function renderBench() {
  if (PAGE !== "benchmarks") return;
  const tablesEl = document.getElementById("bench-tables");
  if (tablesEl) {
    tablesEl.innerHTML = BENCH.tables.map((table) =>
      '<div class="bench-block"><p class="block-title">' + esc(L(table.title)) + "</p>" + tableHtml(table.headers, table.rows) + "</div>"
    ).join("");
  }
  const caveatsEl = document.getElementById("bench-caveats");
  if (caveatsEl) {
    caveatsEl.innerHTML = BENCH.caveats.map((row) => row.length === 1
      ? '<tr><td colspan="2">' + esc(L(row[0])) + "</td></tr>"
      : "<tr><td><strong>" + esc(L(row[0])) + "</strong></td><td>" + esc(L(row[1])) + "</td></tr>"
    ).join("");
  }
  const protocolEl = document.getElementById("bench-protocol");
  if (protocolEl && BENCH.protocol) {
    protocolEl.innerHTML = tableHtml(
      [B("Area", "Область"), B("Verified behavior", "Что проверено"), B("Honest limits", "Честные ограничения")],
      BENCH.protocol.rows
    );
  }
  renderBenchCharts();
}

function initBench() {
  if (PAGE !== "benchmarks") return;
  const tabs = document.getElementById("bench-tabs");
  if (tabs) {
    tabs.addEventListener("click", (event) => {
      const btn = event.target.closest("[data-bench]");
      if (!btn) return;
      benchGroup = btn.getAttribute("data-bench");
      renderBenchCharts();
    });
  }
  const controls = document.getElementById("bench-controls-slot");
  if (controls) {
    controls.addEventListener("click", (event) => {
      const btn = event.target.closest("[data-scenario]");
      if (!btn) return;
      benchScenario = btn.getAttribute("data-scenario");
      const scenario = BENCH.charts.parallel.scenarios.find((item) => item.id === benchScenario);
      benchSelected.parallel = scenario.rows[0].id;
      renderBenchCharts();
    });
  }
  const chart = document.getElementById("bench-chart");
  if (chart) {
    chart.addEventListener("click", (event) => {
      const row = event.target.closest("[data-chart-row]");
      if (!row) return;
      benchSelected[benchGroup] = row.getAttribute("data-chart-row");
      renderBenchCharts();
    });
  }
}

function roadmapTagLabel(tagKey) {
  if (tagKey === "ok") return L(B("available", "доступно"));
  if (tagKey === "prog") return L(B("in validation", "на проверке"));
  return L(B("planned", "в планах"));
}

function renderRoadmap() {
  if (PAGE !== "roadmap") return;
  const statusEl = document.getElementById("road-status");
  if (statusEl) {
    statusEl.innerHTML = tableHtml(
      [B("Module or area", "Модуль или область"), B("Status", "Статус"), B("What is actually true now", "Что реально есть сейчас")],
      ROADMAP.available
    );
  }
  const progressEl = document.getElementById("road-progress");
  if (progressEl) {
    progressEl.innerHTML = ROADMAP.progress.map((item, index) => {
      const tags = (item.tags || []).map((tag) => '<span class="tag">' + esc(tag) + "</span>").join("");
      return '<article class="road-item"><div class="road-status-col"><span class="road-idx">P' + (index + 1) + '</span><span class="status-tag prog">' + esc(roadmapTagLabel("prog")) + "</span></div>" +
        '<div><h3 class="road-title">' + esc(L(item.title)) + '</h3><p class="road-body">' + esc(L(item.body)) + "</p>" + (tags ? '<div class="road-tags">' + tags + "</div>" : "") + "</div></article>";
    }).join("");
  }
  const plannedEl = document.getElementById("road-planned");
  if (plannedEl) {
    plannedEl.innerHTML = ROADMAP.planned.map((item, index) => {
      const tags = (item.tags || []).map((tag) => '<span class="tag">' + esc(tag) + "</span>").join("");
      return '<article class="road-item"><div class="road-status-col"><span class="road-idx">F' + (index + 1) + '</span><span class="status-tag plan">' + esc(roadmapTagLabel("plan")) + "</span></div>" +
        '<div><h3 class="road-title">' + esc(L(item.title)) + '</h3><p class="road-body">' + esc(L(item.body)) + "</p>" + (tags ? '<div class="road-tags">' + tags + "</div>" : "") + "</div></article>";
    }).join("");
  }
  const onlyEl = document.getElementById("road-only");
  if (onlyEl) {
    onlyEl.innerHTML = ROADMAP.only.map((item, index) => {
      const tags = (item.tags || []).map((tag) => '<span class="tag">' + esc(tag) + "</span>").join("");
      return '<article class="road-item only-plans"><div class="road-status-col"><span class="road-idx">O' + (index + 1) + '</span><span class="status-tag plan">' + esc(roadmapTagLabel("plan")) + "</span></div>" +
        '<div><h3 class="road-title">' + esc(L(item.title)) + '</h3><p class="road-body">' + esc(L(item.body)) + "</p>" + (tags ? '<div class="road-tags">' + tags + "</div>" : "") + "</div></article>";
    }).join("");
  }
  const communityEl = document.getElementById("road-community");
  if (communityEl) {
    communityEl.innerHTML = ROADMAP.community.map((item) =>
      '<div class="info-item"><h3>' + esc(L(item.title)) + "</h3><p>" + esc(L(item.body)) + "</p></div>"
    ).join("");
  }
}

function renderCommunity() {
  if (PAGE !== "community") return;
  const stepsEl = document.getElementById("community-steps");
  if (stepsEl) {
    stepsEl.innerHTML = COMMUNITY.steps.map((step, index) =>
      '<div class="step"><span class="step-num">' + String(index + 1).padStart(2, "0") + '</span><div class="step-body"><h3 class="step-title">' + esc(L(step.title)) + '</h3><p class="step-text">' + esc(L(step.text)) + "</p>" +
      codeCardHtml(step.code, "shell", "sh") + "</div></div>"
    ).join("");
  }
  const reportEl = document.getElementById("community-report");
  if (reportEl) {
    reportEl.innerHTML = COMMUNITY.report.map((row) => "<tr><td><strong>" + esc(L(row[0])) + "</strong></td><td>" + esc(L(row[1])) + "</td></tr>").join("");
  }
  const statusEl = document.getElementById("community-status");
  if (statusEl) {
    statusEl.innerHTML = '<table class="data-table"><thead><tr>' +
      [B("Area", "Область"), B("State", "Состояние"), B("Detail", "Детали")].map(renderHeadCell).join("") +
      "</tr></thead><tbody>" +
      COMMUNITY.status.map((row) => "<tr>" + row.map(renderCell).join("") + "</tr>").join("") +
      "</tbody></table>";
  }
  const claimsEl = document.getElementById("community-claims");
  if (claimsEl) {
    claimsEl.innerHTML = '<table class="data-table"><thead><tr>' +
      [B("Claim", "Утверждение"), B("Evidence on this site", "Подтверждение на сайте"), B("How to challenge it", "Как оспорить")].map(renderHeadCell).join("") +
      "</tr></thead><tbody>" +
      COMMUNITY.claims.map((row) => "<tr>" + row.map(renderCell).join("") + "</tr>").join("") +
      "</tbody></table>";
  }
}

function learnLevels() {
  if (!window.FTL_LEARN || !Array.isArray(window.FTL_LEARN.levels)) return [];
  return window.FTL_LEARN.levels;
}

function currentLearnLevel() {
  const levels = learnLevels();
  return levels.find((item) => item.id === learnLevel) || levels[0] || null;
}

function inlineFmt(text) {
  let html = esc(text);
  html = html.replace(/`([^`]+)`/g, "<code>$1</code>");
  html = html.replace(/\*\*([^*]+)\*\*/g, "<strong>$1</strong>");
  return html;
}

function learnCell(cell, tag) {
  if (cell && typeof cell === "object" && cell.href) {
    return "<" + tag + '><a href="' + esc(cell.href) + '">' + inlineFmt(L(cell.text)) + "</a></" + tag + ">";
  }
  const raw = (cell && typeof cell === "object") ? L(cell) : String(cell == null ? "" : cell);
  return "<" + tag + ">" + inlineFmt(raw) + "</" + tag + ">";
}

const RANDOM_DEMO_SNIPPET = ['ftl::random<uint16_t> cords;', 'const uint16_t a = cords.gen(0, 100);', 'const uint16_t b = cords.gen(0, 100);', '', 'ftl::random<int> dice(42u);', 'const int roll = dice.gen(1, 6);', 'const double unit = dice.real(0.0, 1.0);', 'const bool lucky = dice.chance(0.25);', 'const ftl::string token = dice.token(16);'].join("\n");
const POOL_DEMO_SNIPPET = ['ftl::mt::ThreadPool pool;', 'pool.set.workers(4).queue(64);', 'pool.parallelFor(8, [](size_t i) {', '    work(i);', '});', 'const int total = pool.parallelReduce(8, 0,', '    [](size_t i) { return static_cast<int>(i); },', '    [](int a, int b) { return a + b; });', 'pool.waitIdle();', 'pool.stop();'].join("\n");
const SERVER_WIDGET_DEFAULTS = { port: 8080, workers: 4, backlog: 1024, maxConn: 1024, idle: 30000, frameCodec: true, maxPayload: 4096, noDelay: true, reusePort: true };

function randomDemoValues() {
  const hex = "0123456789abcdef";
  let token = "";
  for (let i = 0; i < 32; i++) token += hex.charAt(Math.floor(Math.random() * 16));
  return {
    a: Math.floor(Math.random() * 101),
    b: Math.floor(Math.random() * 101),
    die: 1 + Math.floor(Math.random() * 6),
    real: Math.random().toFixed(4),
    lucky: Math.random() < 0.25 ? "true" : "false",
    token: token
  };
}

function randomChipsHtml(values) {
  const rows = [
    ["cord_a", String(values.a)],
    ["cord_b", String(values.b)],
    ["dice.gen(1, 6)", String(values.die)],
    ["real(0.0, 1.0)", values.real],
    ["chance(0.25)", values.lucky],
    ["token(16)", values.token]
  ];
  return rows.map((row) => '<span class="rand-chip"><code>' + esc(row[0]) + "</code><strong>" + esc(row[1]) + "</strong></span>").join("");
}

function serverSnippet(cfg) {
  const frameLine = cfg.frameCodec ? "true, " + cfg.maxPayload : "false";
  return [
    "ftl::net::Server<EchoHandler> server;",
    "server.set.address(ftl::net::Address::LoopbackIpv4(0))",
    "          .port(" + cfg.port + ").workers(" + cfg.workers + ")",
    "          .backlog(" + cfg.backlog + ").maxConnections(" + cfg.maxConn + ")",
    "          .idleTimeoutMs(" + cfg.idle + ")",
    "          .frameCodec(" + frameLine + ")",
    "          .tcpNoDelay(" + (cfg.noDelay ? "true" : "false") + ")",
    "          .reusePort(" + (cfg.reusePort ? "true" : "false") + ");",
    "",
    "if (server.start() != ftl::net::ReactorError::None) {",
    "    return 1;",
    "}",
    "const uint16_t port = server.port();",
    "const bool alive = server.running();",
    "const ftl::net::ServerStats stats = server.stats();",
    "server.stop();"
  ].join("\n");
}

function serverNumberField(labelKey, name, min, max, value) {
  return '<label class="widget-field"><span>' + esc(t(labelKey)) + '</span><input type="number" data-server-field="' + name + '" min="' + min + '" max="' + max + '" value="' + value + '"></label>';
}

function serverCheckField(labelKey, name, checked) {
  return '<label class="widget-check"><input type="checkbox" data-server-field="' + name + '"' + (checked ? " checked" : "") + "><span>" + esc(t(labelKey)) + "</span></label>";
}

function randomWidgetHtml() {
  return '<div class="learn-widget" data-widget="random">' +
    '<div class="widget-head"><span class="widget-title">' + esc(t("learn.w.random.title")) + '</span>' +
    '<button type="button" class="btn btn-sm" data-random-roll>' + esc(t("learn.w.random.btn")) + "</button></div>" +
    '<div class="widget-body">' +
      '<div class="random-grid" data-random-out>' + randomChipsHtml(randomDemoValues()) + "</div>" +
      '<p class="widget-note">' + esc(t("learn.w.random.note")) + "</p>" +
      '<div class="widget-snippet"><span class="widget-sublabel">' + esc(t("learn.w.random.snippet")) + "</span>" +
      codeCardHtml(RANDOM_DEMO_SNIPPET, "random_demo.cpp", "cpp") + "</div>" +
    "</div></div>";
}

function serverWidgetHtml() {
  const cfg = SERVER_WIDGET_DEFAULTS;
  const snippet = serverSnippet(cfg);
  return '<div class="learn-widget" data-widget="server">' +
    '<div class="widget-head"><span class="widget-title">' + esc(t("learn.w.server.title")) + '</span>' +
    '<button type="button" class="btn btn-sm" data-server-reset>' + esc(t("learn.w.server.reset")) + "</button></div>" +
    '<div class="widget-body">' +
      '<div class="widget-form">' +
        serverNumberField("learn.w.server.port", "port", 0, 65535, cfg.port) +
        serverNumberField("learn.w.server.workers", "workers", 1, 256, cfg.workers) +
        serverNumberField("learn.w.server.backlog", "backlog", 1, 65535, cfg.backlog) +
        serverNumberField("learn.w.server.maxConn", "maxConn", 1, 1048576, cfg.maxConn) +
        serverNumberField("learn.w.server.idle", "idle", 0, 3600000, cfg.idle) +
        serverNumberField("learn.w.server.maxPayload", "maxPayload", 16, 1048576, cfg.maxPayload) +
        '<div class="widget-checks">' +
          serverCheckField("learn.w.server.frame", "frameCodec", cfg.frameCodec) +
          serverCheckField("learn.w.server.nodelay", "noDelay", cfg.noDelay) +
          serverCheckField("learn.w.server.reuse", "reusePort", cfg.reusePort) +
        "</div>" +
      "</div>" +
      '<p class="widget-note">' + esc(t("learn.w.server.note")) + "</p>" +
      '<div class="widget-snippet"><span class="widget-sublabel">' + esc(t("learn.w.server.snippet")) + "</span>" +
      '<div class="code-card" data-lang="cpp"><div class="code-head"><span class="code-file">server_setup.cpp</span><button class="copy-btn" type="button" data-copy>' + COPY_ICON + "<span>" + esc(t("ui.copy")) + '</span></button></div><pre><code data-lang="cpp" data-hl="1" data-server-snippet>' + highlightCode(snippet, "cpp") + "</code></pre></div></div>" +
    "</div></div>";
}

function poolWidgetHtml() {
  const workers = [0, 1, 2, 3].map((w) =>
    '<div class="pool-worker" data-pool-worker="' + w + '">' +
      '<div class="pool-worker-head"><span>' + esc(t("learn.w.pool.workers").replace("{n}", String(w + 1))) + '</span><span class="pool-worker-state" data-worker-state>' + esc(t("learn.w.pool.idle")) + "</span></div>" +
      '<div class="pool-lane" data-worker-lane><span class="pool-lane-empty">—</span></div>' +
    "</div>"
  ).join("");
  let tasks = "";
  for (let i = 0; i < 8; i++) tasks += '<span class="pool-task" data-pool-task="' + i + '">i=' + i + "</span>";
  return '<div class="learn-widget" data-widget="pool">' +
    '<div class="widget-head"><span class="widget-title">' + esc(t("learn.w.pool.title")) + '</span>' +
    '<button type="button" class="btn btn-sm" data-pool-run>' + esc(t("learn.w.pool.btn")) + "</button></div>" +
    '<div class="widget-body">' +
      '<div class="pool-grid">' + workers + "</div>" +
      '<div class="pool-tasks">' + tasks + "</div>" +
      '<div class="pool-progress"><span class="micro" data-pool-progress-label>' + esc(t("learn.w.pool.progress").replace("{done}", "0").replace("{total}", "8")) + '</span><span class="pool-progress-track"><span class="pool-progress-fill" data-pool-progress-fill></span></span></div>' +
      '<div class="pool-sum micro" data-pool-sum>' + esc(t("learn.w.pool.sum").replace("{sum}", "—")) + "</div>" +
      '<p class="widget-note">' + esc(t("learn.w.pool.note")) + "</p>" +
      '<div class="widget-snippet"><span class="widget-sublabel">' + esc(t("learn.w.pool.snippet")) + "</span>" +
      codeCardHtml(POOL_DEMO_SNIPPET, "pool_demo.cpp", "cpp") + "</div>" +
    "</div></div>";
}

function renderLearnWidget(kind) {
  if (kind === "random") return randomWidgetHtml();
  if (kind === "server") return serverWidgetHtml();
  if (kind === "pool") return poolWidgetHtml();
  return "";
}

function renderLearnBlock(block) {
  if (!block) return "";
  if (block.t === "p") return '<p class="learn-p">' + inlineFmt(L(block.text)) + "</p>";
  if (block.t === "h") return '<h4 class="learn-subhead">' + inlineFmt(L(block.text)) + "</h4>";
  if (block.t === "code") {
    const lang = normalizeLang(block.lang) || detectLang(block.code, block.file);
    return '<div class="learn-code">' + codeCardHtml(block.code, block.file, lang) + "</div>";
  }
  if (block.t === "note") {
    const kind = ["tip", "why", "warn", "info"].indexOf(block.kind) !== -1 ? block.kind : "info";
    return '<aside class="learn-callout callout-' + kind + '"><span class="callout-tag">' + esc(t("learn.callout." + kind)) + '</span><div class="callout-body"><strong>' + inlineFmt(L(block.title)) + "</strong><p>" + inlineFmt(L(block.text)) + "</p></div></aside>";
  }
  if (block.t === "list") {
    return '<ul class="learn-list">' + (block.items || []).map((item) => "<li>" + inlineFmt(L(item)) + "</li>").join("") + "</ul>";
  }
  if (block.t === "steps") {
    return '<ol class="learn-numbered">' + (block.items || []).map((item) => "<li>" + inlineFmt(L(item)) + "</li>").join("") + "</ol>";
  }
  if (block.t === "table") {
    const head = (block.head || []).map((cell) => learnCell(cell, "th")).join("");
    const rows = (block.rows || []).map((row) => "<tr>" + row.map((cell) => learnCell(cell, "td")).join("") + "</tr>").join("");
    return '<div class="table-wrap learn-table-wrap"><table class="data-table learn-table"><thead><tr>' + head + "</tr></thead><tbody>" + rows + "</tbody></table></div>";
  }
  if (block.t === "widget") return renderLearnWidget(block.kind);
  if (block.t === "links") {
    return '<div class="learn-links">' + (block.items || []).map((item) =>
      '<a class="learn-link-card" href="' + esc(item.href) + '"><span>' + inlineFmt(L(item.text)) + '</span><span aria-hidden="true">→</span></a>'
    ).join("") + "</div>";
  }
  return "";
}

function renderLearnChapter(chapter) {
  return '<article class="learn-chapter" id="learn-' + esc(chapter.id) + '" data-chapter-id="' + esc(chapter.id) + '">' +
    '<header class="learn-chapter-head"><span class="learn-chapter-kicker">' + esc(chapter.kicker ? L(chapter.kicker) : chapter.id) + '</span>' +
    '<h3 class="learn-chapter-title">' + esc(L(chapter.title)) + "</h3></header>" +
    '<div class="learn-chapter-body">' + (chapter.blocks || []).map(renderLearnBlock).join("") + "</div></article>";
}

function renderLearnLevelNav(index, levels) {
  const prev = index > 0 ? levels[index - 1] : null;
  const next = index < levels.length - 1 ? levels[index + 1] : null;
  const prevHtml = prev
    ? '<button type="button" class="learn-nav-btn prev" data-learn-level="' + esc(prev.id) + '"><span>' + esc(t("learn.prev")) + "</span><strong>" + esc(L(prev.label)) + "</strong></button>"
    : "<span></span>";
  const nextHtml = next
    ? '<button type="button" class="learn-nav-btn next" data-learn-level="' + esc(next.id) + '"><span>' + esc(t("learn.next")) + "</span><strong>" + esc(L(next.label)) + "</strong></button>"
    : "<span></span>";
  return '<nav class="learn-level-nav" aria-label="Level navigation">' + prevHtml + nextHtml + "</nav>";
}

function updateLearnProgress() {
  if (PAGE !== "learn") return;
  const level = currentLearnLevel();
  const fill = document.getElementById("learn-progress-fill");
  if (!level) return;
  const total = level.chapters.length;
  const idx = Math.max(0, level.chapters.findIndex((item) => item.id === learnChapter));
  const labelEl = document.getElementById("learn-progress-label");
  if (labelEl) {
    labelEl.textContent = t("learn.progressLevel")
      .replace("{label}", L(level.label))
      .replace("{n}", String(idx + 1))
      .replace("{total}", String(total));
  }
  if (fill) fill.style.width = (total ? Math.round(((idx + 1) / total) * 100) : 0) + "%";
  document.querySelectorAll(".learn-toc-item").forEach((btn) => {
    const active = btn.getAttribute("data-chapter") === learnChapter;
    btn.classList.toggle("active", active);
    if (active) btn.setAttribute("aria-current", "true");
    else btn.removeAttribute("aria-current");
  });
}

function moveLearnIndicator() {
  const tabs = document.getElementById("learn-tabs");
  const indicator = document.getElementById("learn-tab-indicator");
  if (!tabs || !indicator) return;
  const active = tabs.querySelector(".learn-tab.active");
  if (!active || !active.offsetWidth) {
    indicator.style.opacity = "0";
    return;
  }
  indicator.style.opacity = "1";
  indicator.style.width = active.offsetWidth + "px";
  indicator.style.transform = "translateX(" + active.offsetLeft + "px)";
}

function stopPoolWidget() {
  if (poolRunTimer !== null) {
    window.clearInterval(poolRunTimer);
    poolRunTimer = null;
  }
}

function bindRandomWidget(root) {
  const box = root.querySelector('[data-widget="random"]');
  if (!box) return;
  const btn = box.querySelector("[data-random-roll]");
  const out = box.querySelector("[data-random-out]");
  if (!btn || !out) return;
  btn.addEventListener("click", () => {
    out.innerHTML = randomChipsHtml(randomDemoValues());
  });
}

function bindServerWidget(root) {
  const box = root.querySelector('[data-widget="server"]');
  if (!box) return;
  const codeEl = box.querySelector("[data-server-snippet]");
  const fields = Array.from(box.querySelectorAll("[data-server-field]"));
  const cfg = {};
  Object.keys(SERVER_WIDGET_DEFAULTS).forEach((key) => { cfg[key] = SERVER_WIDGET_DEFAULTS[key]; });
  const sync = () => {
    fields.forEach((el) => {
      const key = el.getAttribute("data-server-field");
      if (!Object.prototype.hasOwnProperty.call(SERVER_WIDGET_DEFAULTS, key)) return;
      if (el.type === "checkbox") {
        cfg[key] = el.checked;
        return;
      }
      let value = parseInt(el.value, 10);
      if (!Number.isFinite(value)) value = SERVER_WIDGET_DEFAULTS[key];
      const min = parseInt(el.getAttribute("min"), 10);
      const max = parseInt(el.getAttribute("max"), 10);
      if (Number.isFinite(min) && value < min) value = min;
      if (Number.isFinite(max) && value > max) value = max;
      cfg[key] = value;
    });
    const payloadEl = box.querySelector('[data-server-field="maxPayload"]');
    if (payloadEl) payloadEl.disabled = !cfg.frameCodec;
    if (codeEl) codeEl.innerHTML = highlightCode(serverSnippet(cfg), "cpp");
  };
  fields.forEach((el) => {
    el.addEventListener("input", sync);
    el.addEventListener("change", sync);
  });
  const resetBtn = box.querySelector("[data-server-reset]");
  if (resetBtn) {
    resetBtn.addEventListener("click", () => {
      fields.forEach((el) => {
        const key = el.getAttribute("data-server-field");
        if (!Object.prototype.hasOwnProperty.call(SERVER_WIDGET_DEFAULTS, key)) return;
        if (el.type === "checkbox") el.checked = !!SERVER_WIDGET_DEFAULTS[key];
        else el.value = String(SERVER_WIDGET_DEFAULTS[key]);
      });
      sync();
    });
  }
}

function bindPoolWidget(root) {
  const box = root.querySelector('[data-widget="pool"]');
  if (!box) return;
  const runBtn = box.querySelector("[data-pool-run]");
  const tasks = Array.from(box.querySelectorAll("[data-pool-task]"));
  const workers = Array.from(box.querySelectorAll("[data-pool-worker]"));
  const label = box.querySelector("[data-pool-progress-label]");
  const fill = box.querySelector("[data-pool-progress-fill]");
  const sumEl = box.querySelector("[data-pool-sum]");
  if (!runBtn) return;
  let running = false;
  const setTask = (index, state) => {
    if (tasks[index]) tasks[index].setAttribute("data-state", state);
  };
  const setWorker = (workerIndex, value, state, stateKey) => {
    const el = workers[workerIndex];
    if (!el) return;
    const lane = el.querySelector("[data-worker-lane]");
    const stateEl = el.querySelector("[data-worker-state]");
    if (lane) lane.innerHTML = value === "" ? '<span class="pool-lane-empty">—</span>' : esc(value);
    if (stateEl) stateEl.textContent = state;
    el.setAttribute("data-state", stateKey);
  };
  const update = (done) => {
    if (label) label.textContent = t("learn.w.pool.progress").replace("{done}", String(done)).replace("{total}", "8");
    if (fill) fill.style.width = String(Math.round((done / 8) * 100)) + "%";
  };
  const startFrame = (first, done) => {
    for (let w = 0; w < 4; w++) {
      const idx = first + w;
      setWorker(w, "i=" + idx, t("learn.w.pool.running"), "running");
      setTask(idx, "running");
    }
    update(done);
  };
  const finishFrame = (first, done) => {
    for (let w = 0; w < 4; w++) {
      const idx = first + w;
      setWorker(w, "i=" + idx, t("learn.w.pool.done"), "done");
      setTask(idx, "done");
    }
    update(done);
  };
  runBtn.addEventListener("click", () => {
    if (running) return;
    running = true;
    stopPoolWidget();
    tasks.forEach((el) => el.setAttribute("data-state", "pending"));
    workers.forEach((el, w) => setWorker(w, "", t("learn.w.pool.idle"), "idle"));
    if (sumEl) sumEl.textContent = t("learn.w.pool.sum").replace("{sum}", "—");
    update(0);
    let frame = 0;
    const tick = () => {
      if (frame === 0) startFrame(0, 0);
      else if (frame === 1) {
        finishFrame(0, 4);
        startFrame(4, 4);
      } else if (frame === 2) {
        finishFrame(4, 8);
        if (sumEl) sumEl.textContent = t("learn.w.pool.sum").replace("{sum}", "28");
        stopPoolWidget();
        running = false;
      }
      frame++;
    };
    tick();
    poolRunTimer = window.setInterval(() => {
      if (frame > 2) {
        stopPoolWidget();
        running = false;
        return;
      }
      tick();
    }, 650);
  });
}

function bindLearnWidgets(root) {
  if (!root) return;
  bindRandomWidget(root);
  bindServerWidget(root);
  bindPoolWidget(root);
}

function scrollToLearnChapter(id) {
  const el = document.getElementById("learn-" + id);
  if (!el) return;
  learnChapter = id;
  updateLearnProgress();
  const top = Math.max(0, el.getBoundingClientRect().top + window.scrollY - 126);
  window.scrollTo({ top: top, behavior: prefersReducedMotion() ? "auto" : "smooth" });
}

function renderLearn() {
  if (PAGE !== "learn") return;
  const panel = document.getElementById("learn-panel");
  const levels = learnLevels();
  if (!panel) return;
  stopPoolWidget();
  if (!levels.length) {
    panel.innerHTML = '<div class="docs-empty">' + esc(t("docs.empty")) + "</div>";
    return;
  }
  let levelIndex = levels.findIndex((item) => item.id === learnLevel);
  if (levelIndex < 0) levelIndex = 0;
  learnLevel = levels[levelIndex].id;
  const level = levels[levelIndex];
  if (!level.chapters.some((item) => item.id === learnChapter)) {
    learnChapter = level.chapters.length ? level.chapters[0].id : "";
  }
  document.querySelectorAll(".learn-tab").forEach((btn) => {
    const id = btn.getAttribute("data-level");
    const item = levels.find((lv) => lv.id === id);
    const labelEl = btn.querySelector(".learn-tab-label");
    const numEl = btn.querySelector(".learn-tab-num");
    if (item && labelEl) labelEl.textContent = L(item.label);
    if (item && numEl) numEl.textContent = item.num;
    const active = id === level.id;
    btn.classList.toggle("active", active);
    btn.setAttribute("aria-selected", active ? "true" : "false");
    btn.setAttribute("tabindex", active ? "0" : "-1");
  });
  const activeTab = document.getElementById("learn-tab-" + level.id);
  if (activeTab) panel.setAttribute("aria-labelledby", activeTab.id);
  const tocEl = document.getElementById("learn-toc");
  if (tocEl) {
    tocEl.innerHTML = level.chapters.map((chapter, index) =>
      '<button type="button" class="learn-toc-item' + (chapter.id === learnChapter ? " active" : "") + '" data-chapter="' + esc(chapter.id) + '">' +
      '<span class="learn-toc-num">' + String(index + 1).padStart(2, "0") + "</span>" +
      '<span class="learn-toc-label">' + esc(L(chapter.title)) + "</span></button>"
    ).join("");
  }
  const stepsEl = document.getElementById("learn-steps");
  if (stepsEl) {
    stepsEl.innerHTML = levels.map((item) =>
      '<button type="button" class="learn-step-btn' + (item.id === level.id ? " active" : "") + '" data-learn-level="' + esc(item.id) + '"' + (item.id === level.id ? ' aria-current="true"' : "") + ">" +
      '<span class="learn-step-num">' + esc(item.num) + "</span>" +
      '<span class="learn-step-text"><strong>' + esc(L(item.label)) + "</strong><small>" + esc(L(item.title)) + "</small></span></button>"
    ).join("");
  }
  const sideNote = document.getElementById("learn-side-note");
  if (sideNote) sideNote.textContent = t("learn.sideNote");
  panel.innerHTML =
    '<header class="learn-level-head">' +
      '<p class="eyebrow">' + esc(level.num) + " / " + esc(String(levels.length).padStart(2, "0")) + " · " + esc(L(level.label)) + "</p>" +
      '<h2 class="learn-level-title">' + esc(L(level.title)) + "</h2>" +
      '<p class="learn-level-lead">' + esc(L(level.lead)) + "</p>" +
      '<div class="learn-level-meta">' + (level.meta || []).map((item) => '<span class="meta-item">' + esc(L(item)) + "</span>").join("") + "</div>" +
    "</header>" +
    level.chapters.map(renderLearnChapter).join("") +
    renderLearnLevelNav(levelIndex, levels);
  bindLearnWidgets(panel);
  applyHighlight(panel);
  markReveal(panel);
  moveLearnIndicator();
  updateLearnProgress();
}

function setLearnLevel(id, options) {
  const levels = learnLevels();
  if (!levels.some((item) => item.id === id)) return;
  const opts = options || {};
  const changed = id !== learnLevel;
  learnLevel = id;
  writeStore(STORAGE_LEARN, learnLevel);
  if (opts.updateHash !== false) {
    try {
      window.history.replaceState(null, "", window.location.pathname + window.location.search + "#" + learnLevel);
    } catch (error) {
    }
  }
  if (changed) learnChapter = "";
  renderLearn();
  const panel = document.getElementById("learn-panel");
  if (panel && (changed || opts.scroll)) {
    const top = Math.max(0, panel.getBoundingClientRect().top + window.scrollY - 122);
    if (window.scrollY > top + 8 || opts.scroll) {
      window.scrollTo({ top: top, behavior: prefersReducedMotion() ? "auto" : "smooth" });
    }
  }
  if (opts.focus) {
    const tab = document.getElementById("learn-tab-" + id);
    if (tab) tab.focus();
  }
}

function learnTargetFromLocation() {
  const levels = learnLevels().map((item) => item.id);
  let hash = "";
  try {
    hash = decodeURIComponent(window.location.hash.replace(/^#/, "")).toLowerCase();
  } catch (error) {
    hash = "";
  }
  if (levels.indexOf(hash) !== -1) return hash;
  const stored = readStore(STORAGE_LEARN);
  if (stored && levels.indexOf(stored) !== -1) return stored;
  return levels[0] || "beginner";
}

function initLearn() {
  if (PAGE !== "learn") return;
  learnLevel = learnTargetFromLocation();
  const tabs = document.getElementById("learn-tabs");
  if (tabs) {
    tabs.addEventListener("click", (event) => {
      const btn = event.target.closest(".learn-tab");
      if (!btn) return;
      setLearnLevel(btn.getAttribute("data-level"), { scroll: false });
    });
    tabs.addEventListener("keydown", (event) => {
      const levels = learnLevels().map((item) => item.id);
      if (!levels.length) return;
      const current = Math.max(0, levels.indexOf(learnLevel));
      let next = current;
      if (event.key === "ArrowRight") next = (current + 1) % levels.length;
      else if (event.key === "ArrowLeft") next = (current - 1 + levels.length) % levels.length;
      else if (event.key === "Home") next = 0;
      else if (event.key === "End") next = levels.length - 1;
      else return;
      event.preventDefault();
      setLearnLevel(levels[next], { scroll: false, focus: true });
    });
  }
  const steps = document.getElementById("learn-steps");
  if (steps) {
    steps.addEventListener("click", (event) => {
      const btn = event.target.closest("[data-learn-level]");
      if (!btn) return;
      setLearnLevel(btn.getAttribute("data-learn-level"), { scroll: true });
    });
  }
  const toc = document.getElementById("learn-toc");
  if (toc) {
    toc.addEventListener("click", (event) => {
      const btn = event.target.closest("[data-chapter]");
      if (!btn) return;
      scrollToLearnChapter(btn.getAttribute("data-chapter"));
    });
  }
  const panel = document.getElementById("learn-panel");
  if (panel) {
    panel.addEventListener("click", (event) => {
      const navBtn = event.target.closest("[data-learn-level]");
      if (!navBtn) return;
      setLearnLevel(navBtn.getAttribute("data-learn-level"), { scroll: true });
    });
  }
  window.addEventListener("hashchange", () => {
    const levels = learnLevels().map((item) => item.id);
    let hash = "";
    try {
      hash = decodeURIComponent(window.location.hash.replace(/^#/, "")).toLowerCase();
    } catch (error) {
      hash = "";
    }
    if (levels.indexOf(hash) !== -1 && hash !== learnLevel) {
      setLearnLevel(hash, { updateHash: false, scroll: false });
    }
  });
  window.addEventListener("resize", () => { moveLearnIndicator(); });
  window.addEventListener("scroll", () => {
    if (learnScrollRaf) return;
    learnScrollRaf = window.requestAnimationFrame(() => {
      learnScrollRaf = 0;
      const level = currentLearnLevel();
      if (!level || !level.chapters.length) return;
      let active = level.chapters[0].id;
      level.chapters.forEach((chapter) => {
        const el = document.getElementById("learn-" + chapter.id);
        if (el && el.getBoundingClientRect().top <= 150) active = chapter.id;
      });
      if (active !== learnChapter) {
        learnChapter = active;
        updateLearnProgress();
      }
    });
  }, { passive: true });
}

function applyLanguage() {
  document.documentElement.setAttribute("lang", lang);
  document.title = t("meta." + PAGE + ".title");
  document.querySelectorAll("[data-i18n]").forEach((node) => {
    node.textContent = t(node.getAttribute("data-i18n"));
  });
  document.querySelectorAll("[data-i18n-placeholder]").forEach((node) => {
    node.setAttribute("placeholder", t(node.getAttribute("data-i18n-placeholder")));
  });
  document.querySelectorAll("[data-i18n-aria]").forEach((node) => {
    node.setAttribute("aria-label", t(node.getAttribute("data-i18n-aria")));
  });
  document.querySelectorAll(".copy-btn").forEach((btn) => {
    btn.classList.remove("copied");
    const label = btn.querySelector("span");
    if (label) label.textContent = t("ui.copy");
  });
  renderTelegram();
  if (PAGE === "index") renderIndex();
  else if (PAGE === "docs") renderDocs();
  else if (PAGE === "benchmarks") renderBench();
  else if (PAGE === "roadmap") renderRoadmap();
  else if (PAGE === "community") renderCommunity();
  else if (PAGE === "learn") renderLearn();
  applyHighlight(document);
  markReveal(document);
  document.dispatchEvent(new CustomEvent("ftl:lang", { detail: { lang: lang } }));
}

function telegramReady() {
  return typeof TELEGRAM_URL === "string" && (TELEGRAM_URL.indexOf("https://") === 0 || TELEGRAM_URL.indexOf("http://") === 0);
}

function renderTelegram() {
  const ready = telegramReady();
  document.querySelectorAll(".tg-link").forEach((el) => {
    el.classList.toggle("is-disabled", !ready);
    if (ready) {
      el.setAttribute("href", TELEGRAM_URL);
      el.setAttribute("target", "_blank");
      el.setAttribute("rel", "noopener");
      el.removeAttribute("aria-disabled");
    } else {
      el.removeAttribute("href");
      el.removeAttribute("target");
      el.removeAttribute("rel");
      el.setAttribute("aria-disabled", "true");
    }
    const label = el.querySelector("span[data-i18n]");
    if (label) label.textContent = ready ? t("community.telegram.btn") : t("tg.notConfiguredShort");
  });
  const handle = document.getElementById("tg-handle");
  if (handle) handle.textContent = ready ? TELEGRAM_URL.replace("https://t.me/", "@").replace("https://", "").replace("http://", "") : "@kaban2402";
}

function initChrome() {
  const storedLang = readStore(STORAGE_LANG);
  const storedTheme = readStore(STORAGE_THEME);
  lang = storedLang === "ru" ? "ru" : "en";
  theme = storedTheme === "light" ? "light" : "dark";
  const nav = document.getElementById("primary-nav");
  if (nav) {
    nav.querySelectorAll("a[data-nav]").forEach((link) => {
      const active = link.getAttribute("data-nav") === PAGE;
      link.classList.toggle("active", active);
      if (active) link.setAttribute("aria-current", "page");
    });
  }
  const langBtn = document.getElementById("lang-toggle");
  if (langBtn) {
    langBtn.addEventListener("click", () => {
      lang = lang === "en" ? "ru" : "en";
      writeStore(STORAGE_LANG, lang);
      applyLanguage();
    });
  }
  const themeBtn = document.getElementById("theme-toggle");
  if (themeBtn) {
    themeBtn.addEventListener("click", () => {
      theme = theme === "dark" ? "light" : "dark";
      writeStore(STORAGE_THEME, theme);
      applyTheme();
    });
  }
  const menuBtn = document.getElementById("menu-toggle");
  if (menuBtn && nav) {
    const setMenu = (open) => {
      nav.classList.toggle("open", open);
      menuBtn.setAttribute("aria-expanded", open ? "true" : "false");
    };
    menuBtn.addEventListener("click", () => setMenu(!nav.classList.contains("open")));
    nav.querySelectorAll("a").forEach((link) => link.addEventListener("click", () => setMenu(false)));
    document.addEventListener("keydown", (event) => {
      if (event.key === "Escape") setMenu(false);
    });
    window.addEventListener("resize", () => {
      if (window.innerWidth > 980) setMenu(false);
    });
  }
}

function initCopy() {
  document.addEventListener("click", (event) => {
    const btn = event.target.closest("[data-copy]");
    if (!btn) return;
    const host = btn.closest(".code-card");
    const code = host ? host.querySelector("pre code") : null;
    if (!code) return;
    const text = code.textContent;
    const done = () => {
      btn.classList.add("copied");
      const label = btn.querySelector("span");
      if (label) label.textContent = t("ui.copied");
      window.setTimeout(() => {
        btn.classList.remove("copied");
        if (label) label.textContent = t("ui.copy");
      }, 1600);
    };
    const fallback = () => {
      const area = document.createElement("textarea");
      area.value = text;
      area.setAttribute("readonly", "");
      area.style.position = "fixed";
      area.style.opacity = "0";
      document.body.appendChild(area);
      area.select();
      try {
        document.execCommand("copy");
        done();
      } catch (error) {
        return;
      } finally {
        area.remove();
      }
    };
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(text).then(done).catch(fallback);
    } else {
      fallback();
    }
  });
}

function init() {
  initChrome();
  initCopy();
  initReveal();
  if (PAGE === "docs") initDocs();
  if (PAGE === "benchmarks") initBench();
  if (PAGE === "learn") initLearn();
  window.FTL = {
    t: t,
    L: L,
    getLang: function () { return lang; },
    getTheme: function () { return theme; },
    getLearnLevel: function () { return learnLevel; },
    highlight: highlightCode,
    TELEGRAM_URL: TELEGRAM_URL
  };
  applyTheme();
  applyLanguage();
}

init();
