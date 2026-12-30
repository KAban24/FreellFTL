#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
TMPDIR=${TMPDIR:-/tmp/ftl}
mkdir -p "$TMPDIR"

NM_BIN=${NM:-nm}
OBJDUMP_BIN=${OBJDUMP:-objdump}
for TOOL in "$NM_BIN" "$OBJDUMP_BIN"; do
    if ! command -v "$TOOL" >/dev/null 2>&1; then
        echo "FAIL: required audit tool not found: $TOOL" >&2
        exit 1
    fi
done

FORBIDDEN='__cxa_|__dso_handle|_Unwind|__gxx_personality|__static_initialization|_GLOBAL__sub_I|__tls_init|_ZTH|_ZSt|_ZNSt'
INIT_SECTIONS='\.init_array|\.fini_array|\.ctors'
STRICT='-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wcast-align -Wdouble-promotion -Wformat=2 -Werror'

runtime_ops() {
    printf '%s\n' "$1" | \
        grep -E '[[:space:]](_Zn[aw][mj]|_ZdlP|_ZdaP)[A-Za-z0-9_]*$' | \
        grep -v 'N3ftl' || true
}

for ARCHIVE in "$@"; do
    if [ ! -f "$ARCHIVE" ]; then
        echo "FAIL: static library not found: $ARCHIVE" >&2
        exit 1
    fi
    RAW=$("$NM_BIN" -A "$ARCHIVE") || {
        echo "FAIL: nm failed on $ARCHIVE" >&2
        exit 1
    }
    RAW_FILTERED=$(printf '%s\n' "$RAW" | grep -v 'gThreadCachePtr' || true)
    BAD=$(printf '%s\n' "$RAW_FILTERED" | grep -E "$FORBIDDEN" || true)
    OPS=$(runtime_ops "$RAW_FILTERED")
    if [ -n "$BAD$OPS" ]; then
        echo "FAIL: C++ runtime/CRT symbols in $ARCHIVE:" >&2
        [ -n "$BAD" ] && echo "$BAD" >&2
        [ -n "$OPS" ] && echo "$OPS" >&2
        exit 1
    fi
    DEMANGLED=$("$NM_BIN" -AC "$ARCHIVE") || {
        echo "FAIL: nm -C failed on $ARCHIVE" >&2
        exit 1
    }
    DEMANGLED_FILTERED=$(printf '%s\n' "$DEMANGLED" | grep -v 'gThreadCachePtr' || true)
    STD=$(printf '%s\n' "$DEMANGLED_FILTERED" | grep -E 'std::|TLS init function for' || true)
    if [ -n "$STD" ]; then
        echo "FAIL: std:: symbols in $ARCHIVE:" >&2
        echo "$STD" >&2
        exit 1
    fi
    SECTIONS=$("$OBJDUMP_BIN" -h "$ARCHIVE") || {
        echo "FAIL: objdump failed on $ARCHIVE" >&2
        exit 1
    }
    INIT=$(printf '%s\n' "$SECTIONS" | grep -E "$INIT_SECTIONS" || true)
    if [ -n "$INIT" ]; then
        echo "FAIL: static initializer sections in $ARCHIVE:" >&2
        echo "$INIT" >&2
        exit 1
    fi
done

check_object() {
    label=$1
    obj=$2
    UNDEF=$("$NM_BIN" -u "$obj") || {
        echo "FAIL: nm failed on $label" >&2
        exit 1
    }
    BAD_UNDEF=$(printf '%s\n' "$UNDEF" | \
        awk '$1 != "w" && $1 != "v" {print $2}' | \
        grep -vE '^(ftl|_ZN3ftl|_ZNK3ftl|_Z3ftl|_GLOBAL_OFFSET_TABLE_|_ZnwmN3ftl|_ZdlPvN3ftl)' || true)
    if [ -n "$BAD_UNDEF" ]; then
        echo "FAIL: freestanding object ($label) has undefined symbols:" >&2
        echo "$BAD_UNDEF" >&2
        exit 1
    fi
    ALL_MANGLED=$("$NM_BIN" "$obj") || {
        echo "FAIL: nm failed on $label" >&2
        exit 1
    }
    ALL_MANGLED_FILTERED=$(printf '%s\n' "$ALL_MANGLED" | \
        grep -v 'gThreadCachePtr' || true)
    OPS=$(runtime_ops "$ALL_MANGLED_FILTERED")
    if [ -n "$OPS" ]; then
        echo "FAIL: freestanding object ($label) has runtime operator new/delete:" >&2
        echo "$OPS" >&2
        exit 1
    fi
    ALL_DEMANGLED=$("$NM_BIN" -C "$obj") || {
        echo "FAIL: nm -C failed on $label" >&2
        exit 1
    }
    ALL_DEMANGLED_FILTERED=$(printf '%s\n' "$ALL_DEMANGLED" | \
        grep -v 'gThreadCachePtr' || true)
    BAD_RAW_TLS=$(printf '%s\n' "$ALL_MANGLED_FILTERED" | \
        grep -E "$FORBIDDEN" || true)
    BAD_CRT=$(printf '%s\n' "$ALL_DEMANGLED_FILTERED" | \
        grep -E "$FORBIDDEN|std::|TLS init function for" || true)
    BAD_CRT=$(printf '%s\n%s\n' "$BAD_RAW_TLS" "$BAD_CRT" |         grep -v '^$' || true)
    if [ -n "$BAD_CRT" ]; then
        echo "FAIL: freestanding object ($label) has CRT/std refs:" >&2
        echo "$BAD_CRT" >&2
        exit 1
    fi
    SECTIONS=$("$OBJDUMP_BIN" -h "$obj") || {
        echo "FAIL: objdump failed on $label" >&2
        exit 1
    }
    INIT=$(printf '%s\n' "$SECTIONS" | grep -E "$INIT_SECTIONS" || true)
    if [ -n "$INIT" ]; then
        echo "FAIL: freestanding object ($label) has static initializer sections:" >&2
        echo "$INIT" >&2
        exit 1
    fi
}

TLS_FIXTURE="$TMPDIR/ftl_bad_tls_fixture.cpp"
cat >"$TLS_FIXTURE" <<'TLS_FIXTURE_EOF'
int ftl_bad_tls_seed() { return 7; }
thread_local int ftl_bad_tls_value = ftl_bad_tls_seed();
int ftl_bad_tls_get() { return ftl_bad_tls_value; }
TLS_FIXTURE_EOF

for CXX in g++ clang++; do
    if ! command -v "$CXX" >/dev/null 2>&1; then
        continue
    fi
    for OPT in -O2 -Os; do
        TAG=${OPT#-}
        ALLOC_OBJ="$TMPDIR/ftl_alloc_freestanding_${CXX}_${TAG}.o"
        "$CXX" -std=c++20 "$OPT" -DNDEBUG -DFTL_ALLOC_FREESTANDING \
            -ffreestanding -fno-exceptions -fno-rtti $STRICT \
            -fno-asynchronous-unwind-tables -fno-unwind-tables \
            -I"$ROOT" -c "$ROOT/allocator.cpp" -o "$ALLOC_OBJ"
        check_object "allocator.cpp $CXX $OPT" "$ALLOC_OBJ"

        MT_OBJ="$TMPDIR/ftl_mt_freestanding_${CXX}_${TAG}.o"
        "$CXX" -std=c++20 "$OPT" -DNDEBUG -DFTL_ALLOC_FREESTANDING \
            -ffreestanding -fno-exceptions -fno-rtti $STRICT \
            -fno-asynchronous-unwind-tables -fno-unwind-tables \
            -I"$ROOT" -c "$ROOT/mt.cpp" -o "$MT_OBJ"
        check_object "mt.cpp $CXX $OPT" "$MT_OBJ"
    done

    TLS_OBJ="$TMPDIR/ftl_bad_tls_fixture_${CXX}.o"
    "$CXX" -std=c++20 -O2 -ffreestanding -fno-exceptions -fno-rtti \
        -nostdinc++ -c "$TLS_FIXTURE" -o "$TLS_OBJ"
    if ! "$NM_BIN" -C "$TLS_OBJ" | \
        grep -E '__tls_init|TLS init function for' | grep -q .; then
        echo "FAIL: TLS fixture produced no dynamic TLS init ($CXX)" >&2
        exit 1
    fi
    if (check_object "TLS fixture $CXX" "$TLS_OBJ") >/dev/null 2>&1; then
        echo "FAIL: audit accepted dynamic TLS init ($CXX)" >&2
        exit 1
    fi

    if [ "$(uname -m)" = "x86_64" ]; then
        PROBE="$TMPDIR/ftl_kernel_cstr_probe.cpp"
        cat >"$PROBE" <<'PROBE_EOF'
#include "cstr.hpp"
#include "core/string.hpp"
#include "memory.hpp"
extern "C" int FtlKernelCstrProbe(const char* text) {
    ftl::string value(text);
    (void)ftl::cstr::Len(text);
    return static_cast<int>(value.size());
}
PROBE_EOF
        KERNEL_OBJ="$TMPDIR/ftl_kernel_cstr_probe_${CXX}.o"
        "$CXX" -std=c++20 -Os -DNDEBUG -DFTL_SYS_FREESTANDING \
            -DFTL_ALLOC_FREESTANDING -ffreestanding -nostdinc++ \
            -mno-sse -mno-sse2 -fno-exceptions -fno-rtti $STRICT \
            -I"$ROOT" -c "$PROBE" -o "$KERNEL_OBJ"
        check_object "kernel cstr/string probe $CXX" "$KERNEL_OBJ"
    fi
done

echo "No-CRT audit passed"
