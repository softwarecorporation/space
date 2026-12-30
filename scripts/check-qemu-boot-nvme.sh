#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SPACE_DIR="$(dirname "$SCRIPT_DIR")"
# shellcheck source=inauguration-dir.sh
source "$SCRIPT_DIR/inauguration-dir.sh"
INAUG_DIR="$(inauguration_dir "$SPACE_DIR")"
BUILD_DIR="${BUILD_DIR:-/tmp/space-boot-nvme}"
IN="$INAUG_DIR/in-cli/target/release/in"
SERIAL="$BUILD_DIR/serial.log"
FIFO="$BUILD_DIR/serial_in"
NVME_IMG="$BUILD_DIR/nvme.img"
mkdir -p "$BUILD_DIR"
if [ -n "${KERNEL_BIN:-}" ]; then
  KERNEL="$KERNEL_BIN"
else
  echo "[1/3] Building compiler..."
  [ -x "$IN" ] || cargo build --release -q --manifest-path "$INAUG_DIR/in-cli/Cargo.toml"
  echo "[2/3] Assembling trampoline and compiling kernel..."
  NASM="${NASM:-nasm}"
  "$NASM" -f bin "$SPACE_DIR/boot/multiboot.asm" -o "$BUILD_DIR/trampoline.bin"
  [ $(wc -c < "$BUILD_DIR/trampoline.bin") -eq 4096 ] || { echo "trampoline size error" >&2; exit 1; }
  "$IN" compile --path "$SPACE_DIR/kernel/kernel-root.in" --entry kernel-entry --emit boot \
    --trampoline "$BUILD_DIR/trampoline.bin" \
    --target native --target-triple x86_64-unknown-none --linkage static-lib \
    --out "$BUILD_DIR/kernel.bin"
  KERNEL="$BUILD_DIR/kernel.bin"
fi
echo "[3/3] Booting with NVMe and checking output..."
rm -f "$SERIAL" "$FIFO" "$NVME_IMG"
truncate -s 64M "$NVME_IMG"
mkfifo "$FIFO"
# Start QEMU with an NVMe controller backed by a raw disk image.
qemu-system-x86_64 -kernel "$KERNEL" -m 512M \
  -rtc base=utc \
  -vga std -serial stdio -display none -no-reboot \
  -drive file="$NVME_IMG",format=raw,if=none,id=nvme0 \
  -device nvme,drive=nvme0,serial=testserial \
  <"$FIFO" >"$SERIAL" 2>/dev/null &
QPID=$!
exec 3>"$FIFO"
# Wait for the interactive shell prompt to appear.
for _ in $(seq 1 150); do
  grep -qF "interactive shell" "$SERIAL" 2>/dev/null && break
  kill -0 "$QPID" 2>/dev/null || break
  sleep 0.1
done
if [ "${CHECK_LINUX_PERSONALITY:-0}" = 1 ]; then
# Send the 'linux' command to run the Linux personality demo.
echo "linux" >&3
# Wait for the demo to complete.
for _ in $(seq 1 100); do
  grep -qF "linux: personality demo complete" "$SERIAL" 2>/dev/null && break
  kill -0 "$QPID" 2>/dev/null || break
  sleep 0.1
done
echo "linuxelf" >&3
for _ in $(seq 1 100); do
  grep -qF "linux: ELF execve probe" "$SERIAL" 2>/dev/null && break
  kill -0 "$QPID" 2>/dev/null || break
  sleep 0.1
done
echo "fb" >&3
sleep 0.5
echo "fetch" >&3
sleep 0.5
fi
echo "format" >&3
sleep 0.5
echo "write storage-truth x" >&3
sleep 0.5
echo "read storage-truth" >&3
sleep 0.5
echo "halt" >&3
exec 3>&-
sleep 0.5
kill "$QPID" 2>/dev/null || true
wait "$QPID" 2>/dev/null || true
rm -f "$FIFO"
# --- assertions ---
for m in "kernel root entered" "nvme: storage component ready" \
         "interactive shell" "  disk formatted" "  written"; do
  if grep -qF "$m" "$SERIAL" 2>/dev/null; then echo "  ok: $m"
  else echo "  MISSING: $m" >&2; fail=1; fi
done
# The shell echoes the filename even if the read fails.
if ! grep -Fxq 'x' "$SERIAL"; then echo '  MISSING: shell readback' >&2; fail=1; fi
# The shell can serve inline data from RAM. Check the closed disk independently.
python3 - "$SCRIPT_DIR/check-native-persistence.py" "$NVME_IMG" <<'PY'
from pathlib import Path
import runpy
import sys

read_disk_file = runpy.run_path(sys.argv[1])['read_disk_file']
_, content = read_disk_file(Path(sys.argv[2]), 'storage-truth')
if content != b'x':
    raise SystemExit('FAIL: storage-truth has incorrect bytes on NVMe')
PY
[ -z "${fail:-}" ] && { echo "PASS"; exit 0; } || { echo "FAIL" >&2; exit 1; }
