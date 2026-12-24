#!/usr/bin/env bash
set -euo pipefail
trap '' PIPE

# check-dynamic-modules.sh — Prove the dynamic nanokernel contract:
#   1. The kernel boot image publishes its own export table.
#   2. A dynamic module imports kernel serial services + one libspace symbol;
#      the loader binds all call sites before the module's entry runs.
#   3. Negative paths: unresolved imports, undeclared capability grants, and
#      corrupted SCI manifests are all denied before entry and boot continues.

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${BUILD_DIR:-/tmp/space-dynmod-check}"
SERIAL="$BUILD_DIR/serial.log"
DENY="$BUILD_DIR/deny.log"
DENY_CAP="$BUILD_DIR/deny-cap.log"
DENY_ENTRY="$BUILD_DIR/deny-entry.log"
DENY_MAGIC="$BUILD_DIR/deny-magic.log"
DENY_CALL="$BUILD_DIR/deny-call.log"

BUILD_DIR="$BUILD_DIR" "$SCRIPT_DIR/build-dynamic-modules.sh" >/dev/null

# Craft hostile SCI v2 payloads from dynmod.sci without rebuilding the kernel:
#   - dyn-badcap.sci: requests undeclared capability bits 0xFF (exceeds grants)
#   - deny-entry.bin: even non-page-aligned entry (+8) caught by sci-image-acceptable
#   - dyn-badmagic.sci: packer refuses bad magic; in-place magic corruption in
#     deny-magic.bin proves boot-image-find refuses it before loader entry.
python3 - "$BUILD_DIR" "$SCRIPT_DIR/pack-sci-image.py" <<'PY'
import pathlib, struct, subprocess, sys

build = pathlib.Path(sys.argv[1])
packer = sys.argv[2]
orig = (build / "dynmod.sci").read_bytes()

badcap = bytearray(orig)
struct.pack_into("<Q", badcap, 8, 0xFF)
(build / "dyn-badcap.sci").write_bytes(badcap)
subprocess.run(
    [sys.executable, packer, str(build / "kernel.bin"), str(build / "deny-cap.bin"),
     f"7:{build / 'libspace.sci'}", f"8:{build / 'dyn-badcap.sci'}", f"9:{build / 'consumer.sci'}"],
    check=True, stdout=subprocess.DEVNULL,
)

badmagic = bytearray(orig)
struct.pack_into("<Q", badmagic, 0, 0x5343490000000099)
(build / "dyn-badmagic.sci").write_bytes(badmagic)
pack_bad = subprocess.run(
    [sys.executable, packer, str(build / "kernel.bin"), str(build / "deny-magic-refused.bin"),
     f"7:{build / 'libspace.sci'}", f"8:{build / 'dyn-badmagic.sci'}"],
    capture_output=True, text=True,
)
assert pack_bad.returncode != 0, "packer should reject corrupted SCI magic"

base_img = (build / "combined.bin").read_bytes()
pos = base_img.find(orig[:64])
assert pos > 0, "could not locate packed kind-8 SCI header in combined.bin"

# Change only the final import's opcode in the compiler-produced module.
count, table = struct.unpack_from("<QQ", orig, 48)
assert count > 1
site = struct.unpack_from("<Q", orig, table + (count - 1) * 16 + 8)[0]
assert orig[64 + site:69 + site] == b"\xe8\0\0\0\0"
bad_call = bytearray(base_img)
bad_call[pos + 64 + site] = 0x90
(build / "deny-call.bin").write_bytes(bad_call)

bad_entry = bytearray(base_img)
orig_entry = struct.unpack_from("<Q", orig, 16)[0]
struct.pack_into("<Q", bad_entry, pos + 16, orig_entry + 8)
(build / "deny-entry.bin").write_bytes(bad_entry)

patched = bytearray(base_img)
struct.pack_into("<Q", patched, pos, 0x5343490000000099)
(build / "deny-magic.bin").write_bytes(patched)
PY

boot_image() {
  local kernel="$1" log="$2"
  local fifo="$BUILD_DIR/fifo-$3"
  rm -f "$log" "$fifo"
  mkfifo "$fifo"
  qemu-system-x86_64 -kernel "$kernel" -m 256M \
    -device isa-debug-exit,iobase=0xf4 -display none -serial stdio -no-reboot \
    <"$fifo" >"$log" 2>/dev/null &
  local qpid=$!
  exec 3>"$fifo"
  for _ in $(seq 1 400); do
    grep -qF "interactive shell" "$log" 2>/dev/null && break
    kill -0 "$qpid" 2>/dev/null || break
    sleep 0.1
  done
  if [[ "$3" == good || "$3" == denycap ]]; then
    { echo "runapp calc" >&3; } 2>/dev/null || true
    for _ in $(seq 1 100); do
      grep -qF 'runapp: app-calc returned' "$log" && break
      kill -0 "$qpid" 2>/dev/null || break
      sleep 0.1
    done
  fi
  { echo "halt" >&3; } 2>/dev/null || true
  exec 3>&-
  sleep 0.5
  kill "$qpid" 2>/dev/null || true
  wait "$qpid" 2>/dev/null || true
  rm -f "$fifo"
}

boot_image "$BUILD_DIR/combined.bin" "$SERIAL" good
boot_image "$BUILD_DIR/deny.bin" "$DENY" deny
boot_image "$BUILD_DIR/deny-cap.bin" "$DENY_CAP" denycap
boot_image "$BUILD_DIR/deny-entry.bin" "$DENY_ENTRY" denyentry
boot_image "$BUILD_DIR/deny-magic.bin" "$DENY_MAGIC" denymagic
boot_image "$BUILD_DIR/deny-call.bin" "$DENY_CALL" denycall

grep -qF 'SCI: DENIED invalid import opcode' "$DENY_CALL" || { echo 'MISSING: non-call denial' >&2; exit 1; }
if grep -qF 'SCI: starting dynmod' "$DENY_CALL"; then
  echo 'FAIL: malformed module entered' >&2; exit 1
fi
grep -qF 'halting on request' "$DENY_CALL" || { echo 'MISSING: shell after non-call denial' >&2; exit 1; }

for marker in \
  "SCI: library registered at 0x000000003f000040" \
  "SCI: bound 7 imports" \
  "dynmod: kernel services bound, marker 0x00000000000000d9" \
  "consumer: calling dynmod" \
  "runapp: app-calc returned 0x00000000000000da"; do
  grep -qF "$marker" "$SERIAL" || { echo "MISSING: $marker" >&2; exit 1; }
done

[[ $(grep -cx 'lib' "$SERIAL") == 2 ]] \
  || { echo "MISSING: libspace output from both provider and consumer" >&2; exit 1; }
grep -qE "SCI: kernel exports registered: [0-9]+" "$SERIAL" \
  || { echo "MISSING: kernel exports registered" >&2; exit 1; }

grep -qF "SCI: DENIED unresolved import no-such-service" "$DENY" \
  || { echo "MISSING: unresolved-import deny" >&2; exit 1; }
grep -qF "interactive shell" "$DENY" \
  || { echo "MISSING: shell after unresolved-import deny" >&2; exit 1; }

grep -qF "SCI: DENIED undeclared cap 0x00000000000000fe" "$DENY_CAP" \
  || { echo "MISSING: undeclared-cap deny" >&2; exit 1; }
if grep -qF "dynmod: kernel services bound" "$DENY_CAP" 2>/dev/null; then
  echo "FAIL: denied-cap module executed" >&2; exit 1
fi
grep -qF "interactive shell" "$DENY_CAP" \
  || { echo "MISSING: shell after undeclared-cap deny" >&2; exit 1; }
grep -qF "SCI: DENIED unresolved import dyn-mod-entry" "$DENY_CAP" \
  || { echo "MISSING: consumer refused after provider denial" >&2; exit 1; }
if grep -qE 'SCI: starting app-calc|consumer: calling dynmod' "$DENY_CAP"; then
  echo "FAIL: consumer entered without its provider" >&2; exit 1
fi
grep -qF 'halting on request' "$DENY_CAP" \
  || { echo "MISSING: shell did not accept halt after consumer denial" >&2; exit 1; }

grep -qF "SCI: invalid entry or image-size" "$DENY_ENTRY" \
  || { echo "MISSING: misaligned-entry deny" >&2; exit 1; }
if grep -qF "dynmod: kernel services bound" "$DENY_ENTRY" 2>/dev/null; then
  echo "FAIL: misaligned-entry module executed" >&2; exit 1
fi
grep -qF "interactive shell" "$DENY_ENTRY" \
  || { echo "MISSING: shell after misaligned-entry deny" >&2; exit 1; }

if grep -qF "SCI: loading dynmod" "$DENY_MAGIC" 2>/dev/null \
   || grep -qF "dynmod: kernel services bound" "$DENY_MAGIC" 2>/dev/null; then
  echo "FAIL: bad-magic module was accepted" >&2; exit 1
fi
grep -qF "interactive shell" "$DENY_MAGIC" \
  || { echo "MISSING: shell after bad-magic deny" >&2; exit 1; }

echo "PASS: dynamic nanokernel binds kernel exports, chained modules, and denies unresolved imports, undeclared caps, misaligned entries, and malformed manifests"
