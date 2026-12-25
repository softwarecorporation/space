#!/usr/bin/env bash
# SPDP surface-pipeline proof (compositor/client split groundwork).
#
# Runs the `dsp demo` shell command: a client-owned pool buffer is filled with
# a red/green checker pattern, attached + committed to a surface via the SPDP
# surface API, and composited once onto the framebuffer. The screenshot is
# checked for the checker colors (red/green) and the dark-blue composite
# background. A separate probe boots the same compositor with three clipped
# layers and checks the framebuffer after each teardown.
#
# Usage:
#   bash scripts/check-spdp-composite.sh
#   KERNEL_BIN=/path/kernel.bin bash scripts/check-spdp-composite.sh
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SPACE_DIR="$(dirname "$SCRIPT_DIR")"
# shellcheck source=inauguration-dir.sh
source "$SCRIPT_DIR/inauguration-dir.sh"
INAUG_DIR="$(inauguration_dir "$SPACE_DIR")"
BUILD_DIR="${BUILD_DIR:-/tmp/space-spdp-composite}"
IN="${IN:-$INAUG_DIR/in-cli/target/release/in}"
SERIAL_BASE="$BUILD_DIR/serial"
SERIAL_IN="$SERIAL_BASE.in"
SERIAL_OUT="$SERIAL_BASE.out"
SERIAL_LOG="$BUILD_DIR/serial.log"
MONITOR="$BUILD_DIR/qemu-monitor.sock"
PPM="$BUILD_DIR/composite.ppm"
QEMU_PID_FILE="$BUILD_DIR/qemu.pid"
CATPID=""
cleanup() {
  if [ -S "$MONITOR" ]; then
    printf 'quit\n' | timeout 1 nc -U "$MONITOR" >/dev/null 2>&1 || true
  fi
  if [ -f "$QEMU_PID_FILE" ]; then
    kill "$(cat "$QEMU_PID_FILE")" 2>/dev/null || true
  fi
  if [ -n "$CATPID" ]; then kill "$CATPID" 2>/dev/null || true; fi
  rm -f "$SERIAL_IN" "$SERIAL_OUT" "$MONITOR" "$QEMU_PID_FILE"
}

mkdir -p "$BUILD_DIR"
rm -f "$SERIAL_IN" "$SERIAL_OUT" "$SERIAL_LOG" "$MONITOR" "$PPM" "$QEMU_PID_FILE"

echo "[1/5] Building kernel and overlap probe..."
[ -x "$IN" ] || cargo build --release -q --manifest-path "$INAUG_DIR/in-cli/Cargo.toml"
"${NASM:-nasm}" -f bin "$SPACE_DIR/boot/multiboot.asm" -o "$BUILD_DIR/trampoline.bin"
[ "$(wc -c < "$BUILD_DIR/trampoline.bin")" -eq 4096 ] || { echo "trampoline size error" >&2; exit 1; }
compile() {
  "$IN" compile --path "$1" --entry "$2" --emit boot \
    --trampoline "$BUILD_DIR/trampoline.bin" \
    --target native --target-triple x86_64-unknown-none --linkage static-lib \
    --out "$3"
}
KERNEL=${KERNEL_BIN:-$BUILD_DIR/kernel.bin}
if [ -z "${KERNEL_BIN:-}" ]; then compile "$SPACE_DIR/kernel/kernel-root.in" kernel-entry "$KERNEL"; fi
compile "$SCRIPT_DIR/spdp-overlap-probe.in" overlap-entry "$BUILD_DIR/overlap.bin"

boot() {
  mkfifo "$SERIAL_IN" "$SERIAL_OUT"
  qemu-system-x86_64 -kernel "$1" -m 256M -no-reboot \
    -vga std -display none -serial "pipe:$SERIAL_BASE" \
    -monitor "unix:$MONITOR,server,nowait" -pidfile "$QEMU_PID_FILE" -daemonize
  timeout 30 cat "$SERIAL_OUT" > "$SERIAL_LOG" &
  CATPID=$!
}
wait_for() {
  for _ in $(seq 1 200); do
    grep -qF "$1" "$SERIAL_LOG" 2>/dev/null && return
    sleep 0.1
  done
  echo "Missing $1 in $SERIAL_LOG" >&2
  exit 1
}

echo "[2/5] Booting to shell..."
trap cleanup EXIT
boot "$KERNEL"
wait_for "space interactive shell"
echo "[3/5] Running dsp demo..."
printf 'dsp demo\n' > "$SERIAL_IN"
wait_for "dsp: demo composited"
python3 "$SCRIPT_DIR/check-qemu-frame.py" "$MONITOR" "$PPM"
printf 'halt\n' > "$SERIAL_IN"
cleanup

echo "[4/5] Checking composite pixels..."
python3 - "$PPM" <<'PY'
from pathlib import Path
import sys

data = Path(sys.argv[1]).read_bytes()
parts = []
i = 0
while len(parts) < 4:
    j = data.find(b"\n", i)
    line = data[i:j].strip()
    i = j + 1
    if line and not line.startswith(b"#"):
        parts.extend(line.split())
if parts[0] != b"P6" or int(parts[1]) != 1920 or int(parts[2]) != 1080:
    raise SystemExit("unexpected screendump format")
pixels = data[i:]
width = int(parts[1])
height = int(parts[2])

# Surface is placed at (40,80), 96x32, red/green 8px checker. The composite
# fills the screen with dark blue (0x00000080 -> RGB (0,0,128)) first.
def c(x, y):
    row = y * width * 3 + x * 3
    return tuple(pixels[row:row + 3])

red = green = blue = 0
for y in range(80, 112):
    for x in range(40, 136):
        col = c(x, y)
        expected = (255, 0, 0) if (((x-40)//8 + (y-80)//8) % 2 == 0) else (0, 255, 0)
        if col != expected:
            raise SystemExit(f"surface pixel {x},{y}: {col} != {expected}")
        if col == (255, 0, 0):
            red += 1
        elif col == (0, 255, 0):
            green += 1
        elif col == (0, 0, 128):
            blue += 1
# Probe both the old transposed placement and every invalid-slice pixel.
for x,y in [(80,40),(39,80),(136,80),(40,112)]:
    if c(x,y) != (0,0,128):
        raise SystemExit(f"surface escaped geometry at {x},{y}: {c(x,y)}")
for y in range(200,232):
    for x in range(400,496):
        if c(x,y) != (0,0,128):
            raise SystemExit(f"out-of-pool slice rendered at {x},{y}")
# Dark-blue background outside the surface.
bg = 0
for n in range(0, width * height, 7):
    col = c(n % width, n // width)
    if col == (0, 0, 128):
        bg += 1

print(f"checker: red={red} green={green} blue={blue}; bg samples={bg}")
if red < 500 or green < 500:
    raise SystemExit(f"checker pattern missing: red={red} green={green}")
if bg < 5000:
    raise SystemExit(f"composite background missing: {bg} < 5000")
print("PASS: spdp surface composited (red/green checker on dark-blue bg)")
PY

echo "[5/5] Checking clipped overlap and teardown..."
SERIAL_LOG="$BUILD_DIR/overlap.log"
boot "$BUILD_DIR/overlap.bin"
for stage in stacked 'middle gone' 'foreground gone'; do
  wait_for "$stage"
  path="$BUILD_DIR/${stage// /-}.ppm"
  rm -f "$path"
  python3 "$SCRIPT_DIR/check-qemu-frame.py" "$MONITOR" "$path"
  printf x > "$SERIAL_IN"
done
python3 - "$BUILD_DIR" <<'PY'
from pathlib import Path
import sys

for stage in ('stacked', 'middle-gone', 'foreground-gone'):
    frame = (Path(sys.argv[1]) / (stage + '.ppm')).read_bytes().split(b'\n', 3)
    assert frame[:3] == [b'P6', b'1920 1080', b'255']
    pixels = frame[3]
    # Compare the whole scanout, including the next row after each clipped edge.
    expected = bytearray(b'\x00\x00\x80' * (1920 * 1080))
    def put(x, y, rgb):
        offset = (y * 1920 + x) * 3
        expected[offset:offset+3] = bytes(rgb)

    for y in range(1030, 1080):
        for x in range(1840, 1920):
            if stage != 'foreground-gone' and x >= 1888 and y >= 1060:
                put(x, y, (32, 48 + y - 1060, 192 + x - 1888))
            elif stage == 'stacked' and x >= 1860:
                put(x, y, (224, 16 + y - 1030, 16 + x - 1860))
            elif y >= 1042:
                put(x, y, (0, 160 + y - 1042, 32 + x - 1840))
    cx, cy = (1888, 1069) if stage == 'stacked' else (40, 40)
    for delta in range(-8, 9):
        put(cx + delta, cy, (255, 255, 255))
        put(cx, cy + delta, (255, 255, 255))
    assert len(pixels) == len(expected)
    if pixels != expected:
        i = next(i for i, value in enumerate(pixels) if value != expected[i]) // 3
        raise SystemExit(f'{stage}: incorrect pixel at {i % 1920},{i // 1920}')
    print(f'PASS: {stage} including clipped edges and former cursor footprint')
PY
