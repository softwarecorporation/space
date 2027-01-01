#!/usr/bin/env bash
set -euo pipefail

# build-images.sh — Build the two distributable boot images (Space 0.1.0):
#
#   standard.bin — full nanokernel (network, NVMe/USB, personalities,
#                  display/input) + libspace + Rust libraries + user demos + dynmod + apps.
#   minimal.bin  — core-only nanokernel (serial, VM, domains, dynamic
#                  linking, filesystem shell) + libspace + apps.
#
# Apps are preinstalled dynamic modules (boot kinds 9-13) that bind kernel
# services and libspace at load time and run on demand via `runapp`.

# Default remains the full two-image build. A targeted build never certifies
# the other variant; this allows standard-app testing while minimal is broken.
VARIANT=all
if [ "$#" -gt 0 ]; then
  if [ "$#" -ne 2 ] || [ "$1" != --variant ]; then
    echo "usage: $0 [--variant all|standard|minimal]" >&2
    exit 2
  fi
  VARIANT="$2"
fi
case "$VARIANT" in
  all|standard|minimal) ;;
  *) echo "unknown image variant: $VARIANT" >&2; exit 2 ;;
esac

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SPACE_DIR="$(dirname "$SCRIPT_DIR")"
# shellcheck source=inauguration-dir.sh
source "$SCRIPT_DIR/inauguration-dir.sh"
INAUG_DIR="$(inauguration_dir "$SPACE_DIR")"
BUILD_DIR="${BUILD_DIR:-/tmp/space-images}"
IN="${IN:-$INAUG_DIR/in-cli/target/release/in}"
GUI_PROFILE="${GUI_PROFILE:-protected}"
case "$GUI_PROFILE" in
  legacy|window|protected) ;;
  *) echo "unknown native GUI profile: $GUI_PROFILE" >&2; exit 2 ;;
esac

LIB_BASE=0x3F000000
API_BASE=0x3E000000
HELLO_BASE=0x70000000
ECHO_BASE=0x71000000
DYNMOD_BASE=0x72000000
CALC_BASE=0x73000000
NOTES_BASE=0x74000000
HD_BASE=0x75000000
SYSMON_BASE=0x76000000
BENCH_BASE=0x77000000
FILES_BASE=0x78000000
CLOCK_BASE=0x79000000
SUM_BASE=0x7A000000
MAN_BASE=0x7B000000
SYSINFO_BASE=0x7C000000
GREP_BASE=0x68000000
WC_BASE=0x69000000
TREE_BASE=0x6A000000
DIFF_BASE=0x6B000000
DESKTOP_BASE=0x6C000000

mkdir -p "$BUILD_DIR"

echo "[1/3] Building compiler and trampoline..."
[ -x "$IN" ] || cargo build --release -q --manifest-path "$INAUG_DIR/in-cli/Cargo.toml"
NASM="${NASM:-nasm}"
"$NASM" -f bin "$SPACE_DIR/boot/multiboot.asm" -o "$BUILD_DIR/trampoline.bin"

sci() { # path entry base out
  "$IN" compile --path "$1" --entry "$2" \
    --target native --target-triple x86_64-unknown-none --emit sci \
    --base "$3" --out "$4"
}

echo "[2/3] Compiling shared libraries, demos, and apps..."
sci "$SPACE_DIR/components/guests/libspace.in" lib-entry "$LIB_BASE" "$BUILD_DIR/libspace.sci"
sci "$SPACE_DIR/components/guests/appapi.in" api-entry "$API_BASE" "$BUILD_DIR/appapi.sci"
sci "$SPACE_DIR/components/guests/user-hello.in" hello-entry "$HELLO_BASE" "$BUILD_DIR/user-hello.sci"
sci "$SPACE_DIR/components/guests/user-echo.in" echo-entry "$ECHO_BASE" "$BUILD_DIR/user-echo.sci"
sci "$SPACE_DIR/components/guests/dyn-mod.in" dyn-mod-entry "$DYNMOD_BASE" "$BUILD_DIR/dynmod.sci"
sci "$SPACE_DIR/components/apps/app-calc.in" app-calc-entry "$CALC_BASE" "$BUILD_DIR/app-calc.sci"
sci "$SPACE_DIR/components/apps/app-notes.in" app-notes-entry "$NOTES_BASE" "$BUILD_DIR/app-notes.sci"
sci "$SPACE_DIR/components/apps/app-hd.in" app-hd-entry "$HD_BASE" "$BUILD_DIR/app-hd.sci"
sci "$SPACE_DIR/components/apps/app-sysmon.in" app-sysmon-entry "$SYSMON_BASE" "$BUILD_DIR/app-sysmon.sci"
sci "$SPACE_DIR/components/apps/app-bench.in" app-bench-entry "$BENCH_BASE" "$BUILD_DIR/app-bench.sci"
sci "$SPACE_DIR/components/apps/app-files.in" app-files-entry "$FILES_BASE" "$BUILD_DIR/app-files.sci"
sci "$SPACE_DIR/components/apps/app-clock.in" app-clock-entry "$CLOCK_BASE" "$BUILD_DIR/app-clock.sci"
sci "$SPACE_DIR/components/apps/app-sum.in" app-sum-entry "$SUM_BASE" "$BUILD_DIR/app-sum.sci"
sci "$SPACE_DIR/components/apps/app-man.in" app-man-entry "$MAN_BASE" "$BUILD_DIR/app-man.sci"
sci "$SPACE_DIR/components/apps/app-sysinfo.in" app-sysinfo-entry "$SYSINFO_BASE" "$BUILD_DIR/app-sysinfo.sci"
sci "$SPACE_DIR/components/apps/app-grep.in" app-grep-entry "$GREP_BASE" "$BUILD_DIR/app-grep.sci"
sci "$SPACE_DIR/components/apps/app-wc.in" app-wc-entry "$WC_BASE" "$BUILD_DIR/app-wc.sci"
sci "$SPACE_DIR/components/apps/app-tree.in" app-tree-entry "$TREE_BASE" "$BUILD_DIR/app-tree.sci"
sci "$SPACE_DIR/components/apps/app-diff.in" app-diff-entry "$DIFF_BASE" "$BUILD_DIR/app-diff.sci"
sci "$SPACE_DIR/components/desktop/app-desktop.in" app-desktop-entry "$DESKTOP_BASE" "$BUILD_DIR/app-desktop.sci"
sci "$SPACE_DIR/components/desktop/window-calc.in" calculator-entry 0x6D000000 "$BUILD_DIR/window-calc.raw.sci"
python3 "$SCRIPT_DIR/pack-spdp-sci.py" --profile calculator "$BUILD_DIR/window-calc.raw.sci" \
  "$BUILD_DIR/window-calc.raw.component-metadata.json" "$BUILD_DIR/window-calc.sci"
sci "$SPACE_DIR/components/desktop/desktop-radix.in" radix-entry 0x6E000000 "$BUILD_DIR/window-radix.raw.sci"
python3 "$SCRIPT_DIR/pack-spdp-sci.py" --profile radix "$BUILD_DIR/window-radix.raw.sci" \
  "$BUILD_DIR/window-radix.raw.component-metadata.json" "$BUILD_DIR/window-radix.sci"
sci "$SPACE_DIR/components/desktop/window-clocks.in" clocks-entry 0x6F000000 "$BUILD_DIR/window-clocks.raw.sci"
python3 "$SCRIPT_DIR/pack-spdp-sci.py" --profile clocks "$BUILD_DIR/window-clocks.raw.sci" \
  "$BUILD_DIR/window-clocks.raw.component-metadata.json" "$BUILD_DIR/window-clocks.sci"
sci "$SPACE_DIR/components/desktop/window-calendar.in" calendar-entry 0x6C000000 "$BUILD_DIR/window-calendar.raw.sci"
python3 "$SCRIPT_DIR/pack-spdp-sci.py" --profile calendar "$BUILD_DIR/window-calendar.raw.sci" \
  "$BUILD_DIR/window-calendar.raw.component-metadata.json" "$BUILD_DIR/window-calendar.sci"
sci "$SPACE_DIR/components/desktop/window-reader.in" reader-entry 0x6B000000 "$BUILD_DIR/window-reader.raw.sci"
python3 "$SCRIPT_DIR/pack-spdp-sci.py" --profile reader "$BUILD_DIR/window-reader.raw.sci" \
  "$BUILD_DIR/window-reader.raw.component-metadata.json" "$BUILD_DIR/window-reader.sci"
sci "$SPACE_DIR/components/desktop/window-graph.in" graph-entry 0x6A000000 "$BUILD_DIR/window-graph.raw.sci"
python3 "$SCRIPT_DIR/pack-spdp-sci.py" --profile graph "$BUILD_DIR/window-graph.raw.sci" \
  "$BUILD_DIR/window-graph.raw.component-metadata.json" "$BUILD_DIR/window-graph.sci"
sci "$SPACE_DIR/components/desktop/window-monitor.in" monitor-entry 0x68000000 "$BUILD_DIR/window-monitor.raw.sci"
python3 "$SCRIPT_DIR/pack-spdp-sci.py" --profile monitor "$BUILD_DIR/window-monitor.raw.sci" \
  "$BUILD_DIR/window-monitor.raw.component-metadata.json" "$BUILD_DIR/window-monitor.sci"
sci "$SPACE_DIR/components/desktop/window-settings.in" settings-entry 0x66000000 "$BUILD_DIR/window-settings.raw.sci"
python3 "$SCRIPT_DIR/pack-spdp-sci.py" --profile settings "$BUILD_DIR/window-settings.raw.sci" \
  "$BUILD_DIR/window-settings.raw.component-metadata.json" "$BUILD_DIR/window-settings.sci"
sci "$SPACE_DIR/components/desktop/window-hex.in" hex-entry 0x69000000 "$BUILD_DIR/window-hex.raw.sci"
python3 "$SCRIPT_DIR/pack-spdp-sci.py" --profile hex "$BUILD_DIR/window-hex.raw.sci" \
  "$BUILD_DIR/window-hex.raw.component-metadata.json" "$BUILD_DIR/window-hex.sci"
sci "$SPACE_DIR/components/desktop/window-tasks.in" tasks-entry 0x67000000 "$BUILD_DIR/window-tasks.raw.sci"
python3 "$SCRIPT_DIR/pack-spdp-sci.py" --profile tasks "$BUILD_DIR/window-tasks.raw.sci" \
  "$BUILD_DIR/window-tasks.raw.component-metadata.json" "$BUILD_DIR/window-tasks.sci"
sci "$SPACE_DIR/components/desktop/window-terminal.in" terminal-entry 0x65000000 "$BUILD_DIR/window-terminal.raw.sci"
sci "$SPACE_DIR/components/desktop/window-files.in" files-entry 0x64000000 "$BUILD_DIR/window-files.raw.sci"
python3 "$SCRIPT_DIR/pack-spdp-sci.py" --profile terminal "$BUILD_DIR/window-terminal.raw.sci" \
  "$BUILD_DIR/window-terminal.raw.component-metadata.json" "$BUILD_DIR/window-terminal.sci"
python3 "$SCRIPT_DIR/pack-spdp-sci.py" --profile files "$BUILD_DIR/window-files.raw.sci" \
  "$BUILD_DIR/window-files.raw.component-metadata.json" "$BUILD_DIR/window-files.sci"
sci "$SPACE_DIR/components/desktop/window-editor.in" editor-entry 0x63000000 "$BUILD_DIR/window-editor.raw.sci"
python3 "$SCRIPT_DIR/pack-spdp-sci.py" --profile editor "$BUILD_DIR/window-editor.raw.sci" \
  "$BUILD_DIR/window-editor.raw.component-metadata.json" "$BUILD_DIR/window-editor.sci"

echo "[3/3] Compiling kernels and assembling images..."
if [ "$VARIANT" != minimal ]; then
# The compiler writes its Rust link workspace next to the package manifest.
cp -R "$SPACE_DIR/components/guests/libinflate" "$BUILD_DIR/"
sci "$BUILD_DIR/libinflate/lib.inx" inflate_word 0x3D000000 "$BUILD_DIR/libinflate.sci"
sci "$SPACE_DIR/components/guests/user-inflate.in" inflate-entry 0x7D000000 "$BUILD_DIR/user-inflate.sci"
cp -R "$SPACE_DIR/components/guests/libbase64" "$BUILD_DIR/"
sci "$BUILD_DIR/libbase64/lib.inx" base64_decode 0x3C000000 "$BUILD_DIR/libbase64.sci"
sci "$SPACE_DIR/components/guests/user-base64.in" base64-entry 0x7E000000 "$BUILD_DIR/user-base64.sci"
sci "$SPACE_DIR/components/guests/user-unpack.in" unpack-entry 0x7F000000 "$BUILD_DIR/user-unpack.sci"
cp -R "$SPACE_DIR/components/guests/libcalc" "$BUILD_DIR/"
sci "$BUILD_DIR/libcalc/lib.inx" calc_evaluate 0x3B000000 "$BUILD_DIR/libcalc.sci"
sci "$SPACE_DIR/components/guests/user-rustcalc.in" rustcalc-entry 0x5F000000 "$BUILD_DIR/user-rustcalc.sci"
# The wrapper crate in libchain calls the decoder crate in the libbase64 copy above.
cp -R "$SPACE_DIR/components/guests/libchain" "$BUILD_DIR/"
sci "$BUILD_DIR/libchain/lib.inx" chain_decode_u32 0x3A000000 "$BUILD_DIR/libchain.sci"
sci "$SPACE_DIR/components/guests/user-chain.in" chain-entry 0x5E000000 "$BUILD_DIR/user-chain.sci"
# Exercise Inauguration's native Rust lowering, not a Cargo-built dependency.
sci "$SPACE_DIR/components/guests/libgeneric/src/lib.rs" generic_trace 0x39000000 "$BUILD_DIR/libgeneric.sci"
sci "$SPACE_DIR/components/guests/user-generic.in" generic-entry 0x5D000000 "$BUILD_DIR/user-generic.sci"
renderer=()
if [[ -n ${INUIT_PAYLOAD:-} ]]; then
  python3 -B "$SCRIPT_DIR/inuit_payload.py" "$INUIT_PAYLOAD" "$BUILD_DIR/inuit.bin"
  renderer=("67:$BUILD_DIR/inuit.bin")
fi
# Optional native GUI artifacts are only built and packed into standard.
sci "$SPACE_DIR/components/devices/input.in" input-poll-entry 0x50000000 "$BUILD_DIR/gui-seat.sci"
GUI_CALC_SOURCE=app-gui-calc.in
GUI_EDITOR_SOURCE=app-gui-editor.in
if [ "$GUI_PROFILE" = window ]; then
  GUI_CALC_SOURCE=app-window-calc.in
  GUI_EDITOR_SOURCE=app-window-editor.in
fi
GUI_CALC_BASE=0x48000000
GUI_EDITOR_BASE=0x49000000
GUI_CALC_KIND=68
GUI_EDITOR_KIND=69
GUI_PACK_FLAG=
if [ "$GUI_PROFILE" = protected ]; then
  GUI_CALC_SOURCE=app-protected-window-calc.in
  GUI_EDITOR_SOURCE=app-protected-window-editor.in
  GUI_CALC_BASE=0x60000000
  GUI_EDITOR_BASE=0x60000000
  GUI_CALC_KIND=71
  GUI_EDITOR_KIND=72
  GUI_PACK_FLAG=--protected
fi
sci "$SPACE_DIR/components/$GUI_CALC_SOURCE" client-entry "$GUI_CALC_BASE" "$BUILD_DIR/gui-calc.raw.sci"
sci "$SPACE_DIR/components/$GUI_EDITOR_SOURCE" client-entry "$GUI_EDITOR_BASE" "$BUILD_DIR/gui-editor.raw.sci"
for GUI_APP in calc editor; do
  if ! python3 "$SCRIPT_DIR/pack-gui-sci.py" "$BUILD_DIR/gui-$GUI_APP.raw.sci" "$BUILD_DIR/gui-$GUI_APP.raw.component-metadata.json" "$BUILD_DIR/gui-$GUI_APP.sci" ${GUI_PACK_FLAG:+"$GUI_PACK_FLAG"}; then
    if [ "$GUI_PROFILE" = protected ]; then
      echo "Protected GUI packaging refused this compiler/artifact. Build the Inauguration revision pinned in .github/workflows/ci.yml for hash-bound, page-aligned sci_layout metadata, or explicitly choose GUI_PROFILE=window/legacy for a trusted baseline." >&2
    fi
    exit 1
  fi
done
"$IN" compile --path "$SPACE_DIR/kernel/kernel-root.in" --entry kernel-entry --emit boot \
  --trampoline "$BUILD_DIR/trampoline.bin" \
  --target native --target-triple x86_64-unknown-none --linkage static-lib \
  --out "$BUILD_DIR/kernel-standard.bin" >/dev/null

python3 "$SCRIPT_DIR/pack-sci-image.py" "$BUILD_DIR/kernel-standard.bin" "$BUILD_DIR/standard.bin" \
  "7:$BUILD_DIR/libspace.sci" "14:$BUILD_DIR/appapi.sci" "5:$BUILD_DIR/user-hello.sci" "6:$BUILD_DIR/user-echo.sci" \
  "74:$BUILD_DIR/libinflate.sci" "75:$BUILD_DIR/user-inflate.sci" \
  "76:$BUILD_DIR/libbase64.sci" "77:$BUILD_DIR/user-base64.sci" "78:$BUILD_DIR/user-unpack.sci" \
  "79:$BUILD_DIR/libcalc.sci" "80:$BUILD_DIR/user-rustcalc.sci" \
  "81:$BUILD_DIR/libchain.sci" "82:$BUILD_DIR/user-chain.sci" \
  "83:$BUILD_DIR/libgeneric.sci" "84:$BUILD_DIR/user-generic.sci" \
  "8:$BUILD_DIR/dynmod.sci" "9:$BUILD_DIR/app-calc.sci" "10:$BUILD_DIR/app-notes.sci" \
  "11:$BUILD_DIR/app-hd.sci" "12:$BUILD_DIR/app-sysmon.sci" "13:$BUILD_DIR/app-bench.sci" \
  "15:$BUILD_DIR/app-files.sci" "16:$BUILD_DIR/app-clock.sci" "17:$BUILD_DIR/app-sum.sci" \
  "18:$BUILD_DIR/app-man.sci" "19:$BUILD_DIR/app-sysinfo.sci" \
  "50:$BUILD_DIR/app-grep.sci" "51:$BUILD_DIR/app-wc.sci" \
  "52:$BUILD_DIR/app-tree.sci" "53:$BUILD_DIR/app-diff.sci" \
  "49:$BUILD_DIR/app-desktop.sci" "54:$BUILD_DIR/window-calc.sci" "55:$BUILD_DIR/window-radix.sci" \
  "56:$BUILD_DIR/window-clocks.sci" "57:$BUILD_DIR/window-calendar.sci" \
  "58:$BUILD_DIR/window-reader.sci" "59:$BUILD_DIR/window-graph.sci" "60:$BUILD_DIR/window-hex.sci" "61:$BUILD_DIR/window-monitor.sci" \
  "62:$BUILD_DIR/window-tasks.sci" \
  "63:$BUILD_DIR/window-settings.sci" "64:$BUILD_DIR/window-terminal.sci" \
  "65:$BUILD_DIR/window-files.sci" "66:$BUILD_DIR/window-editor.sci" ${renderer[@]+"${renderer[@]}"} \
  "$GUI_CALC_KIND:$BUILD_DIR/gui-calc.sci" "$GUI_EDITOR_KIND:$BUILD_DIR/gui-editor.sci" "70:$BUILD_DIR/gui-seat.sci"

fi

if [ "$VARIANT" != standard ]; then
"$IN" compile --path "$SPACE_DIR/kernel/kernel-root-minimal.in" --entry kernel-entry --emit boot \
  --trampoline "$BUILD_DIR/trampoline.bin" \
  --target native --target-triple x86_64-unknown-none --linkage static-lib \
  --out "$BUILD_DIR/kernel-minimal.bin" >/dev/null

python3 "$SCRIPT_DIR/pack-sci-image.py" "$BUILD_DIR/kernel-minimal.bin" "$BUILD_DIR/minimal.bin" \
  "7:$BUILD_DIR/libspace.sci" "14:$BUILD_DIR/appapi.sci" "9:$BUILD_DIR/app-calc.sci" "10:$BUILD_DIR/app-notes.sci" \
  "11:$BUILD_DIR/app-hd.sci" "12:$BUILD_DIR/app-sysmon.sci" "13:$BUILD_DIR/app-bench.sci" \
  "15:$BUILD_DIR/app-files.sci" "16:$BUILD_DIR/app-clock.sci" "17:$BUILD_DIR/app-sum.sci" \
  "18:$BUILD_DIR/app-man.sci" "19:$BUILD_DIR/app-sysinfo.sci" \
  "50:$BUILD_DIR/app-grep.sci" "51:$BUILD_DIR/app-wc.sci" \
  "52:$BUILD_DIR/app-tree.sci" "53:$BUILD_DIR/app-diff.sci"

fi

echo "Done: requested image variant $VARIANT. Boot with:"
if [ "$VARIANT" != minimal ]; then
  ls -lh "$BUILD_DIR/standard.bin"
  echo "  qemu-system-x86_64 -kernel $BUILD_DIR/standard.bin -m 256M -nographic -no-reboot -serial stdio"
fi
if [ "$VARIANT" != standard ]; then
  ls -lh "$BUILD_DIR/minimal.bin"
  echo "  qemu-system-x86_64 -kernel $BUILD_DIR/minimal.bin -m 256M -nographic -no-reboot -serial stdio"
fi
