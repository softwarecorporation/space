#!/usr/bin/env bash
# QEMU shell-command smoke: reports, checkpoints and fatal CPU exceptions.
# Reuses KERNEL_BIN when CI already compiled the image.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SPACE_DIR="$(dirname "$SCRIPT_DIR")"
# shellcheck source=inauguration-dir.sh
source "$SCRIPT_DIR/inauguration-dir.sh"
INAUG_DIR="$(inauguration_dir "$SPACE_DIR")"
BUILD_DIR="${BUILD_DIR:-/tmp/space-qemu-shell}"
IN="${IN:-$INAUG_DIR/in-cli/target/release/in}"
SERIAL="$BUILD_DIR/serial.log"
FIFO="$BUILD_DIR/serial_in"

mkdir -p "$BUILD_DIR"

if [ -n "${KERNEL_BIN:-}" ]; then
  KERNEL="$KERNEL_BIN"
  echo "[1/2] Reusing KERNEL_BIN=$KERNEL"
else
  echo "[1/2] Building kernel..."
  [ -x "$IN" ] || cargo build --release -q --manifest-path "$INAUG_DIR/in-cli/Cargo.toml"
  NASM="${NASM:-nasm}"
  "$NASM" -f bin "$SPACE_DIR/boot/multiboot.asm" -o "$BUILD_DIR/trampoline.bin"
  "$IN" compile --path "$SPACE_DIR/kernel/kernel-root.in" --entry kernel-entry --emit boot \
    --trampoline "$BUILD_DIR/trampoline.bin" \
    --target native --target-triple x86_64-unknown-none --linkage static-lib \
    --out "$BUILD_DIR/kernel.bin"
  KERNEL="$BUILD_DIR/kernel.bin"
fi

[ -f "$KERNEL" ] || { echo "missing kernel image" >&2; exit 1; }

echo "[2/2] Booting..."
boot_shell() {
  rm -f "$SERIAL" "$FIFO"
  mkfifo "$FIFO"
  qemu-system-x86_64 -kernel "$KERNEL" -m 256M \
    -device isa-debug-exit,iobase=0xf4 \
    -vga std -serial stdio -display none -no-reboot <"$FIFO" >"$SERIAL" 2>/dev/null &
  QPID=$!
  trap stop_shell EXIT
  exec 3>"$FIFO"
  for _ in $(seq 1 200); do
    grep -qF "space> " "$SERIAL" 2>/dev/null && return 0
    kill -0 "$QPID" 2>/dev/null || break
    sleep 0.1
  done
  echo "Missing shell prompt: $SERIAL" >&2
  return 1
}

stop_shell() {
  trap - EXIT
  exec 3>&-
  kill "$QPID" 2>/dev/null || true
  wait "$QPID" 2>/dev/null || true
  rm -f "$FIFO"
}

check_trap() {
  local cmd=$1 vector=$2 offset reply
  offset=$(wc -c <"$SERIAL")
  echo "$cmd" >&3
  for _ in $(seq 1 80); do
    grep -qF 'space: nanokernel fault handler halting' "$SERIAL" && break
    kill -0 "$QPID" 2>/dev/null || break
    sleep 0.1
  done
  reply=$(tail -c +$((offset + 1)) "$SERIAL" | tr -d '\r')
  grep -Eq "^space: \\*\\*\\* CPU EXCEPTION vector 0x0{15}${vector} error 0x0{16} rip 0x[[:xdigit:]]{16}$" <<<"$reply" &&
    [[ $reply == *'space: nanokernel fault handler halting' ]]
}

send_cmd() {
  local cmd="$1"
  local expect="$2"
  local offset
  offset=$(wc -c <"$SERIAL")
  echo "$cmd" >&3
  for _ in $(seq 1 80); do
    # Only match this command's reply, even for consecutive identical saves.
    reply=$(tail -c +$((offset + 1)) "$SERIAL" | tr -d '\r')
    if [[ $reply == *'space> '* ]]; then
      # A longer hex version must not pass by matching its prefix.
      [[ $reply == *"$expect"[[:space:]]* ]] && return 0
      break
    fi
    kill -0 "$QPID" 2>/dev/null || return 1
    sleep 0.1
  done
  echo "  $cmd: expected '$expect' before the next prompt" >&2
  return 1
}

check_history() {
  local reply base first_id
  local count=' objects (0x[[:xdigit:]]{16}) caps '
  local spawn='spawned object id (0x[[:xdigit:]]{16}) \(objects now (0x[[:xdigit:]]{16})\)'
  send_cmd restore 'no checkpoint' || return 1
  send_cmd status 'realm object id' || return 1
  [[ $reply =~ $count ]] || return 1
  base=${BASH_REMATCH[1]}

  send_cmd snapshot 'checkpoint version 0x0000000000000001' || return 1
  send_cmd 'restore previous' 'no checkpoint' || return 1
  send_cmd snapshot 'checkpoint version 0x0000000000000001' || return 1
  send_cmd spawn 'spawned object id' || return 1
  [[ $reply =~ $spawn ]] || return 1
  first_id=${BASH_REMATCH[1]}
  (( BASH_REMATCH[2] == base + 1 )) || return 1
  send_cmd snapshot 'checkpoint version 0x0000000000000002' || return 1
  send_cmd 'restore previous' "restored checkpoint version 0x0000000000000001 objects $base" || return 1
  send_cmd status 'realm object id' || return 1
  [[ $reply =~ $count && ${BASH_REMATCH[1]} == "$base" ]] || return 1

  send_cmd spawn 'spawned object id' || return 1
  [[ $reply =~ $spawn ]] || return 1
  (( BASH_REMATCH[2] == base + 1 && BASH_REMATCH[1] != first_id )) || return 1
  send_cmd snapshot 'checkpoint version 0x0000000000000003' || return 1
  send_cmd 'restore previous' 'restored checkpoint version 0x0000000000000002' || return 1
  send_cmd restore 'restored checkpoint version 0x0000000000000003' || return 1
  send_cmd cap 'cap OK' || return 1
  send_cmd restore 'restore refused: capability table changed' || return 1
  send_cmd status 'realm object id' || return 1
  [[ $reply =~ $count ]] && (( BASH_REMATCH[1] == base + 2 ))
}

fail=0
boot_shell
send_cmd help "halt up/down=hist" || true
# The unpacked kernel has no boot record for the standard-only guest.
send_cmd inflate 'SCI: null load address' || fail=1
send_cmd base64 'SCI: null load address' || fail=1
send_cmd unpack 'SCI: null load address' || fail=1
send_cmd rustcalc 'SCI: null load address' || fail=1
send_cmd chain 'SCI: null load address' || fail=1
send_cmd generic 'SCI: null load address' || fail=1
send_cmd divcheck 'divcheck: zero divisor returned 1' || fail=1
send_cmd ps "total processes:" || true
send_cmd mem "heap used:" || true
send_cmd ticks "timer ticks" || true
send_cmd uptime " ticks)" || true
if ! send_cmd det ' MATCH' || ! grep -q '^space: seed 42 run 1 sum 0x\([0-9a-f]\{16\}\) run 2 sum 0x\1 MATCH$' <<<"$reply"; then
  echo "  FAIL: expected equal xorshift64 sums" >&2
  fail=1
fi
if check_history; then
  echo "  ok: checkpoint versions, rollback count and fresh object ID"
else
  echo "  FAIL: checkpoint history" >&2
  fail=1
fi
if ! check_trap divzero 0; then
  echo '  FAIL: missing CPU divide error and fault halt' >&2
  fail=1
fi
stop_shell

for m in "kernel root entered" "space>" "halt up/down=hist" "total processes:" "heap used:" "realm object id" "timer ticks 0x" " ticks)"; do
  if grep -qF "$m" "$SERIAL" 2>/dev/null; then
    echo "  ok: $m"
  else
    echo "  MISSING: $m" >&2
    fail=1
  fi
done
if grep -qF "halt up/down=hist" "$SERIAL" && grep -qF "status mem ticks ps kill" "$SERIAL"; then
  echo "  ok: help lists ps/mem/halt"
else
  echo "  MISSING: help lists ps/mem/halt" >&2
  fail=1
fi
SERIAL="$BUILD_DIR/page-fault.log"
boot_shell
if ! check_trap fault e || ! grep -qF 'page fault address CR2 0x0000000100000000' "$SERIAL"; then
  echo '  FAIL: missing page fault at the identity map boundary' >&2
  fail=1
fi
if [ "$fail" -eq 0 ]; then
  echo "PASS: QEMU shell smoke"
  exit 0
fi
echo "FAIL: QEMU shell smoke" >&2
tail -60 "$BUILD_DIR/serial.log" "$SERIAL" >&2 || true
exit 1
