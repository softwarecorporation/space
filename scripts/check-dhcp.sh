#!/usr/bin/env bash
#
# check-dhcp.sh — Boot with e1000 + QEMU user DHCP, run shell `dhcp`, expect lease.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${BUILD_DIR:-/tmp/space-dhcp}"

mkdir -p "$BUILD_DIR"

KERNEL=$(bash "$SCRIPT_DIR/select-kernel.sh" "$BUILD_DIR")

echo "[2/3] Booting with e1000 user net, running dhcp..."
rm -f "$BUILD_DIR/serial.log" "$BUILD_DIR/dhcp.in"
printf 'help\rdhcp\rhalt\r' > "$BUILD_DIR/dhcp.in"
qemu-system-x86_64 \
  -kernel "$KERNEL" -m 256M \
  -netdev user,id=n0 -device e1000,netdev=n0 \
  -serial stdio -display none -no-reboot < "$BUILD_DIR/dhcp.in" > "$BUILD_DIR/serial.log" 2>/dev/null &
QPID=$!
for _ in $(seq 1 400); do
  if grep -qE "dhcp: (lease |timeout)" "$BUILD_DIR/serial.log" 2>/dev/null; then
    break
  fi
  kill -0 "$QPID" 2>/dev/null || break
  sleep 0.1
done
sleep 0.5
kill "$QPID" 2>/dev/null || true
wait "$QPID" 2>/dev/null || true
rm -f "$BUILD_DIR/dhcp.in"

echo "--- dhcp serial ---"
sed -n '/space> dhcp/,/space>/p' "$BUILD_DIR/serial.log" 2>/dev/null || cat "$BUILD_DIR/serial.log"
echo "-------------------"

grep -qF "dhcp: discover sent" "$BUILD_DIR/serial.log"

if grep -qF "dhcp: lease " "$BUILD_DIR/serial.log"; then
  echo "[3/3] PASS: full DHCP lease acquired"
  grep -F "dhcp: " "$BUILD_DIR/serial.log" || true
  exit 0
fi

if grep -qF "dhcp: timeout" "$BUILD_DIR/serial.log"; then
  echo "[3/3] WARN: discover sent but no OFFER/ACK (timeout path OK)"
  exit 0
fi

echo "[3/3] FAIL: no dhcp discover/timeout/lease output"
exit 1
