#!/bin/sh
# High-load loopback HTTP keep-alive benchmark: FTL reactors vs Boost.Asio.
# Builds Tests/Bench/BenchNetScale.cpp and runs server and client as separate
# processes. Validates every response byte, checks server/client agreement,
# repeats trials interleaved per implementation and prints medians/min-max.
#
# Environment:
#   FTL_NET_OUT=/tmp/ftl-net-scale      build/log directory
#   CXX=g++                             C++20 compiler
#   BOOST_ROOT=/path/to/boost_1_88_0    optional Boost.Asio headers
#   FTL_NET_IMPLS="ftl_epoll asio"      ftl_epoll, ftl_io_uring, asio
#   FTL_NET_CONFIGS="2,4,128,8 4,4,128,4 8,8,1024,1 16,8,512,32"
#                                       each entry: workers,client_threads,
#                                       connections,pipeline
#   FTL_NET_TRIALS=3
#   FTL_NET_MS=1500
#   FTL_NET_WARMUP_MS=700
#   FTL_NET_BLOCK_SIZE=4096
#   FTL_NET_CPUS="0-11:12-23"           optional server:client CPU masks
#   FTL_NET_SERVER_CPUS / FTL_NET_CLIENT_CPUS override the masks
#   FTL_NET_IDLE_CHECK=1                check idle server CPU is under 1%
#   FTL_NET_IDLE_CHECK=0                disable the idle check
#
# Flags override environment: --impl, --configs, --trials, --ms, --warmup-ms,
# --block-size, --server-cpus, --client-cpus, --out, --no-idle-check.

set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
OUT=${FTL_NET_OUT:-${TMPDIR:-/tmp}/ftl-net-scale}
CXX=${CXX:-g++}
BOOST_ROOT=${BOOST_ROOT:-}
IMPLS=${FTL_NET_IMPLS:-}
CONFIGS=${FTL_NET_CONFIGS:-"2,4,128,8 4,4,128,4 8,8,1024,1 16,8,512,32"}
TRIALS=${FTL_NET_TRIALS:-3}
MEASURE_MS=${FTL_NET_MS:-1500}
WARMUP_MS=${FTL_NET_WARMUP_MS:-700}
BLOCK_SIZE=${FTL_NET_BLOCK_SIZE:-4096}
SERVER_CPUS=${FTL_NET_SERVER_CPUS:-}
CLIENT_CPUS=${FTL_NET_CLIENT_CPUS:-}
IDLE_CHECK=${FTL_NET_IDLE_CHECK:-1}

if [ -n "${FTL_NET_CPUS:-}" ]; then
    case "$FTL_NET_CPUS" in
        *:*)
            SERVER_CPUS=${FTL_NET_CPUS%%:*}
            CLIENT_CPUS=${FTL_NET_CPUS#*:}
            ;;
        *)
            if [ -z "$SERVER_CPUS" ]; then
                SERVER_CPUS=$FTL_NET_CPUS
            fi
            ;;
    esac
fi

while [ $# -gt 0 ]; do
    case "$1" in
        --impl)
            [ $# -ge 2 ] || { echo "--impl needs a value" >&2; exit 2; }
            IMPLS=$2
            shift 2
            ;;
        --configs)
            [ $# -ge 2 ] || { echo "--configs needs a value" >&2; exit 2; }
            CONFIGS=$2
            shift 2
            ;;
        --trials)
            [ $# -ge 2 ] || { echo "--trials needs a value" >&2; exit 2; }
            TRIALS=$2
            shift 2
            ;;
        --ms)
            [ $# -ge 2 ] || { echo "--ms needs a value" >&2; exit 2; }
            MEASURE_MS=$2
            shift 2
            ;;
        --warmup-ms)
            [ $# -ge 2 ] || { echo "--warmup-ms needs a value" >&2; exit 2; }
            WARMUP_MS=$2
            shift 2
            ;;
        --block-size)
            [ $# -ge 2 ] || { echo "--block-size needs a value" >&2; exit 2; }
            BLOCK_SIZE=$2
            shift 2
            ;;
        --server-cpus)
            [ $# -ge 2 ] || { echo "--server-cpus needs a value" >&2; exit 2; }
            SERVER_CPUS=$2
            shift 2
            ;;
        --client-cpus)
            [ $# -ge 2 ] || { echo "--client-cpus needs a value" >&2; exit 2; }
            CLIENT_CPUS=$2
            shift 2
            ;;
        --out)
            [ $# -ge 2 ] || { echo "--out needs a value" >&2; exit 2; }
            OUT=$2
            shift 2
            ;;
        --no-idle-check)
            IDLE_CHECK=0
            shift
            ;;
        --help|-h)
            sed -n '2,30p' "$0"
            exit 0
            ;;
        *)
            echo "unknown argument: $1" >&2
            exit 2
            ;;
    esac
done

is_uint() {
    case "$1" in
        ''|*[!0-9]*) return 1 ;;
        *) return 0 ;;
    esac
}

is_uint "$TRIALS" && [ "$TRIALS" -ge 1 ] || { echo "invalid trials" >&2; exit 2; }
is_uint "$MEASURE_MS" && [ "$MEASURE_MS" -ge 100 ] || { echo "invalid ms" >&2; exit 2; }
is_uint "$WARMUP_MS" || { echo "invalid warmup-ms" >&2; exit 2; }
is_uint "$BLOCK_SIZE" && [ "$BLOCK_SIZE" -ge 256 ] && [ "$BLOCK_SIZE" -le 65536 ] || {
    echo "invalid block-size" >&2
    exit 2
}

mkdir -p "$OUT"
BIN="$OUT/bench_net_scale"

HAVE_BOOST=0
BOOST_FLAGS=""
if [ -n "$BOOST_ROOT" ]; then
    if [ -f "$BOOST_ROOT/boost/asio.hpp" ]; then
        HAVE_BOOST=1
        BOOST_FLAGS="-DBENCH_HAVE_BOOST_ASIO=1 -I$BOOST_ROOT"
    else
        echo "warning: $BOOST_ROOT/boost/asio.hpp not found; building FTL only" >&2
    fi
elif [ -f /usr/include/boost/asio.hpp ]; then
    HAVE_BOOST=1
    BOOST_FLAGS="-DBENCH_HAVE_BOOST_ASIO=1"
fi

if [ -z "$IMPLS" ]; then
    if [ "$HAVE_BOOST" -eq 1 ]; then
        IMPLS="ftl_epoll asio"
    else
        IMPLS="ftl_epoll"
    fi
fi
IMPLS=$(printf '%s' "$IMPLS" | tr ',;' '  ')
CONFIGS=$(printf '%s' "$CONFIGS" | tr ';' ' ')

for impl in $IMPLS; do
    case "$impl" in
        ftl_epoll|ftl_io_uring) ;;
        asio)
            if [ "$HAVE_BOOST" -ne 1 ]; then
                echo "asio requested but Boost.Asio headers are unavailable (set BOOST_ROOT)" >&2
                exit 2
            fi
            ;;
        *)
            echo "unknown impl: $impl" >&2
            exit 2
            ;;
    esac
done

echo "BUILD bin=$BIN impls=$IMPLS boost=$HAVE_BOOST"
# shellcheck disable=SC2086
"$CXX" -std=c++20 -O3 -DNDEBUG -pthread -I"$ROOT" $BOOST_FLAGS \
    "$ROOT/Tests/Bench/BenchNetScale.cpp" "$ROOT/allocator.cpp" \
    "$ROOT/mt.cpp" -ldl -o "$BIN"

rm -rf "$OUT/groups" "$OUT/keys.txt" "$OUT/results.txt"
mkdir -p "$OUT/groups"
: > "$OUT/keys.txt"
: > "$OUT/results.txt"

HZ=$(getconf CLK_TCK 2>/dev/null || echo 100)
CHECKSUM=""
SERVER_PID=0
SERVER_PORT=""

now_ns() {
    date +%s%N
}

cpu_ticks() {
    pid=$1
    if [ ! -r "/proc/$pid/stat" ]; then
        echo 0
        return
    fi
    stat_line=$(cat "/proc/$pid/stat" 2>/dev/null || echo "")
    prop=${stat_line#*) }
    # shellcheck disable=SC2086
    set -- $prop
    if [ $# -lt 13 ]; then
        echo 0
        return
    fi
    echo $(( ${12} + ${13} ))
}

field() {
    line=$1
    key=$2
    printf '%s\n' "$line" | tr ' ' '\n' | sed -n "s/^$key=//p" | head -n 1
}

start_server() {
    s_impl=$1
    s_workers=$2
    s_conns=$3
    s_block=$4
    s_pipe=$5
    s_cpus=$6
    s_log=$7
    : > "$s_log"
    set -- "$BIN" server --impl "$s_impl" --workers "$s_workers" \
        --max-conns "$s_conns" --block-size "$s_block" --pipeline "$s_pipe"
    if [ -n "$s_cpus" ]; then
        if command -v taskset >/dev/null 2>&1; then
            set -- taskset -c "$s_cpus" "$@"
        else
            set -- "$@" --affinity "$s_cpus"
        fi
    fi
    "$@" >"$s_log" 2>&1 &
    SERVER_PID=$!
}

wait_server_port() {
    w_log=$1
    w_pid=$2
    w_i=0
    SERVER_PORT=""
    while [ "$w_i" -lt 500 ]; do
        SERVER_PORT=$(sed -n 's/^PORT=\([0-9][0-9]*\).*/\1/p' \
            "$w_log" 2>/dev/null | head -n 1)
        if [ -n "$SERVER_PORT" ]; then
            return 0
        fi
        if ! kill -0 "$w_pid" 2>/dev/null; then
            return 1
        fi
        sleep 0.02
        w_i=$((w_i + 1))
    done
    return 1
}

stop_server() {
    stop_pid=$1
    if kill -0 "$stop_pid" 2>/dev/null; then
        kill -TERM "$stop_pid" 2>/dev/null || true
    fi
    stop_rc=0
    wait "$stop_pid" 2>/dev/null || stop_rc=$?
    return "$stop_rc"
}

run_idle_check() {
    i_impl=$1
    i_log="$OUT/idle_${i_impl}.log"
    start_server "$i_impl" 2 16 4096 1 "" "$i_log"
    if ! wait_server_port "$i_log" "$SERVER_PID"; then
        cat "$i_log" >&2
        stop_server "$SERVER_PID" || true
        echo "FAIL idle check: server failed to start for $i_impl" >&2
        exit 1
    fi
    sleep 0.1
    i_t0=$(cpu_ticks "$SERVER_PID")
    i_n0=$(now_ns)
    sleep 0.6
    i_t1=$(cpu_ticks "$SERVER_PID")
    i_n1=$(now_ns)
    stop_server "$SERVER_PID" || true
    i_dt=$((i_t1 - i_t0))
    i_ns=$((i_n1 - i_n0))
    i_cpu=$(awk -v dt="$i_dt" -v hz="$HZ" -v ns="$i_ns" \
        'BEGIN { if (ns <= 0) print "100.000"; else printf "%.3f", dt / hz / (ns / 1000000000) * 100 }')
    echo "IDLE impl=$i_impl ticks=$i_dt cpu_pct=$i_cpu"
    if [ "$i_dt" -ne 0 ]; then
        echo "FAIL idle check: $i_impl used $i_dt ticks in ${i_ns}ns ($i_cpu%)" >&2
        exit 1
    fi
}

if [ "$IDLE_CHECK" -eq 1 ]; then
    for impl in $IMPLS; do
        run_idle_check "$impl"
    done
fi

median_min_max() {
    m_file=$1
    m_fmt=$2
    if [ ! -s "$m_file" ]; then
        echo "nan nan nan"
        return
    fi
    sort -n "$m_file" | awk -v fmt="$m_fmt" '
        { a[NR] = $1 }
        END {
            if (NR == 0) { print "nan nan nan"; exit }
            n = NR
            if (n % 2 == 1) med = a[(n + 1) / 2]
            else med = (a[n / 2] + a[n / 2 + 1]) / 2
            printf(fmt, med); printf(" ")
            printf(fmt, a[1]); printf(" ")
            printf(fmt, a[n]); printf("\n")
        }'
}

median_value() {
    m_file=$1
    m_fmt=$2
    median_min_max "$m_file" "$m_fmt" | awk '{print $1}'
}

trial=1
while [ "$trial" -le "$TRIALS" ]; do
    if [ $((trial % 2)) -eq 0 ]; then
        RUN_IMPLS=$(printf '%s\n' $IMPLS | awk '
            { a[NR] = $0 }
            END { for (i = NR; i >= 1; --i) printf "%s%s", a[i], (i > 1 ? " " : "") }')
    else
        RUN_IMPLS=$IMPLS
    fi
    for cfg in $CONFIGS; do
        old_ifs=$IFS
        IFS=,
        # shellcheck disable=SC2086
        set -- $cfg
        IFS=$old_ifs
        if [ $# -ne 4 ]; then
            echo "invalid config: $cfg" >&2
            exit 2
        fi
        cfg_workers=$1
        cfg_ct=$2
        cfg_conns=$3
        cfg_pipe=$4
        if ! is_uint "$cfg_workers" || ! is_uint "$cfg_ct" ||
           ! is_uint "$cfg_conns" || ! is_uint "$cfg_pipe" ||
           [ "$cfg_workers" -lt 1 ] || [ "$cfg_ct" -lt 1 ] ||
           [ "$cfg_conns" -lt "$cfg_ct" ] || [ "$cfg_pipe" -lt 1 ] ||
           [ "$cfg_pipe" -gt 128 ]; then
            echo "invalid config values: $cfg" >&2
            exit 2
        fi

        for impl in $RUN_IMPLS; do
            slog="$OUT/server_${impl}_${trial}_${cfg_workers}_${cfg_ct}_${cfg_conns}_${cfg_pipe}.log"
            cli_out="$OUT/client.out"
            cli_err="$OUT/client.err"
            start_server "$impl" "$cfg_workers" "$cfg_conns" \
                "$BLOCK_SIZE" "$cfg_pipe" "$SERVER_CPUS" "$slog"
            if ! wait_server_port "$slog" "$SERVER_PID"; then
                echo "FAIL: server did not start: $impl cfg=$cfg" >&2
                cat "$slog" >&2 || true
                stop_server "$SERVER_PID" || true
                exit 1
            fi
            port=$SERVER_PORT
            spid=$SERVER_PID
            srv_ticks0=$(cpu_ticks "$spid")
            wall0=$(now_ns)
            set -- "$BIN" client --port "$port" --connections "$cfg_conns" \
                --client-threads "$cfg_ct" --pipeline "$cfg_pipe" \
                --block-size "$BLOCK_SIZE" --warmup-ms "$WARMUP_MS" \
                --ms "$MEASURE_MS"
            if [ -n "$CLIENT_CPUS" ]; then
                if command -v taskset >/dev/null 2>&1; then
                    set -- taskset -c "$CLIENT_CPUS" "$@"
                else
                    set -- "$@" --affinity "$CLIENT_CPUS"
                fi
            fi
            cli_rc=0
            "$@" >"$cli_out" 2>"$cli_err" || cli_rc=$?
            wall1=$(now_ns)
            srv_ticks1=$(cpu_ticks "$spid")
            srv_rc=0
            stop_server "$spid" || srv_rc=$?
            if [ "$cli_rc" -ne 0 ]; then
                echo "FAIL: client rc=$cli_rc impl=$impl trial=$trial cfg=$cfg" >&2
                cat "$cli_out" >&2 || true
                cat "$cli_err" >&2 || true
                cat "$slog" >&2 || true
                exit 1
            fi
            if [ "$srv_rc" -ne 0 ]; then
                echo "FAIL: server rc=$srv_rc impl=$impl trial=$trial cfg=$cfg" >&2
                cat "$slog" >&2 || true
                exit 1
            fi
            cline=$(grep '^NET_CLIENT ' "$cli_out" | tail -n 1 || true)
            sline=$(grep '^SERVER ' "$slog" | tail -n 1 || true)
            if [ -z "$cline" ] || [ -z "$sline" ]; then
                echo "FAIL: missing result line impl=$impl trial=$trial cfg=$cfg" >&2
                cat "$cli_out" >&2 || true
                cat "$slog" >&2 || true
                exit 1
            fi
            c_requests=$(field "$cline" requests)
            c_validated=$(field "$cline" validated)
            c_total=$(field "$cline" total_requests)
            c_errors=$(field "$cline" errors)
            c_connect=$(field "$cline" connect_fail)
            c_bytes_rx=$(field "$cline" bytes_rx)
            c_bytes_raw=$(field "$cline" bytes_rx_raw)
            c_bytes_tx=$(field "$cline" bytes_tx)
            c_checksum=$(field "$cline" checksum)
            c_rps=$(field "$cline" rps)
            c_cpu=$(field "$cline" cpu_pct)
            c_p50=$(field "$cline" p50_us)
            c_p99=$(field "$cline" p99_us)
            s_requests=$(field "$sline" requests)
            s_bytes_read=$(field "$sline" bytes_read)
            s_bytes_written=$(field "$sline" bytes_written)
            s_errors=$(field "$sline" errors)
            s_dropped=$(field "$sline" dropped)
            s_timeouts=$(field "$sline" timeouts)
            s_backpressure=$(field "$sline" backpressure)
            s_pool=$(field "$sline" pool_exhausted)
            s_fallback=$(field "$sline" fallback)

            if [ "$c_errors" -ne 0 ] || [ "$c_connect" -ne 0 ]; then
                echo "FAIL: client errors=$c_errors connect_fail=$c_connect impl=$impl trial=$trial cfg=$cfg" >&2
                cat "$cli_out" >&2
                exit 1
            fi
            if [ "$c_requests" -le 0 ] || [ "$c_validated" -ne "$c_requests" ]; then
                echo "FAIL: client validation mismatch impl=$impl trial=$trial cfg=$cfg" >&2
                cat "$cli_out" >&2
                exit 1
            fi
            if [ "$c_bytes_rx" -ne $((64 * c_requests)) ]; then
                echo "FAIL: client bytes_rx=$c_bytes_rx != 64*requests impl=$impl trial=$trial cfg=$cfg" >&2
                exit 1
            fi
            if [ "$c_bytes_raw" -lt "$c_bytes_rx" ] ||
               [ $((c_bytes_raw - c_bytes_rx)) -ge $((64 * cfg_conns)) ]; then
                echo "FAIL: client raw bytes mismatch raw=$c_bytes_raw valid=$c_bytes_rx impl=$impl trial=$trial cfg=$cfg" >&2
                exit 1
            fi
            if [ "$c_bytes_tx" -le 0 ]; then
                echo "FAIL: client bytes_tx=0 impl=$impl trial=$trial cfg=$cfg" >&2
                exit 1
            fi
            if [ -z "$CHECKSUM" ]; then
                CHECKSUM=$c_checksum
            elif [ "$CHECKSUM" != "$c_checksum" ]; then
                echo "FAIL: checksum mismatch have=$CHECKSUM got=$c_checksum impl=$impl trial=$trial cfg=$cfg" >&2
                exit 1
            fi
            if [ "$s_errors" -ne 0 ] || [ "$s_dropped" -ne 0 ] ||
               [ "$s_timeouts" -ne 0 ] || [ "$s_backpressure" -ne 0 ] ||
               [ "$s_pool" -ne 0 ] || [ "$s_fallback" -ne 0 ]; then
                echo "FAIL: server errors impl=$impl trial=$trial cfg=$cfg line=$sline" >&2
                exit 1
            fi
            if [ "$s_requests" -lt "$c_total" ]; then
                echo "FAIL: server requests=$s_requests < client total=$c_total impl=$impl trial=$trial cfg=$cfg" >&2
                exit 1
            fi
            max_diff=$((cfg_conns * cfg_pipe + cfg_conns + 64))
            if [ $((s_requests - c_total)) -gt "$max_diff" ]; then
                echo "FAIL: server/client request gap $((s_requests - c_total)) > $max_diff impl=$impl trial=$trial cfg=$cfg" >&2
                exit 1
            fi
            if [ "$s_bytes_read" -lt $((51 * s_requests)) ] ||
               [ $((s_bytes_read - 51 * s_requests)) -ge $((51 * cfg_conns)) ]; then
                echo "FAIL: server bytes_read=$s_bytes_read requests=$s_requests impl=$impl trial=$trial cfg=$cfg" >&2
                exit 1
            fi
            if [ "$s_bytes_written" -lt $((64 * c_total)) ] ||
               [ "$s_bytes_written" -gt $((64 * s_requests)) ]; then
                echo "FAIL: server bytes_written=$s_bytes_written client_total=$c_total server_requests=$s_requests impl=$impl trial=$trial cfg=$cfg" >&2
                exit 1
            fi
            srv_cpu=$(awk -v dt=$((srv_ticks1 - srv_ticks0)) -v hz="$HZ" \
                -v ns=$((wall1 - wall0)) \
                'BEGIN { if (ns <= 0) print "0.0"; else printf "%.1f", dt / hz / (ns / 1000000000) * 100 }')
            key="${impl}_${cfg_workers}_${cfg_ct}_${cfg_conns}_${cfg_pipe}"
            if ! grep -qxF "$key" "$OUT/keys.txt"; then
                echo "$key" >> "$OUT/keys.txt"
            fi
            echo "$c_rps" >> "$OUT/groups/rps_${key}.txt"
            echo "$srv_cpu" >> "$OUT/groups/scpu_${key}.txt"
            echo "$c_cpu" >> "$OUT/groups/ccpu_${key}.txt"
            echo "$c_p50" >> "$OUT/groups/p50_${key}.txt"
            echo "$c_p99" >> "$OUT/groups/p99_${key}.txt"
            tline="TRIAL impl=$impl config=$cfg_workers,$cfg_ct,$cfg_conns,$cfg_pipe trial=$trial rps=$c_rps requests=$c_requests total_requests=$c_total server_requests=$s_requests errors=$c_errors checksum=$c_checksum server_cpu_pct=$srv_cpu client_cpu_pct=$c_cpu p50_us=$c_p50 p99_us=$c_p99"
            echo "$tline"
            echo "$tline" >> "$OUT/results.txt"
        done
    done
    trial=$((trial + 1))
done

for impl in $IMPLS; do
    for cfg in $CONFIGS; do
        old_ifs=$IFS
        IFS=,
        # shellcheck disable=SC2086
        set -- $cfg
        IFS=$old_ifs
        cfg_workers=$1
        cfg_ct=$2
        cfg_conns=$3
        cfg_pipe=$4
        key="${impl}_${cfg_workers}_${cfg_ct}_${cfg_conns}_${cfg_pipe}"
        rps_mm=$(median_min_max "$OUT/groups/rps_${key}.txt" "%.0f")
        scpu_mm=$(median_min_max "$OUT/groups/scpu_${key}.txt" "%.1f")
        ccpu_mm=$(median_min_max "$OUT/groups/ccpu_${key}.txt" "%.1f")
        p50_mm=$(median_min_max "$OUT/groups/p50_${key}.txt" "%.2f")
        p99_mm=$(median_min_max "$OUT/groups/p99_${key}.txt" "%.2f")
        set -- $rps_mm
        rps_med=$1; rps_min=$2; rps_max=$3
        set -- $scpu_mm
        scpu_med=$1
        set -- $ccpu_mm
        ccpu_med=$1
        set -- $p50_mm
        p50_med=$1
        set -- $p99_mm
        p99_med=$1
        echo "SUMMARY impl=$impl config=$cfg_workers,$cfg_ct,$cfg_conns,$cfg_pipe trials=$TRIALS median_rps=$rps_med min_rps=$rps_min max_rps=$rps_max median_server_cpu_pct=$scpu_med median_client_cpu_pct=$ccpu_med median_p50_us=$p50_med median_p99_us=$p99_med errors=0 checksum=$CHECKSUM"
    done
done

if [ "$HAVE_BOOST" -eq 1 ] && printf '%s\n' $IMPLS | grep -qx 'asio'; then
    for ftl_impl in $IMPLS; do
        case "$ftl_impl" in
            ftl_epoll|ftl_io_uring) ;;
            *) continue ;;
        esac
        for cfg in $CONFIGS; do
            old_ifs=$IFS
            IFS=,
            # shellcheck disable=SC2086
            set -- $cfg
            IFS=$old_ifs
            cfg_workers=$1
            cfg_ct=$2
            cfg_conns=$3
            cfg_pipe=$4
            fkey="${ftl_impl}_${cfg_workers}_${cfg_ct}_${cfg_conns}_${cfg_pipe}"
            akey="asio_${cfg_workers}_${cfg_ct}_${cfg_conns}_${cfg_pipe}"
            frps=$(median_value "$OUT/groups/rps_${fkey}.txt" "%.0f")
            arps=$(median_value "$OUT/groups/rps_${akey}.txt" "%.0f")
            ratio=$(awk -v a="$arps" -v f="$frps" \
                'BEGIN { if (f > 0) printf "%.3f", a / f; else print "nan" }')
            echo "RATIO config=$cfg_workers,$cfg_ct,$cfg_conns,$cfg_pipe ftl=$ftl_impl asio_over_ftl=$ratio"
        done
    done
fi

echo "net scale complete: $OUT"
