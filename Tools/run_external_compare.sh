#!/bin/sh
# Optional external STL-alternative benchmark harness.
# Compares FTL core against C++ std, Abseil, Boost, Rust std (StressCompare),
# libc malloc vs mimalloc (BenchAlloc), and FTL HighloadServer vs Boost.Asio
# (BenchAsio). Missing dependencies are reported and skipped; no network
# access is performed by this script.
#
# Environment:
#   FTL_COMPARE_OUT=/tmp/ftl-compare   output directory
#   FTL_COMPARE_TRIALS=7              StressCompare/Alloc trials
#   FTL_COMPARE_CPU=                  optional CPU for taskset pinning
#   ABSL_PREFIX=/path/to/absl/install (include/, lib or lib64/, pkgconfig)
#   BOOST_ROOT=/path/to/boost_1_88_0  (headers only)
#   MIMALLOC_ROOT=/path/to/mimalloc   (include/mimalloc.h, lib/libmimalloc.a)
#   RUSTC=rustc

set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
OUT=${FTL_COMPARE_OUT:-${TMPDIR:-/tmp}/ftl-compare}
TRIALS=${FTL_COMPARE_TRIALS:-7}
CPU=${FTL_COMPARE_CPU:-}
CXX=${CXX:-g++}
RUSTC_BIN=${RUSTC:-rustc}
ABSL_PREFIX=${ABSL_PREFIX:-}
BOOST_ROOT=${BOOST_ROOT:-}
MIMALLOC_ROOT=${MIMALLOC_ROOT:-}
mkdir -p "$OUT"

pin() {
    if [ -n "$CPU" ] && command -v taskset >/dev/null 2>&1; then
        taskset -c "$CPU" "$@"
    else
        "$@"
    fi
}

have_absl=0
ABSL_INC=""
ABSL_LIBS=""
if [ -n "$ABSL_PREFIX" ] && [ -d "$ABSL_PREFIX/include/absl" ]; then
    ABSL_INC="-I$ABSL_PREFIX/include"
    ABSL_LIB_DIR=""
    ABSL_PC_DIR=""
    for candidate in "$ABSL_PREFIX/lib64" "$ABSL_PREFIX/lib"; do
        if [ -d "$candidate" ]; then
            ABSL_LIB_DIR=$candidate
            if [ -d "$candidate/pkgconfig" ]; then
                ABSL_PC_DIR=$candidate/pkgconfig
            fi
            break
        fi
    done
    if [ -n "$ABSL_PC_DIR" ] && command -v pkg-config >/dev/null 2>&1; then
        ABSL_LIBS=$(PKG_CONFIG_PATH="$ABSL_PC_DIR" pkg-config --libs \
            absl_flat_hash_map absl_inlined_vector 2>/dev/null | \
            sed "s#-L[^ ]*#-L$ABSL_LIB_DIR#g")
    fi
    if [ -n "$ABSL_LIBS" ]; then
        have_absl=1
    fi
fi

have_boost=0
if [ -n "$BOOST_ROOT" ] && [ -f "$BOOST_ROOT/boost/asio.hpp" ]; then
    have_boost=1
fi

have_mi=0
MI_INC=""
MI_LIB=""
if [ -n "$MIMALLOC_ROOT" ]; then
    if [ -f "$MIMALLOC_ROOT/include/mimalloc.h" ]; then
        MI_INC="-I$MIMALLOC_ROOT/include"
    fi
    for candidate in "$MIMALLOC_ROOT/lib/libmimalloc.a" \
                     "$MIMALLOC_ROOT/build/libmimalloc.a"; do
        if [ -f "$candidate" ]; then
            MI_LIB=$candidate
            break
        fi
    done
    if [ -n "$MI_INC" ] && [ -n "$MI_LIB" ]; then
        have_mi=1
    fi
fi

echo "=== build StressCompare variants ==="
g++ -std=c++20 -O3 -DNDEBUG -fno-exceptions -fno-rtti -I"$ROOT" \
    -DSTRESS_VARIANT_CORE -DSTRESS_LABEL='"ftl_core"' \
    "$ROOT/Tests/StressCompare.cpp" "$ROOT/allocator.cpp" "$ROOT/mt.cpp" \
    -pthread -ldl -o "$OUT/stress_core"
g++ -std=c++20 -O3 -DNDEBUG -I"$ROOT" \
    -DSTRESS_VARIANT_STL -DSTRESS_LABEL='"stl_release"' \
    "$ROOT/Tests/StressCompare.cpp" -pthread -o "$OUT/stress_stl"
if [ "$have_absl" = 1 ]; then
    g++ -std=c++20 -O3 -DNDEBUG -I"$ROOT" $ABSL_INC \
        -DSTRESS_VARIANT_ABSL -DSTRESS_LABEL='"absl_release"' \
        "$ROOT/Tests/StressCompare.cpp" $ABSL_LIBS -pthread \
        -o "$OUT/stress_absl"
else
    echo "SKIP absl StressCompare (set ABSL_PREFIX to installed Abseil)"
fi
if [ "$have_boost" = 1 ]; then
    g++ -std=c++20 -O3 -DNDEBUG -I"$ROOT" -I"$BOOST_ROOT" \
        -DSTRESS_VARIANT_BOOST -DSTRESS_LABEL='"boost_release"' \
        "$ROOT/Tests/StressCompare.cpp" -pthread -o "$OUT/stress_boost"
else
    echo "SKIP boost StressCompare (set BOOST_ROOT to Boost root)"
fi
if command -v "$RUSTC_BIN" >/dev/null 2>&1; then
    "$RUSTC_BIN" -O "$ROOT/Tests/StressCompare.rs" -o "$OUT/stress_rust"
else
    echo "SKIP rust StressCompare (rustc not found)"
fi

echo "=== run StressCompare variants ==="
STRESS_OUT="$OUT/stress_results.txt"
: > "$STRESS_OUT"
for tag in core stl absl boost rust; do
    bin="$OUT/stress_$tag"
    if [ -x "$bin" ]; then
        echo "--- $tag ---"
        pin "$bin" "$TRIALS" | tee -a "$STRESS_OUT"
    fi
done
python3 - "$STRESS_OUT" <<'PY'
import re, sys
path = sys.argv[1]
expected = {
    "entity_sim": "0x5c5f339f720a7864",
    "command_parse": "0x8066daf0abfd7fed",
    "vector_churn": "0x175db760ea74ce03",
    "map_churn": "0xf9f46d5419f065c0",
}
seen = {}
for line in open(path):
    m = re.search(r"label=(\S+) workload=(\S+).*checksum=(0x[0-9a-f]+)", line)
    if m:
        label, workload, checksum = m.groups()
        if checksum != expected[workload]:
            raise SystemExit(f"checksum mismatch: {label} {workload} {checksum}")
        seen.setdefault(label, set()).add(workload)
if not seen:
    raise SystemExit("no stress results parsed")
print("stress checksums OK:", ", ".join(sorted(seen)))
PY

echo "=== build BenchAlloc variants ==="
g++ -std=c++20 -O3 -DNDEBUG -I"$ROOT" -DALLOC_VARIANT_FTL \
    -DALLOC_LABEL='"ftl_mt"' "$ROOT/Tests/Bench/BenchAlloc.cpp" \
    "$ROOT/allocator.cpp" "$ROOT/mt.cpp" -pthread -ldl -o "$OUT/alloc_ftl"
g++ -std=c++20 -O3 -DNDEBUG -DALLOC_VARIANT_MALLOC \
    -DALLOC_LABEL='"libc_malloc"' "$ROOT/Tests/Bench/BenchAlloc.cpp" \
    -o "$OUT/alloc_malloc"
if [ "$have_mi" = 1 ]; then
    g++ -std=c++20 -O3 -DNDEBUG -DALLOC_VARIANT_MIMALLOC \
        -DALLOC_LABEL='"mimalloc"' $MI_INC "$ROOT/Tests/Bench/BenchAlloc.cpp" \
        "$MI_LIB" -pthread -o "$OUT/alloc_mimalloc"
else
    echo "SKIP mimalloc BenchAlloc (set MIMALLOC_ROOT)"
fi

echo "=== run BenchAlloc variants ==="
ALLOC_OUT="$OUT/alloc_results.txt"
: > "$ALLOC_OUT"
for tag in ftl malloc mimalloc; do
    bin="$OUT/alloc_$tag"
    if [ -x "$bin" ]; then
        pin "$bin" "$TRIALS" | tee -a "$ALLOC_OUT"
    fi
done
python3 - "$ALLOC_OUT" <<'PY'
import re, sys
by_workload = {}
for line in open(sys.argv[1]):
    m = re.search(r"workload=(\S+).*checksum=(0x[0-9a-f]+)", line)
    if m:
        by_workload.setdefault(m.group(1), set()).add(m.group(2))
for workload, values in by_workload.items():
    if len(values) != 1:
        raise SystemExit(f"alloc checksum mismatch: {workload} {values}")
print("alloc checksums OK:", ", ".join(sorted(by_workload)))
PY

echo "=== build/run BenchAsio ==="
if [ "$have_boost" = 1 ]; then
    g++ -std=c++20 -O3 -DNDEBUG -pthread -I"$ROOT" \
        -DBENCH_HAVE_BOOST_ASIO=1 -I"$BOOST_ROOT" \
        "$ROOT/Tests/Bench/BenchAsio.cpp" "$ROOT/allocator.cpp" \
        "$ROOT/mt.cpp" -ldl -o "$OUT/bench_asio"
    ASIO_OUT="$OUT/asio_results.txt"
    : > "$ASIO_OUT"
    for impl in ftl asio; do
        "$OUT/bench_asio" --impl "$impl" --ms 1500 --clients 4 \
            --workers 2 | tee -a "$ASIO_OUT"
    done
else
    echo "SKIP BenchAsio (set BOOST_ROOT to Boost root)"
fi

echo "external compare complete: $OUT"
