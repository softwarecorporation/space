#!/usr/bin/env bash
set -euo pipefail
# Use the normal kernel, desktop, libraries and guest. Only the probe build
# attempts a supervisor read, on a key the stock Calculator ignores.
build=${BUILD_DIR:?build-images.sh output required}
probe=$build/probe
mkdir -p "$probe/components/desktop" "$probe/protocol"
cp protocol/*.in "$probe/protocol/"
cp components/desktop/window-*.in "$probe/components/desktop/"
sed -i '/^fn calc-key(ch: Int)/a\  if ch == 33 { store64(RESULT, load64(0x100000)); return }' "$probe/components/desktop/window-calc.in"
"${IN:?source-built compiler required}" compile --path "$probe/components/desktop/window-calc.in" \
  --entry calculator-entry --target native --target-triple x86_64-unknown-none \
  --emit sci --base 0x6D000000 --out "$probe/calc.sci"
python3 scripts/pack-sci-image.py "$build/kernel-standard.bin" "$probe/image.bin" \
  "7:$build/libspace.sci" "14:$build/appapi.sci" "49:$build/app-desktop.sci" "54:$probe/calc.sci"
python3 scripts/check-desktop-shells.py --image "$probe/image.bin" --out-dir "$probe/screens" --window-probe
