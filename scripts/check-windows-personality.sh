#!/usr/bin/env bash
# Prove Windows personality CreateFile/WriteFile/ReadFile demo path boots.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${BUILD_DIR:-/tmp/space-windows-personality}"
SERIAL_BASE="$BUILD_DIR/serial"
SERIAL_IN="$SERIAL_BASE.in"
SERIAL_OUT="$SERIAL_BASE.out"
SERIAL_LOG="$BUILD_DIR/serial.log"
cleanup() {
  if [ -n "${CATPID:-}" ]; then
    kill "$CATPID" 2>/dev/null || true
    wait "$CATPID" 2>/dev/null || true
  fi
  if [ -n "${QPID:-}" ]; then
    kill "$QPID" 2>/dev/null || true
    wait "$QPID" 2>/dev/null || true
  fi
  rm -f "$SERIAL_IN" "$SERIAL_OUT"
}
trap cleanup EXIT

mkdir -p "$BUILD_DIR"
rm -f "$SERIAL_IN" "$SERIAL_OUT" "$SERIAL_LOG"

KERNEL_BIN="$(bash "$SCRIPT_DIR/select-kernel.sh" "$BUILD_DIR")"

mkfifo "$SERIAL_IN" "$SERIAL_OUT"
qemu-system-x86_64 -kernel "$KERNEL_BIN" -m 512M -no-reboot \
  -display none -serial "pipe:$SERIAL_BASE" &
QPID=$!
timeout 40 cat "$SERIAL_OUT" > "$SERIAL_LOG" &
CATPID=$!
for _ in $(seq 1 300); do
  grep -qF "space interactive shell" "$SERIAL_LOG" 2>/dev/null && break
  sleep 0.1
done
if ! grep -qF "space interactive shell" "$SERIAL_LOG" 2>/dev/null; then
  echo "FAIL: shell did not start" >&2
  kill "$CATPID" 2>/dev/null || true
  wait "$CATPID" 2>/dev/null || true
  rm -f "$SERIAL_IN" "$SERIAL_OUT"
  exit 1
fi

printf 'windows\nhalt\n' > "$SERIAL_IN"
for _ in $(seq 1 200); do
  grep -qF "windows: personality demo complete" "$SERIAL_LOG" 2>/dev/null && break
  sleep 0.1
done
kill "$CATPID" 2>/dev/null || true
wait "$CATPID" 2>/dev/null || true
CATPID=""
rm -f "$SERIAL_IN" "$SERIAL_OUT"

grep -qE "CreateFile|WriteFile" "$SERIAL_LOG"
grep -qE "SetFilePointer|MoveFile" "$SERIAL_LOG"
grep -qE "CreateDirectory|GetLastError|VirtualAlloc" "$SERIAL_LOG"
grep -qE "HeapAlloc|CopyFile|GetModuleFileName" "$SERIAL_LOG"
grep -qF "windows: typed handles active" "$SERIAL_LOG"
grep -qF "windows: WaitForSingleObject invalid handle WAIT_FAILED OK" "$SERIAL_LOG"
# GetStdHandle optional deeper marker
# LastError / NTSTATUS must be real codes, paired, and not leftover zeros.
grep -qE 'windows: DeleteFileA\(missing\) GetLastError = 2 NTSTATUS = -1073741772' "$SERIAL_LOG"
grep -qE 'windows: ReadFile\(unopened handle\) GetLastError = 6 NTSTATUS = -1073741816' "$SERIAL_LOG"
grep -qE 'windows: CreateDirectoryA\(existing\) GetLastError = 183 NTSTATUS = -1073741771' "$SERIAL_LOG"
grep -qE 'windows: SetLastError\(ERROR_DISK_FULL\) GetLastError = 112 NTSTATUS = -1073741697' "$SERIAL_LOG"
grep -qF "windows: errno/NTSTATUS pairs consistent 10/10" "$SERIAL_LOG"
if grep -qF "windows: LastError/NTSTATUS consistency FAILED" "$SERIAL_LOG"; then
  echo "FAIL: windows LastError/NTSTATUS consistency check failed" >&2
  exit 1
fi
grep -qF "windows: LastError/NTSTATUS consistency OK" "$SERIAL_LOG"
grep -qF "windows: personality demo complete" "$SERIAL_LOG"
echo "PASS: Windows personality demo (CreateFile/HeapAlloc/typed handles + LastError/NTSTATUS maps)"
