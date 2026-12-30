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
#   CXX=g++                           C++ compiler for all variants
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

rm -f "$OUT/stress_core" "$OUT/stress_stl" "$OUT/stress_absl" \
      "$OUT/stress_boost" "$OUT/stress_rust" \
      "$OUT/alloc_ftl" "$OUT/alloc_malloc" "$OUT/alloc_mimalloc" \
      "$OUT/bench_asio"

run_logged() {
    log_file=$1
    shift
    tmp_file="$OUT/.run_logged.$$.tmp"
    rc=0
    if "$@" > "$tmp_file" 2>&1; then
        rc=0
    else
        rc=$?
    fi
    cat "$tmp_file"
    cat "$tmp_file" >> "$log_file"
    rm -f "$tmp_file"
    if [ "$rc" -ne 0 ]; then
        echo "command failed (exit $rc): $*" >&2
        exit "$rc"
    fi
}

run_pinned() {
    log_file=$1
    shift
    if [ -n "$CPU" ] && command -v taskset >/dev/null 2>&1; then
        run_logged "$log_file" taskset -c "$CPU" "$@"
    else
        run_logged "$log_file" "$@"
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

have_rust=0
if command -v "$RUSTC_BIN" >/dev/null 2>&1; then
    have_rust=1
fi

echo "=== build StressCompare variants ==="
"$CXX" -std=c++20 -O3 -DNDEBUG -fno-exceptions -fno-rtti -I"$ROOT" \
    -DSTRESS_VARIANT_CORE -DSTRESS_LABEL='"ftl_core"' \
    "$ROOT/Tests/StressCompare.cpp" "$ROOT/allocator.cpp" "$ROOT/mt.cpp" \
    -pthread -ldl -o "$OUT/stress_core"
"$CXX" -std=c++20 -O3 -DNDEBUG -I"$ROOT" \
    -DSTRESS_VARIANT_STL -DSTRESS_LABEL='"stl_release"' \
    "$ROOT/Tests/StressCompare.cpp" -pthread -o "$OUT/stress_stl"
stress_expected="core stl"
if [ "$have_absl" = 1 ]; then
    "$CXX" -std=c++20 -O3 -DNDEBUG -I"$ROOT" $ABSL_INC \
        -DSTRESS_VARIANT_ABSL -DSTRESS_LABEL='"absl_release"' \
        "$ROOT/Tests/StressCompare.cpp" $ABSL_LIBS -pthread \
        -o "$OUT/stress_absl"
    stress_expected="$stress_expected absl"
else
    echo "SKIP absl StressCompare (set ABSL_PREFIX to installed Abseil)"
fi
if [ "$have_boost" = 1 ]; then
    "$CXX" -std=c++20 -O3 -DNDEBUG -I"$ROOT" -I"$BOOST_ROOT" \
        -DSTRESS_VARIANT_BOOST -DSTRESS_LABEL='"boost_release"' \
        "$ROOT/Tests/StressCompare.cpp" -pthread -o "$OUT/stress_boost"
    stress_expected="$stress_expected boost"
else
    echo "SKIP boost StressCompare (set BOOST_ROOT to Boost root)"
fi
if [ "$have_rust" = 1 ]; then
    "$RUSTC_BIN" -O "$ROOT/Tests/StressCompare.rs" -o "$OUT/stress_rust"
    stress_expected="$stress_expected rust"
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
        run_pinned "$STRESS_OUT" "$bin" "$TRIALS"
    fi
done
python3 - "$STRESS_OUT" "$stress_expected" <<'PY'
import re, sys
path = sys.argv[1]
expected_tags = sys.argv[2].split()
label_for_tag = {
    "core": "ftl_core",
    "stl": "stl_release",
    "absl": "absl_release",
    "boost": "boost_release",
    "rust": "rust_release",
}
expected = {
    "entity_sim": "0x5c5f339f720a7864",
    "command_parse": "0x8066daf0abfd7fed",
    "vector_churn": "0x175db760ea74ce03",
    "map_churn": "0xf9f46d5419f065c0",
}
required_workloads = set(expected)
expected_labels = {label_for_tag[tag] for tag in expected_tags}
seen = {}
counts = {}
for line in open(path):
    m = re.search(r"label=(\S+) workload=(\S+).*checksum=(0x[0-9a-f]+)", line)
    if m:
        label, workload, checksum = m.groups()
        if label not in expected_labels:
            raise SystemExit(f"unexpected label: {label}")
        if workload not in expected:
            raise SystemExit(f"unexpected workload: {label} {workload}")
        if checksum != expected[workload]:
            raise SystemExit(f"checksum mismatch: {label} {workload} {checksum}")
        seen.setdefault(label, set()).add(workload)
        counts[label] = counts.get(label, 0) + 1
if not expected_labels:
    raise SystemExit("no expected stress labels")
for label in sorted(expected_labels):
    missing = required_workloads - seen.get(label, set())
    if missing:
        raise SystemExit(f"missing workloads for {label}: {sorted(missing)}")
    if counts.get(label) != len(required_workloads):
        raise SystemExit(f"unexpected line count for {label}: {counts.get(label)}")
print("stress checksums OK:", ", ".join(sorted(seen)))
PY

echo "=== build BenchAlloc variants ==="
"$CXX" -std=c++20 -O3 -DNDEBUG -I"$ROOT" -DALLOC_VARIANT_FTL \
    -DALLOC_LABEL='"ftl_mt"' "$ROOT/Tests/Bench/BenchAlloc.cpp" \
    "$ROOT/allocator.cpp" "$ROOT/mt.cpp" -pthread -ldl -o "$OUT/alloc_ftl"
"$CXX" -std=c++20 -O3 -DNDEBUG -DALLOC_VARIANT_MALLOC \
    -DALLOC_LABEL='"libc_malloc"' "$ROOT/Tests/Bench/BenchAlloc.cpp" \
    -o "$OUT/alloc_malloc"
alloc_expected="ftl malloc"
if [ "$have_mi" = 1 ]; then
    "$CXX" -std=c++20 -O3 -DNDEBUG -DALLOC_VARIANT_MIMALLOC \
        -DALLOC_LABEL='"mimalloc"' $MI_INC "$ROOT/Tests/Bench/BenchAlloc.cpp" \
        "$MI_LIB" -pthread -o "$OUT/alloc_mimalloc"
    alloc_expected="$alloc_expected mimalloc"
else
    echo "SKIP mimalloc BenchAlloc (set MIMALLOC_ROOT)"
fi

echo "=== run BenchAlloc variants ==="
ALLOC_OUT="$OUT/alloc_results.txt"
: > "$ALLOC_OUT"
for tag in ftl malloc mimalloc; do
    bin="$OUT/alloc_$tag"
    if [ -x "$bin" ]; then
        run_pinned "$ALLOC_OUT" "$bin" "$TRIALS"
    fi
done
python3 - "$ALLOC_OUT" "$alloc_expected" <<'PY'
import re, sys
label_for_tag = {
    "ftl": "ftl_mt",
    "malloc": "libc_malloc",
    "mimalloc": "mimalloc",
}
expected_labels = {label_for_tag[tag] for tag in sys.argv[2].split()}
required_workloads = {"batch_churn", "single_churn"}
expected_checksums = {
    "batch_churn": "0x0488beb90ab0fd26",
    "single_churn": "0x956328f8bd23e470",
}
seen = {}
workload_checksums = {}
counts = {}
for line in open(sys.argv[1]):
    m = re.search(r"label=(\S+) workload=(\S+).*checksum=(0x[0-9a-f]+)", line)
    if m:
        label, workload, checksum = m.groups()
        if label not in expected_labels:
            raise SystemExit(f"unexpected alloc label: {label}")
        if workload not in required_workloads:
            raise SystemExit(f"unexpected alloc workload: {label} {workload}")
        if checksum != expected_checksums[workload]:
            raise SystemExit(
                f"alloc checksum mismatch: {label} {workload} "
                f"got={checksum} expected={expected_checksums[workload]}")
        workload_checksums.setdefault(workload, set()).add(checksum)
        seen.setdefault(label, set()).add(workload)
        counts[label] = counts.get(label, 0) + 1
for workload, values in workload_checksums.items():
    if len(values) != 1:
        raise SystemExit(f"alloc checksum mismatch across variants: {workload} {values}")
for label in sorted(expected_labels):
    missing = required_workloads - seen.get(label, set())
    if missing:
        raise SystemExit(f"missing alloc workloads for {label}: {sorted(missing)}")
    if counts.get(label) != len(required_workloads):
        raise SystemExit(f"unexpected alloc line count for {label}: {counts.get(label)}")
print("alloc checksums OK:", ", ".join(sorted(seen)))
PY

echo "=== build/run BenchAsio ==="
if [ "$have_boost" = 1 ]; then
    "$CXX" -std=c++20 -O3 -DNDEBUG -pthread -I"$ROOT" \
        -DBENCH_HAVE_BOOST_ASIO=1 -I"$BOOST_ROOT" \
        "$ROOT/Tests/Bench/BenchAsio.cpp" "$ROOT/allocator.cpp" \
        "$ROOT/mt.cpp" -ldl -o "$OUT/bench_asio"
    ASIO_OUT="$OUT/asio_results.txt"
    : > "$ASIO_OUT"
    for config in 4:2 8:4; do
        asio_clients=${config%%:*}
        asio_workers=${config##*:}
        for impl in ftl asio; do
            trial=1
            while [ "$trial" -le 3 ]; do
                run_logged "$ASIO_OUT" "$OUT/bench_asio" --impl "$impl" \
                    --ms 1500 --clients "$asio_clients" --workers "$asio_workers"
                trial=$((trial + 1))
            done
        done
    done
    python3 - "$ASIO_OUT" "$OUT/asio_summary.txt" <<'PY'
import re, statistics, sys
results_path, summary_path = sys.argv[1], sys.argv[2]
pattern = re.compile(
    r"impl=(\S+) backend=\S+ workers=(\d+) clients=(\d+) ms=\d+ "
    r"requests=(\d+) errors=(\d+) rps=(\d+) checksum=(0x[0-9a-f]+)")
rows = []
for line in open(results_path):
    m = pattern.search(line)
    if m:
        impl, workers, clients, requests, errors, rps, checksum = m.groups()
        rows.append((impl, int(clients), int(workers), int(requests),
                     int(errors), int(rps), checksum))
if len(rows) != 12:
    raise SystemExit(f"expected 12 asio result rows, got {len(rows)}")
expected_checksum = "0xd6ce69e12164b29d"
for impl, clients, workers, requests, errors, rps, checksum in rows:
    if checksum != expected_checksum:
        raise SystemExit(
            f"asio checksum mismatch: impl={impl} clients={clients} "
            f"workers={workers} got={checksum} expected={expected_checksum}")
checksums = {row[6] for row in rows}
if checksums != {expected_checksum}:
    raise SystemExit(f"asio checksum mismatch across rows: {sorted(checksums)}")
for impl, clients, workers, requests, errors, rps, checksum in rows:
    if errors != 0:
        raise SystemExit(
            f"asio errors={errors}: impl={impl} clients={clients} workers={workers}")
    if requests <= 0 or rps <= 0:
        raise SystemExit(
            f"asio empty result: impl={impl} clients={clients} workers={workers}")
groups = {}
for impl, clients, workers, requests, errors, rps, checksum in rows:
    groups.setdefault((impl, clients, workers), []).append(rps)
expected_keys = {(impl, clients, workers)
                 for impl in ("ftl", "asio")
                 for clients, workers in ((4, 2), (8, 4))}
if set(groups) != expected_keys:
    raise SystemExit(f"asio unexpected groups: {sorted(groups)}")
for key, values in groups.items():
    if len(values) != 3:
        raise SystemExit(f"asio expected 3 trials for {key}, got {len(values)}")
summary = []
medians = {}
for impl in ("ftl", "asio"):
    for clients, workers in ((4, 2), (8, 4)):
        values = sorted(groups[(impl, clients, workers)])
        median = statistics.median(values)
        medians[(impl, clients, workers)] = median
        summary.append(
            f"ASIO_MEDIAN impl={impl} clients={clients} workers={workers} "
            f"trials=3 median_rps={median:.0f} min_rps={values[0]} "
            f"max_rps={values[-1]} samples={','.join(str(v) for v in values)}")
for clients, workers in ((4, 2), (8, 4)):
    ratio = medians[("asio", clients, workers)] / medians[("ftl", clients, workers)]
    summary.append(
        f"ASIO_RATIO clients={clients} workers={workers} "
        f"asio_over_ftl={ratio:.3f}")
with open(summary_path, "w") as handle:
    handle.write("\n".join(summary) + "\n")
print("asio errors=0 checksum OK:", next(iter(checksums)))
for line in summary:
    print(line)
PY
else
    echo "SKIP BenchAsio (set BOOST_ROOT to Boost root)"
fi

echo "external compare complete: $OUT"
