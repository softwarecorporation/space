#!/usr/bin/env bash
set -euo pipefail
# Reuse build-images.sh output. Instrument only the desktop's driver copy:
# the kernel and every CPL3 window still load their normal binaries.
build=${BUILD_DIR:?build-images.sh output required}
probe=$build/tree
mkdir -p "$probe/components/desktop" "$probe/components/text" "$probe/protocol"
cp protocol/*.in "$probe/protocol/"
cp components/text/*.in "$probe/components/text/"
cp components/{ui-tokens,crepus-storage.generated}.in "$probe/components/"
cp components/desktop/*.in "$probe/components/desktop/"
python3 - "$probe/components" <<'PY'
from pathlib import Path
import sys

root = Path(sys.argv[1])
def hook(file, anchor, line):
    path = root / file
    source = path.read_text()
    if source.count(anchor) != 1:
        sys.exit(f'expected one {anchor!r} in {path}')
    path.write_text(source.replace(anchor, anchor + '\n' + line))

driver = root / 'crepus-view.in'
driver.write_text(Path('components/crepus-view.in').read_text() + '\n' + Path('scripts/crepus-tree-probe.in').read_text())
hook('crepus-view.in', 'fn view-replay(slot: Int, a: Int, b: Int, c: Int) -> void {', '  probe-tree(slot)')
hook('desktop/desktop-apps.in', '      tab-count = 0', '      probe-editor += 1')
hook('desktop/app-desktop.in', '    if desk-dirty != 0 {', '      probe-begin()')
hook('desktop/app-desktop.in', '      desk-frame-count += 1', '      api-writeline(COM1, "view-presented")')
PY
"${IN:?explicit source-built compiler required}" compile --path "$probe/components/desktop/app-desktop.in" \
  --entry app-desktop-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x6C000000 --out "$probe/desktop.sci"
python3 scripts/pack-sci-image.py "$build/kernel-standard.bin" "$probe/image.bin" \
  "7:$build/libspace.sci" "14:$build/appapi.sci" "49:$probe/desktop.sci" \
  "54:$build/window-calc.sci" "55:$build/window-radix.sci" "56:$build/window-clocks.sci" \
  "57:$build/window-calendar.sci" "58:$build/window-reader.sci" "59:$build/window-graph.sci" \
  "60:$build/window-hex.sci" "61:$build/window-monitor.sci" "62:$build/window-tasks.sci" \
  "63:$build/window-settings.sci" "64:$build/window-terminal.sci" "65:$build/window-files.sci" \
  "66:$build/window-editor.sci"
python3 scripts/check-crepus-tree.py "$probe"
