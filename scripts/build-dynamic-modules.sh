#!/usr/bin/env bash
set -euo pipefail

# build-dynamic-modules.sh — Build the dynamic-module images:
#   good: kernel + libspace (kind 7) + appapi (14) + user-hello/echo (5/6) + dynmod (8)
#         — runapp calc loads a test consumer (9) of dynmod and libspace;
#         — runapp sysinfo loads a cross-page data consumer (19) of dynmod,
#           appapi, libspace, and kernel memory helpers.
#   deny: kernel + dynbad (kind 8)
#         — dynbad imports no-such-service; loader must deny and boot on.
# The kernel boot image carries its own export table (dynamic nanokernel).

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SPACE_DIR="$(dirname "$SCRIPT_DIR")"
# shellcheck source=inauguration-dir.sh
source "$SCRIPT_DIR/inauguration-dir.sh"
INAUG_DIR="$(inauguration_dir "$SPACE_DIR")"
BUILD_DIR="${BUILD_DIR:-/tmp/space-dynmod}"
IN="${IN:-$INAUG_DIR/in-cli/target/release/in}"

LIB_BASE=0x3F000000
API_BASE=0x3E000000
HELLO_BASE=0x70000000
ECHO_BASE=0x71000000
DYNMOD_BASE=0x72000000
DATA_CONSUMER_BASE=0x7C000000
DYNBAD_BASE=0x72000000

mkdir -p "$BUILD_DIR"

echo "[1/3] Building compiler and trampoline..."
[ -x "$IN" ] || cargo build --release -q --manifest-path "$INAUG_DIR/in-cli/Cargo.toml"
NASM="${NASM:-nasm}"
"$NASM" -f bin "$SPACE_DIR/boot/multiboot.asm" -o "$BUILD_DIR/trampoline.bin"

echo "[2/3] Compiling kernel, library, and dynamic modules..."
"$IN" compile --path "$SPACE_DIR/kernel/kernel-root.in" --entry kernel-entry --emit boot \
  --trampoline "$BUILD_DIR/trampoline.bin" \
  --target native --target-triple x86_64-unknown-none --linkage static-lib \
  --out "$BUILD_DIR/kernel.bin" >/dev/null

"$IN" compile --path "$SPACE_DIR/components/guests/libspace.in" --entry lib-entry \
  --target native --target-triple x86_64-unknown-none --emit sci \
  --base "$LIB_BASE" --out "$BUILD_DIR/libspace.sci"

"$IN" compile --path "$SPACE_DIR/components/guests/appapi.in" --entry api-entry \
  --target native --target-triple x86_64-unknown-none --emit sci \
  --base "$API_BASE" --out "$BUILD_DIR/appapi.sci"

"$IN" compile --path "$SPACE_DIR/components/guests/user-hello.in" --entry hello-entry \
  --target native --target-triple x86_64-unknown-none --emit sci \
  --base "$HELLO_BASE" --out "$BUILD_DIR/user-hello.sci"

"$IN" compile --path "$SPACE_DIR/components/guests/user-echo.in" --entry echo-entry \
  --target native --target-triple x86_64-unknown-none --emit sci \
  --base "$ECHO_BASE" --out "$BUILD_DIR/user-echo.sci"

"$IN" compile --path "$SPACE_DIR/components/guests/dyn-mod.in" --entry dyn-mod-entry \
  --target native --target-triple x86_64-unknown-none --emit sci \
  --base "$DYNMOD_BASE" --out "$BUILD_DIR/dynmod.sci"

"$IN" compile --path "$SPACE_DIR/components/guests/dyn-consumer.in" --entry app-calc-entry \
  --target native --target-triple x86_64-unknown-none --emit sci \
  --base 0x73000000 --out "$BUILD_DIR/consumer.sci"

"$IN" compile --path "$SPACE_DIR/components/guests/dyn-data-consumer.in" --entry app-sysinfo-entry \
  --target native --target-triple x86_64-unknown-none --emit sci \
  --base "$DATA_CONSUMER_BASE" --out "$BUILD_DIR/data-consumer.sci"

"$IN" compile --path "$SPACE_DIR/components/guests/dyn-bad.in" --entry dyn-bad-entry \
  --target native --target-triple x86_64-unknown-none --emit sci \
  --base "$DYNBAD_BASE" --out "$BUILD_DIR/dynbad.sci"

echo "[3/3] Assembling images..."
python3 "$SCRIPT_DIR/pack-sci-image.py" "$BUILD_DIR/kernel.bin" "$BUILD_DIR/combined.bin" \
  "7:$BUILD_DIR/libspace.sci" "14:$BUILD_DIR/appapi.sci" \
  "5:$BUILD_DIR/user-hello.sci" "6:$BUILD_DIR/user-echo.sci" \
  "8:$BUILD_DIR/dynmod.sci" "9:$BUILD_DIR/consumer.sci" \
  "19:$BUILD_DIR/data-consumer.sci"

python3 "$SCRIPT_DIR/pack-sci-image.py" "$BUILD_DIR/kernel.bin" "$BUILD_DIR/deny.bin" \
  "8:$BUILD_DIR/dynbad.sci"

echo "Done. Boot with:"
echo "  qemu-system-x86_64 -kernel $BUILD_DIR/combined.bin -m 256M -nographic -no-reboot -serial stdio"
