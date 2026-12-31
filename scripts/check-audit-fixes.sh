#!/usr/bin/env bash
# Kernel-audit hardening regression gate.
#
# Boots the kernel and runs the `hardening` shell command, which asserts the
# fixes from docs/kernel-audit.md: chan cap=0 rejection, chan handle sanity,
# sys_write buffer guard, and the bounded DNS parser.
#
# Inputs, in this order:
#   KERNEL_BIN   an existing kernel image; nothing is compiled.
#   IN           an existing Inauguration binary; the kernel is compiled with it.
#   INAUGURATION_DIR, or a sibling ../inauguration checkout, that already holds
#                in-cli/target/release/in; that compiler is used.
# With none of these the gate stops with exit status 2 and says what to set.
# It never builds or installs a compiler, so it cannot start a build in a
# checkout that other work shares. check-kernel-contracts.sh checks that refusal.
#
# Usage:
#   KERNEL_BIN=/path/kernel.bin bash scripts/check-audit-fixes.sh
#   IN=/path/to/in bash scripts/check-audit-fixes.sh
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SPACE_DIR="$(dirname "$SCRIPT_DIR")"

refuse() {
  echo "check-audit-fixes: $1" >&2
  echo "check-audit-fixes: give the gate KERNEL_BIN (a built kernel) or IN (an existing Inauguration binary). It does not build a compiler." >&2
  exit 2
}

# Refuse before creating anything, so a missing input leaves no build directory.
if [ -n "${KERNEL_BIN:-}" ]; then
  [ -f "$KERNEL_BIN" ] || refuse "kernel not found: $KERNEL_BIN"
else
  if [ -n "${INAUGURATION_DIR:-}" ] && [ -z "${IN:-}" ]; then
    IN="$INAUGURATION_DIR/in-cli/target/release/in"
  elif [ -d "$SPACE_DIR/../inauguration/in-cli" ] && [ -z "${IN:-}" ]; then
    IN="$(cd "$SPACE_DIR/.." && pwd)/inauguration/in-cli/target/release/in"
  fi
  # A directory passes the executable test, so require a regular file as well.
  if [ ! -f "${IN:-}" ] || [ ! -x "${IN:-}" ]; then
    refuse "no usable kernel or compiler: KERNEL_BIN is unset and IN is '${IN:-unset}', which is not an executable regular file"
  fi
  # Execute the file we checked, even if a namesake is on PATH.
  if [[ $IN != */* ]]; then IN="./$IN"; fi
fi

BUILD_DIR="${BUILD_DIR:-/tmp/space-audit-fixes}"
SERIAL_BASE="$BUILD_DIR/serial"
SERIAL_IN="$SERIAL_BASE.in"
SERIAL_OUT="$SERIAL_BASE.out"
SERIAL_LOG="$BUILD_DIR/serial.log"
MONITOR="$BUILD_DIR/qemu-monitor.sock"

mkdir -p "$BUILD_DIR"
rm -f "$SERIAL_IN" "$SERIAL_OUT" "$SERIAL_LOG" "$MONITOR"

echo "[1/4] Preparing kernel..."
if [ -n "${KERNEL_BIN:-}" ]; then
  KERNEL="$KERNEL_BIN"
else
  NASM="${NASM:-nasm}"
  "$NASM" -f bin "$SPACE_DIR/boot/multiboot.asm" -o "$BUILD_DIR/trampoline.bin"
  "$IN" compile --path "$SPACE_DIR/kernel/kernel-root.in" --entry kernel-entry --emit boot \
    --trampoline "$BUILD_DIR/trampoline.bin" \
    --target native --target-triple x86_64-unknown-none --linkage static-lib \
    --out "$BUILD_DIR/kernel.bin"
  KERNEL="$BUILD_DIR/kernel.bin"
fi

echo "[2/4] Booting to shell..."
mkfifo "$SERIAL_IN" "$SERIAL_OUT"
qemu-system-x86_64 -kernel "$KERNEL" -m 256M -no-reboot \
  -vga std -display none -serial "pipe:$SERIAL_BASE" \
  -monitor "unix:$MONITOR,server,nowait" -daemonize

timeout 30 cat "$SERIAL_OUT" > "$SERIAL_LOG" &
CATPID=$!
for _ in $(seq 1 200); do
  grep -qF "space interactive shell" "$SERIAL_LOG" 2>/dev/null && break
  sleep 0.1
done
grep -qF "space interactive shell" "$SERIAL_LOG" || { echo "shell did not start" >&2; exit 1; }

echo "[3/4] Running hardening assertions..."
printf 'hardening\n' > "$SERIAL_IN"
for _ in $(seq 1 50); do
  grep -qE "hardening (PASS|FAIL)" "$SERIAL_LOG" 2>/dev/null && break
  sleep 0.1
done

echo "[4/4] Checking result..."
if grep -qF "hardening PASS" "$SERIAL_LOG"; then
  echo "PASS: kernel audit fixes hold (chan/syscall/dns hardening)"
  rc=0
else
  echo "FAIL: hardening assertions failed" >&2
  grep -E "hardening" "$SERIAL_LOG" | tail -5 >&2
  rc=1
fi

printf 'halt\n' > "$SERIAL_IN"
printf 'quit\n' | nc -U "$MONITOR" >/dev/null 2>&1 || true
kill "$CATPID" 2>/dev/null || true
rm -f "$SERIAL_IN" "$SERIAL_OUT" "$MONITOR"
exit "$rc"
