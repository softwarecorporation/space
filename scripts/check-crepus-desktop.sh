#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SPACE_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="${BUILD_DIR:-/tmp/space-crepus-desktop}"
mkdir -p "$BUILD_DIR"
template="$SPACE_DIR/ui/preview/desktop.crepus"
crepus embedded check "$template"
crepus native ir "$template" > "$BUILD_DIR/desktop.json"
rm -f "$BUILD_DIR/desktop.ppm"
crepus embedded snapshot "$template" --width 1280 --height 800 --out "$BUILD_DIR/desktop.ppm"
python3 - "$BUILD_DIR" <<'PY'
import json
import sys
from pathlib import Path

out = Path(sys.argv[1])
nodes = list(json.loads((out / 'desktop.json').read_text())['root'])
bindings = []
while nodes:
    node = nodes.pop()
    nodes.extend(node.get('children', []))
    if node['kind'] == 'text' and node.get('content') and 'bind' in node:
        bindings.append(node['bind'])
expected = ['active_app', 'editor_file', 'editor_file', 'storage_mode', 'typed_text']
if sorted(bindings) != expected:
    sys.exit(f'desktop fixture lost or changed text bindings: {bindings}')

with (out / 'desktop.ppm').open('rb') as image:
    if image.readline().strip() != b'P6' or image.readline().split() != [b'1280', b'800'] or image.readline().strip() != b'255':
        sys.exit('expected a 1280x800 RGB preview')
    pixels = image.read()
    if len(pixels) != 1280 * 800 * 3 or pixels == pixels[:3] * (1280 * 800):
        sys.exit('desktop preview is incomplete or blank')
PY
echo "PASS: host fixture bindings and preview: $BUILD_DIR/desktop.ppm (no QEMU)"
