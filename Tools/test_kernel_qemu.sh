#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
REL=$(uname -r)
KDIR=${KDIR:-/lib/modules/$REL/build}
KERNEL_IMAGE=${KERNEL_IMAGE:-/boot/vmlinuz-$REL}
QEMU=${QEMU:-qemu-system-x86_64}
CXX=${CXX:-g++}
TIMEOUT_SECONDS=${FTL_QEMU_TIMEOUT:-180}

if [ ! -d "$KDIR" ]; then
    echo "FAIL: kernel build directory not found: $KDIR" >&2
    exit 1
fi
if [ ! -f "$KERNEL_IMAGE" ]; then
    for candidate in "/usr/lib/modules/$REL/vmlinuz"; do
        if [ -f "$candidate" ]; then
            KERNEL_IMAGE=$candidate
            break
        fi
    done
fi
if [ ! -f "$KERNEL_IMAGE" ]; then
    echo "FAIL: kernel image not found (set KERNEL_IMAGE)" >&2
    exit 1
fi
for tool in "$QEMU" cpio gzip "$CXX" timeout; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "FAIL: required tool not found: $tool" >&2
        exit 1
    fi
done

TMP_DIR=$(mktemp -d "${TMPDIR:-/tmp}/ftl-kernel-qemu.XXXXXX")
cleanup() {
    rm -rf "$TMP_DIR"
}
trap cleanup EXIT HUP INT TERM

echo "=== build kernel module ==="
make -C "$ROOT/Examples/kernel" KDIR="$KDIR" modules

echo "=== build QEMU init ==="
"$CXX" -std=c++20 -O2 -ffreestanding -fno-exceptions -fno-rtti \
    -fno-stack-protector -fno-tree-vectorize -mno-sse -mno-sse2 -mno-mmx \
    -mno-avx -mno-avx2 -nostdlib -static -fno-pie \
    -Wl,-e,_start -Wall -Wextra -Wpedantic -Werror \
    "$ROOT/Examples/kernel/qemu_init.cpp" -o "$TMP_DIR/init"

mkdir -p "$TMP_DIR/root/dev"
cp "$TMP_DIR/init" "$TMP_DIR/root/init"
cp "$ROOT/Examples/kernel/ftl_kernel_demo.ko" \
    "$TMP_DIR/root/ftl_kernel_demo.ko"
cp "$ROOT/Examples/kernel/ftl_kernel_server.ko" \
    "$TMP_DIR/root/ftl_kernel_server.ko"
chmod +x "$TMP_DIR/root/init"
(
    cd "$TMP_DIR/root"
    printf 'dev\ninit\nftl_kernel_demo.ko\nftl_kernel_server.ko\n' |
        cpio -o -H newc > "$TMP_DIR/initrd.cpio"
)
gzip -9 -c "$TMP_DIR/initrd.cpio" > "$TMP_DIR/initrd.cpio.gz"

if [ -r /dev/kvm ] && [ -w /dev/kvm ]; then
    ACCEL="-enable-kvm -cpu host"
else
    ACCEL="-accel tcg -cpu max"
fi

echo "=== run module load/self-test/unload in QEMU ($REL) ==="
QEMU_LOG="$TMP_DIR/qemu.log"
set +e
timeout "$TIMEOUT_SECONDS" "$QEMU" $ACCEL -smp 2 -m 256M \
    -kernel "$KERNEL_IMAGE" -initrd "$TMP_DIR/initrd.cpio.gz" \
    -append "console=ttyS0 panic=-1" -nographic -no-reboot -nic none \
    > "$QEMU_LOG" 2>&1
QEMU_RC=$?
set -e

if [ "$QEMU_RC" -eq 0 ] && \
    grep -q 'FTL_KERNEL_QEMU_OK' "$QEMU_LOG" && \
    grep -q 'FTL_SERVER_QEMU_OK' "$QEMU_LOG" && \
    grep -q 'ftl_kernel_demo: init self-test passed' "$QEMU_LOG" && \
    grep -q 'ftl_kernel_demo: exit' "$QEMU_LOG" && \
    grep -q 'ftl_kernel_server: init self-test passed' "$QEMU_LOG" && \
    grep -q 'ftl_kernel_server: exit' "$QEMU_LOG" && \
    grep -q 'ftl_kernel_server: exit (arena_used=0)' "$QEMU_LOG" && \
    ! grep -Eq 'FTL_SERVER_QEMU_FAIL|FTL_KERNEL_QEMU_FAIL|arena leak' "$QEMU_LOG" && \
    ! grep -Eq 'WARNING:|BUG:|Oops|Kernel panic|Unpatched return thunk' "$QEMU_LOG"; then
    echo "KERNEL_QEMU PASS: ftl_kernel_demo + ftl_kernel_server ok"
    grep -E 'FTL_(KERNEL|SERVER)_QEMU_OK|ftl_kernel_server: exit' "$QEMU_LOG"
    exit 0
fi

echo "KERNEL_QEMU FAIL (qemu_rc=$QEMU_RC)" >&2
tail -120 "$QEMU_LOG" >&2
exit 1
