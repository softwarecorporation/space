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
DENY_ORDER="$BUILD_DIR/deny-order.log"
QEMU_STARTUP_TIMEOUT=${QEMU_STARTUP_TIMEOUT-300}
if [[ ! $QEMU_STARTUP_TIMEOUT =~ ^[1-9][0-9]{0,3}$ ]]; then
  echo 'QEMU_STARTUP_TIMEOUT must be 1 to 9999 seconds' >&2
  exit 2
fi

BUILD_DIR="$BUILD_DIR" "$SCRIPT_DIR/build-dynamic-modules.sh" >/dev/null

# Craft hostile SCI v2 payloads from dynmod.sci without rebuilding the kernel:
#   - dyn-badcap.sci: requests undeclared capability bits 0xFF (exceeds grants)
#   - deny-entry.bin: a shifted entry (+8) fails boot image validation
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
     f"7:{build / 'libspace.sci'}", f"14:{build / 'appapi.sci'}",
     f"8:{build / 'dyn-badcap.sci'}", f"9:{build / 'consumer.sci'}",
     f"19:{build / 'data-consumer.sci'}"],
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
if pack_bad.returncode == 0:
    raise SystemExit("packer accepted corrupted SCI magic")

base_img = (build / "combined.bin").read_bytes()
pos = base_img.find(orig[:64])
if pos <= 0:
    raise SystemExit("could not locate packed kind-8 SCI header in combined.bin")

# Move both intact tables and their pointers. Names, targets, call sites and
# grants stay valid, so only the SCI section order distinguishes this image.
exports, exp, imports, imp = struct.unpack_from("<4Q", orig, 32)
if not exports or not imports or exp + exports * 16 != imp:
    raise SystemExit("expected adjacent, nonempty SCI export and import tables")
end = imp + imports * 16
reversed_tables = bytearray(base_img)
reversed_tables[pos + exp:pos + end] = orig[imp:end] + orig[exp:imp]
struct.pack_into("<Q", reversed_tables, pos + 40, exp + imports * 16)
struct.pack_into("<Q", reversed_tables, pos + 56, exp)
(build / "deny-order.bin").write_bytes(reversed_tables)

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

boot_image() (
  local kernel="$1" log="$2"
  local fifo="$BUILD_DIR/fifo-$3" pidfile="$BUILD_DIR/qemu-$3.pid"
  rm -f "$log" "$fifo" "$pidfile"
  mkfifo "$fifo"
  qemu-system-x86_64 -kernel "$kernel" -m 256M -pidfile "$pidfile" \
    -device isa-debug-exit,iobase=0xf4 -display none -serial stdio -no-reboot \
    <"$fifo" >"$log" 2>"$log.qemu" &
  local qpid=$!
  trap 'kill "$qpid" 2>/dev/null || true; wait "$qpid" 2>/dev/null || true; rm -f "$fifo" "$pidfile"' EXIT
  exec 3>"$fifo"
  # QEMU writes its pidfile after the host loads the executable. Keep that
  # wait separate from the guest's existing boot and command deadlines.
  local deadline=$((SECONDS + QEMU_STARTUP_TIMEOUT))
  while [[ ! -s "$pidfile" ]] && kill -0 "$qpid" 2>/dev/null && (( SECONDS < deadline )); do
    sleep 0.1
  done
  if [[ ! -s "$pidfile" ]]; then
    echo "QEMU did not start for $kernel" >&2
    cat "$log.qemu" >&2
    return 1
  fi
  wait_for() {
    local until_time=$((SECONDS + $2))
    while kill -0 "$qpid" 2>/dev/null && (( SECONDS < until_time )); do
      grep -qF "$1" "$log" && return 0
      sleep 0.1
    done
    grep -qF "$1" "$log" || { echo "MISSING: $1 in $log" >&2; return 1; }
  }
  wait_for 'interactive shell' 40
  if [[ "$3" != deny ]]; then
    echo "runapp calc" >&3
    wait_for 'runapp: app-calc returned' 10
    echo "runapp sysinfo" >&3
    wait_for 'runapp: app-sysinfo returned' 10
  fi
  echo "halt" >&3
  wait_for 'halting on request' 10
  exec 3>&-
)

boot_image "$BUILD_DIR/combined.bin" "$SERIAL" good
boot_image "$BUILD_DIR/deny.bin" "$DENY" deny
boot_image "$BUILD_DIR/deny-cap.bin" "$DENY_CAP" denycap
boot_image "$BUILD_DIR/deny-entry.bin" "$DENY_ENTRY" denyentry
boot_image "$BUILD_DIR/deny-magic.bin" "$DENY_MAGIC" denymagic
boot_image "$BUILD_DIR/deny-call.bin" "$DENY_CALL" denycall
boot_image "$BUILD_DIR/deny-order.bin" "$DENY_ORDER" denyorder

for marker in \
  "SCI: library registered at 0x000000003f000040" \
  "SCI: library registered at 0x000000003e000040" \
  "SCI: bound 7 imports" \
  "dynmod: kernel services bound, marker 0x00000000000000d9" \
  "consumer: calling dynmod" \
  "consumer: fold 0x0000002100000062 0x0000044100000d04" \
  "runapp: app-calc returned 0x00000000000000da" \
  "data-consumer: crosspage 0x1befd195863acf80 0x1befd19d0aaabe59" \
  "runapp: app-sysinfo returned 0x000000088c9071d9"; do
  grep -qF "$marker" "$SERIAL" || { echo "MISSING: $marker" >&2; exit 1; }
done

[[ $(grep -cx 'lib' "$SERIAL") == 2 ]] \
  || { echo "MISSING: libspace output from both provider and consumer" >&2; exit 1; }
grep -qE "SCI: kernel exports registered: [0-9]+" "$SERIAL" \
  || { echo "MISSING: kernel exports registered" >&2; exit 1; }

grep -qF "SCI: DENIED unresolved import no-such-service" "$DENY" \
  || { echo "MISSING: unresolved-import deny" >&2; exit 1; }
grep -qF "SCI: DENIED undeclared cap 0x00000000000000fe" "$DENY_CAP" \
  || { echo "MISSING: undeclared-cap deny" >&2; exit 1; }

for log in "$DENY" "$DENY_CAP" "$DENY_ENTRY" "$DENY_MAGIC" "$DENY_CALL" "$DENY_ORDER"; do
  if grep -qE 'SCI: starting (dynmod|app-calc|app-sysinfo)|SCI: dynmod thread|dynmod: kernel services bound|consumer: |data-consumer: ' "$log"; then
    echo "FAIL: provider or consumer started in $log" >&2; exit 1
  fi

  # Only deny.bin contains the unresolved module alone, without a consumer.
  [[ "$log" == "$DENY" ]] && continue
  grep -qF 'SCI: DENIED unresolved import dyn-mod-entry' "$log" \
    || { echo "MISSING: consumer denial in $log" >&2; exit 1; }
  grep -qF 'runapp: app-calc returned 0xffffffffffffffff' "$log" \
    || { echo "MISSING: failed consumer result in $log" >&2; exit 1; }
  grep -qF 'SCI: DENIED unresolved import dyn-mod-fold-bytes' "$log" \
    || { echo "MISSING: data-consumer denial in $log" >&2; exit 1; }
  grep -qF 'runapp: app-sysinfo returned 0xffffffffffffffff' "$log" \
    || { echo "MISSING: failed data-consumer result in $log" >&2; exit 1; }
done

# The boot reader rejects malformed images before the loader sees them.
for log in "$DENY_ENTRY" "$DENY_MAGIC" "$DENY_CALL" "$DENY_ORDER"; do
  if grep -qF 'SCI: loading dynmod' "$log"; then
    echo "FAIL: malformed provider reached loader in $log" >&2; exit 1
  fi
done

echo "PASS: dynamic nanokernel binds kernel exports, chained modules, and denies unresolved imports, undeclared caps, misaligned entries, and malformed manifests"
