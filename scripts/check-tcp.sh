#!/usr/bin/env bash
#
# check-tcp.sh — Boot with e1000 user net, run shell `tcp`, expect handshake.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${BUILD_DIR:-/tmp/space-tcp}"

mkdir -p "$BUILD_DIR"

KERNEL=$(bash "$SCRIPT_DIR/select-kernel.sh" "$BUILD_DIR")

# Host TCP endpoint for guest 10.0.2.2:8080 (QEMU SLIRP host gateway).
rm -f "$BUILD_DIR/tcp-ready"
python3 - "$BUILD_DIR/tcp-ready" <<'PY' &
import socket, sys
from pathlib import Path
srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(("127.0.0.1", 8080))
srv.listen(5)
srv.settimeout(60.0)
Path(sys.argv[1]).touch()
try:
    while True:
        try:
            c, _ = srv.accept()
        except socket.timeout:
            break
        try:
            c.recv(1024)
            c.sendall(b"HTTP/1.0 200 OK\r\nContent-Length: 2\r\n\r\nok")
        finally:
            c.close()
except Exception:
    pass
finally:
    srv.close()
PY
HOST_PID=$!
cleanup() {
  kill "$HOST_PID" 2>/dev/null || true
  wait "$HOST_PID" 2>/dev/null || true
  rm -f "$BUILD_DIR/tcp-ready"
}
trap cleanup EXIT

for _ in $(seq 1 50); do
  [ -f "$BUILD_DIR/tcp-ready" ] && break
  kill -0 "$HOST_PID" 2>/dev/null || exit 1
  sleep 0.05
done
[[ -f "$BUILD_DIR/tcp-ready" ]] || { echo 'TCP fixture did not start' >&2; exit 1; }

echo "[2/3] Booting with e1000 user net, running tcp..."
rm -f "$BUILD_DIR/serial.log" "$BUILD_DIR/tcp.in"
printf 'help\rtcp\rhalt\r' > "$BUILD_DIR/tcp.in"
# QEMU e1000 holds RX for one virtual second after RCTL is written. At 16 ns
# per instruction the guest's bounded ARP poll spans that delay even on fast hosts.
qemu-system-x86_64 \
  -icount shift=4,sleep=off \
  -kernel "$KERNEL" -m 256M \
  -netdev user,id=n0 -device e1000,netdev=n0 \
  -object filter-dump,id=tcp,netdev=n0,file="$BUILD_DIR/tcp.pcap" \
  -serial stdio -display none -no-reboot < "$BUILD_DIR/tcp.in" > "$BUILD_DIR/serial.log" 2>"$BUILD_DIR/qemu.log" &
QPID=$!
for _ in $(seq 1 500); do
  if grep -qF "tcp: established" "$BUILD_DIR/serial.log" 2>/dev/null \
    && grep -qF "tcp: connect ok" "$BUILD_DIR/serial.log" 2>/dev/null; then
    break
  fi
  if grep -qF "tcp: connect failed" "$BUILD_DIR/serial.log" 2>/dev/null; then
    break
  fi
  kill -0 "$QPID" 2>/dev/null || break
  sleep 0.1
done
sleep 0.5
kill "$QPID" 2>/dev/null || true
wait "$QPID" 2>/dev/null || true
rm -f "$BUILD_DIR/tcp.in"

echo "--- tcp serial ---"
sed -n '/space> tcp/,/space>/p' "$BUILD_DIR/serial.log" 2>/dev/null || cat "$BUILD_DIR/serial.log"
echo "------------------"

if grep -qF 'tcp: connect 10.0.2.2:8080 failed' "$BUILD_DIR/serial.log"; then
  echo "[3/3] FAIL: guest could not connect to the TCP fixture on 8080"
  exit 1
fi

if grep -qF "tcp: established" "$BUILD_DIR/serial.log" \
  && grep -qF "tcp: connect ok" "$BUILD_DIR/serial.log"; then
  # SLIRP can accept data even when the guest's final handshake ACK is wrong.
  python3 - "$BUILD_DIR/tcp.pcap" <<'PY'
import struct, sys

with open(sys.argv[1], 'rb') as capture:
    capture.read(24)
    client = server = None
    while header := capture.read(16):
        frame = capture.read(struct.unpack_from('<I', header, 8)[0])
        if len(frame) < 54 or frame[12:14] != b'\x08\x00' or frame[23] != 6:
            continue
        tcp = 14 + 4 * (frame[14] & 15)
        src, dst, seq, ack, flags = struct.unpack_from('!HHIIxB', frame, tcp)
        if dst == 8080 and flags == 2:
            client = src
            next_seq = (seq + 1) & 0xffffffff
            server = None
        elif src == 8080 and dst == client and flags == 0x12 and ack == next_seq:
            server = (seq + 1) & 0xffffffff
        elif server is not None and src == client and dst == 8080:
            if (flags, seq, ack) != (0x10, next_seq, server):
                sys.exit(f'FAIL: expected ACK seq={next_seq} ack={server}, got flags={flags:#x} seq={seq} ack={ack}')
            break
    else:
        sys.exit('FAIL: missing TCP handshake on port 8080')
PY
  echo "[3/3] PASS: TCP handshake + shell connect ok"
  grep -E "tcp: " "$BUILD_DIR/serial.log" || true
  exit 0
fi

echo "[3/3] FAIL: no tcp: established / connect ok"
cat "$BUILD_DIR/qemu.log" >&2
grep -E "tcp: " "$BUILD_DIR/serial.log" || true
exit 1
