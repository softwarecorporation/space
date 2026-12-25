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
python3 - "$PPM" "$(dirname "$SCRIPT_DIR")" <<'PY'
from collections import Counter
from pathlib import Path
import sys
import re
import runpy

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
term_rgb = (245, 244, 244)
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

# Utilities rows blend graphite at alpha 238 over the desktop.
surface = (40, 40, 45)
blend_rgb = tuple((s * 238 + d * 17 + 255) >> 8 for s, d in zip(surface, desktop_rgb))
blend_px = 0
for y in range(80, 520):
    row = y * width * 3
    for x in range(1120, 1900, 2):
        c = tuple(pixels[row + x * 3:row + x * 3 + 3])
        if c == blend_rgb:
            blend_px += 1
if blend_px < 500:
    raise SystemExit(f"translucent blend missing: {blend_px} < 500 pixels")
# The active renderer uses the Geist bold and mono banks, not the DejaVu
# fallback bitmaps. Rasterize the packed outlines independently on the host.
root = Path(sys.argv[2])
SfntFont = runpy.run_path(str(root/'scripts/pack-ttf-asset.py'))['SfntFont']
font = SfntFont((root/'assets/fonts/SpaceGeist.ttf').read_bytes())
em = font.get_head()['unitsPerEm']
pairs = (root/'components/display/font-asset-spacegeist.in').read_text()
bold_kern = {v >> 18: (v & 511) - 320 for v in map(lambda s: int(s, 16), re.findall(r'0x[0-9A-F]+', pairs))}

def edges(contour):
    for i, control in enumerate(contour):
        left, right = contour[i-1], contour[(i+1) % len(contour)]
        if control[2]:
            if right[2]:
                yield control[:2], right[:2]
            continue
        a, b = [p[:2] if p[2] else tuple(int((p[j]+control[j])/2) for j in (0,1)) for p in (left,right)]
        prev = a
        for t in range(1, 5):
            point = tuple(int(((4-t)**2*a[j] + 2*t*(4-t)*control[j] + t*t*b[j])/16) for j in (0,1))
            yield prev, point
            prev = point

def glyph(gid, size, advance):
    # Coordinates are in 1/256 pixels. Signed divisions truncate toward zero.
    origin = advance*128 - font.get_glyph_advance(gid)*size*128//em
    baseline = (font.get_hhea()['ascender']*size + em//2)//em * 256
    def scale(p):
        return origin + int(p[0]*size*256/em), baseline - int(p[1]*size*256/em)
    lines = [(scale(a), scale(b)) for contour in font.get_glyph_contours(gid)[0] for a,b in edges(contour)]
    mask = Counter()
    for y in range(32, size*256, 64):
        hits = sorted((x0 + int((y-y0)*(x1-x0)/(y1-y0)), 1 if y1>y0 else -1)
                      for (x0,y0),(x1,y1) in lines if min(y0,y1) <= y < max(y0,y1))
        winding = 0
        for (start, delta), (end, _) in zip(hits, hits[1:]):
            winding += delta
            if winding:
                for x in range(max(0,start//256), min(max(4,advance),(end+255)//256)):
                    overlap = min(end,(x+1)*256) - max(start,x*256)
                    mask[x,y//256] += (overlap+2)//4
    return mask

def check_run(text, x0, y0, fg, bg=term_bg_rgb, bold=False):
    bank, size, strength = (0x4000, 14, 7) if bold else (0x8000, 16, 12)
    expected = {}
    cursor = prev = 0
    for cp in map(ord, text):
        if bold:
            k = bold_kern.get(prev*128+cp, 0)
            cursor += (1 if k >= 0 else -1) * ((abs(k)*size+500)//1000)
        gid = font.map_codepoint(bank+cp)
        advance = (font.get_glyph_advance(gid)*size+em//2)//em
        for (x,y), coverage in glyph(gid, size, advance).items():
            a = min(255, coverage)
            a += (a*(255-a)*strength+4096) >> 13
            dst = expected.get((cursor+x,y), bg)
            expected[cursor+x,y] = tuple((s*a+d*(255-a)+127)//255 for s,d in zip(fg,dst))
        cursor += advance
        prev = cp
    for y in range(size):
        for x in range(cursor):
            offset = ((y0+y)*width+x0+x)*3
            if tuple(pixels[offset:offset+3]) != expected.get((x,y), bg):
                raise SystemExit(f'native glyph/content differs: {text} at {x0+x},{y0+y}')

check_run('Terminal 1', 44, 55, (244,244,245), surface, bold=True)
check_run('fetch', 48, 116, term_rgb)
check_run('SPACEOS', 48, 145, (0,255,255))
check_run('0.2.0', 138, 145, term_rgb)
print(f"PASS: desktop visual pixels and glyphs present (text_px={text_px}, blend_px={blend_px})")
PY

if command -v sips >/dev/null 2>&1; then
  sips -s format png "$PPM" --out "$PNG" >/dev/null
  echo "  screenshot: $PNG"
else
  echo "  screenshot: $PPM"
fi
