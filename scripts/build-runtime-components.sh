#!/usr/bin/env bash
set -euo pipefail

# Compile the display, input and volume components and package their SCI
# images with the selected kernel using the boot image table.
# The optional selftest is an explicit read-only SCI artifact; it never needs a
# persistent filesystem diagnostic file to be created or overwritten.

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SPACE_DIR="$(dirname "$SCRIPT_DIR")"
# shellcheck source=inauguration-dir.sh
source "$SCRIPT_DIR/inauguration-dir.sh"
INAUG_DIR="$(inauguration_dir "$SPACE_DIR")"
BUILD_DIR="${BUILD_DIR:-/tmp/space-runtime}"
IN="${IN:-$INAUG_DIR/in-cli/target/release/in}"

DISPLAY_BASE=0x40000000
INPUT_BASE=0x50000000
VOLUME_BASE=0x60000000

mkdir -p "$BUILD_DIR"

echo "[1/3] Selecting compiler..."
[ -x "$IN" ] || cargo build --release -q --manifest-path "$INAUG_DIR/in-cli/Cargo.toml"

echo "[2/3] Selecting kernel and compiling runtime components..."
KERNEL_BIN="$(IN="$IN" bash "$SCRIPT_DIR/select-kernel.sh" "$BUILD_DIR")"

"$IN" compile --path "$SPACE_DIR/components/display/display-standalone.in" --entry display-entry \
  --target native --target-triple x86_64-unknown-none --emit sci \
  --base "$DISPLAY_BASE" --out "$BUILD_DIR/display.sci"

"$IN" compile --path "$SPACE_DIR/components/devices/input.in" --entry input-entry \
  --target native --target-triple x86_64-unknown-none --emit sci \
  --base "$INPUT_BASE" --out "$BUILD_DIR/input.sci"
"$IN" compile --path "$SPACE_DIR/components/storage/volume.in" --entry volume-entry \
  --target native --target-triple x86_64-unknown-none --emit sci \
  --base "$VOLUME_BASE" --out "$BUILD_DIR/volume.sci"

"$IN" compile --path "$SPACE_DIR/fixtures/runtime-components/selftest.in" --entry runtime-selftest-entry \
  --target native --target-triple x86_64-unknown-none --emit sci \
  --base 0x63000000 --out "$BUILD_DIR/selftest.sci"

echo "[3/3] Assembling combined boot image..."
python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/combined.bin" \
  "2:$BUILD_DIR/display.sci" "3:$BUILD_DIR/input.sci" "4:$BUILD_DIR/volume.sci" "73:$BUILD_DIR/selftest.sci"

echo "Done. Boot with:"
echo "  qemu-system-x86_64 -kernel $BUILD_DIR/combined.bin -m 512M -rtc base=utc -vga std -serial stdio -display none"
