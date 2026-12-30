#!/bin/sh
# Run the MinGW benchmark executables under Wine with per-target timeouts and logs.
# This is a compatibility/order-of-magnitude probe, not a native Windows benchmark.
#
# Environment:
#   FTL_WINE_BENCH_DIR=/path/to/build-wine   directory containing *bench*.exe (default: build-wine)
#   WINE=wine                                Wine launcher
#   WINEPATH=C:\path\to\mingw\bin            optional DLL search path if DLLs are not next to exes
#   WINEDEBUG=-all                           Wine debug mask
#   FTL_WINE_LOG_DIR=/path/to/logs           log directory (default: $FTL_WINE_BENCH_DIR/wine-logs)
#   FTL_WINE_TRIALS=3                        trials for torture/extreme targets
#   FTL_WINE_REACTOR_MS=500                  reactor_bench measure window (ms)
#   FTL_WINE_TARGETS="math_bench copy_bench" optional space-separated target allowlist

set -u

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
DIR=${FTL_WINE_BENCH_DIR:-"$ROOT/build-wine"}
case $DIR in
    /*) ;;
    *) DIR="$PWD/$DIR" ;;
esac
WINE=${WINE:-wine}
export WINEDEBUG=${WINEDEBUG:--all}
if [ -n "${WINEPATH:-}" ]; then
    export WINEPATH
fi
LOGS=${FTL_WINE_LOG_DIR:-"$DIR/wine-logs"}
case $LOGS in
    /*) ;;
    *) LOGS="$PWD/$LOGS" ;;
esac
TRIALS=${FTL_WINE_TRIALS:-3}
REACTOR_MS=${FTL_WINE_REACTOR_MS:-500}
TARGETS=${FTL_WINE_TARGETS:-}

if [ ! -d "$DIR" ]; then
    echo "error: benchmark directory not found: $DIR" >&2
    exit 2
fi
mkdir -p "$LOGS"
SUMMARY="$LOGS/summary.tsv"
printf 'target\tstatus\texit\tduration\tlog\n' > "$SUMMARY"

missing_dll=0
for dll in libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll libatomic-1.dll; do
    if [ ! -f "$DIR/$dll" ] && [ -z "${WINEPATH:-}" ]; then
        echo "warning: $dll not found in $DIR (copy MinGW runtime DLLs or set WINEPATH)" >&2
        missing_dll=1
    fi
done
if [ "$missing_dll" -ne 0 ]; then
    echo "warning: missing runtime DLLs; Wine may fail to start some executables" >&2
fi

failures=0
run_bench() {
    name=$1
    limit=$2
    shift 2
    if [ -n "$TARGETS" ]; then
        case " $TARGETS " in
            *" $name "*) ;;
            *) return 0 ;;
        esac
    fi
    if [ ! -f "$DIR/$name.exe" ]; then
        printf '%s\tSKIP\t-\t0s\t-\n' "$name" >> "$SUMMARY"
        echo "[SKIP] $name.exe not found"
        return 0
    fi
    start=$(date +%s)
    ( cd "$DIR" && timeout "${limit}s" "$WINE" "$name.exe" "$@" ) > "$LOGS/$name.log" 2>&1
    code=$?
    end=$(date +%s)
    elapsed=$((end - start))
    case $code in
        0) status=OK ;;
        124) status=TIMEOUT ;;
        137) status=TIMEOUT ;;
        *) status="FAIL($code)" ;;
    esac
    if [ "$status" != "OK" ]; then
        failures=$((failures + 1))
    fi
    printf '%s\t%s\t%s\t%ss\t%s\n' "$name" "$status" "$code" "${elapsed}" "$LOGS/$name.log" >> "$SUMMARY"
    echo "[$status] $name (${elapsed}s) log=$LOGS/$name.log"
}

run_bench framework_bench 120
run_bench parallel_bench 180
run_bench math_bench 60
run_bench algorithms_bench 60
run_bench nt_bench 90
run_bench allocator_bench 120
run_bench reactor_bench 120 "$REACTOR_MS"
run_bench mt_bench 90
run_bench copy_bench 120
run_bench crypto_bench 120
run_bench torture_compare_core 90 "$TRIALS"
run_bench torture_compare_stl 90 "$TRIALS"
run_bench extreme_bench 300 --trials "$TRIALS" --allow-few-trials --json "$LOGS/extreme_bench.json"
run_bench extreme_bench_core 300 --trials "$TRIALS" --allow-few-trials --json "$LOGS/extreme_bench_core.json"

echo
cat "$SUMMARY"
if [ "$failures" -ne 0 ]; then
    exit 1
fi
exit 0
