#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${BUILD_DIR:-/tmp/space-desktop-visual}"
SERIAL_BASE="$BUILD_DIR/serial"
SERIAL_IN="$SERIAL_BASE.in"
SERIAL_OUT="$SERIAL_BASE.out"
SERIAL_LOG="$BUILD_DIR/serial.log"
MONITOR="$BUILD_DIR/qemu-monitor.sock"
PPM="$BUILD_DIR/desktop.ppm"
PNG="$BUILD_DIR/desktop.png"

mkdir -p "$BUILD_DIR"
rm -f "$SERIAL_IN" "$SERIAL_OUT" "$SERIAL_LOG" "$MONITOR" "$PPM" "$PNG"

KERNEL=$(bash "$SCRIPT_DIR/select-kernel.sh" "$BUILD_DIR")

echo "[1/2] Capturing desktop..."
mkfifo "$SERIAL_IN" "$SERIAL_OUT"
qemu-system-x86_64 -kernel "$KERNEL" -m 256M -no-reboot \
  -vga std -display none -serial "pipe:$SERIAL_BASE" \
  -monitor "unix:$MONITOR,server,nowait" &
QPID=$!

timeout 30 cat "$SERIAL_OUT" > "$SERIAL_LOG" &
CATPID=$!
cleanup() {
  kill "$QPID" "$CATPID" 2>/dev/null || true
  wait "$QPID" "$CATPID" 2>/dev/null || true
  rm -f "$SERIAL_IN" "$SERIAL_OUT" "$MONITOR"
}
trap cleanup EXIT
for _ in $(seq 1 200); do
  grep -qF "space interactive shell" "$SERIAL_LOG" 2>/dev/null && break
  sleep 0.1
done
grep -qF "space interactive shell" "$SERIAL_LOG" || { echo "shell did not start" >&2; exit 1; }

printf 'desktop\n' > "$SERIAL_IN"
for _ in $(seq 1 100); do
  grep -qF "space: compositor running" "$SERIAL_LOG" 2>/dev/null && break
  sleep 0.1
done
grep -qF "space: compositor running" "$SERIAL_LOG" || { echo "desktop did not start" >&2; exit 1; }

for _ in $(seq 1 200); do
  grep -qF "space: compositor frame ready" "$SERIAL_LOG" 2>/dev/null && break
  sleep 0.1
done
grep -qF "space: compositor frame ready" "$SERIAL_LOG" || { echo "desktop did not paint" >&2; exit 1; }

python3 "$SCRIPT_DIR/check-qemu-frame.py" "$MONITOR" "$PPM" f e t c h ret
printf '\033' > "$SERIAL_IN"
for _ in $(seq 1 100); do
  grep -qF "space: compositor exited" "$SERIAL_LOG" 2>/dev/null && break
  sleep 0.1
done
grep -qF "space: compositor exited" "$SERIAL_LOG" || { echo "desktop did not exit" >&2; exit 1; }
printf 'halt\n' > "$SERIAL_IN"

echo "[2/2] Checking pixels..."
python3 - "$PPM" <<'PY'
from collections import Counter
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
counts = Counter(tuple(pixels[n:n + 3]) for n in range(0, len(pixels), 3))
width = int(parts[1])
height = int(parts[2])
area = width * height

# Palette from current display.in:
#   COMP-COLOR-DESKTOP  0x0B0909 = (11,9,9)
#   COMP-COLOR-PANEL    0x1B1818 = (27,24,24)
#   FB-COLOR-GREEN      0x00FF00 = (0,255,0)
#   COMP-COLOR-TERM-TEXT 0xF5F4F4 = (245,244,244)
#   COMP-COLOR-TERM-BG  0x1E1E2E = (30,30,46)
desktop_rgb = (11, 9, 9)
panel_rgb = (27, 24, 24)
term_bg_rgb = (30, 30, 46)

required = {
    "desktop bg": (desktop_rgb, area // 12),
    "panel (top/taskbar)": (panel_rgb, width * 16),
    "prompt green": ((0, 255, 0), 100),
    "term bg": (term_bg_rgb, width * 40),
}
for label, (rgb, minimum) in required.items():
    found = counts[rgb]
    if found < minimum:
        raise SystemExit(f"{label} color missing: {found} < {minimum}")

# Include antialiased coverage, but require the cyan fetch banner itself.
text_px = 0
banner_px = 0
for y in range(108, 218):
    row = y * width * 3
    for x in range(48, 408):
        r, g, b = pixels[row + x * 3:row + x * 3 + 3]
        if max(r, g, b) > 100:
            text_px += 1
        if r < 60 and min(g, b) > 120:
            banner_px += 1
if banner_px < 200:
    raise SystemExit(f"fetch output missing: {banner_px} cyan pixels")
if text_px < 1000:
    raise SystemExit(f"terminal content missing: {text_px} < 1000 pixels")

# Verify per-window translucency: the UTILITIES window (x 976..1920, y 48..~540)
# uses alpha=180, so its white content surface blends to ~(183,182,182) over the
# dark desktop instead of staying opaque white. Count blended pixels in the
# content area right of the sidebar (x > 1112).
blend_px = 0
for y in range(80, 520):
    row = y * width * 3
    for x in range(1120, 1900, 2):
        c = tuple(pixels[row + x * 3:row + x * 3 + 3])
        if 170 <= c[0] <= 195 and abs(c[0] - c[1]) <= 4 and abs(c[1] - c[2]) <= 4:
            blend_px += 1
if blend_px < 500:
    raise SystemExit(f"translucent blend missing: {blend_px} < 500 pixels")
# Count intermediate shades in the title glyphs, excluding background and controls.
aa_px = 0
for y in range(50, 72):
    row = y * width * 3
    for x in range(44, 240):
        c = tuple(pixels[row + x * 3:row + x * 3 + 3])
        if 86 <= c[0] <= 254 and max(c) - min(c) <= 6:
            aa_px += 1
if aa_px < 200:
    raise SystemExit(f"anti-aliased title text missing: {aa_px} < 200 pixels")
print(f"PASS: desktop visual pixels present (text_px={text_px}, blend_px={blend_px}, aa_px={aa_px})")
PY

if command -v sips >/dev/null 2>&1; then
  sips -s format png "$PPM" --out "$PNG" >/dev/null
  echo "  screenshot: $PNG"
else
  echo "  screenshot: $PPM"
fi
