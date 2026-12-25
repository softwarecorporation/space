#!/usr/bin/env bash
# Exercise CPL3 console guests and trusted file/stream fixtures under QEMU.
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
SPACE_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="${BUILD_DIR:-/tmp/space-foreign-syscalls}"
NASM="${NASM:-nasm}"
SERIAL_IN="$BUILD_DIR/serial.in"
vm=""
mkdir -p "$BUILD_DIR"
cleanup() {
  if [ -n "$vm" ]; then
    kill "$vm" 2>/dev/null || true
    wait "$vm" 2>/dev/null || true
    vm=""
  fi
  rm -f "$SERIAL_IN"
}
trap cleanup EXIT
cleanup
boot_guest() {
  mkfifo "$SERIAL_IN"
  : > "$SERIAL_LOG"
  qemu-system-x86_64 "$@" -m 512M -no-reboot -display none -serial stdio \
    <> "$SERIAL_IN" > "$SERIAL_LOG" &
  vm=$!
  for _ in $(seq 1 300); do
    grep -qF 'space> ' "$SERIAL_LOG" && return 0
    kill -0 "$vm" 2>/dev/null || break
    sleep 0.1
  done
  echo "FAIL: shell did not reach prompt: $SERIAL_LOG" >&2
  cat "$SERIAL_LOG" >&2
  return 1
}
KERNEL_BIN="$(bash "$SCRIPT_DIR/select-kernel.sh" "$BUILD_DIR")"
run_fixture() {
ABI="$1"
FIXTURE="$2"
COMMAND="$3"
EXPECTED="$4"
KIND="${5:-serial}"
SERIAL_LOG="$BUILD_DIR/$FIXTURE-serial.log"
if [ "$KIND" = no-adapter ]; then SERIAL_LOG="$BUILD_DIR/$FIXTURE-no-adapter.log"; fi
set -- -I "$SPACE_DIR/fixtures/" -f bin "$SPACE_DIR/fixtures/$FIXTURE.asm" -o "$BUILD_DIR/fixture.bin"
if [ "$KIND" = stdin ]; then
  set -- -DINTERACTIVE "$@"
  SERIAL_LOG="$BUILD_DIR/$FIXTURE-stdin.log"
fi
"$NASM" "$@"
if [[ $ABI == windows && ( $KIND == serial || $KIND == stdin ) ]]; then
  "$NASM" -f bin "$SPACE_DIR/services/windows-console.asm" -o "$BUILD_DIR/console.bin"
fi
python3 - "$BUILD_DIR" "$ABI" "$KIND" "$KERNEL_BIN" "$SCRIPT_DIR" <<'PY'
from pathlib import Path
import struct
import sys
sys.path.insert(0, sys.argv[5])
from boot_fixture_layout import stage_fixture
build = Path(sys.argv[1])
image = (build / 'fixture.bin').read_bytes()
assert len(image) == 4096
if sys.argv[2] == 'linux':
    assert image[:8] == bytes.fromhex('7f454c4602010100')
    assert struct.unpack_from('<HHI', image, 16) == (2, 62, 1)
    assert struct.unpack_from('<Q', image, 24)[0] == 0x2f0080
    assert struct.unpack_from('<II6Q', image, 64) == (1, 5, 0, 0x2f0000, 0x2f0000, 4096, 4096, 4096)
elif sys.argv[2] == 'darwin':
    assert struct.unpack_from('<8I', image) == (0xfeedfacf, 0x1000007, 3, 2, 2, 96, 1, 0)
    base = 0x40000000 if sys.argv[3] == 'mach' else 0x2f0000
    assert struct.unpack_from('<II16s4Q4I', image, 32) == (0x19, 72, b'__TEXT'+bytes(10), base, 4096, 0, 4096, 5, 5, 0, 0)
    assert struct.unpack_from('<IIQQ', image, 104) == (0x80000028, 24, 128, 0)
else:
    assert image[:2] == b'MZ'
    assert struct.unpack_from('<I', image, 60)[0] == 128
    assert struct.unpack_from('<IHH', image, 128) == (0x4550, 0x8664, 1)
    assert struct.unpack_from('<H', image, 152)[0] == 0x20b
    assert struct.unpack_from('<I', image, 168)[0] == 512
    assert struct.unpack_from('<Q', image, 176)[0] == 0x2f0000
    assert struct.unpack_from('<II', image, 272) == (0x800, 40)
    assert image[0x900:0x90d] == b'KERNEL32.dll\0'
    assert struct.unpack_from('<5I', image, 0x800) == (0x840, 0, 0, 0x900, 0x880)
    if sys.argv[3] == 'file':
        assert struct.unpack_from('<6Q', image, 0x880) == (0x9a0, 0x960, 0x940, 0x980, 0x920, 0)
        assert struct.unpack_from('<H', image, 0x920) == (127,)
    elif sys.argv[3] in ('serial', 'stdin'):
        read = 0x960 if sys.argv[3] == 'stdin' else 0
        assert struct.unpack_from('<4Q', image, 0x880) == (0x920, 0x940, read, 0)
        adapter = (build / 'console.bin').read_bytes()
        assert len(adapter) == 4096 and adapter[:8] == b'WCON0002'
        image += adapter
if sys.argv[2] != 'windows':
    assert b'\x0f\x05' in image[128:]
kernel = Path(sys.argv[4]).read_bytes()
assert len(kernel) <= 0x1f0000, 'kernel overlaps foreign fixture'
(build / 'combined.bin').write_bytes(stage_fixture(kernel, image, 0x2f0000))
PY
boot_guest -kernel "$BUILD_DIR/combined.bin"
if [ "$KIND" = stdin ]; then
  printf '%s stdin\nm%s stdin\nzhalt\n' "$COMMAND" "$COMMAND" > "$SERIAL_IN"
else
  printf '%s\n%s\nhalt\n' "$COMMAND" "$COMMAND" > "$SERIAL_IN"
fi
for _ in $(seq 1 100); do
  grep -qF 'halting on request' "$SERIAL_LOG" 2>/dev/null && break
  grep -qF 'validation FAILED' "$SERIAL_LOG" 2>/dev/null && break
  sleep 0.1
done
if grep -qE 'FAILED|CPU EXCEPTION|nanokernel fault' "$SERIAL_LOG"; then
  cat "$SERIAL_LOG" >&2
  exit 1
fi
if [ "$KIND" = stdin ]; then
  [ "$(grep -xE 'M|Z' "$SERIAL_LOG")" = $'M\nZ' ]
fi
if [[ $ABI == linux && ( $KIND == serial || $KIND == stdin ) ]]; then
  grep -qxF 'linux: ELF validation scenarios 13/13' "$SERIAL_LOG"
  [ "$(grep -cxF 'linux: syscall ELF without serial 43' "$SERIAL_LOG")" = 2 ]
fi
[ "$(grep -cxF "$EXPECTED" "$SERIAL_LOG")" = 2 ]
if [ "$KIND" = file ]; then
  [ "$(grep -cxF 'foreign: VFS file contents' "$SERIAL_LOG")" = 2 ]
  [ "$(grep -cxF 'foreign: file I/O handles restored' "$SERIAL_LOG")" = 2 ]
  [ "$(grep -cxF 'foreign: file I/O storage grant required' "$SERIAL_LOG")" = 2 ]
  if [ "$ABI" = windows ]; then
    [ "$(grep -cxF 'windows: PE file I/O validation scenarios 8/8' "$SERIAL_LOG")" = 2 ]
  fi
elif [ "$KIND" = no-adapter ]; then
  [ "$(grep -cxF 'windows: PE without serial -8' "$SERIAL_LOG")" = 2 ]
  if grep -qF 'windows: PE import hello' "$SERIAL_LOG"; then exit 1; fi
elif [ "$ABI" = windows ]; then
  [ "$(grep -cxF 'windows: PE validation scenarios 16/16' "$SERIAL_LOG")" = 2 ]
  [ "$(grep -cxF 'windows: PE import hello' "$SERIAL_LOG")" = 2 ]
  [ "$(grep -cxF 'windows: PE without serial 43' "$SERIAL_LOG")" = 2 ]
elif [ "$KIND" = serial ] || [ "$KIND" = stdin ]; then
  [ "$(grep -cxF "$ABI: hardware syscall hello" "$SERIAL_LOG")" = 2 ]
fi
grep -qF 'halting on request' "$SERIAL_LOG"
echo "PASS: $FIXTURE: $EXPECTED (twice, shell resumes)"
cleanup
}
run_fixture darwin darwin-mach-client darwinmach 'darwin: Mach client exit (granted, ungranted): 42, 43' mach
run_fixture linux linux-syscall-elf linuxsyscall 'linux: syscall ELF exit status 42'
run_fixture darwin darwin-syscall-macho darwinsyscall 'darwin: syscall Mach-O exit status 42'
run_fixture windows windows-import-pe windowspe 'windows: PE import exit status 42'
run_fixture windows windows-import-pe windowspe 'windows: PE import exit status -8' no-adapter
run_fixture linux linux-syscall-elf linuxsyscall 'linux: syscall ELF exit status 42' stdin
run_fixture windows windows-import-pe windowspe 'windows: PE import exit status 42' stdin
run_fixture linux linux-fileio-elf linuxfileio 'foreign: file I/O exit status 42' file
run_fixture darwin darwin-fileio-macho darwinfileio 'foreign: file I/O exit status 42' file
run_fixture windows windows-fileio-pe windowsfileio 'foreign: file I/O exit status 42' file
run_fixture linux linux-fileio-return-elf linuxfileio 'foreign: file I/O exit status 42' file
run_fixture darwin darwin-fileio-return-macho darwinfileio 'foreign: file I/O exit status 42' file

run_fixture linux linux-unix-stream-elf localstream 'local-stream: exit 42' stream

source "$SCRIPT_DIR/darwin-providers.sh"
build_darwin_providers "$BUILD_DIR"
python3 "$SPACE_DIR/fixtures/darwin-objc-root/check-graphical.py" \
  "$KERNEL_BIN" "$BUILD_DIR" "$BUILD_DIR/objc-graphical-arena"

# This is an SDK-linked BSD utility, not an assembly syscall fixture. Its
# optimized paper-tape loop uses SSE4.1, hence the explicit guest CPU.
run_linked() {
local label=$1 image=$2 input=$3
shift 3
python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/linked.bin" \
  "20:$image" "$@"
run_packed "$label" "$BUILD_DIR/linked.bin" "$input"
}
run_packed() {
local label=$1 image=$2 input=$3
SERIAL_LOG="$BUILD_DIR/$label-serial.log"
boot_guest -cpu "${linked_cpu:-Nehalem}" -kernel "$image"
printf '%bhalt\n' "$input" > "$SERIAL_IN"
for _ in $(seq 1 100); do
  grep -qF 'halting on request' "$SERIAL_LOG" && break
  sleep 0.1
done
grep -qF 'halting on request' "$SERIAL_LOG"
cleanup
}
libsystem="21:$BUILD_DIR/libsystem.bin"
leaf="$SPACE_DIR/fixtures/darwin-bundle-dylib/ArithmeticProbe.app"
run_linked no-bundled-dylib "$leaf/Contents/MacOS/ArithmeticProbe" 'darwinrun probe\n' "$libsystem"
grep -qxF 'darwin: cannot bind library @rpath/Arithmetic.framework/Versions/A/Arithmetic' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
run_linked bundled-dylib "$leaf" 'darwinrun probe\ndarwinrun probe Guest\n' "$libsystem"
grep -qxF 'bac858f5' "$SERIAL_LOG" && grep -qxF '509cc37a' "$SERIAL_LOG" || exit 1
[[ $(grep -cxF 'darwin: process exit 0' "$SERIAL_LOG") = 2 ]]
echo 'PASS: SDK client calls its bundled Mach-O dylib on both launches; standalone executable refused'
rect="$SPACE_DIR/fixtures/darwin-bundle-import/RectProbe.app"
run_linked missing-nested-provider "$rect" 'darwinrun probe\n' "$libsystem"
grep -qxF 'darwin: missing or invalid provider: /System/Library/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
check_rect() {
  run_linked "$1" "$2" 'darwinrun probe\ndarwinrun probe Guest\n' "$libsystem" "22:$BUILD_DIR/coregraphics.bin"
  sed -n '/^space> darwinrun probe$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun probe' c1c43225 'darwin: process exit 0' \
    'space> darwinrun probe Guest' 64184d93 'darwin: process exit 0' 'space> halt')
}
check_rect bundled-got "$rect"
echo 'PASS: bundled framework reads CGRectNull and calls CGRectIsNull through its own bound stub twice; missing provider refused'
# Use header padding for two nested run paths and the spare byte between
# __text and __stubs for a literal. Neither changes the executable code.
metadata="$BUILD_DIR/RectMetadata.app"
mkdir -p "$metadata"
cp -R "$rect/." "$metadata/"
metadata_lib="$metadata/Contents/Frameworks/RectCheck.framework/Versions/A/RectCheck"
python3 - "$metadata_lib" <<'PY'
from pathlib import Path
import struct, sys
path = Path(sys.argv[1])
b = bytearray(path.read_bytes())
count, size = struct.unpack_from('<II', b, 16)
assert (count, size) == (14, 1304)
assert struct.unpack_from('<QQ', b, 136) == (5440, 147)
assert struct.unpack_from('<II', b, 1320) == (0x29, 16)
for name in (b'@executable_path/../Frameworks', b'@loader_path/Frameworks'):
    length = (12 + len(name) + 8) & ~7
    struct.pack_into('<III', b, 32 + size, 0x8000001c, length, 12)
    b[44+size:44+size+len(name)] = name
    size += length
struct.pack_into('<II', b, 16, count+2, size)
struct.pack_into('<Q', b, 144, 148)
struct.pack_into('<II', b, 1328, len(b), 8)
b.extend(struct.pack('<IHH', 5587, 1, 1))
for field in (840, 856):  # __LINKEDIT vmsize and filesize
    struct.pack_into('<Q', b, field, len(b)-16384)
path.write_bytes(b)
PY
check_rect nested-runpaths "$metadata"
# Extend the literal one byte into the adjacent stub.
printf '\002' | dd of="$metadata_lib" bs=1 seek=$(( $(wc -c < "$metadata_lib") - 4 )) conv=notrunc status=none
run_linked bad-data-range "$metadata" 'darwinrun probe\n' "$libsystem" "22:$BUILD_DIR/coregraphics.bin"
grep -qxF 'darwin: cannot bind library @rpath/RectCheck.framework/Versions/A/RectCheck' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
# Older linkers advertised RWX as a maximum. RX initial text is supported;
# asking for the same write bit in the initial mapping must refuse entry.
rect_prot="$BUILD_DIR/RectProtections.app"
mkdir -p "$rect_prot"
cp -R "$rect/." "$rect_prot/"
rect_lib="$rect_prot/Contents/Frameworks/RectCheck.framework/Versions/A/RectCheck"
printf '\007' | dd of="$rect_lib" bs=1 seek=$((32 + 56)) conv=notrunc status=none
run_linked legacy-max "$rect_prot" 'darwinrun probe Guest\n' "$libsystem" "22:$BUILD_DIR/coregraphics.bin"
grep -qxF '64184d93' "$SERIAL_LOG"
grep -qxF 'darwin: process exit 0' "$SERIAL_LOG"
printf '\007' | dd of="$rect_lib" bs=1 seek=$((32 + 60)) conv=notrunc status=none
run_linked writable-text "$rect_prot" 'darwinrun probe Guest\n' "$libsystem" "22:$BUILD_DIR/coregraphics.bin"
grep -qxF 'darwin: cannot bind library @rpath/RectCheck.framework/Versions/A/RectCheck' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
echo 'PASS: framework literal read under legacy maximum protection; writable initial text refused'
# Keep the indirect symbol and lazy bind intact but redirect the six-byte
# stub one slot past its declared pointer section. Refuse before app entry.
cp "$rect/Contents/Frameworks/RectCheck.framework/Versions/A/RectCheck" "$rect_lib"
printf '\056' | dd of="$rect_lib" bs=1 seek=$((0x15d4 + 2)) conv=notrunc status=none
run_linked wrong-stub-slot "$rect_prot" 'darwinrun probe Guest\n' "$libsystem" "22:$BUILD_DIR/coregraphics.bin"
grep -qxF 'darwin: cannot bind library @rpath/RectCheck.framework/Versions/A/RectCheck' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
for section in __got __nl_symbol_ptr; do
  cp "${rect%/*}/RectCheck.$section" "$rect_lib"
  check_rect "writable-$section" "$rect_prot"
done
python3 "${rect%/*}/add-absolute-slot.py" "${rect%/*}/RectCheck.__nl_symbol_ptr" "$rect_lib"
check_rect writable-absolute-null "$rect_prot"
echo 'PASS: writable __got and __nl_symbol_ptr; ABSOLUTE null slot needs no import'
python3 - "${rect%/*}/RectCheck.stabs" "$rect_lib" <<'PY'
from pathlib import Path
import struct
import sys

image = bytearray(Path(sys.argv[1]).read_bytes())
assert struct.unpack_from('<4I', image, 0x3a0) == (2, 24, 0x4068, 12)  # LC_SYMTAB
assert struct.unpack_from('<8I', image, 0x3b8) == (11, 80, 0, 8, 8, 1, 9, 3)  # LC_DYSYMTAB
# Move N_OSO from local index 1 to 7 and classify it as an external
# definition. All real exports, imports and indirect indices stay put.
oso, export = 0x4068 + 16, 0x4068 + 8 * 16
assert image[oso + 4] == 0x66
image[oso:export] = image[oso + 16:export] + image[oso:oso + 16]
struct.pack_into('<3I', image, 0x3b8 + 12, 7, 7, 2)
Path(sys.argv[2]).write_bytes(image)
PY
run_linked external-stabs "$rect_prot" 'darwinrun probe\n' "$libsystem" "22:$BUILD_DIR/coregraphics.bin"
sed -n '/^space> darwinrun probe$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun probe' 'darwin: cannot bind library @rpath/RectCheck.framework/Versions/A/RectCheck' 'space> halt')
cp "${rect%/*}/RectCheck.stabs" "$rect_lib"
check_rect local-stabs "$rect_prot"
echo 'PASS: local STABS leave both checksums unchanged; external-definition STABS refused before entry'
cp "${rect%/*}/RectCheck.__const" "$rect_lib"
check_rect bundled-const-rebase "$rect_prot"
echo 'PASS: both FNV parameters read through rebased __DATA,__const pointers on two launches'
cp "${rect%/*}/RectCheck.__cfstring" "$rect_lib"
run_linked bundled-cfstring "$rect_prot" 'darwinrun probe\ndarwinrun probe symbols\ndarwinrun probe linkedit\ndarwinrun probe Guest\n' \
  "$libsystem" "24:$BUILD_DIR/libobjc.bin" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun probe$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun probe' 4f50454e 'darwin: process exit 0' \
  'space> darwinrun probe symbols' 4c494e4b 'darwin: process exit 0' \
  'space> darwinrun probe linkedit' 'darwin: process exit 127' \
  'space> darwinrun probe Guest' 444f4e45 'darwin: process exit 0' 'space> halt')
run_linked bundled-cfstring-no-class "$rect_prot" 'darwinrun probe\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
grep -qxF 'darwin: missing or invalid provider: /System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
echo 'PASS: bundled CFSTR class identity and length dispatch; NSObject name lookup accepts framework text, refuses LINKEDIT; absent CoreFoundation refused'
cp "${rect%/*}/RectCheck.static-class" "$rect_lib"
run_linked bundled-static-class "$rect_prot" 'darwinrun probe\ndarwinrun probe Guest\n' \
  "$libsystem" "24:$BUILD_DIR/libobjc.bin"
sed -n '/^space> darwinrun probe$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun probe' 0e1c0631 'darwin: process exit 0' \
  'space> darwinrun probe Guest' 0d45b12d 'darwin: process exit 0' 'space> halt')
echo 'PASS: bundled static class found by name and missing class returned nil; guest class method hashed both inputs'
cp "${rect%/*}/RectCheck.class-load" "$rect_lib"
run_linked bundled-class-load "$rect_prot" 'darwinrun probe\ndarwinrun probe Guest\n' \
  "$libsystem" "24:$BUILD_DIR/libobjc.bin"
sed -n '/^space> darwinrun probe$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun probe' acea350f 'darwin: process exit 0' \
  'space> darwinrun probe Guest' ac13e00b 'darwin: process exit 0' 'space> halt')
echo 'PASS: framework +load ran once per defining class, parent before child, with fresh state on relaunch'
cp "${rect%/*}/RectCheck.category" "$rect_lib"
run_linked bundled-category "$rect_prot" 'darwinrun probe\ndarwinrun probe missing\ndarwinrun probe Guest\n' \
  "$libsystem" "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/libobjc.bin"
sed -n '/^space> darwinrun probe$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun probe' 0e1c0631 'darwin: process exit 0' \
  'space> darwinrun probe missing' 'darwin: process exit 127' \
  'space> darwinrun probe Guest' 0d45b12d 'darwin: process exit 0' 'space> halt')
echo 'PASS: inherited NSObject category overrides init, distinguishes class and instance sends, and leaves NSBundle executablePath intact; missing selector exits 127 before relaunch'
cp "${rect%/*}/RectCheck.protocol" "$rect_lib"
run_linked bundled-protocol "$rect_prot" 'darwinrun probe RectReadable\ndarwinrun probe RectMissing\ndarwinrun probe RectWritable\n' \
  "$libsystem" "24:$BUILD_DIR/libobjc.bin"
sed -n '/^space> darwinrun probe RectReadable$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun probe RectReadable' 00000001 'darwin: process exit 0' \
  'space> darwinrun probe RectMissing' 00000000 'darwin: process exit 0' \
  'space> darwinrun probe RectWritable' 00000002 'darwin: process exit 0' 'space> halt')
echo 'PASS: bundled protocol lookups match both @protocol references and names; unknown name returns nil across relaunch'
cp "${rect%/*}/RectCheck.class-refs" "$rect_lib"
run_linked bundled-class-refs-no-foundation "$rect_prot" 'darwinrun probe\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
sed -n '/^space> darwinrun probe$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun probe' 'darwin: missing or invalid provider: /System/Library/Frameworks/Foundation.framework/Versions/C/Foundation' 'space> halt')
run_linked bundled-class-refs "$rect_prot" 'darwinrun probe\ndarwinrun probe Guest\n' \
  "$libsystem" "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/libobjc.bin"
sed -n '/^space> darwinrun probe$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun probe' 0e1cf9ce 'darwin: process exit 0' \
  'space> darwinrun probe Guest' 0d454ed2 'darwin: process exit 0' 'space> halt')
echo 'PASS: direct imported and local classes, lexical super sends, independent ivars and fresh framework BSS; absent Foundation refused'
public_fixture=${rect%/*}
public_exe=$rect_prot/Contents/MacOS/RectProbe
for variant in valid wrong-name wrong-meta short-class short-ro wrong-export class-as-code class-as-lazy stub-symbol stub-slot; do
  cp "$public_fixture/RectCheck.public-class" "$rect_lib"
  cp "$public_fixture/RectProbe.public-class" "$public_exe"
  if [[ $variant == valid ]]; then
    run_linked public-class "$rect_prot" 'darwinrun probe\ndarwinrun probe A\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
    sed -n '/^space> darwinrun probe$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
      'space> darwinrun probe' 'darwin: process exit 1' 'space> darwinrun probe A' 'darwin: process exit 196' 'space> halt')
    continue
  fi
  python3 - "$variant" "$rect_lib" "$public_exe" <<'PY'
from pathlib import Path
import sys
variant, lib, exe = sys.argv[1:]
path, offset, old, new = {
    'wrong-name':    (lib, 0x06b6, b'PublicProbe\0', b'Wrong_Probe\0'),
    'wrong-meta':    (lib, 0x1080, b'\x03', b'\x02'),       # clear RO_META
    'short-class':   (lib, 0x0308, b'\x50', b'\x48'),       # last eight bytes of metaclass outside section
    'short-ro':      (lib, 0x0358, b'\xb0', b'\xa8'),       # last eight bytes of class_ro_t outside section
    'wrong-export':  (lib, 0x20a4, b'\x90\x20', b'\xb8\x20'),  # class trie leaf names its metaclass
    'class-as-code': (lib, 0x20a4, b'\x90\x20', b'\xf0\x0c'),  # class trie leaf names __text
    'class-as-lazy': (exe, 0x2070, b'\x80\x10', b'\x80\x00'),  # regular class bind targets __la_symbol_ptr
    'stub-symbol':   (exe, 0x219c, b'\x09', b'\x06'),       # stub's indirect entry names the metaclass
    'stub-slot':     (exe, 0x0738, b'\xff\x25\xda\x08', b'\xff\x25\xca\x08'),  # jump uses metaclass GOT slot
}[variant]
with Path(path).open('r+b') as f:
    f.seek(offset)
    assert f.read(len(old)) == old and len(old) == len(new), variant
    f.seek(offset)
    f.write(new)
PY
  run_linked "public-class-$variant" "$rect_prot" 'darwinrun probe\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
  sed -n '/^space> darwinrun probe$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun probe' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
done
echo 'PASS: SDK framework class and metaclass imports; mismatched metadata, export addresses and call consumers refused before entry'
cp "${rect%/*}/RectProbe.stack-guard" "$rect_prot/Contents/MacOS/RectProbe"
cp "${rect%/*}/RectCheck.stack-guard" "$rect_lib"
linked_cpu=Nehalem,+rdrand run_linked framework-guard "$rect_prot" 'darwinrun probe\ndarwinrun probe\n' "$libsystem"
sed -n '/^space> darwinrun probe$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun probe' OK 'darwin: process exit 0' 'space> darwinrun probe' OK 'darwin: process exit 0' 'space> halt')
linked_cpu=Nehalem,-rdrand run_linked framework-guard-no-rng "$rect_prot" 'darwinrun probe\n' "$libsystem"
sed -n '/^space> darwinrun probe$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun probe' 'darwin: unsupported framework fixup or import' 'space> halt')
echo 'PASS: a framework and its executable share one nonzero stack guard; without entropy the framework is refused before entry'
jsclient="$SPACE_DIR/fixtures/darwin-javascriptcore/javascriptcore.macho"
run_linked absent-jsc "$jsclient" 'darwinrun js\n' "$libsystem"
grep -qxF 'darwin: missing or invalid provider: /System/Library/Frameworks/JavaScriptCore.framework/Versions/A/JavaScriptCore' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
if [[ -n ${MQUICKJS_DIR:-} ]]; then
  run_linked javascriptcore "$jsclient" 'darwinrun js\ndarwinrun js\n' "$libsystem" "32:$BUILD_DIR/javascriptcore.bin"
  [[ $(grep -cxF 'JavaScriptCore: PASS' "$SERIAL_LOG") = 2 && $(grep -cxF 'darwin: process exit 0' "$SERIAL_LOG") = 2 ]]
  echo 'PASS: JavaScriptCore C client evaluates with persistent state, handles a thrown value, releases and relaunches'
  jsworker="$SPACE_DIR/fixtures/darwin-javascriptcore/worker.macho"
  run_linked jsc-worker "$jsworker" 'darwinrun js\ndarwinrun js\n' "$libsystem" "32:$BUILD_DIR/javascriptcore.bin"
  sed -n '/^space> darwinrun js$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
    for _ in 1 2; do printf '%s\n' 'space> darwinrun js' 'JavaScriptCore worker: PASS' 'darwin: process exit 0'; done
    echo 'space> halt')
  jsbridge="$SPACE_DIR/fixtures/darwin-javascriptcore/objc-worker.macho"
  run_linked jsc-objc-worker "$jsbridge" 'darwinrun js\ndarwinrun js\n' "$libsystem" \
    "24:$BUILD_DIR/libobjc.bin" "32:$BUILD_DIR/javascriptcore.bin"
  sed -n '/^space> darwinrun js$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
    for _ in 1 2; do printf '%s\n' 'space> darwinrun js' 'JavaScriptCore ObjC worker: PASS' 'darwin: process exit 0'; done
    echo 'space> halt')
  cp "$BUILD_DIR/javascriptcore.bin" "$BUILD_DIR/jsc-c-worker.bin"
  printf JSC1 | dd of="$BUILD_DIR/jsc-c-worker.bin" bs=1 seek=4092 conv=notrunc status=none
  run_linked jsc-c-only-worker "$jsworker" 'darwinrun js\n' "$libsystem" "32:$BUILD_DIR/jsc-c-worker.bin"
  grep -qxF 'JavaScriptCore worker: PASS' "$SERIAL_LOG" && grep -qxF 'darwin: process exit 0' "$SERIAL_LOG" || exit 1
  run_linked jsc-no-objc-worker "$jsbridge" 'darwinrun js\n' "$libsystem" \
    "24:$BUILD_DIR/libobjc.bin" "32:$BUILD_DIR/jsc-c-worker.bin"
  sed -n '/^space> darwinrun js$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun js' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
  cp "$BUILD_DIR/javascriptcore.bin" "$BUILD_DIR/jsc-main-only.bin"
  dd if=/dev/zero of="$BUILD_DIR/jsc-main-only.bin" bs=1 seek=4092 count=4 conv=notrunc status=none
  run_linked jsc-worker-legacy "$jsworker" 'darwinrun js\n' "$libsystem" "32:$BUILD_DIR/jsc-main-only.bin"
  sed -n '/^space> darwinrun js$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun js' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
  run_linked javascriptcore-objc "$SPACE_DIR/fixtures/darwin-javascriptcore/javascriptcore-objc.macho" 'darwinrun js\ndarwinrun js\n' \
    "$libsystem" "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/libobjc.bin" "29:$BUILD_DIR/corefoundation.bin" "32:$BUILD_DIR/javascriptcore.bin"
  [[ $(grep -cxF 'JavaScriptCore ObjC: PASS' "$SERIAL_LOG") = 2 && $(grep -cxF 'darwin: process exit 0' "$SERIAL_LOG") = 2 ]]
  echo 'PASS: macOS JSContext dispatch evaluates NSString scripts and exposes the thrown JSValue'
  run_linked jsc-exports "$SPACE_DIR/fixtures/darwin-javascriptcore/exports.macho" 'darwinrun js\ndarwinrun js\n' \
    "$libsystem" "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/libobjc.bin" "29:$BUILD_DIR/corefoundation.bin" "32:$BUILD_DIR/javascriptcore.bin"
  sed -n '/^space> darwinrun js$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
    for _ in 1 2; do printf '%s\n' 'space> darwinrun js' 'JavaScriptCore native exports: PASS' 'darwin: process exit 0'; done
    echo 'space> halt')
  run_linked jsc-capture "$SPACE_DIR/fixtures/darwin-javascriptcore/capture.macho" 'darwinrun js\ndarwinrun js\n' \
    "$libsystem" "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/libobjc.bin" "29:$BUILD_DIR/corefoundation.bin" "32:$BUILD_DIR/javascriptcore.bin"
  sed -n '/^space> darwinrun js$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
    for _ in 1 2; do printf '%s\n' 'space> darwinrun js' 'main released; seed: 11' 'callback: 77.5' 'fresh context: PASS' 'darwin: process exit 0'; done
    echo 'space> halt')
  # The engine body is executable, but import targets must still be in its header page.
  cp "$BUILD_DIR/javascriptcore.bin" "$BUILD_DIR/bad-jsc.bin"
  printf '\000\020\000\000' | dd of="$BUILD_DIR/bad-jsc.bin" bs=1 seek=20 conv=notrunc status=none
  run_linked bad-jsc "$jsclient" 'darwinrun js\n' "$libsystem" "32:$BUILD_DIR/bad-jsc.bin"
  grep -qxF 'darwin: unresolved symbol or unsupported fixup' "$SERIAL_LOG"
  if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
else
  echo 'SKIP: JavaScriptCore execution (set MQUICKJS_DIR to its source checkout); missing-provider refusal tested'
fi
run_linked ppt "$SPACE_DIR/fixtures/darwin-cli/ppt.macho" 'darwinrun ppt A B\ndarwinrun ppt\n\000\377\004' "$libsystem"
python3 - "$SERIAL_LOG" <<'PY'
from pathlib import Path
import sys

expected = b'''space> darwinrun ppt A B
___________
| o   .  o|
| o   . o |
___________
darwin: process exit 0
space> darwinrun ppt
___________
|     .   |
|ooooo.ooo|
___________
darwin: process exit 0
space> halt
  halting on request
'''
log = Path(sys.argv[1]).read_bytes()
if not log.endswith(expected):
    sys.exit(f'FAIL: macOS ppt serial transcript: {log[-1024:]!r}')
print('PASS: macOS ppt: argv, binary stdin, EOF, exit 0 twice, shell resumes')
PY

run_linked echo "$SPACE_DIR/fixtures/darwin-cli/echo.macho" \
  'darwinrun echo one %x three\ndarwinrun echo -n uno dos\ndarwinrun echo\n' "$libsystem"
sed -n '/^space> darwinrun echo one %x three$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun echo one %x three' 'one %x three' 'darwin: process exit 0' \
  'space> darwinrun echo -n uno dos' 'uno dosdarwin: process exit 0' \
  'space> darwinrun echo' '' 'darwin: process exit 0' 'space> halt')
echo 'PASS: BSD echo preserves literal arguments, spaces and newline suppression'

run_linked memory "$SPACE_DIR/fixtures/darwin-memory/memory.macho" \
  'darwinrun memory\ndarwinrun memory overflow\ndarwinrun memory\n' "$libsystem"
[ "$(grep -cxF 'Darwin memory: PASS' "$SERIAL_LOG")" = 2 ]
[ "$(grep -F 'darwin: process exit' "$SERIAL_LOG")" = "$(printf 'darwin: process exit %s\n' 0 127 0)" ]
echo 'PASS: macOS memory operations; oversized fortified fill terminates the guest, relaunch succeeds'

run_linked lookup "$SPACE_DIR/fixtures/darwin-lookup/lookup.macho" 'darwinrun lookup\ndarwinrun lookup\n' "$libsystem"
grep -E '^(Darwin guest lookup|darwin: process exit)' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'Darwin guest lookup: PASS' 'darwin: process exit 0' \
  'Darwin guest lookup: PASS' 'darwin: process exit 0')
echo 'PASS: Darwin guest identities and network-order service labels survive relaunch'

process="$BUILD_DIR/Process.app"
mkdir -p "$process/Contents/MacOS"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Process</string></dict></plist>' > "$process/Contents/Info.plist"
cp "$SPACE_DIR/fixtures/darwin-self-process/self-process.macho" "$process/Contents/MacOS/Process"
run_linked self-process "$process" 'darwinrun alias check first\ndarwinrun alias terminate\ndarwinrun alias check another\n' "$libsystem"
sed -n '/^space> darwinrun alias check first$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun alias check first' 'Darwin self process: PASS' 'darwin: process exit 0' \
  'space> darwinrun alias terminate' 'darwin: process exit 137' \
  'space> darwinrun alias check another' 'Darwin self process: PASS' 'darwin: process exit 0' 'space> halt')
echo 'PASS: Darwin self process queries, foreign PID refusal, termination and relaunch'

# Relocate the locale name past the enlarged directory so the row limit alone rejects it.
python3 - "$BUILD_DIR" <<'PY'
from pathlib import Path
import struct, sys
d = Path(sys.argv[1])
lib = (d / 'libsystem.bin').read_bytes()
image = (d / 'linked.bin').read_bytes()
assert image.count(lib) == 1 and lib[4088:4092] == b'SYS2'
bad = bytearray(lib)
struct.pack_into('<II', bad, 12, 161, 1600)
bad[1600:1620] = b'__DefaultRuneLocale\0'
(d / 'too-many-exports.bin').write_bytes(bad)
(d / 'linked.bin').write_bytes(image.replace(lib, bad))
PY
if python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/rejected.bin" \
    "21:$BUILD_DIR/too-many-exports.bin" 2>"$BUILD_DIR/libsystem-error.log"; then exit 1; fi
grep -qxF "invalid libSystem startup or rune locale: $BUILD_DIR/too-many-exports.bin" "$BUILD_DIR/libsystem-error.log"
run_packed oversized-system "$BUILD_DIR/linked.bin" 'darwinrun alias check\n'
sed -n '/^space> darwinrun alias check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun alias check' 'darwin: invalid user library' 'space> halt')
echo 'PASS: packager and guest reject oversized SYS2 directories before entry'

run_linked sprintf-check "$SPACE_DIR/fixtures/darwin-sprintf-check/sprintf-check.macho" \
  'darwinrun format check\ndarwinrun format overflow\ndarwinrun format oversize\ndarwinrun format check\n' "$libsystem"
sed -n '/^space> darwinrun format check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun format check' 'Darwin sprintf check: PASS' 'darwin: process exit 0' \
  'space> darwinrun format overflow' 'darwin: process exit 127' \
  'space> darwinrun format oversize' 'darwin: process exit 127' \
  'space> darwinrun format check' 'Darwin sprintf check: PASS' 'darwin: process exit 0' 'space> halt')
echo 'PASS: checked integer formatting handles register and stack arguments; missing terminator space ends only the client'

run_linked asprintf "$SPACE_DIR/fixtures/darwin-asprintf/asprintf.macho" \
  'darwinrun format check\ndarwinrun format space\n' "$libsystem"
sed -n '/^space> darwinrun format check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  for mode in check space; do
    printf '%s\n' "space> darwinrun format $mode" 'Darwin asprintf: PASS' 'darwin: process exit 0'
  done
  echo 'space> halt')
echo 'PASS: allocating format preserves bounded strings and reports guest heap exhaustion'

stderr_client="$SPACE_DIR/fixtures/darwin-stderr/stderr.macho"
stderr_app="$BUILD_DIR/Stderr.app/Contents"
mkdir -p "$stderr_app/MacOS" "$stderr_app/Resources"
cp "$stderr_client" "$stderr_app/MacOS/stderr"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>stderr</string></dict></plist>' > "$stderr_app/Info.plist"
: > "$stderr_app/Resources/Input"
stderr_command='darwinrun stderr /Applications/Stderr.app/Contents/Resources/Input'
run_linked stderr "${stderr_app%/Contents}" "$stderr_command\n$stderr_command\n" "$libsystem" --bundle-resource Input
python3 - "$SERIAL_LOG" "$stderr_command" <<'PY'
from pathlib import Path
import sys

launch = (b'space> ' + sys.argv[2].encode() + b'\nE\x00\x80R\xff\n'
          b'Applying version 4294967295.12 patch...\n  Modified data (0754)\n'
          b'Darwin stderr: PASS\ndarwin: process exit 0\n')
assert Path(sys.argv[1]).read_bytes().endswith(launch * 2 + b'space> halt\n  halting on request\n')
PY
echo 'PASS: writable stderr slot, fd 2, binary and formatted diagnostics, and read-only stream refusal on two launches'
python3 - "$BUILD_DIR" <<'PY'
from pathlib import Path
from struct import unpack_from, pack_into
import sys

out = Path(sys.argv[1]); image = bytearray((out / 'libsystem.bin').read_bytes())
for row in range(16, 16 + 8 * unpack_from('<I', image, 12)[0], 8):
    name, target = unpack_from('<II', image, row)
    if image.startswith(b'___stderrp\0', name):
        short = image.copy(); pack_into('<I', short, row + 4, 0x10000 + 4096 - 24)
        (out / 'stderr-short.bin').write_bytes(short)
        pack_into('<Q', image, target - 0x10000, 0)
        (out / 'stderr-null.bin').write_bytes(image)
        break
else:
    raise ValueError('missing stderr initializer')
PY
for invalid in short null; do
  run_linked "stderr-$invalid" "$stderr_client" 'darwinrun stderr\n' "21:$BUILD_DIR/stderr-$invalid.bin"
  sed -n '/^space> darwinrun stderr$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun stderr' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
done
echo 'PASS: out-of-header and null stderr initializers refused before entry'

run_linked diagnostics "$SPACE_DIR/fixtures/darwin-diagnostics/diagnostics.macho" \
  'darwinrun /opt/First\ndarwinrun /opt/First all\ndarwinrun /opt/First unsupported\ndarwinrun /another/Second\n' "$libsystem"
python3 "$SPACE_DIR/fixtures/darwin-diagnostics/check-output.py" "$SERIAL_LOG"

run_linked main-queue "$SPACE_DIR/fixtures/darwin-dispatch-main/dispatch-main.macho" \
  'darwinrun queue leave\ndarwinrun queue\ndarwinrun queue\ndarwinrun queue once\ndarwinrun queue recurse\ndarwinrun queue once\n' "$libsystem"
sed -n '/^space> darwinrun queue leave$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  printf '%s\n' 'space> darwinrun queue leave' pending 'darwin: process exit 0'
  for _ in 1 2; do
    printf '%s\n' 'space> darwinrun queue' submitted first second nested 'darwin: process exit 0'
  done
  once=('space> darwinrun queue once' 'dispatch_once: PASS' 'darwin: process exit 0')
  printf '%s\n' "${once[@]}" 'space> darwinrun queue recurse' 'darwin: process exit 127' "${once[@]}"
  echo 'space> halt')
echo 'PASS: main queue defers copied blocks in FIFO order, including nested submission; no pending work survives exit'

run_linked serial-sync "$SPACE_DIR/fixtures/darwin-dispatch-main/serial.macho" \
  'darwinrun serial\ndarwinrun serial recursive\ndarwinrun serial\n' "$libsystem"
serial_ok=('space> darwinrun serial' 'serial sync: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun serial$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${serial_ok[@]}" 'space> darwinrun serial recursive' 'recursive sync' 'darwin: process exit 127' \
  "${serial_ok[@]}" 'space> halt')
echo 'PASS: dispatch_once_f initializes one serial queue; nested sync succeeds only on another queue'

worker="$SPACE_DIR/fixtures/darwin-dispatch-worker"
python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/worker.bin" \
  "20:$worker/dispatch-worker.macho" "$libsystem"
python3 "$worker/check-qemu.py" "$BUILD_DIR/worker.bin"

run_linked strhash "$SPACE_DIR/fixtures/darwin-strhash/cache.macho" 'darwinrun cache\ndarwinrun cache\n' "$libsystem"
sed -n '/^space> darwinrun cache$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  for _ in 1 2; do printf '%s\n' 'space> darwinrun cache' 'strhash mutex cache: PASS' 'darwin: process exit 0'; done
  echo 'space> halt')

run_linked arc-ownership "$SPACE_DIR/fixtures/darwin-arc-ownership/ownership.macho" \
  'darwinrun arc good\ndarwinrun arc ivars\ndarwinrun arc worker\ndarwinrun arc boundary\ndarwinrun arc xthread\ndarwinrun arc missing\ndarwinrun arc good\n' \
  "$libsystem" "24:$BUILD_DIR/libobjc.bin"
arc_good=('space> darwinrun arc good' 'ARC transfers, overrides and nested pool destruction: 3,2,1,4' 'darwin: process exit 0')
sed -n '/^space> darwinrun arc good$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${arc_good[@]}" 'space> darwinrun arc ivars' 'ARC strong ivars released in subclass, superclass order: 2,1' 'darwin: process exit 0' \
  'space> darwinrun arc worker' 'separate worker and main pool drains: 2,1' 'darwin: process exit 0' \
  'space> darwinrun arc boundary' '16 frames, 128 deferred releases, one final dealloc' 'darwin: process exit 0' \
  'space> darwinrun arc xthread' 'darwin: process exit 127' 'space> darwinrun arc missing' 'darwin: process exit 127' "${arc_good[@]}" 'space> halt')

run_linked arc-blocks "$SPACE_DIR/fixtures/darwin-arc-blocks/blocks.macho" \
  'darwinrun arc\ndarwinrun arc byref\ndarwinrun arc\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
arc_blocks=('space> darwinrun arc' 'ARC blocks: global and nil, 120 escaped captures released, pool and ivar cleanup' 'darwin: process exit 0')
sed -n '/^space> darwinrun arc$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${arc_blocks[@]}" 'space> darwinrun arc byref' 'darwin: process exit 127' "${arc_blocks[@]}" 'space> halt')

worker_app="$BUILD_DIR/QueueProbe.app"
mkdir -p "$worker_app"
cp -R "$rect/." "$worker_app/"
cp "${rect%/*}/RectProbe.dispatch-worker" "$worker_app/Contents/MacOS/RectProbe"
cp "${rect%/*}/RectCheck.dispatch-worker" "$worker_app/Contents/Frameworks/RectCheck.framework/Versions/A/RectCheck"
run_linked framework-worker "$worker_app" 'darwinrun probe --space-fault\ndarwinrun probe --space Guest\ndarwinrun probe --space\n' "$libsystem"
sed -n '/^space> darwinrun probe --space-fault$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun probe --space-fault' 'framework worker: faulting' 'darwin: process exit -1' \
  'space> darwinrun probe --space Guest' 64184d93 'darwin: process exit 0' \
  'space> darwinrun probe --space' c1c43225 'darwin: process exit 0' 'space> halt')
echo 'PASS: bundled framework runs a worker and relaunches cleanly after a worker fault'

geometry_app="$BUILD_DIR/GeometryQueue.app"
mkdir -p "$geometry_app"
cp -R "$worker_app/." "$geometry_app/"
cp "${rect%/*}/RectCheck.geometry-worker" "$geometry_app/Contents/Frameworks/RectCheck.framework/Versions/A/RectCheck"
run_linked worker-geometry "$geometry_app" 'darwinrun probe --space Guest\n' "$libsystem" "22:$BUILD_DIR/coregraphics.bin"
sed -n '/^space> darwinrun probe --space Guest$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun probe --space Guest' 64184d93 'darwin: process exit 0' 'space> halt')
cp "$BUILD_DIR/coregraphics.bin" "$BUILD_DIR/coregraphics-main-only.bin"
dd if=/dev/zero of="$BUILD_DIR/coregraphics-main-only.bin" bs=1 seek=4092 count=4 conv=notrunc status=none
run_linked worker-geometry-legacy "$geometry_app" 'darwinrun probe --space Guest\n' "$libsystem" "22:$BUILD_DIR/coregraphics-main-only.bin"
sed -n '/^space> darwinrun probe --space Guest$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun probe --space Guest' 'darwin: unsupported framework fixup or import' 'space> halt')

objc_worker="$SPACE_DIR/fixtures/darwin-block-object/worker.macho"
run_linked objc-worker "$objc_worker" 'darwinrun worker\ndarwinrun worker\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
sed -n '/^space> darwinrun worker$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  for _ in 1 2; do printf '%s\n' 'space> darwinrun worker' 'worker disposed capture; main received 42' 'darwin: process exit 0'; done
  echo 'space> halt')
run_linked objc-worker-pressure "$objc_worker" 'darwinrun worker pressure\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
sed -n '/^space> darwinrun worker pressure$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun worker pressure' 'worker disposed capture; main received 42' 'darwin: process exit 0' 'space> halt')
python3 - "$BUILD_DIR" <<'PY'
from pathlib import Path
import struct, sys
d = Path(sys.argv[1]); objc = bytearray((d / 'libobjc.bin').read_bytes())
features, = struct.unpack_from('<I', objc, 4092)
assert features & (1 << 14)
struct.pack_into('<I', objc, 4092, features & ~(1 << 14))
(d / 'objc-single-context.bin').write_bytes(objc)
PY
run_linked objc-worker-legacy "$objc_worker" 'darwinrun worker\n' "$libsystem" "24:$BUILD_DIR/objc-single-context.bin"
sed -n '/^space> darwinrun worker$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun worker' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
echo 'PASS: captured Objective-C object survives handoff, deallocates on worker, and completes on main; old runtime refused'

rune_fixture="$SPACE_DIR/fixtures/darwin-rune-locale"
run_linked rune-locale "$rune_fixture/rune-locale.macho" 'darwinrun rune\ndarwinrun rune\n' "$libsystem"
sed -n '/^space> darwinrun rune$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  for _ in 1 2; do
    echo 'space> darwinrun rune'; cat "$rune_fixture/expected.txt"; echo 'darwin: process exit 0'
  done
  echo 'space> halt')
echo 'PASS: libSystem default rune locale matches all 256 byte classes, values, case maps and the ABI fingerprint on both launches'
head -c 8192 "$BUILD_DIR/libsystem.bin" > "$BUILD_DIR/libsystem-truncated.bin"
if python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/linked.bin" \
    "21:$BUILD_DIR/libsystem-truncated.bin" 2>"$BUILD_DIR/libsystem-error.log"; then exit 1; fi
grep -qxF "invalid libSystem startup or rune locale: $BUILD_DIR/libsystem-truncated.bin" "$BUILD_DIR/libsystem-error.log"

unwind_fixture="$SPACE_DIR/fixtures/darwin-unwind-sections"
run_linked unwind-sections "$unwind_fixture/UnwindProbe.app" 'darwinrun probe\n' "$libsystem"
grep -Fxq -f "$unwind_fixture/expected.txt" "$SERIAL_LOG" && grep -qxF 'darwin: process exit 0' "$SERIAL_LOG" || exit 1
echo 'PASS: dyld finds the executable and relocated framework unwind sections, not a stack address'

add_image="$SPACE_DIR/fixtures/darwin-add-image"
bundle="$BUILD_DIR/AddImageProbe.app"
mkdir -p "$bundle/Contents/Frameworks"
cp -R "$add_image/AddImageProbe.app/Contents/." "$bundle/Contents/"
cp -R "$unwind_fixture/UnwindProbe.app/Contents/Frameworks/." "$bundle/Contents/Frameworks/"
for variant in standalone linked; do
  image="$add_image/add-image.macho"
  if [[ $variant == linked ]]; then image="$bundle"; fi
  run_linked "add-image-$variant" "$image" 'darwinrun probe exact\ndarwinrun probe exact\n' "$libsystem"
  sed -n '/^space> darwinrun probe exact$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
    for _ in 1 2; do
      echo 'space> darwinrun probe exact'; cat "$add_image/expected-$variant.txt"; echo 'darwin: process exit 0'
    done
    echo 'space> halt')
done
echo 'PASS: both add-image registrations synchronously see exactly the loaded Mach-O headers and slides'

resume="$SPACE_DIR/fixtures/darwin-unwind-resume"
run_linked no-unwind "$resume/resume.macho" 'darwinrun resume\n' "$libsystem"
grep -qxF 'darwin: unresolved symbol or unsupported fixup' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
if [[ -n ${LIBUNWIND_DIR:-} ]]; then
  # The re-export has no import ordinal but still counts as a mapped provider.
  run_linked framework-worker-mixed "$worker_app" 'darwinrun probe --space\n' "$libsystem" "44:$BUILD_DIR/unwind.bin"
  sed -n '/^space> darwinrun probe --space$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun probe --space' 'darwin: unsupported framework fixup or import' 'space> halt')
  catch_worker="$SPACE_DIR/fixtures/darwin-objc-catch/worker.macho"
  run_linked worker-rethrow "$catch_worker" 'darwinrun catch\ndarwinrun catch\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin" "44:$BUILD_DIR/unwind.bin"
  sed -n '/^space> darwinrun catch$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
    for _ in 1 2; do printf '%s\n' 'space> darwinrun catch' 'main and worker rethrew their own objects' 'darwin: process exit 0'; done
    echo 'space> halt')
  cp "$BUILD_DIR/unwind.bin" "$BUILD_DIR/unwind-main-only.bin"
  dd if=/dev/zero of="$BUILD_DIR/unwind-main-only.bin" bs=1 seek=4084 count=4 conv=notrunc status=none
  run_linked worker-rethrow-legacy "$catch_worker" 'darwinrun catch\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin" "44:$BUILD_DIR/unwind-main-only.bin"
  sed -n '/^space> darwinrun catch$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun catch' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
  run_linked unwind-resume "$resume/resume.macho" 'darwinrun resume\ndarwinrun resume\n' "$libsystem" "44:$BUILD_DIR/unwind.bin"
  sed -n '/^space> darwinrun resume$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
    for _ in 1 2; do
      echo 'space> darwinrun resume'; cat "$resume/expected.txt"; echo 'darwin: process exit 0'
    done
    echo 'space> halt')
  head -c -4096 "$BUILD_DIR/unwind.bin" > "$BUILD_DIR/short-unwind.bin"
  if python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/linked.bin" \
      "44:$BUILD_DIR/short-unwind.bin" 2>"$BUILD_DIR/unwind-error.log"; then exit 1; fi
  grep -qxF "invalid Darwin unwinder: $BUILD_DIR/short-unwind.bin" "$BUILD_DIR/unwind-error.log"
  echo 'PASS: Darwin compiler-generated cleanup and resumed catch match macOS twice; truncated provider refused'
else
  echo 'SKIP: Darwin exception resumption (set LIBUNWIND_DIR); missing-provider refusal tested'
fi

linked_cpu=Nehalem,+rdrand run_linked blocks "$SPACE_DIR/fixtures/darwin-blocks/blocks.macho" \
  'darwinrun blocks\ndarwinrun blocks oversized\ndarwinrun blocks leave\ndarwinrun blocks leave\ndarwinrun blocks byref\ndarwinrun blocks\n' "$libsystem"
[ "$(grep -cxF 'Darwin blocks: PASS' "$SERIAL_LOG")" = 2 ]
grep -qxF 'Darwin blocks: oversized refused' "$SERIAL_LOG"
[ "$(grep -cxF 'Darwin blocks: heap left dirty' "$SERIAL_LOG")" = 2 ]
[ "$(grep -F 'darwin: process exit' "$SERIAL_LOG")" = "$(printf 'darwin: process exit %s\n' 0 0 0 0 127 0)" ]
echo 'PASS: escaping nested Blocks, heap reuse, exhaustion, byref refusal and relaunch'

blocks="$SPACE_DIR/fixtures/darwin-blocks/blocks.macho"
linked_cpu=Nehalem,+rdrand run_linked heap-pressure "$blocks" 'darwinrun blocks pressure\ndarwinrun blocks pressure\n' "$libsystem"
grep '^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf 'darwin: process exit %s\n' 0 0)
cp "$BUILD_DIR/libsystem.bin" "$BUILD_DIR/no-hep.bin"
dd if=/dev/zero of="$BUILD_DIR/no-hep.bin" bs=1 seek=4080 count=8 conv=notrunc status=none
linked_cpu=Nehalem,+rdrand run_linked heap-legacy "$blocks" 'darwinrun blocks legacy\n' "21:$BUILD_DIR/no-hep.bin"
grep -qxF 'darwin: process exit 0' "$SERIAL_LOG"
printf HEP2 | dd of="$BUILD_DIR/no-hep.bin" bs=1 seek=4084 conv=notrunc status=none
if python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/linked.bin" "21:$BUILD_DIR/no-hep.bin" 2>"$BUILD_DIR/heap-error.log"; then exit 1; fi
grep -qxF "invalid libSystem heap ABI: $BUILD_DIR/no-hep.bin" "$BUILD_DIR/heap-error.log"
echo 'PASS: negotiated heap fills both pools, refuses exhaustion and resets on relaunch; unmarked and unknown heap versions stay distinct'

capture="$SPACE_DIR/fixtures/darwin-block-object"
run_linked block-object "$capture/block-object.macho" 'darwinrun capture\ndarwinrun capture\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
sed -n '/^space> darwinrun capture$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  for _ in 1 2; do echo 'space> darwinrun capture'; cat "$capture/expected.txt"; echo 'darwin: process exit 0'; done
  echo 'space> halt')
echo 'PASS: direct and nested object captures survive the creating stack until final Block release'

context="$SPACE_DIR/fixtures/darwin-context/context.macho"
linked_cpu=Nehalem,-rdrand run_linked no-rng "$context" 'darwinrun context\n' "$libsystem"
grep -qxF 'darwin: unresolved symbol or unsupported fixup' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
linked_cpu=Nehalem,+rdrand run_linked context "$context" \
  'darwinrun context\ndarwinrun context abort\ndarwinrun context stack\ndarwinrun context test\ndarwinrun context\n' "$libsystem"
[ "$(grep -cxF 'Darwin nonlocal jumps and readonly guard: PASS' "$SERIAL_LOG")" = 2 ]
[ "$(grep -F 'darwin: process exit' "$SERIAL_LOG")" = "$(printf 'darwin: process exit %s\n' 0 127 127 127 0)" ]
echo 'PASS: protected macOS client refuses missing RNG; nested jumps, read-only guard, three fatal exits and relaunch'

geometry="$SPACE_DIR/fixtures/darwin-geometry/geometry.macho"
run_linked geometry "$geometry" 'darwinrun geometry\ndarwinrun geometry -1\ndarwinrun geometry 21\ndarwinrun geometry\n' \
  "$libsystem" "22:$BUILD_DIR/coregraphics.bin"
sed -n '/^space> darwinrun geometry$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun geometry' 'CGRect geometry: PASS' 'darwin: process exit 0' \
  'space> darwinrun geometry -1' 'CGWindowLevel: trying unpublished key' 'darwin: process exit 127' \
  'space> darwinrun geometry 21' 'CGWindowLevel: trying unpublished key' 'darwin: process exit 127' \
  'space> darwinrun geometry' 'CGRect geometry: PASS' 'darwin: process exit 0' 'space> halt')
run_linked missing-provider "$geometry" 'darwinrun geometry\n' "$libsystem"
grep -qxF 'darwin: missing or invalid provider: /System/Library/Frameworks/CoreGraphics.framework/Versions/A/CoreGraphics' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi

# The same names still exist, but their library ordinals now name the wrong
# providers. A flat lookup would silently run this image.
python3 - "$geometry" "$BUILD_DIR/wrong-library.macho" <<'PY'
from pathlib import Path
import struct
import sys

blob = bytearray(Path(sys.argv[1]).read_bytes())
ncmds, cmdbytes = struct.unpack_from('<II', blob, 16)
commands, deps, pos = [], [], 32
for i in range(ncmds):
    cmd, length = struct.unpack_from('<II', blob, pos)
    if cmd == 12:
        deps.append(i)
    commands.append(blob[pos:pos + length])
    pos += length
a, b = deps
commands[a], commands[b] = commands[b], commands[a]
assert pos == 32 + cmdbytes
blob[32:pos] = b''.join(commands)
Path(sys.argv[2]).write_bytes(blob)
PY
run_linked wrong-library "$BUILD_DIR/wrong-library.macho" 'darwinrun geometry\n' "$libsystem" "22:$BUILD_DIR/coregraphics.bin"
grep -qxF 'darwin: unresolved symbol or unsupported fixup' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
echo 'PASS: two-library macOS client; absent provider and incorrect ordinals denied before entry'

arm="$SPACE_DIR/fixtures/darwin-armv6-exit.macho"
run_linked arm "$arm" 'darwinrun arm\ndarwinrun arm\n'
[ "$(grep -cxF 'darwin: interpreted ARM exit 42' "$SERIAL_LOG")" = 2 ]
echo 'PASS: interpreted ARMv6 Mach-O twice, no x86 user library'

run_linked objc "$SPACE_DIR/fixtures/darwin-objc/objc.macho" \
  'darwinrun objc DerivedInsetProbe\ndarwinrun objc missing\ndarwinrun objc missingrect\ndarwinrun objc\n' \
  "$libsystem" "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/libobjc.bin"
python3 - "$SERIAL_LOG" <<'PY'
from pathlib import Path
import sys

expected = '''space> darwinrun objc DerivedInsetProbe
Foundation and ObjC: PASS
darwin: process exit 0
space> darwinrun objc missing
darwin: process exit 127
space> darwinrun objc missingrect
darwin: process exit 127
space> darwinrun objc
Foundation and ObjC: PASS
darwin: process exit 0
space> halt
  halting on request
'''
if not Path(sys.argv[1]).read_text().endswith(expected):
    sys.exit('FAIL: unexpected Foundation/Objective-C guest transcript')
print('PASS: Foundation inset, named class lookup, scalar and structure-return super sends; missing selectors exit 127; relaunch succeeds')
PY

execpath="$SPACE_DIR/fixtures/darwin-execpath/execpath.macho"
run_linked standalone-path "$execpath" 'darwinrun alias /execpath.macho\n' "$libsystem"
grep -qxF 'Executable path: PASS' "$SERIAL_LOG"
grep -qxF 'darwin: process exit 0' "$SERIAL_LOG"
bundle="$BUILD_DIR/Renamed.app"
mkdir -p "$bundle/Contents/MacOS"
cp "$execpath" "$bundle/Contents/MacOS/Probe"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Probe</string></dict></plist>' > "$bundle/Contents/Info.plist"
run_linked bundle-path "$bundle" 'darwinrun alias /Applications/Renamed.app/Contents/MacOS/Probe\n' "$libsystem"
grep -qxF 'Executable path: PASS' "$SERIAL_LOG"
grep -qxF 'darwin: process exit 0' "$SERIAL_LOG"
echo 'PASS: one Mach-O, standalone and renamed bundle paths; dyld API and apple vector agree independently of argv[0]'

client="$SPACE_DIR/fixtures/darwin-main-bundle/main-bundle.macho"
foundation=("$libsystem" "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/libobjc.bin")
check_foundation_json() {
  local label=$1 input='' mode
  shift
  local -a modes=(authored roundtrip encodings numbers fragments malformed space-limits defaults-read defaults-write defaults-file space-bytes)
  for mode in "${modes[@]}"; do input+="darwinrun json $mode\\n"; done
  run_linked "$label" "$SPACE_DIR/fixtures/darwin-json/client.macho" "$input" "$@"
  sed -n '/^space> darwinrun json authored$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
    for mode in "${modes[@]}"; do printf '%s\n' "space> darwinrun json $mode" 'Foundation JSON: PASS' 'darwin: process exit 0'; done
    echo 'space> halt')
}
check_foundation_json json "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
check_keyed_coding() {
  local label=$1 fixture="$SPACE_DIR/fixtures/darwin-keyed-coding"
  shift
  run_linked "$label" "$fixture/client.macho" 'darwinrun coding apple\ndarwinrun coding guest\ndarwinrun coding reject\n' "$@"
  python3 "$fixture/check-transcript.py" "$SERIAL_LOG"
}
check_keyed_coding keyed-coding "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
array_client="$SPACE_DIR/fixtures/darwin-array-class/array-class.macho"
run_linked array-class "$array_client" 'darwinrun array\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
grep -A1 -xF 'CoreFoundation NSArray: PASS' "$SERIAL_LOG" | cmp - <(printf 'CoreFoundation NSArray: PASS\ndarwin: process exit 0\n')
run_linked array-class-no-foundation "$array_client" 'darwinrun array\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun array$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun array' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
echo 'PASS: CoreFoundation NSArray class and metaclass match runtime lookup; missing implementation refuses binding'

run_linked mutable-array "$SPACE_DIR/fixtures/darwin-mutable-array/mutable-array.macho" \
  'darwinrun mutable check\ndarwinrun mutable bounds\ndarwinrun mutable conflict\ndarwinrun mutable snapshot\ndarwinrun mutable check\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
mutable_ok=('space> darwinrun mutable check' 'NSMutableArray: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun mutable check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${mutable_ok[@]}" 'space> darwinrun mutable bounds' 'NSMutableArray: testing removal at count' \
  'darwin: process exit 127' 'space> darwinrun mutable conflict' 'NSMutableArray: removing during copy' \
  'darwin: process exit 127' 'space> darwinrun mutable snapshot' 'darwin: process exit 0' "${mutable_ok[@]}" 'space> halt')
echo 'PASS: mutable arrays preserve insertion order and duplicates, remove by index, and refuse out-of-range removal'

mutable_string="$SPACE_DIR/fixtures/darwin-mutable-string/mutable-string.macho"
run_linked mutable-string "$mutable_string" 'darwinrun mutable-string\ndarwinrun mutable-string\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
grep -E '^(NSMutableString |darwin: process exit)' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'NSMutableString permissions and UTF-16: PASS' 'darwin: process exit 0' \
  'NSMutableString permissions and UTF-16: PASS' 'darwin: process exit 0')
echo 'PASS: NSMutableString preserves immutable copies across append, pool drain and relaunch'

sets="$SPACE_DIR/fixtures/darwin-shortcut-sets"
run_linked umbrella-sets "$sets/umbrella.macho" 'darwinrun sets\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
grep -A1 -xF 'Foundation umbrella sets: PASS' "$SERIAL_LOG" | cmp - <(printf 'Foundation umbrella sets: PASS\ndarwin: process exit 0\n')
if [[ -n ${LIBUNWIND_DIR:-} ]]; then
  run_linked shortcut-sets "$sets/sets.macho" \
    'darwinrun sets bundles\ndarwinrun sets ownership\ndarwinrun sets numbers\ndarwinrun sets number-neighbors\ndarwinrun sets nil-add\ndarwinrun sets nil-remove\ndarwinrun sets space-capacity\ndarwinrun sets space-overflow\ndarwinrun sets bundles\n' \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" "44:$BUILD_DIR/unwind.bin"
  [[ $(grep -cxF 'Foundation sets: PASS' "$SERIAL_LOG") = 8 && $(grep -cxF 'darwin: process exit 0' "$SERIAL_LOG") = 8 ]]
  [[ $(grep -cxF 'NSInvalidArgumentException' "$SERIAL_LOG") = 2 ]]
  grep -A1 -xF 'space> darwinrun sets space-overflow' "$SERIAL_LOG" | grep -qxF 'darwin: process exit 127'
fi

run_linked string-split "$SPACE_DIR/fixtures/darwin-string-split/split.macho" \
  'darwinrun split check\ndarwinrun split capacity\ndarwinrun split overflow\ndarwinrun split surrogate\ndarwinrun split past\ndarwinrun split check\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
split_ok=('NSString split: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun split check$/,$p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun split check' "${split_ok[@]}" 'space> darwinrun split capacity' "${split_ok[@]}" \
  'space> darwinrun split overflow' 'NSString split: 33 parts' 'darwin: process exit 127' \
  'space> darwinrun split surrogate' 'darwin: process exit 127' 'space> darwinrun split past' 'darwin: process exit 127' \
  'space> darwinrun split check' "${split_ok[@]}" 'space> halt' '  halting on request')

run_linked array-arguments "$SPACE_DIR/fixtures/darwin-array-arguments/array-arguments.macho" \
  'darwinrun args check\ndarwinrun args atomic\ndarwinrun args slice\ndarwinrun args range-overflow\ndarwinrun args capacity\ndarwinrun args overflow\ndarwinrun args append-overflow\ndarwinrun args mutable-overflow\ndarwinrun args mutation\ndarwinrun args check\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
args_ok=('space> darwinrun args check' 'NSArray arguments: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun args check$/,$p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${args_ok[@]}" 'space> darwinrun args atomic' 'NSArray atomic: PASS' 'darwin: process exit 0' \
  'space> darwinrun args slice' 'NSArray slice: PASS' 'darwin: process exit 0' \
  'space> darwinrun args range-overflow' 'NSArray slice: out of range' 'darwin: process exit 127' \
  'space> darwinrun args capacity' 'NSArray arguments: PASS' 'darwin: process exit 0' \
  'space> darwinrun args overflow' 'NSArray arguments: constructing 33' 'darwin: process exit 127' \
  'space> darwinrun args append-overflow' 'NSArray arguments: appending to 32' 'darwin: process exit 127' \
  'space> darwinrun args mutable-overflow' 'NSArray arguments: adding to mutable 32' 'darwin: process exit 127' \
  'space> darwinrun args mutation' 'NSArray arguments: reporting mutation' 'darwin: process exit 127' \
  "${args_ok[@]}" 'space> halt' '  halting on request')
echo 'PASS: NSArray copies ordered argument slots and appends independently; constructing or appending a 33rd element is refused'

python3 - "$BUILD_DIR" <<'PY'
from pathlib import Path
import struct, sys
out = Path(sys.argv[1])
cf = bytearray((out / 'corefoundation.bin').read_bytes())
assert cf[4092:4096] == b'CFR2'
struct.pack_into('<I', cf, 4088, 4096)
(out / 'cf-header-only.bin').write_bytes(cf[:4096])
struct.pack_into('<I', cf, 4088, len(cf) + 4096)
(out / 'cf-wrong-size.bin').write_bytes(cf)
for bit, name in [(2, 'name-slots'), (64, 'cfr2'), (128, 'signature'), (512, 'number'), (2048, 'value')]:
    objc = bytearray((out / 'libobjc.bin').read_bytes())
    features, = struct.unpack_from('<I', objc, 4092)
    struct.pack_into('<I', objc, 4092, features & ~bit)
    (out / f'objc-no-{name}.bin').write_bytes(objc)
objc = bytearray((out / 'libobjc.bin').read_bytes())
(out / 'objc-header-only.bin').write_bytes(objc[:4096])
wrong_size = objc.copy()
struct.pack_into('<I', wrong_size, 4088, len(objc) + 4096)
(out / 'objc-wrong-size.bin').write_bytes(wrong_size)
struct.pack_into('<I', objc, 4092, struct.unpack_from('<I', objc, 4092)[0] & ~4096)
(out / 'objc-unmarked-body.bin').write_bytes(objc)
foundation = bytearray((out / 'foundation.bin').read_bytes())
for row in range(16, 16 + 8 * struct.unpack_from('<I', foundation, 12)[0], 8):
    name, target = struct.unpack_from('<II', foundation, row)
    if foundation.startswith(b'_OBJC_CLASS_$_NSException\0', name):
        struct.pack_into('<I', foundation, row + 4, target + 8)
        (out / 'foundation-wrong-exception.bin').write_bytes(foundation)
        break
else:
    raise AssertionError('missing NSException class export')
PY
for objc in "$BUILD_DIR"/objc-{header-only,unmarked-body,wrong-size}.bin; do
  if python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/linked.bin" "24:$objc" 2>"$BUILD_DIR/objc-error.log"; then exit 1; fi
  grep -qxF "wrong libobjc image size: $objc" "$BUILD_DIR/objc-error.log"
done
for cf in "$BUILD_DIR"/cf-{header-only,wrong-size}.bin; do
  if python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/linked.bin" "29:$cf" 2>"$BUILD_DIR/cf-error.log"; then exit 1; fi
  grep -qxF "wrong CoreFoundation image size: $cf" "$BUILD_DIR/cf-error.log"
done
run_linked array-class-old-objc "$array_client" 'darwinrun array\n' "$libsystem" \
  "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/objc-no-cfr2.bin" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun array$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun array' 'darwin: libobjc cannot read CoreFoundation body metadata' 'space> halt')
echo 'PASS: packager refuses header-only and misreported CFR2; loader refuses libobjc without CFR2 support before entry'

invocation="$SPACE_DIR/fixtures/darwin-invocation/invocation.macho"
run_linked invocation "$invocation" 'darwinrun invoke check\ndarwinrun invoke bounds\ndarwinrun invoke unsupported\ndarwinrun invoke mismatch\ndarwinrun invoke check\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
invoke_ok=('space> darwinrun invoke check' 'NSInvocation: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun invoke check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${invoke_ok[@]}" 'space> darwinrun invoke bounds' 'NSInvocation: testing index 3' 'darwin: process exit 127' \
  'space> darwinrun invoke unsupported' 'NSInvocation: testing int argument' 'darwin: process exit 127' \
  'space> darwinrun invoke mismatch' 'NSInvocation: testing mismatched selector' 'darwin: process exit 127' "${invoke_ok[@]}" 'space> halt')
run_linked invocation-old-objc "$invocation" 'darwinrun invoke check\n' "$libsystem" \
  "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/objc-no-signature.bin" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun invoke check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun invoke check' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
echo 'PASS: guest invocations dispatch copied BOOL arguments; unsupported signatures, invalid indices and incompatible libobjc refused'

run_linked foundation-path "$client" 'darwinrun alias --space-owned\ndarwinrun alias\n' "${foundation[@]}"
sed -n '/^space> darwinrun alias --space-owned$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun alias --space-owned' 'allocated bundle deallocated' 'darwin: process exit 0' \
  'space> darwinrun alias' '/main-bundle.macho' 'darwin: process exit 0' 'space> halt')
bundle="$BUILD_DIR/Renamed 🚀.app"
mkdir -p "$bundle/Contents/MacOS"
cp "$client" "$bundle/Contents/MacOS/Probe"
cp "$BUILD_DIR/Renamed.app/Contents/Info.plist" "$bundle/Contents/Info.plist"
run_linked foundation-bundle "$bundle" 'darwinrun alias\ndarwinrun another\n' "${foundation[@]}"
bundle_path='/Applications/Renamed 🚀.app/Contents/MacOS/Probe'
sed -n '/^space> darwinrun alias$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun alias' "$bundle_path" 'darwin: process exit 0' \
  'space> darwinrun another' "$bundle_path" 'darwin: process exit 0' 'space> halt')
echo 'PASS: copied main-bundle capture reports the executable and UTF-16 length independently of argv[0]; an allocated bundle retains counted ownership'

run_linked foundation-keys "$SPACE_DIR/fixtures/darwin-foundation-keys/foundation-keys.macho" \
  'darwinrun keys\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
grep -A1 -xF 'Foundation keys: PASS' "$SERIAL_LOG" | cmp - <(printf 'Foundation keys: PASS\ndarwin: process exit 0\n')
echo 'PASS: Foundation keys and CoreFoundation URL resource keys have stable string values across Objective-C and CF calls'

check_main_operations() {
  local label=$1; shift
  run_linked "$label" "$SPACE_DIR/fixtures/darwin-dispatch-main/operations.macho" \
    'darwinrun ops leave\ndarwinrun ops\ndarwinrun ops private\ndarwinrun ops\n' "$@"
  local ops_ok=('space> darwinrun ops' 'main operations: PASS' 'darwin: process exit 0')
  sed -n '/^space> darwinrun ops leave$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun ops leave' 'darwin: process exit 0' "${ops_ok[@]}" \
    'space> darwinrun ops private' 'allocating private queue' 'darwin: process exit 127' "${ops_ok[@]}" 'space> halt')
  echo "PASS: $label share dispatch FIFO, refuse private queues and discard work on exit"
}
check_main_operations operations "${foundation[@]}"

readers="$SPACE_DIR/fixtures/darwin-foundation-worker"
reader_records=("${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin")
check_observer_retirement() {
  local name=$1; shift
  run_linked "$name" "$readers/retire.macho" 'darwinrun retire\n' "$@"
  grep -A1 -xF 'Foundation observer retirement: PASS' "$SERIAL_LOG" | cmp - <(printf 'Foundation observer retirement: PASS\ndarwin: process exit 0\n')
  run_linked "$name-weak" "$readers/weak-observer.macho" 'darwinrun weak\ndarwinrun weak custom\ndarwinrun weak mutate\ndarwinrun weak swap\ndarwinrun weak\n' "$@"
  local success=('Foundation zeroing observer: PASS' 'darwin: process exit 0')
  grep -E '^(Foundation|darwin:)' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${success[@]}" \
    'Foundation: registering custom ownership' 'darwin: process exit 127' \
    'Foundation: changing observed retain' 'darwin: process exit 127' \
    'Foundation: changing observed retain' 'darwin: process exit 127' "${success[@]}")
}
run_linked weak-runtime "$readers/weak-runtime.macho" 'darwinrun weak\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
grep -A1 -xF 'Counted observer main/worker handoff: PASS' "$SERIAL_LOG" | cmp - <(printf 'Counted observer main/worker handoff: PASS\ndarwin: process exit 0\n')
check_observer_retirement foundation-retire "${reader_records[@]}"
run_linked foundation-readers "$readers/main.macho" 'darwinrun readers\ndarwinrun readers mutate\ndarwinrun readers\n' "${reader_records[@]}"
reader_ok=('space> darwinrun readers' 'Foundation reentrant reader: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun readers$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${reader_ok[@]}" 'space> darwinrun readers mutate' 'Foundation: nested mutation' 'darwin: process exit 127' "${reader_ok[@]}" 'space> halt')
run_linked foundation-readers-worker "$readers/worker.macho" 'darwinrun readers\n' "${reader_records[@]}"
sed -n '/^space> darwinrun readers$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun readers' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')

bundle_worker="$readers/bundle-worker.macho"
worker_command='darwinrun probe /bundle-worker.macho'
worker_success=("space> $worker_command" '/bundle-worker.macho' 'Foundation worker and main met in notification callbacks' 'darwin: process exit 0')
run_linked foundation-bundle-worker "$bundle_worker" "$worker_command\n$worker_command\n" "${foundation[@]}"
sed -n '/^space> darwinrun probe /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${worker_success[@]}" "${worker_success[@]}" 'space> halt')
refuse_bundle_worker() {
  local label=$1; shift
  run_linked "$label" "$bundle_worker" "$worker_command\n" "$@"
  sed -n '/^space> darwinrun probe /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> $worker_command" 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
}
cp "$BUILD_DIR/foundation.bin" "$BUILD_DIR/foundation-without-fwp1.bin"
dd if=/dev/zero of="$BUILD_DIR/foundation-without-fwp1.bin" bs=1 seek=988 count=4 conv=notrunc status=none
cp "$BUILD_DIR/libobjc.bin" "$BUILD_DIR/libobjc-without-owr1.bin"
dd if=/dev/zero of="$BUILD_DIR/libobjc-without-owr1.bin" bs=1 seek=$((0xfd0)) count=4 conv=notrunc status=none
refuse_bundle_worker foundation-worker-unmarked "$libsystem" "23:$BUILD_DIR/foundation-without-fwp1.bin" "24:$BUILD_DIR/libobjc.bin"
refuse_bundle_worker foundation-worker-no-owr1 "$libsystem" "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/libobjc-without-owr1.bin"
refuse_bundle_worker foundation-worker-implicit-cf "${reader_records[@]}"
if [[ -n ${EXPAT_DIR:-} ]]; then
  xml_worker="$readers/xml-worker.macho"
  xml_objc="24:$BUILD_DIR/libobjc.bin"
  xml_foundation="23:$BUILD_DIR/foundation-xml.bin"
  xml_parser="43:$BUILD_DIR/xml.bin"
  xml_ok=('space> darwinrun xml --space' 'XML worker and main selected distinct elements; malformed input returned NSError' 'darwin: process exit 0')
  run_linked xml-worker "$xml_worker" 'darwinrun xml --space\ndarwinrun xml --space\n' "$libsystem" "$xml_foundation" "$xml_objc" "$xml_parser"
  sed -n '/^space> darwinrun xml --space$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "${xml_ok[@]}" "${xml_ok[@]}" 'space> halt')

  cp "$BUILD_DIR/foundation-xml.bin" "$BUILD_DIR/foundation-xml-without-fxw1.bin"
  dd if=/dev/zero of="$BUILD_DIR/foundation-xml-without-fxw1.bin" bs=1 seek=1972 count=4 conv=notrunc status=none
  cp "$BUILD_DIR/xml.bin" "$BUILD_DIR/xml-without-xmw1.bin"
  dd if=/dev/zero of="$BUILD_DIR/xml-without-xmw1.bin" bs=1 seek=4084 count=4 conv=notrunc status=none
  xml_unmarked="23:$BUILD_DIR/foundation-xml-without-fxw1.bin"
  refuse_bundle_worker foundation-worker-legacy-xml "$libsystem" "$xml_unmarked" "$xml_objc" "$xml_parser"
  refuse_xml_worker() {
    local label=$1 expected=$2; shift 2
    run_linked "$label" "$xml_worker" 'darwinrun xml --space\n' "$libsystem" "$xml_objc" "$@"
    sed -n '/^space> darwinrun xml --space$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
      'space> darwinrun xml --space' "$expected" 'space> halt')
  }
  worker_denied='darwin: unresolved symbol or unsupported fixup'
  refuse_xml_worker xml-worker-no-fxw1 "$worker_denied" "$xml_unmarked" "$xml_parser"
  refuse_xml_worker xml-worker-no-xmw1 "$worker_denied" "$xml_foundation" "43:$BUILD_DIR/xml-without-xmw1.bin"
  cp "$BUILD_DIR/corefoundation.bin" "$BUILD_DIR/corefoundation-without-cfw1.bin"
  dd if=/dev/zero of="$BUILD_DIR/corefoundation-without-cfw1.bin" bs=1 seek=4080 count=4 conv=notrunc status=none
  refuse_xml_worker xml-worker-implicit-old-cf "$worker_denied" "$xml_foundation" "$xml_parser" "29:$BUILD_DIR/corefoundation-without-cfw1.bin"
  refuse_xml_worker xml-worker-no-parser 'darwin: missing or invalid Foundation XML parser' "$xml_foundation"
  echo 'PASS: two XML worker launches parsed distinct documents; unmarked providers and missing parser refused entry'

  transitions="$SPACE_DIR/fixtures/darwin-quartzcore/transition-worker.macho"
  transition_records=("$libsystem" "$xml_foundation" "$xml_objc" "$xml_parser")
  web="$SPACE_DIR/fixtures/darwin-webview/xml-worker.macho"
  web_ok=('space> darwinrun web' 'WebView delegates and frame + XML worker XPath: PASS' 'darwin: process exit 0')
  icon_bundle="$BUILD_DIR/Worker.app"
  mkdir -p "$icon_bundle/Contents/MacOS"
  cp "$web" "$icon_bundle/Contents/MacOS/Worker"
  printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Worker</string>
    <key>NSMainNibFile</key><string>Startup</string>
    <key>CFBundleIconFile</key><string>First.icns</string></dict></plist>' > "$icon_bundle/Contents/Info.plist"
  python3 "$SPACE_DIR/fixtures/darwin-image/resources.py" "$icon_bundle/Contents/Resources"
  python3 "$SPACE_DIR/fixtures/darwin-application-main/make-nib.py" > "$icon_bundle/Contents/Resources/Startup.nib"
  icon_records=("${transition_records[@]}" "27:$BUILD_DIR/appkit.bin" "29:$BUILD_DIR/corefoundation.bin" "41:$BUILD_DIR/webkit.bin")
  run_linked worker-noicon "$icon_bundle" 'darwinrun web noicon\n' "${icon_records[@]}" --bundle-resource Second.icns
  sed -n '/^space> darwinrun web noicon$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun web noicon' 'NSWorkspace: worker refused unselected icon' 'darwin: process exit 0' 'space> halt')
  run_linked worker-icon "$icon_bundle" 'darwinrun web icon\ndarwinrun web icon\n' "${icon_records[@]}" --bundle-resource First.icns
  icon_ok=('space> darwinrun web icon' 'NSWorkspace: worker icon TIFF matched on main after pool drain' 'darwin: process exit 0')
  sed -n '/^space> darwinrun web icon$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${icon_ok[@]}" "${icon_ok[@]}" 'space> halt')
  python3 - "$BUILD_DIR" <<'PY'
from pathlib import Path
import struct, sys
out = Path(sys.argv[1])
original = (out / 'appkit.bin').read_bytes()
assert original[4060:4064] == b'AKT4' and len(original) <= 39 * 4096
for pages in (39, 40):
    image = bytearray(original.ljust(pages * 4096, b'\0'))
    struct.pack_into('<I', image, 4056, len(image))
    (out / f'appkit-{pages}.bin').write_bytes(image)
PY
  for suffix in '' -39; do
    run_linked "xml-ui-worker$suffix" "$web" 'darwinrun web\ndarwinrun web webkit\ndarwinrun web appkit-header\ndarwinrun web appkit-body\ndarwinrun web\n' \
      "${transition_records[@]}" "27:$BUILD_DIR/appkit$suffix.bin" "41:$BUILD_DIR/webkit.bin"
    sed -n '/^space> darwinrun web$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
      "${web_ok[@]}" 'space> darwinrun web webkit' 'XML worker: calling WebView.frameLoadDelegate' 'darwin: process exit -1' \
      'space> darwinrun web appkit-header' 'XML worker: calling NSView.frame' 'darwin: process exit -1' \
      'space> darwinrun web appkit-body' 'XML worker: calling NSProgressIndicator.style' 'darwin: process exit -1' "${web_ok[@]}" 'space> halt')
  done
  if python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/linked.bin" \
    "27:$BUILD_DIR/appkit-40.bin" 2>"$BUILD_DIR/appkit-error.log"; then exit 1; fi
  grep -qxF "invalid Darwin user library: $BUILD_DIR/appkit-40.bin" "$BUILD_DIR/appkit-error.log"
  for marker in appkit webkit appkit-pid foundation-pid; do
    appkit=appkit; webkit=webkit; foundation_image=foundation-xml
    case $marker in
      appkit) provider=appkit; appkit=appkit-legacy; offset=4048 ;;
      webkit) provider=webkit; webkit=webkit-legacy; offset=4092 ;;
      appkit-pid) provider=appkit; appkit=appkit-legacy; offset=$((0x19b8)) ;;
      foundation-pid) provider=foundation-xml; foundation_image=foundation-xml-legacy; offset=$((0x1620)) ;;
    esac
    cp "$BUILD_DIR/$provider.bin" "$BUILD_DIR/$provider-legacy.bin"
    dd if=/dev/zero of="$BUILD_DIR/$provider-legacy.bin" bs=1 seek="$offset" count=4 conv=notrunc status=none
    run_linked "xml-ui-worker-old-$marker" "$web" 'darwinrun web\n' "$libsystem" "23:$BUILD_DIR/$foundation_image.bin" \
      "$xml_objc" "$xml_parser" "27:$BUILD_DIR/$appkit.bin" "41:$BUILD_DIR/$webkit.bin"
    sed -n '/^space> darwinrun web$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' 'space> darwinrun web' "$worker_denied" 'space> halt')
  done
  run_linked transition-worker "$transitions" 'darwinrun transitions\n' "${transition_records[@]}" "33:$BUILD_DIR/quartzcore.bin"
  sed -n '/^space> darwinrun transitions$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun transitions' 'QuartzCore XML worker: push/fromLeft and reveal/fromRight stayed independent' 'darwin: process exit 0' 'space> halt')
  cp "$BUILD_DIR/quartzcore.bin" "$BUILD_DIR/quartzcore-without-qcw1.bin"
  dd if=/dev/zero of="$BUILD_DIR/quartzcore-without-qcw1.bin" bs=1 seek=4092 count=4 conv=notrunc status=none
  run_linked transition-worker-unmarked "$transitions" 'darwinrun transitions\n' "${transition_records[@]}" "33:$BUILD_DIR/quartzcore-without-qcw1.bin"
  sed -n '/^space> darwinrun transitions$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun transitions' "$worker_denied" 'space> halt')
  echo 'PASS: separate QuartzCore transitions on main and XML worker; unmarked descriptor provider refused entry'

  run_linked transition-worker-cf "$transitions" 'darwinrun transitions\n' "${transition_records[@]}" "33:$BUILD_DIR/quartzcore.bin" "29:$BUILD_DIR/corefoundation.bin"
  grep -A1 -xF 'QuartzCore XML worker: push/fromLeft and reveal/fromRight stayed independent' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'QuartzCore XML worker: push/fromLeft and reveal/fromRight stayed independent' 'darwin: process exit 0')
  run_linked xml-cf-readers "$readers/worker.macho" 'darwinrun readers\n' "${transition_records[@]}" "29:$BUILD_DIR/corefoundation.bin"
  grep -A1 -xF 'Foundation concurrent readers: PASS' "$SERIAL_LOG" | cmp - <(printf 'Foundation concurrent readers: PASS\ndarwin: process exit 0\n')
  cp "$BUILD_DIR/libobjc.bin" "$BUILD_DIR/libobjc-without-prv1.bin"
  dd if=/dev/zero of="$BUILD_DIR/libobjc-without-prv1.bin" bs=1 seek=4040 count=4 conv=notrunc status=none
  run_linked xml-cf-no-return-pool "$xml_worker" 'darwinrun xml --space\n' "$libsystem" "$xml_foundation" \
    "24:$BUILD_DIR/libobjc-without-prv1.bin" "$xml_parser" "29:$BUILD_DIR/corefoundation.bin"
  sed -n '/^space> darwinrun xml --space$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun xml --space' "$worker_denied" 'space> halt')
fi
echo 'PASS: two plain Foundation worker rendezvous; missing FWP1, missing OWR1 and an unimported mapped CoreFoundation refuse entry'

selector_input='darwinrun selector\n'
selector_success=('space> darwinrun selector' 'executable method' 'bundled method' 'class and selector names: PASS' 'darwin: process exit 0')
selector_expected=("${selector_success[@]}")
for mode in shared uid-shared; do
  selector_input+="darwinrun selector $mode\n"
  selector_expected+=("space> darwinrun selector $mode" 'executable shared method' 'bundled shared method' 'darwin: process exit 0')
done
for mode in unregistered nonclass nonselector; do
  selector_input+="darwinrun selector $mode\ndarwinrun selector\n"
  selector_expected+=("space> darwinrun selector $mode" 'darwin: process exit 127' "${selector_success[@]}")
done
run_linked selector "$SPACE_DIR/fixtures/darwin-selector/SelectorProbe.app" \
  "$selector_input" "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun selector$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${selector_expected[@]}" 'space> halt')
echo 'PASS: both images dispatch; class and selector names survive allocation exhaustion; invalid inputs exit 127 before relaunch'

uid_app="$BUILD_DIR/Uid.app"
mkdir -p "$uid_app"
cp -R "$SPACE_DIR/fixtures/darwin-selector/SelectorProbe.app/." "$uid_app/"
cp "$SPACE_DIR/fixtures/darwin-selector/uid.macho" "$uid_app/Contents/MacOS/SelectorProbe"
run_linked selector-uid "$uid_app" 'darwinrun selector\ndarwinrun selector dynamicName\ndarwinrun selector\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
uid_ok=('space> darwinrun selector' 'bundled method' 'C selector lookup: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun selector$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${uid_ok[@]}" 'space> darwinrun selector dynamicName' 'darwin: process exit 127' "${uid_ok[@]}" 'space> halt')

search_client="$SPACE_DIR/fixtures/darwin-search-dirs/search-dirs.macho"
search_bundle="$BUILD_DIR/Search.app"
mkdir -p "$search_bundle/Contents/MacOS" "$search_bundle/Contents/Resources"
cp "$search_client" "$search_bundle/Contents/MacOS/Probe"
cp "$BUILD_DIR/Renamed.app/Contents/Info.plist" "$search_bundle/Contents/Info.plist"
printf S > "$search_bundle/Contents/Resources/Marker"
check_search_dirs() {
  local label=$1 image=$2 mode=$3
  shift 3
  local -a paths=(/tmp/ /Users/guest)
  if [[ $mode = selected ]]; then paths=(/Applications "${paths[@]}"); fi
  local -a success=("space> darwinrun dirs $mode" "${paths[@]}" 'search directories ok' 'darwin: process exit 0')
  run_linked "$label" "$image" "darwinrun dirs $mode\ndarwinrun dirs $mode bounds\ndarwinrun dirs $mode\n" "${foundation[@]}" "$@"
  sed -n '/^space> darwinrun dirs /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "${success[@]}" "space> darwinrun dirs $mode bounds" "${paths[@]}" 'index at count' 'darwin: process exit 127' \
    "${success[@]}" 'space> halt')
}
check_search_dirs search-standalone "$search_client" empty
check_search_dirs search-unselected "$search_bundle" empty
check_search_dirs search-selected "$search_bundle" selected "29:$BUILD_DIR/corefoundation.bin" --bundle-resource Marker
echo 'PASS: empty user caches; local /Applications leads to a readable selected resource only; indexing at count stops the guest'
echo 'PASS: NSFileManager returns an existing local application directory URL; missing user directories report NSError even with create:YES'
echo 'PASS: /tmp/ supports independent file offsets and unlink, denies traversal, and starts empty after normal and bounds exits'
echo 'PASS: /Users/guest isolates probe from /tmp, rejects root removal, traversal and other users, and resets on exit'

# The client uses O_EXCL and returns 9 if /tmp/probe already exists.
keep='darwinrun --keep-tmp /tmp/probe dirs empty'
bad='darwinrun --keep-tmp /tmp/../probe dirs empty'
run_linked session-file "$search_client" "$bad\n$keep\n$keep\ndarwinrun dirs empty\n$keep\n" "${foundation[@]}"
created=(/tmp/ /Users/guest 'search directories ok' 'darwin: process exit 0')
sed -n '/^space> darwinrun --keep-tmp /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "space> $bad" 'darwin: session file unavailable' "space> $keep" "${created[@]}" \
  "space> $keep" 'darwin: process exit 9' 'space> darwinrun dirs empty' "${created[@]}" \
  "space> $keep" 'darwin: process exit 9' 'space> halt')
echo 'PASS: only opted-in launches see the saved file; traversal refused before entry'

chmod_bundle="$BUILD_DIR/Mode.app"
mkdir -p "$chmod_bundle/Contents/MacOS" "$chmod_bundle/Contents/Resources"
cp "$SPACE_DIR/fixtures/darwin-chmod/chmod.macho" "$chmod_bundle/Contents/MacOS/chmod"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>chmod</string></dict></plist>' > "$chmod_bundle/Contents/Info.plist"
printf M > "$chmod_bundle/Contents/Resources/Marker"
chmod_command='darwinrun chmod --space /tmp/mode /Applications/Mode.app/Contents/Resources/Marker'
run_linked chmod "$chmod_bundle" "$chmod_command\n$chmod_command\n" "$libsystem" --bundle-resource Marker
sed -n '/^space> darwinrun chmod /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "space> $chmod_command" 'chmod ok' 'darwin: process exit 0' \
  "space> $chmod_command" 'chmod ok' 'darwin: process exit 0' 'space> halt')
echo 'PASS: chmod and lchmod affect new scratch opens, preserve held descriptors and refuse protected paths and modes'
echo 'PASS: fchown keeps scratch ownership across unlink, refuses transfers, and distinguishes sealed and closed descriptors'

cp "$SPACE_DIR/fixtures/darwin-readlink/readlink.macho" "$chmod_bundle/Contents/MacOS/chmod"
ln -sfn Marker "$chmod_bundle/Contents/Resources/Alias"
readlink_cmd='darwinrun ref /Applications/Mode.app/Contents/Resources/Alias'
run_linked readlink "$chmod_bundle" "$readlink_cmd\n$readlink_cmd\n" "$libsystem" --bundle-resource Alias
readlink_ok=("space> $readlink_cmd" 'readlink: nonlinks, missing names and path errors; buffer untouched' 'darwin: process exit 0')
sed -n '/^space> darwinrun ref /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${readlink_ok[@]}" "${readlink_ok[@]}" 'space> halt')

cp "$SPACE_DIR/fixtures/darwin-file-times/file-times.macho" "$chmod_bundle/Contents/MacOS/chmod"
times_cmd="darwinrun times /Applications/Mode.app/Contents/Resources/Marker $(date +%s)"
run_linked file-times "$chmod_bundle" "$times_cmd\n$times_cmd\n" "$libsystem" --bundle-resource Marker
sed -n '/^space> darwinrun times /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  for _ in 1 2; do printf '%s\n' "space> $times_cmd" 'file times ok' 'darwin: process exit 0'; done
  echo 'space> halt')

cp "$SPACE_DIR/fixtures/darwin-xattr/xattr.macho" "$chmod_bundle/Contents/MacOS/chmod"
xattr_cmd='darwinrun xattr /Applications/Mode.app/Contents/Resources/Marker'
run_linked xattr "$chmod_bundle" "$xattr_cmd\n$xattr_cmd\n" "$libsystem" --bundle-resource Marker
sed -n '/^space> darwinrun xattr /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  for _ in 1 2; do printf '%s\n' "space> $xattr_cmd" 'xattr ok' 'darwin: process exit 0'; done
  echo 'space> halt')

cp "$SPACE_DIR/fixtures/darwin-file-map/file-map.macho" "$chmod_bundle/Contents/MacOS/chmod"
head -c 4095 /dev/zero > "$chmod_bundle/Contents/Resources/Map"
printf ABC >> "$chmod_bundle/Contents/Resources/Map"
map_cmd='darwinrun map /Applications/Mode.app/Contents/Resources/Map'
run_linked file-map "$chmod_bundle" "$map_cmd\n$map_cmd write\n$map_cmd unmapped\n$map_cmd\n" "$libsystem" --bundle-resource Map
map_ok=("space> $map_cmd" 'file mappings ok' 'darwin: process exit 0')
sed -n '/^space> darwinrun map /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${map_ok[@]}" \
  "space> $map_cmd write" 'writing read-only mapping' 'darwin: process exit -1' \
  "space> $map_cmd unmapped" 'reading unmapped page' 'darwin: process exit -1' "${map_ok[@]}" 'space> halt')

fts_bundle="$BUILD_DIR/Fts.app/Contents"
mkdir -p "$fts_bundle/MacOS" "$fts_bundle/Resources/folder"
cp "$SPACE_DIR/fixtures/darwin-fts/fts.macho" "$fts_bundle/MacOS/Probe"
cp "$search_bundle/Contents/Info.plist" "$fts_bundle/Info.plist"
printf ZZ > "$fts_bundle/Resources/z"; printf b > "$fts_bundle/Resources/folder/b"; : > "$fts_bundle/Resources/folder/a"
printf hidden > "$fts_bundle/Resources/not-selected"
run_linked fts "$BUILD_DIR/Fts.app" 'darwinrun fts\n' "$libsystem" --bundle-resource z --bundle-resource folder/b --bundle-resource folder/a
sed -n '/^space> darwinrun fts$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun fts' 'fts: sorted selected tree, stat, independent walks and errors PASS' 'darwin: process exit 0' 'space> halt')

run_linked nslog "$SPACE_DIR/fixtures/darwin-nslog/nslog.macho" 'darwinrun log\ndarwinrun log unsupported\ndarwinrun log\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
log_lines=('nslog literal' 'nslog 100%: first | café | from-description | (null) | fifth | stack-six' 'darwin: process exit 0')
sed -n '/^space> darwinrun log$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun log' "${log_lines[@]}" 'space> darwinrun log unsupported' 'darwin: process exit 127' \
  'space> darwinrun log' "${log_lines[@]}" 'space> halt')
echo 'PASS: NSLog formats UTF-8 and object descriptions; unsupported conversion writes no partial line'

run_linked asl "$SPACE_DIR/fixtures/darwin-nslog/asl.macho" 'darwinrun asl\ndarwinrun asl\n' "$libsystem"
asl_lines=('space> darwinrun asl' 'Updater [org.example:3] 100% ready' 'Worker [org.example:4] retry' 'darwin: process exit 0')
sed -n '/^space> darwinrun asl$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${asl_lines[@]}" "${asl_lines[@]}" 'space> halt')
echo 'PASS: guest ASL copies values, filters debug messages and releases records across launches'

run_linked oslog "$SPACE_DIR/fixtures/darwin-nslog/oslog.macho" 'darwinrun log\ndarwinrun log unsupported\ndarwinrun log\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
oslog_lines=('Updater [org.example:3] 100% ready' 'Updater [org.example:5] <private>' 'Updater [org.example:2] failed' 'darwin: process exit 0')
sed -n '/^space> darwinrun log$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun log' "${oslog_lines[@]}" 'space> darwinrun log unsupported' 'darwin: process exit 127' \
  'space> darwinrun log' "${oslog_lines[@]}" 'space> halt')
echo 'PASS: legacy os_log copies tags, formats public objects and withholds private and debug messages'

run_linked assertion-handler "$SPACE_DIR/fixtures/darwin-assertion-handler/assertion-handler.macho" \
  'darwinrun assert function-pass\ndarwinrun assert function-fail\ndarwinrun assert method-pass\ndarwinrun assert method-fail\ndarwinrun assert function-pass\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun assert function-pass$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun assert function-pass' 'NSCAssert pass' 'darwin: process exit 0' \
  'space> darwinrun assert function-fail' 'NSCAssert failure: function 100% stopped' 'darwin: process exit 127' \
  'space> darwinrun assert method-pass' 'NSAssert pass' 'darwin: process exit 0' \
  'space> darwinrun assert method-fail' 'NSAssert failure: method 100% stopped' 'darwin: process exit 127' \
  'space> darwinrun assert function-pass' 'NSCAssert pass' 'darwin: process exit 0' 'space> halt')
echo 'PASS: default assertion handler has stable identity; both failure selectors format and stop only their activation'

run_linked assertion-substitution "$SPACE_DIR/fixtures/darwin-assertion-handler/substitution.macho" \
  'darwinrun assert\ndarwinrun assert\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun assert$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun assert' 'Assertion handler substitution: PASS' 'darwin: process exit 0' \
  'space> darwinrun assert' 'Assertion handler substitution: PASS' 'darwin: process exit 0' 'space> halt')

formatter="$SPACE_DIR/fixtures/darwin-byte-count"
run_linked byte-count "$formatter/byte-count.macho" 'darwinrun bytes check\ndarwinrun bytes unsupported\ndarwinrun bytes check\n' "${foundation[@]}"
sed -n '/^space> darwinrun bytes check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  echo 'space> darwinrun bytes check'; cat "$formatter/en_US.txt"; echo 'darwin: process exit 0'
  printf '%s\n' 'space> darwinrun bytes unsupported' 'darwin: process exit 127'
  echo 'space> darwinrun bytes check'; cat "$formatter/en_US.txt"; printf '%s\n' 'darwin: process exit 0' 'space> halt')
echo 'PASS: independent byte-count formatters match Apple Foundation en_US output before and after a refused selector'

charset="$SPACE_DIR/fixtures/darwin-character-set"
run_linked character-set "$charset/character-set.macho" 'darwinrun sets check\ndarwinrun sets unsupported\ndarwinrun sets check\n' "${foundation[@]}"
sed -n '/^space> darwinrun sets check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  echo 'space> darwinrun sets check'; cat "$charset/character-ranges.txt"; echo 'darwin: process exit 0'
  printf '%s\n' 'space> darwinrun sets unsupported' 'darwin: process exit 127'
  echo 'space> darwinrun sets check'; cat "$charset/character-ranges.txt"; printf '%s\n' 'darwin: process exit 0' 'space> halt')
echo 'PASS: whitespace and newline membership matches macOS before and after a refused selector'

run_linked string-uppercase "$SPACE_DIR/fixtures/darwin-string-uppercase/uppercase.macho" \
  'darwinrun upper check\ndarwinrun upper unsupported\ndarwinrun upper check\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
upper_ok=('space> darwinrun upper check' 'NSString uppercase: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun upper check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${upper_ok[@]}" 'space> darwinrun upper unsupported' 'uppercase: non-ASCII after NUL' \
  'darwin: process exit 127' "${upper_ok[@]}" 'space> halt')

run_linked mutable-charset "$SPACE_DIR/fixtures/darwin-mutable-character-set/mutable-character-set.macho" \
  'darwinrun sets check\ndarwinrun sets unsupported\ndarwinrun sets check\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
set_ok=('space> darwinrun sets check' 'NSMutableCharacterSet: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun sets check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${set_ok[@]}" 'space> darwinrun sets unsupported' 'NSMutableCharacterSet: sending bitmapRepresentation' \
  'darwin: process exit 127' "${set_ok[@]}" 'space> halt')
echo 'PASS: independent mutable character sets, inverted snapshots and Unicode string trimming'

cp "$BUILD_DIR/libsystem.bin" "$BUILD_DIR/no-aln.bin"
dd if=/dev/zero of="$BUILD_DIR/no-aln.bin" bs=1 seek=4068 count=4 conv=notrunc status=none
run_linked missing-alphanumeric "$SPACE_DIR/fixtures/darwin-mutable-character-set/mutable-character-set.macho" \
  'darwinrun sets check\n' "21:$BUILD_DIR/no-aln.bin" "${foundation[@]:1}" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun sets check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun sets check' 'darwin: process exit 127' 'space> halt')

run_linked literal-strings "$SPACE_DIR/fixtures/darwin-constant-strings/constant-strings.macho" \
  'darwinrun literals\ndarwinrun literals cache-limit\ndarwinrun literals cache-limit reverse\ndarwinrun literals out-of-range\ndarwinrun literals\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun literals$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun literals' 'constant strings ok' 'darwin: process exit 0' \
  'space> darwinrun literals cache-limit' 'constant strings cache-limit ok' 'darwin: process exit 0' \
  'space> darwinrun literals cache-limit reverse' 'constant strings cache-limit ok' 'darwin: process exit 0' \
  'space> darwinrun literals out-of-range' 'darwin: process exit 127' \
  'space> darwinrun literals' 'constant strings ok' 'darwin: process exit 0' 'space> halt')
echo 'PASS: Objective-C literal strings preserve UTF-16 units and UTF-8 bytes; out-of-range access stops the guest'

bundle="$BUILD_DIR/Reader.app"
resource="/Applications/Reader.app/Contents/Resources/Base.lproj/Menu.nib"
mkdir -p "$bundle/Contents/MacOS" "$bundle/Contents/Resources/Base.lproj"
cp "$SPACE_DIR/fixtures/darwin-bundle-read/bundle-read.macho" "$bundle/Contents/MacOS/Reader"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Reader</string><key>NSMainNibFile</key><string>Menu</string></dict></plist>' > "$bundle/Contents/Info.plist"
python3 -c 'import sys; sys.stdout.buffer.write(bytes(range(256))*19 + b"\x07\0end")' > "$bundle/Contents/Resources/Base.lproj/Menu.nib"
run_linked bundle-read "$bundle" "darwinrun alias $resource /absent\ndarwinrun again $resource /absent\n" "$libsystem"
[ "$(grep -cxF d57318df "$SERIAL_LOG")" = 2 ]
[ "$(grep -cxF 'darwin: process exit 0' "$SERIAL_LOG")" = 2 ]
echo 'PASS: macOS client reads exact declared bundle bytes twice and rejects an absent resource'

resources=/Applications/Reader.app/Contents/Resources
python3 -c 'import sys; sys.stdout.buffer.write(bytes(range(256))*2049 + b"end")' > "$bundle/Contents/Resources/Data"
printf private > "$bundle/Contents/Resources/Omitted"
run_linked bundle-files "$bundle" "darwinrun read $resource $resources/Data $resources/Omitted\n" \
  "$libsystem" --bundle-resource Data
grep -A2 -xF d57318df "$SERIAL_LOG" | cmp - <(printf 'd57318df\n175b3eaa\ndarwin: process exit 0\n')
echo 'PASS: a selected file over 512 KiB reads to EOF; sibling and writes denied'

printf hello > "$bundle/Contents/Resources/Data"
cp "$SPACE_DIR/fixtures/darwin-file-handle/file-handle.macho" "$bundle/Contents/MacOS/Reader"
run_linked file-handle "$bundle" 'darwinrun handle\ndarwinrun handle\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" --bundle-resource Data
handle_lines=('space> darwinrun handle' 'NSFileHandle: stdout' 'NSFileHandle: stderr' 'darwin: process exit 0')
sed -n '/^space> darwinrun handle$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${handle_lines[@]}" "${handle_lines[@]}" 'space> halt')
echo 'PASS: Foundation file handles share guest descriptors; close and reuse preserve independent reads'

pipe_client="$SPACE_DIR/fixtures/darwin-pipe-foundation/pipe.macho"
run_linked foundation-pipe "$pipe_client" 'darwinrun pipe check\ndarwinrun pipe live\ndarwinrun pipe check\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
pipe_lines=('space> darwinrun pipe check' 'NSPipe: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun pipe check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${pipe_lines[@]}" 'space> darwinrun pipe live' 'NSPipe: reading live pipe' 'darwin: process exit 127' \
  "${pipe_lines[@]}" 'space> halt')
echo 'PASS: Foundation drains pipes, decodes UTF-8 after EOF, rejects malformed text and refuses live empty pipes'

run_linked graphical-pipe "$SPACE_DIR/fixtures/darwin-pipe-foundation/graphical.macho" \
  'darwinrun pipe check\ndarwinrun pipe full\ndarwinrun pipe live\ndarwinrun pipe full\n' \
  "${foundation[@]}" "27:$BUILD_DIR/appkit.bin" "29:$BUILD_DIR/corefoundation.bin"
full_ring=('space> darwinrun pipe full' 'NSPipe: full ring PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun pipe check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${pipe_lines[@]}" "${full_ring[@]}" 'space> darwinrun pipe live' 'NSPipe: reading live pipe' 'darwin: process exit 127' \
  "${full_ring[@]}" 'space> halt')
echo 'PASS: graphical NSPipe endpoints and full-ring UTF-8 decoding across relaunch'

run_linked task "$SPACE_DIR/fixtures/darwin-task/task.macho" \
  'darwinrun task check\ndarwinrun task null\ndarwinrun task duplicate\ndarwinrun task launch\ndarwinrun task duplicate\ndarwinrun task null\ndarwinrun task check\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
task_ok=('space> darwinrun task check' 'NSTask: PASS' 'darwin: process exit 0')
task_null=('space> darwinrun task null' 'NSTask: null streams PASS' 'darwin: process exit 0')
task_dup=('space> darwinrun task duplicate' 'NSTask: duplicate streams PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun task check$/,$p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${task_ok[@]}" "${task_null[@]}" "${task_dup[@]}" 'space> darwinrun task launch' 'NSTask: sending launch' 'darwin: process exit 127' \
  "${task_dup[@]}" "${task_null[@]}" "${task_ok[@]}" 'space> halt' '  halting on request')
echo 'PASS: task arguments, null handles and independent pipe duplicates before and after refused launch'
python3 "$SPACE_DIR/fixtures/darwin-task/check-child.py" "$KERNEL_BIN" "$BUILD_DIR" "$BUILD_DIR/task-child"

thread_client="$SPACE_DIR/fixtures/darwin-thread/thread.macho"
run_linked thread "$thread_client" \
  'darwinrun thread check\ndarwinrun thread detach\ndarwinrun thread check\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
thread_ok=('space> darwinrun thread check' 'NSThread: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun thread check$/,$p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${thread_ok[@]}" 'space> darwinrun thread detach' 'NSThread: sending detach' 'darwin: process exit 127' \
  "${thread_ok[@]}" 'space> halt' '  halting on request')
echo 'PASS: main and unstarted threads have independent dictionaries; detach exits before callback or return; next launch starts clean'
run_linked thread-no-slots "$thread_client" 'darwinrun thread check\n' "$libsystem" \
  "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/objc-no-name-slots.bin" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun thread check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun thread check' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')

timer_client="$SPACE_DIR/fixtures/darwin-timer/timer.macho"
run_linked timer "$timer_client" \
  'darwinrun timer check\ndarwinrun timer scheduled\ndarwinrun timer check\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
timer_ok=('space> darwinrun timer check' 'NSTimer: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun timer check$/,$p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${timer_ok[@]}" 'space> darwinrun timer scheduled' 'NSTimer: requesting scheduled timer' 'darwin: process exit 127' \
  "${timer_ok[@]}" 'space> halt' '  halting on request')
run_linked timer-old-objc "$timer_client" 'darwinrun timer check\n' "$libsystem" \
  "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/objc-no-signature.bin" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun timer check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun timer check' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
echo 'PASS: unregistered NSTimers fire explicitly until invalidation; scheduling stops before return or callback'

info_client="$SPACE_DIR/fixtures/darwin-process-info/process-info.macho"
run_linked process-info "$info_client" 'darwinrun info check\ndarwinrun info check\n' "${foundation[@]}"
awk '/^NSProcessInfo: PASS pid=[1-9][0-9]*$/ { ids[$3]++; n++ } END { exit !(n == 2 && length(ids) == 2) }' "$SERIAL_LOG"
[ "$(grep -cxF 'darwin: process exit 0' "$SERIAL_LOG")" = 2 ]
echo 'PASS: Foundation and getpid agree on distinct launch IDs; selector lookup distinguishes class and instance methods'

axproviders=("$libsystem" "28:$BUILD_DIR/applicationservices.bin" "29:$BUILD_DIR/corefoundation.bin")
for exe in process-name.macho Renamed; do
  cp "$SPACE_DIR/fixtures/darwin-process-info/process-name.macho" "$BUILD_DIR/$exe"
  run_linked "name-$exe" "$BUILD_DIR/$exe" "darwinrun alias $exe\n" "${axproviders[@]}" "22:$BUILD_DIR/coregraphics.bin"
  grep -qxF 'darwin: process exit 0' "$SERIAL_LOG"
done
echo 'PASS: Process Manager copies the selected executable name, rejects foreign PIDs and releases owned strings'

run_linked waitpid "$SPACE_DIR/fixtures/darwin-process-info/waitpid.macho" 'darwinrun waitpid\ndarwinrun waitpid\n' "$libsystem"
wait_ok=('space> darwinrun waitpid' 'waitpid: no children with live GCD worker: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun waitpid$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${wait_ok[@]}" "${wait_ok[@]}" 'space> halt')

run_linked cpu-sysctl "$SPACE_DIR/fixtures/darwin-sysctl-cpu/cpu.macho" 'darwinrun cpu\ndarwinrun cpu\n' "$libsystem"
cpu_ok=('space> darwinrun cpu' 'sysctl: x86/arch1, 64-bit, SSE/SSE2, one CPU; sizes, refusal and canaries OK' 'darwin: process exit 0')
sed -n '/^space> darwinrun cpu$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${cpu_ok[@]}" "${cpu_ok[@]}" 'space> halt')

volume_bundle="$BUILD_DIR/Stats.app"
mkdir -p "$volume_bundle/Contents/"{MacOS,Resources}
cp "$SPACE_DIR/fixtures/darwin-statfs/statfs.macho" "$volume_bundle/Contents/MacOS/Stats"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Stats</string></dict></plist>' > "$volume_bundle/Contents/Info.plist"
printf '12345' > "$volume_bundle/Contents/Resources/Volume"
volume_cmd='darwinrun volume /Applications/Stats.app/Contents/Resources/Volume'
run_linked statfs "$volume_bundle" "$volume_cmd\n$volume_cmd\n" "$libsystem" --bundle-resource Volume
volume_ok=("space> $volume_cmd" 'statfs64: sealed bytes, scratch capacity and pinned rows' 'darwin: process exit 0')
sed -n '/^space> darwinrun volume /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${volume_ok[@]}" "${volume_ok[@]}" 'space> halt')

cp "$SPACE_DIR/fixtures/darwin-file-manager/file-manager.macho" "$bundle/Contents/MacOS/Reader"
for selected in Data Omitted; do
  expected=data; other=omitted
  if [[ $selected = Omitted ]]; then expected=omitted; other=data; fi
  run_linked "file-manager-$expected" "$bundle" \
    "darwinrun manager $expected\ndarwinrun manager $other\ndarwinrun manager $expected\n" \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" --bundle-resource "$selected"
  manager_lines=("space> darwinrun manager $expected" 'NSFileManager: PASS' 'darwin: process exit 0')
  sed -n '/^space> darwinrun manager /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "${manager_lines[@]}" "space> darwinrun manager $other" 'darwin: process exit 2' "${manager_lines[@]}" 'space> halt')
done
echo 'PASS: NSFileManager follows the selected resource, directory permissions and POSIX create/unlink/recreate modes'

resource_fixture="$SPACE_DIR/fixtures/darwin-resource-path"
cp "$resource_fixture/resource-path.macho" "$bundle/Contents/MacOS/Reader"
bash "$resource_fixture/resources.sh" "$bundle/Contents/Resources" both
for mode in atlas cover; do
  selected=Atlas.bin; other=cover
  if [[ $mode = cover ]]; then selected=Cover.map; other=atlas; fi
  run_linked "resource-path-$mode" "$bundle" \
    "darwinrun alias $mode\ndarwinrun alias $other\ndarwinrun again $mode\n" \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" --bundle-resource "$selected" --bundle-resource Credits.txt
  sed -n '/^space> darwinrun alias /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> darwinrun alias $mode" 'NSBundle resource paths: PASS' 'darwin: process exit 0' \
    "space> darwinrun alias $other" 'darwin: process exit 2' \
    "space> darwinrun again $mode" 'NSBundle resource paths: PASS' 'darwin: process exit 0' 'space> halt')
done
echo 'PASS: main-bundle lookups preserve distinct selected resource paths and bytes; omitted names and wrong extensions return nil'

check_resource_list() {
  local label=$1 resources="$bundle/Contents/Resources" input='' args
  shift
  local -a files=(Works/a.map Works/b.map Works/c.MAP Works/z.js Works/Nested/deep.map Workshed/w.map top.map)
  local -a selection=() cases=('Works map 2 1199199723' 'Works js 1 4228327905' 'Works - 4 1470035846'
    'Works/Nested map 1 1862566189' 'Workshed map 1 3304210361' '- map 1 1604763039'
    'Works missing 0 0' 'absent js 0 0' 'Works/../Workshed map 0 0' '/Works map 0 0')
  mkdir -p "$resources/Works/Nested" "$resources/Workshed"
  printf north > "$resources/Works/a.map"; printf south > "$resources/Works/b.map"
  printf upper > "$resources/Works/c.MAP"; printf js > "$resources/Works/z.js"
  printf deep > "$resources/Works/Nested/deep.map"; printf other > "$resources/Workshed/w.map"
  printf root > "$resources/top.map"; printf omitted > "$resources/Works/omitted.map"
  for args in "${files[@]}"; do selection+=(--bundle-resource "$args"); done
  for args in "${cases[@]}"; do input+="darwinrun list $args\\n"; done
  cp "$resource_fixture/list.macho" "$bundle/Contents/MacOS/Reader"
  run_linked "$label" "$bundle" "$input" "$@" ${selection[@]+"${selection[@]}"}
  sed -n '/^space> darwinrun list /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
    for args in "${cases[@]}"; do printf '%s\n' "space> darwinrun list $args" 'NSBundle resource list: PASS' 'darwin: process exit 0'; done
    echo 'space> halt')
}
check_resource_list bundle-list "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
if [[ -n ${EXPAT_DIR:-} ]]; then
  check_resource_list bundle-list-xml "$libsystem" "$xml_foundation" "$xml_objc" "$xml_parser" "29:$BUILD_DIR/corefoundation.bin"
fi
cp "$resource_fixture/resource-path.macho" "$bundle/Contents/MacOS/Reader"

for variant in original alternate truncated duplicate invalid-text missing recycle; do
  mode=$variant; selection=(--bundle-resource Settings.plist)
  flag=true; first=north; last=east; close='</dict></plist>'
  case $variant in
    alternate) flag=false; first=south; last=west;;
    truncated) mode=invalid; close='</dict>';;
    duplicate) mode=invalid; close='<key>rows</key><array/></dict></plist>';;
    invalid-text) mode=invalid; last='a]]>b';;
    missing) selection=();;
  esac
  {
    echo '<plist version="1.0"><dict>'
    if [[ $variant == recycle ]]; then
      printf '<key>key%s</key><array/>\n' {1..6}
      printf '<key>key%s</key><string>last</string>\n' {7..12}
    else
      printf '%s\n' "<key>enabled</key><$flag/>" '<key>empty</key><array/>' \
        "<key>rows</key><array><string>$first</string><string>$last</string></array>"
    fi
    echo "$close"
  } > "$bundle/Contents/Resources/Settings.plist"
  cmd="darwinrun alias plist $mode"
  run_linked "plist-dictionary-$variant" "$bundle" "$cmd\n$cmd\n" \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" ${selection[@]+"${selection[@]}"}
  ok=("space> $cmd" 'resource dictionary: PASS' 'darwin: process exit 0')
  sed -n '/^space> darwinrun alias plist /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${ok[@]}" "${ok[@]}" 'space> halt')
done

cp "$SPACE_DIR/fixtures/darwin-input-stream/input-stream.macho" "$bundle/Contents/MacOS/Reader"
for mode in atlas cover; do
  selected=Atlas.bin; other=cover
  if [[ $mode = cover ]]; then selected=Cover.map; other=atlas; fi
  run_linked "input-stream-$mode" "$bundle" "darwinrun stream $mode\ndarwinrun stream $other\ndarwinrun stream $mode\n" \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" --bundle-resource "$selected"
  stream_lines=("space> darwinrun stream $mode" 'NSInputStream: PASS' 'darwin: process exit 0')
  sed -n '/^space> darwinrun stream /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "${stream_lines[@]}" "space> darwinrun stream $other" 'darwin: process exit 2' "${stream_lines[@]}" 'space> halt')
done
echo 'PASS: CFReadStream and NSInputStream share file offsets and lifetime; unselected files cannot open'

image_fixture="$SPACE_DIR/fixtures/darwin-image"
cp "$image_fixture/image.macho" "$bundle/Contents/MacOS/Reader"
image_records=("${foundation[@]}" "27:$BUILD_DIR/appkit.bin" "29:$BUILD_DIR/corefoundation.bin"
  --bundle-resource First.icns --bundle-resource Second.icns --bundle-resource Broken.icns)
image_lines=('space> darwinrun image' 'NSImage: PASS' 'darwin: process exit 0')
python3 "$image_fixture/resources.py" "$bundle/Contents/Resources"
run_linked image "$bundle" 'darwinrun image\ndarwinrun image\n' "${image_records[@]}"
sed -n '/^space> darwinrun image$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${image_lines[@]}" "${image_lines[@]}" 'space> halt')
echo 'PASS: classic NSImage icon pixels, independent TIFF data, missing and malformed files'
if [[ -n ${ZLIB_DIR:-} ]]; then
  python3 "$image_fixture/resources.py" "$bundle/Contents/Resources" --png
  run_linked image-no-zlib "$bundle" 'darwinrun image\n' "${image_records[@]}"
  grep -qx 'darwin: process exit 1' "$SERIAL_LOG"
  run_linked image-png "$bundle" 'darwinrun image\ndarwinrun image\n' "38:$BUILD_DIR/zlib.bin" "${image_records[@]}"
  sed -n '/^space> darwinrun image$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "${image_lines[@]}" "${image_lines[@]}" 'space> halt')
  echo 'PASS: ic11 PNG pixels, split IDAT, invalid CRC, missing libz and relaunch'
fi

cp "$SPACE_DIR/fixtures/darwin-seek/seek.macho" "$bundle/Contents/MacOS/Reader"
cp "$SPACE_DIR/fixtures/darwin-seek/Data" "$bundle/Contents/Resources/Data"
run_linked bundle-seek "$bundle" "darwinrun seek $resources/Data\n" "$libsystem" --bundle-resource Data
grep -A1 -xF 'seek ok' "$SERIAL_LOG" | cmp - <(printf 'seek ok\ndarwin: process exit 0\n')
echo 'PASS: 64-bit macOS bundle seeks, past-EOF reads and unchanged positions after refused seeks'

cp "$SPACE_DIR/fixtures/darwin-fsref/fsref.macho" "$bundle/Contents/MacOS/Reader"
printf 'ABCDEF\n' > "$bundle/Contents/Resources/Data"
test -f "$bundle/Contents/Resources/Omitted"
fsref_providers=("$libsystem" "29:$BUILD_DIR/corefoundation.bin" "31:$BUILD_DIR/coreservices.bin")
run_linked bundle-fsref "$bundle" 'darwinrun fsref\ndarwinrun fsref\n' "${fsref_providers[@]}" --bundle-resource Data
sed -n '/^space> darwinrun fsref$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun fsref' 'fsref ok' 'darwin: process exit 0' \
  'space> darwinrun fsref' 'fsref ok' 'darwin: process exit 0' 'space> halt')
run_linked bundle-fsref-unselected "$bundle" 'darwinrun fsref u\n' "${fsref_providers[@]}"
sed -n '/^space> darwinrun fsref u$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun fsref u' 'fsref unselected' 'darwin: process exit 0' 'space> halt')
echo 'PASS: selected file URLs distinguish Data from its parent; neither is an alias; package copies and unselected reads stay denied'

cp "$SPACE_DIR/fixtures/darwin-fsref/worker-fsref.macho" "$bundle/Contents/MacOS/Reader"
cmd="darwinrun worker $resources"
run_linked worker-fsref "$bundle" "$cmd $resources/Data\n$cmd $resources/Omitted\n" \
  "$libsystem" "31:$BUILD_DIR/coreservices.bin" --bundle-resource Data
sed -n '/^space> darwinrun worker /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "space> $cmd $resources/Data" 'worker FSRef: directory + file' 'darwin: process exit 0' \
  "space> $cmd $resources/Omitted" 'worker FSRef: directory + fnfErr' 'darwin: process exit 0' 'space> halt')
cp "$BUILD_DIR/coreservices.bin" "$BUILD_DIR/coreservices-main-only.bin"
dd if=/dev/zero of="$BUILD_DIR/coreservices-main-only.bin" bs=1 seek=208 count=4 conv=notrunc status=none
run_linked worker-fsref-legacy "$bundle" "$cmd $resources/Data\n" \
  "$libsystem" "31:$BUILD_DIR/coreservices-main-only.bin" --bundle-resource Data
sed -n '/^space> darwinrun worker /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "space> $cmd $resources/Data" 'darwin: unresolved symbol or unsupported fixup' 'space> halt')

# Rebuild the six-row directory (the original six targets are unchanged).
cp "$BUILD_DIR/coreservices.bin" "$BUILD_DIR/coreservices-six.bin"
printf '\006\000\000\000' | dd of="$BUILD_DIR/coreservices-six.bin" bs=1 seek=12 conv=notrunc status=none
printf CSV1 | dd of="$BUILD_DIR/coreservices-six.bin" bs=1 seek=64 conv=notrunc status=none
run_linked worker-fsref-six "$bundle" "$cmd $resources/Data\n" \
  "$libsystem" "31:$BUILD_DIR/coreservices-six.bin" --bundle-resource Data
grep -A1 -xF 'worker FSRef: directory + file' "$SERIAL_LOG" | cmp - <(printf 'worker FSRef: directory + file\ndarwin: process exit 0\n')

cp "$SPACE_DIR/fixtures/darwin-launch-services/kinds.macho" "$bundle/Contents/MacOS/Reader"
kind_providers=("${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" "31:$BUILD_DIR/coreservices.bin")
run_linked launch-services "$bundle" 'darwinrun kinds\ndarwinrun kinds\n' "${kind_providers[@]}" --bundle-resource Data
kind_ok=('space> darwinrun kinds' 'Selected URL kinds, no registered handlers' 'darwin: process exit 0')
sed -n '/^space> darwinrun kinds$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${kind_ok[@]}" "${kind_ok[@]}" 'space> halt')
run_linked launch-services-unselected "$bundle" 'darwinrun kinds unselected\n' "${kind_providers[@]}"
sed -n '/^space> darwinrun kinds unselected$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun kinds unselected' 'Unselected URL denied' 'darwin: process exit 0' 'space> halt')

cp "$SPACE_DIR/fixtures/darwin-mditem/metadata.macho" "$bundle/Contents/MacOS/Reader"
run_linked mditem "$bundle" 'darwinrun metadata\ndarwinrun metadata\n' "${kind_providers[@]}" --bundle-resource Data
metadata_ok=('space> darwinrun metadata' 'MDItem selected application and owned attributes' 'darwin: process exit 0')
sed -n '/^space> darwinrun metadata$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${metadata_ok[@]}" "${metadata_ok[@]}" 'space> halt')
run_linked mditem-unselected "$bundle" 'darwinrun metadata unselected\n' "${kind_providers[@]}"
sed -n '/^space> darwinrun metadata unselected$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun metadata unselected' 'MDItem unselected denied' 'darwin: process exit 0' 'space> halt')
cp "$BUILD_DIR/corefoundation.bin" "$BUILD_DIR/corefoundation-no-mditem.bin"
dd if=/dev/zero of="$BUILD_DIR/corefoundation-no-mditem.bin" bs=1 seek=$((0x63e)) count=4 conv=notrunc status=none
run_linked mditem-old-cf "$bundle" 'darwinrun metadata\n' "${foundation[@]}" \
  "29:$BUILD_DIR/corefoundation-no-mditem.bin" "31:$BUILD_DIR/coreservices.bin" --bundle-resource Data
run_md_denied=('space> darwinrun metadata' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
sed -n '/^space> darwinrun metadata$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${run_md_denied[@]}")
run_linked mditem-old-cs "$bundle" 'darwinrun metadata\n' "${foundation[@]}" \
  "29:$BUILD_DIR/corefoundation.bin" "31:$BUILD_DIR/coreservices-main-only.bin" --bundle-resource Data
sed -n '/^space> darwinrun metadata$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${run_md_denied[@]}")

uti_cmd="darwinrun types $resources/Data $resources/Omitted"
uti_providers=("${foundation[@]}" "31:$BUILD_DIR/coreservices.bin" --bundle-resource Data)
cp "$SPACE_DIR/fixtures/darwin-uti/types.macho" "$bundle/Contents/MacOS/Reader"
run_linked uti "$bundle" "$uti_cmd\n$uti_cmd\n" "${uti_providers[@]}" "29:$BUILD_DIR/corefoundation.bin"
uti_ok=("space> $uti_cmd" 'UTI strings and sealed paths: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun types /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${uti_ok[@]}" "${uti_ok[@]}" 'space> halt')
cp "$BUILD_DIR/corefoundation.bin" "$BUILD_DIR/corefoundation-no-uti.bin"
dd if=/dev/zero of="$BUILD_DIR/corefoundation-no-uti.bin" bs=1 seek=$((0x664)) count=4 conv=notrunc status=none
run_linked uti-old-cf "$bundle" "$uti_cmd\n" "${uti_providers[@]}" "29:$BUILD_DIR/corefoundation-no-uti.bin"
uti_denied=("space> $uti_cmd" 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
sed -n '/^space> darwinrun types /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${uti_denied[@]}")

cp "$SPACE_DIR/fixtures/darwin-uti/worker.macho" "$bundle/Contents/MacOS/Reader"
run_linked uti-worker-plain-foundation "$bundle" "$uti_cmd\n" "${uti_providers[@]}" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun types /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${uti_denied[@]}")
if [[ -n ${EXPAT_DIR:-} ]]; then
  uti_worker=("$libsystem" "$xml_foundation" "$xml_objc" "$xml_parser" "29:$BUILD_DIR/corefoundation.bin" --bundle-resource Data)
  run_linked uti-worker "$bundle" "$uti_cmd\n$uti_cmd\n" "${uti_worker[@]}" "31:$BUILD_DIR/coreservices.bin"
  sed -n '/^space> darwinrun types /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${uti_ok[@]}" "${uti_ok[@]}" 'space> halt')
  cp "$BUILD_DIR/coreservices.bin" "$BUILD_DIR/coreservices-wrong-tag.bin"
  printf CSV5 | dd of="$BUILD_DIR/coreservices-wrong-tag.bin" bs=1 seek=208 conv=notrunc status=none
  for revision in six wrong-tag; do
    run_linked "uti-worker-$revision" "$bundle" "$uti_cmd\n" "${uti_worker[@]}" "31:$BUILD_DIR/coreservices-$revision.bin"
    sed -n '/^space> darwinrun types /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${uti_denied[@]}")
  done
fi

login_items="$SPACE_DIR/fixtures/darwin-login-items/login-items.macho"
login_providers=("${foundation[@]}" "31:$BUILD_DIR/coreservices.bin")
run_linked login-items "$login_items" 'darwinrun login-items\ndarwinrun login-items\n' "${login_providers[@]}" "29:$BUILD_DIR/corefoundation.bin"
login_ok=('space> darwinrun login-items' 'Session login items: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun login-items$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${login_ok[@]}" "${login_ok[@]}" 'space> halt')
cp "$BUILD_DIR/corefoundation.bin" "$BUILD_DIR/corefoundation-no-list.bin"
dd if=/dev/zero of="$BUILD_DIR/corefoundation-no-list.bin" bs=1 seek=$((0x98c)) count=4 conv=notrunc status=none
run_linked login-items-old-cf "$login_items" 'darwinrun login-items\n' "${login_providers[@]}" "29:$BUILD_DIR/corefoundation-no-list.bin"
sed -n '/^space> darwinrun login-items$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun login-items' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')

cp "$SPACE_DIR/fixtures/darwin-stdio/stdio.macho" "$bundle/Contents/MacOS/Reader"
printf '\000\245\101\377\012\176\200' > "$bundle/Contents/Resources/Data"
run_linked bundle-stdio "$bundle" "darwinrun stdio $resources/Data\ndarwinrun stdio $resources/Omitted\n" \
  "$libsystem" --bundle-resource Data
grep -A4 -xF "space> darwinrun stdio $resources/Data" "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "space> darwinrun stdio $resources/Data" 'stdio ok' 'darwin: process exit 0' \
  "space> darwinrun stdio $resources/Omitted" 'darwin: process exit 2')
echo 'PASS: SDK stdio client reads complete items, distinguishes EOF and reopens only a declared file'

cp "$SPACE_DIR/fixtures/darwin-bzip2/bzip2.macho" "$bundle/Contents/MacOS/Reader"
run_linked missing-bzip2 "$bundle" 'darwinrun bz\n' "$libsystem"
grep -qxF 'darwin: missing or invalid provider: /usr/lib/libbz2.1.0.dylib' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
if [[ -n ${BZIP2_DIR:-} ]]; then
  python3 "$SPACE_DIR/fixtures/darwin-bzip2/resources.py" "$bundle/Contents/Resources"
  run_linked bzip2 "$bundle" "darwinrun bz v $resources/Valid.bz2\ndarwinrun bz t $resources/Short.bz2\ndarwinrun bz c $resources/BadCRC.bz2\n" \
    "$libsystem" "36:$BUILD_DIR/bzip2.bin" --bundle-resource Valid.bz2 --bundle-resource Short.bz2 --bundle-resource BadCRC.bz2
  grep -E '^bzip2 |^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'bzip2 bytes and reopen ok' 'darwin: process exit 0' 'bzip2 truncated rejected' 'darwin: process exit 0' \
    'bzip2 corrupt rejected' 'darwin: process exit 0')
  echo 'PASS: macOS client decodes compressed bundle bytes, rejects truncation and CRC mismatch'

  cp "$SPACE_DIR/fixtures/darwin-bzip2/worker-bzip2.macho" "$bundle/Contents/MacOS/Reader"
  bz_cmd="darwinrun bz $resources/Valid.bz2 $resources/Worker.bz2"
  run_linked bzip2-worker "$bundle" "$bz_cmd\n$bz_cmd\n" "$libsystem" "36:$BUILD_DIR/bzip2.bin" \
    --bundle-resource Valid.bz2 --bundle-resource Worker.bz2
  sed -n '/^space> darwinrun bz /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
    for _ in 1 2; do printf '%s\n' "space> $bz_cmd" 'bzip2 worker readers: PASS' 'darwin: process exit 0'; done
    echo 'space> halt')
  cp "$BUILD_DIR/bzip2.bin" "$BUILD_DIR/bzip2-main-only.bin"
  dd if=/dev/zero of="$BUILD_DIR/bzip2-main-only.bin" bs=1 seek=4092 count=4 conv=notrunc status=none
  run_linked bzip2-worker-legacy "$bundle" "$bz_cmd\n" "$libsystem" "36:$BUILD_DIR/bzip2-main-only.bin" \
    --bundle-resource Valid.bz2 --bundle-resource Worker.bz2
  sed -n '/^space> darwinrun bz /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> $bz_cmd" 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
  if [[ -n ${EXPAT_DIR:-} ]]; then
    cp "$SPACE_DIR/fixtures/darwin-bzip2/xml-bzip2.macho" "$bundle/Contents/MacOS/Reader"
    cmd="darwinrun xml $resources/Main.xml.bz2 $resources/Worker.xml.bz2"
    wrong="darwinrun xml $resources/Main.xml.bz2 $resources/Main.xml.bz2"
    xml_bz=("$libsystem" "$xml_foundation" "$xml_objc" "$xml_parser" --bundle-resource Main.xml.bz2 --bundle-resource Worker.xml.bz2)
    run_linked xml-bzip2 "$bundle" "$cmd\n$wrong\n$cmd\n" "${xml_bz[@]}" "36:$BUILD_DIR/bzip2.bin"
    ok=("space> $cmd" 'XML worker and main: bzip2 streams to distinct XPath results: PASS' 'darwin: process exit 0')
    sed -n '/^space> darwinrun xml /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
      "${ok[@]}" "space> $wrong" 'darwin: process exit 4' "${ok[@]}" 'space> halt')
    run_linked xml-bzip2-legacy "$bundle" "$cmd\n" "${xml_bz[@]}" "36:$BUILD_DIR/bzip2-main-only.bin"
    sed -n '/^space> darwinrun xml /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "space> $cmd" "$worker_denied" 'space> halt')
  fi
else
  echo 'SKIP: bzip2 execution (set BZIP2_DIR to its source checkout); missing-provider refusal tested'
fi

cp "$SPACE_DIR/fixtures/darwin-xar/read.macho" "$bundle/Contents/MacOS/Reader"
run_linked missing-xar "$bundle" 'darwinrun xar\n' "$libsystem"
grep -qxF 'darwin: missing or invalid provider: /usr/lib/libxar.1.dylib' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
if [[ -n ${EXPAT_DIR:-} ]]; then
  python3 "$SPACE_DIR/fixtures/darwin-xar/resources.py" "$bundle/Contents/Resources"
  run_linked xar "$bundle" "darwinrun xar one $resources/Good.xar\ndarwinrun xar pair $resources/Pair.xar\ndarwinrun xar bad $resources/BadTOC.xar\ndarwinrun xar missing $resources/Absent.xar\ndarwinrun xar one $resources/BadTOC.xar\ndarwinrun xar subdocs $resources/Metadata.xar\ndarwinrun xar nested $resources/Nested.xar\ndarwinrun xar subdocs $resources/Metadata.xar\n" \
    "$libsystem" "37:$BUILD_DIR/xar.bin" --bundle-resource Good.xar --bundle-resource Pair.xar --bundle-resource BadTOC.xar \
    --bundle-resource Metadata.xar --bundle-resource Nested.xar
  grep -E '^xar |^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'xar Greeting twice' 'darwin: process exit 0' 'xar Greeting and Reply twice' 'darwin: process exit 0' \
    'xar bad digest refused' 'darwin: process exit 0' 'xar missing refused' 'darwin: process exit 0' 'darwin: process exit 2' \
    'xar catalog and edition, Greeting and Reply twice' 'darwin: process exit 0' 'xar nested subdoc refused' 'darwin: process exit 0' \
    'xar catalog and edition, Greeting and Reply twice' 'darwin: process exit 0')
  echo 'PASS: SDK client reads XAR files and named subdocuments; nested metadata and damaged TOC refused'

  cp "$SPACE_DIR/fixtures/darwin-xar/extract.macho" "$bundle/Contents/MacOS/Reader"
  xar_extract="darwinrun xar $resources/Extract.xar /tmp/chosen"
  run_linked xar-extract "$bundle" "$xar_extract\n$xar_extract\n" "$libsystem" "37:$BUILD_DIR/xar.bin" --bundle-resource Extract.xar
  extract_ok=("space> $xar_extract" 'xar extract: readback, truncation and sealed refusal passed' 'darwin: process exit 0')
  sed -n '/^space> darwinrun xar /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${extract_ok[@]}" "${extract_ok[@]}" 'space> halt')

  cp "$SPACE_DIR/fixtures/darwin-xar/worker-read.macho" "$bundle/Contents/MacOS/Reader"
  xar_cmd="darwinrun xar $resources/Good.xar $resources/Metadata.xar"
  xar_files=(--bundle-resource Good.xar --bundle-resource Metadata.xar)
  run_linked xar-worker "$bundle" "$xar_cmd\n$xar_cmd\n" "$libsystem" "37:$BUILD_DIR/xar.bin" "${xar_files[@]}"
  sed -n '/^space> darwinrun xar /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
    for _ in 1 2; do printf '%s\n' "space> $xar_cmd" 'xar worker archives: PASS' 'darwin: process exit 0'; done
    echo 'space> halt')
  cp "$BUILD_DIR/xar.bin" "$BUILD_DIR/xar-main-only.bin"
  dd if=/dev/zero of="$BUILD_DIR/xar-main-only.bin" bs=1 seek=4092 count=4 conv=notrunc status=none
  run_linked xar-worker-legacy "$bundle" "$xar_cmd\n" "$libsystem" "37:$BUILD_DIR/xar-main-only.bin" "${xar_files[@]}"
  sed -n '/^space> darwinrun xar /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> $xar_cmd" 'darwin: unresolved symbol or unsupported fixup' 'space> halt')

  cp "$SPACE_DIR/fixtures/darwin-foundation-worker/xml-xar-worker.macho" "$bundle/Contents/MacOS/Reader"
  cmd="darwinrun xml $resources/main.xar"
  xml_xar=("$libsystem" "$xml_foundation" "$xml_objc" "$xml_parser" --bundle-resource main.xar --bundle-resource worker.xar --bundle-resource BadTOC.xar)
  run_linked xml-xar "$bundle" "$cmd $resources/worker.xar\n$cmd $resources/main.xar\n$cmd $resources/BadTOC.xar\n" "${xml_xar[@]}" "37:$BUILD_DIR/xar.bin"
  sed -n '/^space> darwinrun xml /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> $cmd $resources/worker.xar" 'XML worker and main: XAR subdocuments to distinct XPath results: PASS' 'darwin: process exit 0' \
    "space> $cmd $resources/main.xar" 'darwin: process exit 4' "space> $cmd $resources/BadTOC.xar" 'darwin: process exit 11' 'space> halt')
  run_linked xml-xar-legacy "$bundle" "$cmd $resources/worker.xar\n" "${xml_xar[@]}" "37:$BUILD_DIR/xar-main-only.bin"
  sed -n '/^space> darwinrun xml /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "space> $cmd $resources/worker.xar" "$worker_denied" 'space> halt')
else
  echo 'SKIP: XAR execution (set EXPAT_DIR, ZLIB_DIR and MBEDTLS_DIR); missing-provider refusal tested'
fi

if [[ -n ${EXPAT_DIR:-} ]]; then
  xml_fixture="$SPACE_DIR/fixtures/darwin-xml-document"
  xml_records=("$libsystem" "23:$BUILD_DIR/foundation-xml.bin" "24:$BUILD_DIR/libobjc.bin" "29:$BUILD_DIR/corefoundation.bin")
  check_main_operations xml-operations "${xml_records[@]}" "43:$BUILD_DIR/xml.bin"
  check_foundation_json json-xml "${xml_records[@]}" "43:$BUILD_DIR/xml.bin"
  check_keyed_coding keyed-coding-xml "${xml_records[@]}" "43:$BUILD_DIR/xml.bin"
  defaults_fixture="$SPACE_DIR/fixtures/darwin-user-defaults"
  cp "$defaults_fixture/return-worker.macho" "$bundle/Contents/MacOS/Reader"
  cp "$defaults_fixture/Defaults.xml" "$bundle/Contents/Resources/"
  run_linked defaults-worker "$bundle" 'darwinrun defaults --space\n' "${xml_records[@]}" "43:$BUILD_DIR/xml.bin" --bundle-resource Defaults.xml
  grep -A1 -xF 'NSUserDefaults worker: separate pools freed one slot each; reused 128 reads; XML selected preference' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'NSUserDefaults worker: separate pools freed one slot each; reused 128 reads; XML selected preference' 'darwin: process exit 0')
  run_linked defaults-worker-omitted "$bundle" 'darwinrun defaults --space\n' "${xml_records[@]}" "43:$BUILD_DIR/xml.bin"
  sed -n '/^space> darwinrun defaults --space$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun defaults --space' 'darwin: process exit 10' 'space> halt')
  cp "$xml_fixture/xml-document.macho" "$bundle/Contents/MacOS/Reader"
  cp "$xml_fixture/"*.xml "$bundle/Contents/Resources/"
  cp "$xml_fixture/Feed #1.xml" "$bundle/Contents/Resources/Omitted.xml"
  check_observer_retirement xml-retire "${xml_records[@]}" "43:$BUILD_DIR/xml.bin"
  # The XML variant uses the same body directory as plain Foundation.
  run_linked xml-array-class "$array_client" 'darwinrun array\n' "${xml_records[@]}" "43:$BUILD_DIR/xml.bin"
  grep -A1 -xF 'CoreFoundation NSArray: PASS' "$SERIAL_LOG" | cmp - <(printf 'CoreFoundation NSArray: PASS\ndarwin: process exit 0\n')
  run_linked missing-xml "$bundle" 'darwinrun xml check\n' "${xml_records[@]}"
  grep -qxF 'darwin: missing or invalid Foundation XML parser' "$SERIAL_LOG"
  if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
  run_linked xml-document "$bundle" 'darwinrun xml check\ndarwinrun xml missing\ndarwinrun xml malformed\ndarwinrun xml dtd\ndarwinrun xml invalid-xpath\ndarwinrun xml nonfile\ndarwinrun xml check\n' \
    "${xml_records[@]}" "43:$BUILD_DIR/xml.bin" --bundle-resource 'Feed #1.xml' --bundle-resource Malformed.xml --bundle-resource DTD.xml
  grep -E '^NSXMLDocument|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'NSXMLDocument: PASS' 'darwin: process exit 0' 'NSXMLDocument missing: PASS' 'darwin: process exit 0' \
    'NSXMLDocument malformed: PASS' 'darwin: process exit 0' 'NSXMLDocument DTD denied: PASS' 'darwin: process exit 0' \
    'NSXMLDocument invalid XPath: PASS' 'darwin: process exit 0' 'NSXMLDocument nonfile URL denied: PASS' 'darwin: process exit 0' \
    'NSXMLDocument: PASS' 'darwin: process exit 0')
  echo 'PASS: file URL XML selection, class identity, decoded attributes, missing file, DTD refusal and relaunch'
  # Change only the version headers in the known-good image, bypassing the
  # packer to exercise the loader's independent pre-entry pairing check.
  python3 - "$BUILD_DIR" <<'PY'
from pathlib import Path
import struct, sys
out = Path(sys.argv[1])
image = bytearray((out / 'linked.bin').read_bytes())
table = struct.unpack_from('<Q', image, 0xf00)[0] - 0x100000
rows = {kind: (address - 0x100000, size) for kind, address, size, _ in struct.iter_unpack('<4Q', image[table + 16:])}
f, fs = rows[23]
x, xs = rows[43]
name = x + struct.unpack_from('<I', image, x + 16)[0]
assert image[f + 988:f + 991] == b'XFD' and image[x + 4092:x + 4095] == b'XML'
assert image[name:name + 18] == b'_space_xml_parse_v'
# Test the dependency version mismatch, not the separate FXW1 layout check (FXW1 requires XFD2).
image[f + 1972:f + 1976] = bytes(4)
for v, w in ((1, 2), (2, 1)):
    image[f + 991] = 48 + v
    image[x + 4095] = image[name + 18] = 48 + w
    (out / f'cross-f{v}.bin').write_bytes(image[f:f + fs])
    (out / f'cross-x{w}.bin').write_bytes(image[x:x + xs])
    (out / f'cross-{v}{w}.bin').write_bytes(image)
PY
  for v in 1 2; do
    w=$((3 - v))
    if python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/rejected.bin" \
      "43:$BUILD_DIR/cross-x$w.bin" "23:$BUILD_DIR/cross-f$v.bin" 2>"$BUILD_DIR/cross-error.log"; then exit 1; fi
    grep -qxF 'incompatible Foundation XML parser' "$BUILD_DIR/cross-error.log"
    run_packed "cross-$v$w" "$BUILD_DIR/cross-$v$w.bin" 'darwinrun xml check\n'
    sed -n '/^space> darwinrun xml check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
      'space> darwinrun xml check' 'darwin: incompatible Foundation XML parser' 'space> halt')
  done
  echo 'PASS: packer and loader refuse both Foundation/XML cross-pairs before entry'
fi

zclient="$SPACE_DIR/fixtures/darwin-zlib/checksums.macho"
run_linked missing-zlib "$zclient" 'darwinrun checksums\n' "$libsystem"
grep -qxF 'darwin: missing or invalid provider: /usr/lib/libz.1.dylib' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
if [[ -n ${ZLIB_DIR:-} ]]; then
  run_linked zlib "$zclient" 'darwinrun checksums\ndarwinrun checksums\n' "$libsystem" "38:$BUILD_DIR/zlib.bin"
  grep -E '^zlib |^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'zlib checksums ok' 'darwin: process exit 0' 'zlib checksums ok' 'darwin: process exit 0')
  echo 'PASS: SDK client calls libz version and incremental CRC-32 and Adler-32 checksums'
else
  echo 'SKIP: zlib execution (set ZLIB_DIR); missing-provider refusal tested'
fi

appkit_providers=("$libsystem" "24:$BUILD_DIR/libobjc.bin" "27:$BUILD_DIR/appkit.bin")
run_linked appkit "$SPACE_DIR/fixtures/darwin-appkit/appkit.macho" 'darwinrun appkit\ndarwinrun again\n' \
  "${appkit_providers[@]}"
[ "$(grep -cxF 'AppKit delegate: PASS' "$SERIAL_LOG")" = 2 ]
[ "$(grep -cxF 'darwin: process exit 0' "$SERIAL_LOG")" = 2 ]
echo 'PASS: writable NSApp tracks the shared application; NSApp and delegate reset on relaunch'

run_linked bezier "$SPACE_DIR/fixtures/darwin-bezier/client.macho" \
  'darwinrun bezier\ndarwinrun bezier empty-bounds\ndarwinrun bezier stroke\ndarwinrun bezier bad-index\ndarwinrun bezier\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
grep -E '^NSBezierPath:|^empty-bounds$|^stroke$|^bad-index$|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'NSBezierPath: subpaths, cubic extrema, rounded corners, oval and ownership PASS' 'darwin: process exit 0' \
  empty-bounds 'darwin: process exit 127' stroke 'darwin: process exit 127' bad-index 'darwin: process exit 127' \
  'NSBezierPath: subpaths, cubic extrema, rounded corners, oval and ownership PASS' 'darwin: process exit 0')
echo 'PASS: Bezier geometry matches the SDK client; invalid reads and contextless stroke refuse'

run_linked color "$SPACE_DIR/fixtures/darwin-color/client.macho" \
  'darwinrun color\ndarwinrun color set\ndarwinrun color setFill\ndarwinrun color setStroke\ndarwinrun color wrong-model\ndarwinrun color\n' \
  "${appkit_providers[@]}"
grep -E '^NSColor:|^set(Fill|Stroke)?$|^wrong-model$|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'NSColor: recorder values, blends, alpha and ownership PASS' 'darwin: process exit 0' \
  set 'darwin: process exit 127' setFill 'darwin: process exit 127' setStroke 'darwin: process exit 127' \
  wrong-model 'darwin: process exit 127' 'NSColor: recorder values, blends, alpha and ownership PASS' 'darwin: process exit 0')
echo 'PASS: immutable recorder colors survive pool drains; applying color without a context refuses'

run_linked event "$SPACE_DIR/fixtures/darwin-event/client.macho" \
  'darwinrun event\ndarwinrun event live-flags\ndarwinrun event mouse-key\ndarwinrun event key-clicks\ndarwinrun event wrong-factory\ndarwinrun event monitor\ndarwinrun event\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
grep -E '^NSEvent:|^(live-flags|mouse-key|key-clicks|wrong-factory|monitor)$|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'NSEvent: independent key, mouse and tracking values PASS' 'darwin: process exit 0' \
  live-flags 'darwin: process exit 127' mouse-key 'darwin: process exit 127' key-clicks 'darwin: process exit 127' \
  wrong-factory 'darwin: process exit 127' monitor 'darwin: process exit 0' \
  'NSEvent: independent key, mouse and tracking values PASS' 'darwin: process exit 0')
echo 'PASS: caller-created event data survives caller release; no global input snapshot or monitor'

run_linked gradient "$SPACE_DIR/fixtures/darwin-gradient/client.macho" \
  'darwinrun gradient\ndarwinrun gradient draw\ndarwinrun gradient bad-index\ndarwinrun gradient\n' \
  "${appkit_providers[@]}"
grep -E '^NSGradient:|^(draw|bad-index)$|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'NSGradient: stop ownership and premultiplied samples PASS' 'darwin: process exit 0' \
  draw 'darwin: process exit 127' bad-index 'darwin: process exit 127' \
  'NSGradient: stop ownership and premultiplied samples PASS' 'darwin: process exit 0')
echo 'PASS: gradient stops survive a pool drain; drawing without a context refuses'

run_linked host "$SPACE_DIR/fixtures/darwin-host/host.macho" 'darwinrun host\ndarwinrun host\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
grep -E '^(NSHost:|NSHost numeric addresses:|darwin: process exit)' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'NSHost numeric addresses: PASS' 'darwin: process exit 0' \
  'NSHost numeric addresses: PASS' 'darwin: process exit 0')
echo 'PASS: Foundation NSHost preserves numeric addresses without reverse lookup'

"${HOST_CC:-${CLANG:-clang}}" -std=c11 -Wall -Wextra -Werror "$SPACE_DIR/fixtures/darwin-regex/check-engine.c" -o "$BUILD_DIR/check-regex"
"$BUILD_DIR/check-regex"
run_linked regex "$SPACE_DIR/fixtures/darwin-regex/regex.macho" 'darwinrun regex\ndarwinrun regex\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
grep -E '^(NSRegularExpression|darwin: process exit)' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'NSRegularExpression ranges, ownership and errors: PASS' 'darwin: process exit 0' \
  'NSRegularExpression ranges, ownership and errors: PASS' 'darwin: process exit 0')
echo 'PASS: Foundation regex results retain their patterns and return bounded ranges'

run_linked scanner "$SPACE_DIR/fixtures/darwin-scanner/scanner.macho" 'darwinrun scanner\ndarwinrun scanner\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
grep -E '^(NSScanner|darwin: process exit)' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'NSScanner integers and ownership: PASS' 'darwin: process exit 0' \
  'NSScanner integers and ownership: PASS' 'darwin: process exit 0')
echo 'PASS: Foundation integer scans clamp overflow and preserve the cursor on failure'

run_linked sort-descriptor "$SPACE_DIR/fixtures/darwin-sort-descriptor/sort-descriptor.macho" \
  'darwinrun sort-descriptor\ndarwinrun sort-descriptor tree\ndarwinrun sort-descriptor tree invalid\ndarwinrun sort-descriptor tree\ndarwinrun sort-descriptor\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
grep -E '^(NSSortDescriptor|NSTreeController|darwin: process exit)' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'NSSortDescriptor keys, selectors and comparators: PASS' 'darwin: process exit 0' \
  'NSTreeController: sorted levels, original models and detached leaf: PASS' 'darwin: process exit 0' \
  'NSTreeController: invalid children' 'darwin: process exit 127' \
  'NSTreeController: sorted levels, original models and detached leaf: PASS' 'darwin: process exit 0' \
  'NSSortDescriptor keys, selectors and comparators: PASS' 'darwin: process exit 0')
echo 'PASS: Foundation sort descriptors preserve captured comparators and dispatch selectors'

run_linked open-panel "$SPACE_DIR/fixtures/darwin-open-panel/open-panel.macho" \
  'darwinrun open-panel\ndarwinrun open-panel modal\ndarwinrun open-panel\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin" "31:$BUILD_DIR/coreservices.bin"
grep -E '^(NSOpenPanel|darwin: process exit)' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'NSOpenPanel configuration and ownership: PASS' 'darwin: process exit 0' \
  'NSOpenPanel: trying runModal without a loan' 'darwin: process exit 127' \
  'NSOpenPanel configuration and ownership: PASS' 'darwin: process exit 0')
echo 'PASS: NSOpenPanel owns its configuration and refuses unconfigured selection'

panel_bundle="$BUILD_DIR/Panel.app"
mkdir -p "$panel_bundle/Contents/"{MacOS,Resources}
cp "$SPACE_DIR/fixtures/darwin-open-panel/open-panel.macho" "$panel_bundle/Contents/MacOS/Probe"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Probe</string>
  <key>NSMainNibFile</key><string>Startup</string>
  <key>CFBundleIconFile</key><string>First.icns</string></dict></plist>' > "$panel_bundle/Contents/Info.plist"
python3 "$SPACE_DIR/fixtures/darwin-application-main/make-nib.py" > "$panel_bundle/Contents/Resources/Startup.nib"
printf S > "$panel_bundle/Contents/Resources/Marker"
python3 "$image_fixture/resources.py" "$panel_bundle/Contents/Resources"
run_linked panel-noicon "$panel_bundle" 'darwinrun panel noicon\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin" "31:$BUILD_DIR/coreservices.bin" \
  --bundle-resource Second.icns
grep -qx 'darwin: process exit 0' "$SERIAL_LOG"
run_linked panel-applications "$panel_bundle" 'darwinrun panel applications\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin" "31:$BUILD_DIR/coreservices.bin" \
  --bundle-resource Marker --bundle-resource First.icns
grep -E '^(NSOpenPanel|darwin: process exit)' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'NSOpenPanel: local Applications URL and bundle filter' \
  'NSOpenPanel configuration and ownership: PASS' 'darwin: process exit 0')
python3 "$SPACE_DIR/fixtures/darwin-dialog/check-modal.py" "$BUILD_DIR/linked.bin" "$BUILD_DIR/panel-live" panel

run_linked pasteboard "$SPACE_DIR/fixtures/darwin-pasteboard/pasteboard.macho" \
  'darwinrun pasteboard\ndarwinrun pasteboard\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
grep -E '^(NSPasteboard|darwin: process exit)' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'NSPasteboard activation-local snapshots: PASS' 'darwin: process exit 0' \
  'NSPasteboard activation-local snapshots: PASS' 'darwin: process exit 0')
echo 'PASS: NSPasteboard snapshots strings and filename lists without crossing launches'

run_linked popup "$SPACE_DIR/fixtures/darwin-popup/popup.macho" \
  'darwinrun popup\ndarwinrun popup\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
grep -E '^(NSPopUpButton|darwin: process exit)' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'NSPopUpButton subclass, selection and menu ownership: PASS' 'darwin: process exit 0' \
  'NSPopUpButton subclass, selection and menu ownership: PASS' 'darwin: process exit 0')
echo 'PASS: NSPopUpButton subclass selects and detaches real menu items'

run_linked styles "$SPACE_DIR/fixtures/darwin-text-style/client.macho" \
  'darwinrun styles paragraph\ndarwinrun styles shadow\ndarwinrun styles ownership\ndarwinrun styles recorder\ndarwinrun styles set\ndarwinrun styles recorder\ndarwinrun styles attributed\ndarwinrun styles bad-index\ndarwinrun styles attributed\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
grep -E '^(paragraph:|shadow:|ownership:|recorder:|attributed:|invalid attribute index$|set shadow$|darwin: process exit)' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'paragraph: independent mutable copies and immutable snapshot PASS' 'darwin: process exit 0' \
  'shadow: offset, blur and color survive source release and pool drain PASS' 'darwin: process exit 0' \
  'ownership: setter copies; replacement and deallocation release PASS' 'darwin: process exit 0' \
  'recorder: attributes own centered tail truncation and white offset shadow PASS' 'darwin: process exit 0' \
  'set shadow' 'darwin: process exit 127' \
  'recorder: attributes own centered tail truncation and white offset shadow PASS' 'darwin: process exit 0' \
  'attributed: copied color and effective range PASS' 'darwin: process exit 0' \
  'invalid attribute index' 'darwin: process exit 127' \
  'attributed: copied color and effective range PASS' 'darwin: process exit 0')
echo 'PASS: recorder style and shadow values survive owner release; applying the shadow still refuses'

# An in-bounds metaclass is still not an instance-class export. Corrupt the
# already packed control as well so the kernel does not rely on host checks.
python3 - "$BUILD_DIR" <<'PY'
from pathlib import Path
import struct, sys
out = Path(sys.argv[1]); good = (out/'appkit.bin').read_bytes(); bad = bytearray(good)
assert good[4064:4068] == b'ACX1'
table, n = struct.unpack_from('<II', good, 4068)
rows = {good[4096+k:good.index(0,4096+k)]: (4100+table+8*i, target) for i,(k,target) in
        enumerate(struct.iter_unpack('<II', good[4096+table:4096+table+8*n]))}
struct.pack_into('<I', bad, rows[b'_OBJC_CLASS_$_NSShadow'][0], rows[b'_OBJC_METACLASS_$_NSShadow'][1])
(out/'wrong-style-class.bin').write_bytes(bad)
image = (out/'linked.bin').read_bytes(); assert image.count(good) == 1
(out/'wrong-style-image.bin').write_bytes(image.replace(good,bad))
PY
if python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/rejected.bin" \
  "27:$BUILD_DIR/wrong-style-class.bin" 2>"$BUILD_DIR/style-error.log"; then exit 1; fi
grep -qxF 'invalid AppKit class metadata' "$BUILD_DIR/style-error.log"
run_packed wrong-style-image "$BUILD_DIR/wrong-style-image.bin" 'darwinrun styles recorder\n'
grep -qxF 'darwin: missing or invalid provider: /System/Library/Frameworks/AppKit.framework/Versions/C/AppKit' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi

screen="$SPACE_DIR/fixtures/darwin-screen"
python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/screen.bin" \
  "20:$screen/screen.macho" "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
python3 "$screen/check.py" "$BUILD_DIR/screen.bin" "$BUILD_DIR/screen.log"

run_linked tracking-area "$SPACE_DIR/fixtures/darwin-tracking-area/client.macho" \
  'darwinrun track values\ndarwinrun track registration\ndarwinrun track teardown\ndarwinrun track legacy\ndarwinrun track denied\ndarwinrun track wrong-view\ndarwinrun track duplicate\ndarwinrun track active-always\ndarwinrun track registration\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
grep -E '^tracking |^(wrong-view|duplicate|active-always)$|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'tracking values: SDK rect, recorder flags, assigned owner, copied userInfo PASS' 'darwin: process exit 0' \
  'tracking registration: separate views, immutable snapshots, removal and reinstallation PASS' 'darwin: process exit 0' \
  'tracking teardown: view releases installed area and its payload without owner cycle PASS' 'darwin: process exit 0' \
  'tracking event: caller-created enter has no delivering area or callback PASS' 'darwin: process exit 0' \
  'tracking denied: registration grants no screen, surface, seat or event PASS' 'darwin: process exit 0' \
  wrong-view 'darwin: process exit 127' duplicate 'darwin: process exit 127' active-always 'darwin: process exit 127' \
  'tracking registration: separate views, immutable snapshots, removal and reinstallation PASS' 'darwin: process exit 0')

context="$SPACE_DIR/fixtures/darwin-graphics-context"
python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/graphics-context.bin" \
  "20:$context/client.macho" "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
python3 "$context/check-qemu.py" "$BUILD_DIR/graphics-context.bin" "$BUILD_DIR/graphics-context"
echo 'PASS: modal context selection, clipped fill, state restore and close'

run_linked font-weight "$SPACE_DIR/fixtures/darwin-font-weight/font-weight.macho" 'darwinrun weight\n' \
  "${appkit_providers[@]}"
grep -A1 -xF 'AppKit regular weight: PASS' "$SERIAL_LOG" | cmp - <(printf 'AppKit regular weight: PASS\ndarwin: process exit 0\n')
echo 'PASS: a present AppKit weak import binds the address of a positive-zero CGFloat'

python3 - "$BUILD_DIR/appkit.bin" "$BUILD_DIR/appkit-without-weight.bin" <<'PY'
from pathlib import Path
import sys
data = Path(sys.argv[1]).read_bytes()
name = b'_NSFontWeightRegular\0'
assert data.count(name) == 1
Path(sys.argv[2]).write_bytes(data.replace(name, b'_NoFontWeightRegular\0'))
PY
# The same SDK binary returns 1 only when its weak pointer is null; it also
# reads the strong NSApp import from this still-required AppKit provider.
run_linked font-weight-absent "$SPACE_DIR/fixtures/darwin-font-weight/font-weight.macho" 'darwinrun weight\n' \
  "$libsystem" "24:$BUILD_DIR/libobjc.bin" "27:$BUILD_DIR/appkit-without-weight.bin"
sed -n '/^space> darwinrun weight$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun weight' 'darwin: process exit 1' 'space> halt')

run_linked font "$SPACE_DIR/fixtures/darwin-font/font.macho" 'darwinrun font\ndarwinrun font metrics\ndarwinrun font\n' \
  "${appkit_providers[@]}"
sed -n '/^space> darwinrun font$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun font' 'NSFont: PASS' 'darwin: process exit 0' \
  'space> darwinrun font metrics' 'SpaceSans metrics: PASS' 'darwin: process exit 0' \
  'space> darwinrun font' 'NSFont: PASS' 'darwin: process exit 0' 'space> halt')
echo 'PASS: retained NSFonts keep their point sizes; SpaceSans scales tabular digits and proportional letters'

notifications="$SPACE_DIR/fixtures/darwin-app-notifications/app-notifications.macho"
run_linked app-notifications "$notifications" 'darwinrun names\ndarwinrun names\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin"
grep -E '^AppKit notification names:|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'AppKit notification names: PASS' 'darwin: process exit 0' 'AppKit notification names: PASS' 'darwin: process exit 0')
run_linked app-notifications-no-foundation "$notifications" 'darwinrun names\n' "${appkit_providers[@]}"
sed -n '/^space> darwinrun names$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun names' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
echo 'PASS: AppKit notification names and recycle operation match their NSString values; missing Foundation denies binding'

keys="$SPACE_DIR/fixtures/darwin-text-keys/text-keys.macho"
run_linked text-keys "$keys" 'darwinrun keys\ndarwinrun keys\n' "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin"
sed -n '/^space> darwinrun keys$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  for _ in 1 2; do printf '%s\n' 'space> darwinrun keys' NSFont NSColor NSParagraphStyle NSShadow 'AppKit text keys: PASS' 'darwin: process exit 0'; done
  echo 'space> halt')
run_linked text-keys-no-foundation "$keys" 'darwinrun keys\n' "${appkit_providers[@]}"
sed -n '/^space> darwinrun keys$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun keys' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')

run_linked alert "$SPACE_DIR/fixtures/darwin-alert/alert.macho" 'darwinrun alert\ndarwinrun alert\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin"
grep -E '^AppKit alert text:|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'AppKit alert text: PASS' 'darwin: process exit 0' 'AppKit alert text: PASS' 'darwin: process exit 0')
echo 'PASS: NSAlert copies per-instance message and informative text through guest NSCopying'

python3 - "$BUILD_DIR" <<'PY'
from pathlib import Path
import struct, sys
out = Path(sys.argv[1])
original = (out / 'appkit.bin').read_bytes()
count, = struct.unpack_from('<I', original, 12)
targets = {original[name:original.index(0, name)]: 20 + 8*i for i, (name, _) in
           enumerate(struct.iter_unpack('<II', original[16:16 + 8*count]))}
slot, = struct.unpack_from('<I', original, targets[b'_NSApp'])
for case, symbol, offset in (('neighbor', b'_NSApp', slot + 8),
                             ('wrong-name', b'_OBJC_CLASS_$_NSApplication', slot)):
    page = bytearray(original)
    struct.pack_into('<I', page, targets[symbol], offset)
    (out / f'appkit-{case}.bin').write_bytes(page)
PY
for case in neighbor wrong-name; do
  run_linked "appkit-$case" "$SPACE_DIR/fixtures/darwin-appkit/appkit.macho" 'darwinrun appkit\n' \
    "$libsystem" "24:$BUILD_DIR/libobjc.bin" "27:$BUILD_DIR/appkit-$case.bin"
  sed -n '/^space> darwinrun appkit$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun appkit' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
done
echo 'PASS: binder refuses an adjacent NSApp slot and another export claiming its address before entry'

run_linked view "$SPACE_DIR/fixtures/darwin-view/view.macho" 'darwinrun view\ndarwinrun view\n' \
  "$libsystem" "24:$BUILD_DIR/libobjc.bin" "27:$BUILD_DIR/appkit.bin"
grep -E '^AppKit NSView frame:|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'AppKit NSView frame: PASS' 'darwin: process exit 0' 'AppKit NSView frame: PASS' 'darwin: process exit 0')
echo 'PASS: SDK NSView subclass initializes via super and retains its own frame across geometry changes'

run_linked window-controller "$SPACE_DIR/fixtures/darwin-window-controller/window-controller.macho" \
  'darwinrun window check\ndarwinrun window force\ndarwinrun window check\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
window_ok=('space> darwinrun window check' 'NSWindowController: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun window check$/,$p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${window_ok[@]}" 'space> darwinrun window force' 'NSWindowController: sending window for SpaceMissingFirst' \
  'darwin: process exit 127' "${window_ok[@]}" 'space> halt' '  halting on request')
echo 'PASS: nil-window and lazy nib controllers preserve independent state; forcing the missing nib stops only that launch'

run_linked view-controller "$SPACE_DIR/fixtures/darwin-window-controller/view-controller.macho" \
  'darwinrun vc check\ndarwinrun vc nib\ndarwinrun vc check\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
vc_ok=('space> darwinrun vc check' 'NSViewController: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun vc check$/,$p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${vc_ok[@]}" 'space> darwinrun vc nib' 'requesting default nib' \
  'darwin: process exit 127' "${vc_ok[@]}" 'space> halt' '  halting on request')
echo 'PASS: lazy view callbacks, shared view ownership and clean relaunch after unavailable nib'

run_linked workspace "$SPACE_DIR/fixtures/darwin-workspace/workspace.macho" \
  'darwinrun workspace check\ndarwinrun workspace open\ndarwinrun workspace reenter\ndarwinrun workspace check\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin" "29:$BUILD_DIR/corefoundation.bin"
workspace_ok=('space> darwinrun workspace check' 'NSWorkspace: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun workspace check$/,$p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${workspace_ok[@]}" 'space> darwinrun workspace open' 'NSWorkspace: sending openURL:' \
  'darwin: process exit 127' 'space> darwinrun workspace reenter' 'NSWorkspace: PASS' 'darwin: process exit 0' \
  "${workspace_ok[@]}" 'space> halt' '  halting on request')
echo 'PASS: only the workspace center delivers to its registered observer; openURL: refused, then check succeeds again'

python3 "$SPACE_DIR/fixtures/darwin-workspace/check-frontmost.py" "$KERNEL_BIN" "$BUILD_DIR" "$BUILD_DIR/appkit.bin" "$BUILD_DIR/workspace-frontmost"

run_linked workspace-no-slots "$SPACE_DIR/fixtures/darwin-workspace/workspace.macho" 'darwinrun workspace check\n' \
  "$libsystem" "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/objc-no-name-slots.bin" \
  "27:$BUILD_DIR/appkit.bin" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun workspace check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun workspace check' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
echo 'PASS: NSWorkspace refuses a runtime without shared object-page slot support before entry'

# This client imports NSWorkspace without NSRunningApplication. PID1 lacks the workspace entry point.
cp "$BUILD_DIR/foundation.bin" "$BUILD_DIR/foundation-pid1.bin"
printf 'PID1' | dd of="$BUILD_DIR/foundation-pid1.bin" bs=1 seek=$((0x1620)) conv=notrunc status=none
run_linked workspace-pid1 "$SPACE_DIR/fixtures/darwin-workspace/workspace.macho" 'darwinrun workspace check\n' \
  "${appkit_providers[@]}" "23:$BUILD_DIR/foundation-pid1.bin" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun workspace check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun workspace check' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
echo 'PASS: NSWorkspace refuses PID1 Foundation before entry'

run_linked progress-indicator "$SPACE_DIR/fixtures/darwin-progress-indicator/progress-indicator.macho" \
  'darwinrun progress check\ndarwinrun progress animate\ndarwinrun progress invalid-box\ndarwinrun progress check\n' "${appkit_providers[@]}"
progress_ok=('space> darwinrun progress check' 'NSProgressIndicator: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun progress check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${progress_ok[@]}" 'space> darwinrun progress animate' 'NSProgressIndicator: testing startAnimation:' \
  'darwin: process exit 127' 'space> darwinrun progress invalid-box' 'NSBox: testing invalid type' \
  'darwin: process exit 127' "${progress_ok[@]}" 'space> halt')
echo 'PASS: progress indicators retain independent frames and styles; animation refused, then check succeeds again'

run_linked layout-constraint "$SPACE_DIR/fixtures/darwin-layout-constraint/layout-constraint.macho" \
  'darwinrun layout check\ndarwinrun layout install\ndarwinrun layout check\n' "${appkit_providers[@]}" "23:$BUILD_DIR/foundation.bin"
layout_ok=('space> darwinrun layout check' 'NSLayoutConstraint: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun layout check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${layout_ok[@]}" 'space> darwinrun layout install' 'NSLayoutConstraint: testing addConstraint:' \
  'darwin: process exit 127' "${layout_ok[@]}" 'space> halt')
echo 'PASS: detached constraints preserve endpoints, constants and priorities; installation refused'

webview="$SPACE_DIR/fixtures/darwin-webview/webview.macho"
run_linked webview-no-appkit "$webview" 'darwinrun web\n' \
  "$libsystem" "24:$BUILD_DIR/libobjc.bin" "41:$BUILD_DIR/webkit.bin"
grep -qxF 'darwin: missing runtime dependency: /System/Library/Frameworks/AppKit.framework/Versions/C/AppKit' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
run_linked webview "$webview" 'darwinrun web\ndarwinrun web mainFrame\ndarwinrun web\n' \
  "$libsystem" "24:$BUILD_DIR/libobjc.bin" "27:$BUILD_DIR/appkit.bin" "41:$BUILD_DIR/webkit.bin"
grep -E '^WebKit WebView:|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'WebKit WebView: PASS' 'darwin: process exit 0' 'darwin: process exit 127' 'WebKit WebView: PASS' 'darwin: process exit 0')
echo 'PASS: WebView frame and delegate slots, missing AppKit and unsupported mainFrame, clean relaunch'

run_linked objc-root "$SPACE_DIR/fixtures/darwin-objc-root/root.macho" \
  'darwinrun root\ndarwinrun root arena\ndarwinrun root arena\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
grep -qxF 'NSObject alloc/init: PASS' "$SERIAL_LOG"
grep -qxF 'NSObject construction and identity: PASS' "$SERIAL_LOG"
[ "$(grep -cxF 'NSObject arena: PASS' "$SERIAL_LOG")" = 2 ]
[ "$(grep -cxF 'darwin: process exit 0' "$SERIAL_LOG")" = 3 ]
echo 'PASS: NSObject construction, class identity, separate ivars, allocation exhaustion and relaunch'

run_linked add-method "$SPACE_DIR/fixtures/darwin-add-method/add-method.macho" \
  'darwinrun add\ndarwinrun add bounded\ndarwinrun add noncode\ndarwinrun add replace\ndarwinrun add replace-noncode\ndarwinrun add set-noncode\ndarwinrun add strong\ndarwinrun add\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
added=('space> darwinrun add' 'class_addMethod dispatch: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun add$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${added[@]}" 'space> darwinrun add bounded' 'class_addMethod capacity: PASS' 'darwin: process exit 0' \
  'space> darwinrun add noncode' 'darwin: process exit 127' \
  'space> darwinrun add replace' 'method replacement: PASS' 'darwin: process exit 0' \
  'space> darwinrun add replace-noncode' 'darwin: process exit 127' \
  'space> darwinrun add set-noncode' 'darwin: process exit 127' \
  'space> darwinrun add strong' 'objc_storeStrong ordering: PASS' 'darwin: process exit 0' "${added[@]}" 'space> halt')
echo 'PASS: added and replaced methods dispatch, data IMPs are refused, and strong stores retain before replacing'

run_linked class-reflection "$SPACE_DIR/fixtures/darwin-class-reflection/class-reflection.macho" \
  'darwinrun reflect\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
sed -n '/^space> darwinrun reflect$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun reflect' 'class reflection: PASS' 'darwin: process exit 0' 'space> halt')

linked_cpu=Nehalem,+rdrand run_linked class-pair "$SPACE_DIR/fixtures/darwin-class-pair/class-pair.macho" \
  'darwinrun pair\ndarwinrun pair early\ndarwinrun pair early-meta\ndarwinrun pair bad-register\ndarwinrun pair twice\ndarwinrun pair\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
pair_ok=('space> darwinrun pair' 'class pair: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun pair$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${pair_ok[@]}" \
  'space> darwinrun pair early' 'darwin: process exit 127' 'space> darwinrun pair early-meta' 'darwin: process exit 127' \
  'space> darwinrun pair bad-register' 'darwin: process exit 127' 'space> darwinrun pair twice' 'darwin: process exit 127' \
  "${pair_ok[@]}" 'space> halt')

inplace_ok=('space> darwinrun pair' 'in-place class pair: PASS' 'darwin: process exit 0')
inplace_cmd='darwinrun pair\n'
inplace_expected=("${inplace_ok[@]}")
for mode in pending pending-meta tag fake fake-meta parent unregistered; do
    inplace_cmd+="darwinrun pair $mode\\n"
    inplace_expected+=("space> darwinrun pair $mode" 'darwin: process exit 127')
done
linked_cpu=Nehalem,+rdrand run_linked inplace-class-pair "$SPACE_DIR/fixtures/darwin-inplace-class-pair/inplace.macho" \
  "${inplace_cmd}darwinrun pair\n" "$libsystem" "24:$BUILD_DIR/libobjc.bin"
sed -n '/^space> darwinrun pair$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${inplace_expected[@]}" "${inplace_ok[@]}" 'space> halt')

run_linked construct-instance "$SPACE_DIR/fixtures/darwin-construct-instance/construct-instance.macho" \
  'darwinrun construct\ndarwinrun construct misaligned\ndarwinrun construct\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
constructed=('space> darwinrun construct' 'objc_constructInstance: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun construct$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${constructed[@]}" 'space> darwinrun construct misaligned' 'darwin: process exit 127' "${constructed[@]}" 'space> halt')

run_linked object-ivar "$SPACE_DIR/fixtures/darwin-object-ivar/object-ivar.macho" \
  'darwinrun probe\ndarwinrun probe getwrong\ndarwinrun probe setwrong\ndarwinrun probe primitive\ndarwinrun probe disposed\ndarwinrun probe\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
ivar_ok=('space> darwinrun probe' 'object ivars: inherited strong replacement, pooled weak reads and zeroing, unretained ARC and MRC, nil' 'darwin: process exit 0')
sed -n '/^space> darwinrun probe$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${ivar_ok[@]}" \
  'space> darwinrun probe getwrong' 'darwin: process exit 127' 'space> darwinrun probe setwrong' 'darwin: process exit 127' \
  'space> darwinrun probe primitive' 'darwin: process exit 127' 'space> darwinrun probe disposed' 'darwin: process exit 127' "${ivar_ok[@]}" 'space> halt')

image_cmd='darwinrun classes /Applications/ImageClasses.app/Contents/Frameworks/Markers.framework/Versions/A/Markers'
run_linked image-classes "$SPACE_DIR/fixtures/darwin-image-classes/ImageClasses.app" \
  "$image_cmd\ndarwinrun classes protocols\ndarwinrun classes space-unlisted\ndarwinrun classes protocols\n" "$libsystem" "24:$BUILD_DIR/libobjc.bin"
protocol_ok=('space> darwinrun classes protocols' 'duplicate protocols: distinct references'
  'duplicate protocols: names, descriptions, conformance and direct lists PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun classes /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "space> $image_cmd" 'image classes: PASS' 'darwin: process exit 0' "${protocol_ok[@]}" \
  'space> darwinrun classes space-unlisted' 'unlisted: calling protocol_getName on record copy' 'darwin: process exit 127' \
  "${protocol_ok[@]}" 'space> halt')

for name in ClassProbe RenamedClassProbe; do
  app="$BUILD_DIR/$name.app"
  mkdir -p "$app"
  cp -R "$SPACE_DIR/fixtures/darwin-image-classes/ImageClasses.app/." "$app/"
  cp "$SPACE_DIR/fixtures/darwin-class-bundle/client.macho" "$app/Contents/MacOS/ImageClasses"
  mkdir -p "$app/Contents/Resources"
  echo 'main only' > "$app/Contents/Resources/OnlyMain.txt"
  cmd="darwinrun alias /Applications/$name.app/Contents/Frameworks/Markers.framework/Versions/A/Markers"
  run_linked "class-bundle-$name" "$app" "$cmd\n${cmd}X\n$cmd\n" \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" --bundle-resource OnlyMain.txt
  ready='class bundle: both images and main resource present'
  ok=("space> $cmd" "$ready" 'class bundle: PASS' 'darwin: process exit 0')
  sed -n '/^space> darwinrun alias /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "${ok[@]}" "space> ${cmd}X" "$ready" 'darwin: process exit 7' "${ok[@]}" 'space> halt')
done

for mode in selected omitted not-selected missing-key wrong-type truncated; do
  id_app="$BUILD_DIR/Metadata-$mode.app"
  python3 "$SPACE_DIR/fixtures/darwin-class-bundle/stage-identifiers.py" "$id_app" "$mode"
  main_id=org.example.host; framework_id=net.other.plugin; selection=(--framework-info)
  case $mode in
    omitted) framework_id=nil; selection=();;
    not-selected) main_id=nil;;
    missing-key|wrong-type) main_id=nil; framework_id=nil;;
    truncated) framework_id=nil;;
  esac
  cmd="darwinrun renamed ids $main_id $framework_id"
  info="darwinrun renamed info $mode"
  run_linked "bundle-identifier-$mode" "$id_app" "$cmd\n$info\n$cmd\n$info\n" \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" ${selection[@]+"${selection[@]}"}
  ok=("space> $cmd" 'scoped bundle identifiers: PASS' 'darwin: process exit 0'
      "space> $info" 'scoped typed Info.plist values: PASS' 'darwin: process exit 0')
  sed -n '/^space> darwinrun renamed /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${ok[@]}" "${ok[@]}" 'space> halt')
  if [[ $mode != missing-key ]]; then
    root="/Applications/Metadata-$mode.app"
    directory="darwinrun renamed directory $root/Contents/Frameworks/Markers.framework/Versions/A $framework_id"
    host="darwinrun renamed directory $root nil"
    if [[ $mode == selected ]]; then host="darwinrun renamed directory $root org.example.host"; fi
    run_linked "bundle-directory-$mode" "$id_app" "$directory\n$host\n$directory\n" \
      "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" ${selection[@]+"${selection[@]}"}
    sed -n '/^space> darwinrun renamed /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
      "space> $directory" 'darwin: process exit 0' "space> $host" 'darwin: process exit 0' \
      "space> $directory" 'darwin: process exit 0' 'space> halt')
  fi
  if [[ $mode == selected ]]; then
    copy='darwinrun renamed copy'
    run_linked bundle-identifier-copy "$id_app" "$copy good\n$copy unrelated\n$copy good\n" \
      "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" --framework-info
    ok=("space> $copy good" 'bundle metadata copy, replacement and pool lifetime: PASS' 'darwin: process exit 0')
    sed -n '/^space> darwinrun renamed /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
      "${ok[@]}" "space> $copy unrelated" 'darwin: process exit 127' "${ok[@]}" 'space> halt')
  fi
done

run_linked weak-storage "$SPACE_DIR/fixtures/darwin-weak-storage/weak-storage.macho" \
  'darwinrun weak good\ndarwinrun weak worker\ndarwinrun weak custom\ndarwinrun weak edit\ndarwinrun weak readonly\ndarwinrun weak good\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
weak_ok=('space> darwinrun weak good' 'ARC weak stack, global and ivar cells zero before dealloc; destroyed cells unregistered' 'darwin: process exit 0')
sed -n '/^space> darwinrun weak good$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${weak_ok[@]}" 'space> darwinrun weak worker' 'worker upgraded main stack weak cell; final release cleared it' 'darwin: process exit 0' \
  'space> darwinrun weak custom' 'darwin: process exit 127' 'space> darwinrun weak edit' 'darwin: process exit 127' \
  'space> darwinrun weak readonly' 'darwin: process exit 127' "${weak_ok[@]}" 'space> halt')

accessors="$SPACE_DIR/fixtures/darwin-property-accessors"
property_commands=$(sed -n 's/^space> \(darwinrun prop .*\)$/\1/p' "$accessors/expected.txt")
run_linked property-accessors "$accessors/accessors.macho" "$property_commands\n" "$libsystem" "24:$BUILD_DIR/libobjc.bin"
sed -n '/^space> darwinrun prop /,/^space> halt$/p' "$SERIAL_LOG" | cmp - "$accessors/expected.txt"

run_linked add-property "$SPACE_DIR/fixtures/darwin-add-property/add-property.macho" \
  'darwinrun add-property\ndarwinrun add-property bounded\ndarwinrun add-property\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
registered=('space> darwinrun add-property' 'class_addProperty registration: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun add-property$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${registered[@]}" 'space> darwinrun add-property bounded' 'class_addProperty capacity: PASS' 'darwin: process exit 0' \
  "${registered[@]}" 'space> halt')
echo 'PASS: property metadata survives caller edits, respects inheritance and capacity, and resets on relaunch'

run_linked property-attributes "$SPACE_DIR/fixtures/darwin-property-attributes/attributes.macho" \
  'darwinrun attrs\ndarwinrun attrs\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
attributes=('space> darwinrun attrs' 'property attributes: SDK metadata round-trip, quoted names and flags, independent freeable lists' 'darwin: process exit 0')
sed -n '/^space> darwinrun attrs$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${attributes[@]}" "${attributes[@]}" 'space> halt')

run_linked add-protocol "$SPACE_DIR/fixtures/darwin-add-protocol/add-protocol.macho" \
  'darwinrun add-protocol\ndarwinrun add-protocol\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
adopted=('space> darwinrun add-protocol' 'class_addProtocol registration: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun add-protocol$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${adopted[@]}" "${adopted[@]}" 'space> halt')
echo 'PASS: protocol conformance follows adopted protocols while list copies contain direct adoptions only'

run_linked protocol-description "$SPACE_DIR/fixtures/darwin-protocol-description/description.macho" \
  'darwinrun proto\ndarwinrun proto unregistered\ndarwinrun proto\n' "$libsystem" "24:$BUILD_DIR/libobjc.bin"
description=('space> darwinrun proto' 'protocol descriptions: four lists, direct and depth-first inherited types, null misses' 'darwin: process exit 0')
sed -n '/^space> darwinrun proto$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${description[@]}" 'space> darwinrun proto unregistered' 'darwin: process exit 127' "${description[@]}" 'space> halt')

cp "$SPACE_DIR/fixtures/darwin-nib-delegate/nib.macho" "$bundle/Contents/MacOS/Reader"
python3 "$SPACE_DIR/fixtures/darwin-nib-delegate/make-nib.py" > "$bundle/Contents/Resources/Base.lproj/Menu.nib"
run_linked nib-delegate "$bundle" "darwinrun nib $resource\n" \
  "$libsystem" "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/libobjc.bin" "27:$BUILD_DIR/appkit.bin"
grep -qxF 'OutletProbe' "$SERIAL_LOG"
grep -qxF 'Nib delegate: PASS' "$SERIAL_LOG"
grep -qxF 'Nib action: PASS' "$SERIAL_LOG"
grep -qxF 'darwin: process exit 0' "$SERIAL_LOG"
echo 'PASS: guest sends an archived action with the decoded sender and target'

launch_fixture="$SPACE_DIR/fixtures/darwin-application-main"
launch_app="$BUILD_DIR/LaunchProbe.app"
mkdir -p "$launch_app/Contents/"{MacOS,Resources/Base.lproj}
cp "$launch_fixture/application-main.macho" "$launch_app/Contents/MacOS/LaunchProbe"
cp "$launch_fixture/Info.plist" "$launch_app/Contents/Info.plist"
for variant in basic large renumbered other-object other-outlet cocoa cocoa-import; do
  args=(); [[ $variant == basic ]] || args+=("$variant")
  if [[ $variant == cocoa* ]]; then
    args=()
    # Keep the ordinal numbers. Foundation is unused here; AppKit owns live imports.
    python3 - "$launch_fixture/application-main.macho" "$launch_app/Contents/MacOS/LaunchProbe" "$variant" <<'PY'
from pathlib import Path
import struct, sys
src, dst, mode = sys.argv[1:]
image = bytearray(Path(src).read_bytes())
owner = b'Foundation' if mode == 'cocoa' else b'AppKit'
p = 32
for _ in range(struct.unpack_from('<I', image, 16)[0]):
    cmd, size = struct.unpack_from('<II', image, p)
    if cmd == 12 and image[p+24:p+size].rstrip(b'\0').endswith(b'/' + owner):
        struct.pack_into('<II', image, p+16, 23<<16, 1<<16)
        image[p+24:p+size] = b'/System/Library/Frameworks/Cocoa.framework/Versions/A/Cocoa'.ljust(size-24, b'\0')
        break
    p += size
else: raise AssertionError(owner)
Path(dst).write_bytes(image)
PY
  fi
  python3 "$launch_fixture/make-nib.py" ${args[@]+"${args[@]}"} > "$launch_app/Contents/Resources/Base.lproj/Startup.nib"
  run_linked "launch-$variant" "$launch_app" 'darwinrun launch\n' "$libsystem" \
    "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/libobjc.bin" "27:$BUILD_DIR/appkit.bin" "29:$BUILD_DIR/corefoundation.bin"
  case $variant in
    basic|large|renumbered|cocoa) expected=('launch: init' 'launch: awake' 'launch: will' 'launch: did' 'darwin: process exit 0');;
    cocoa-import) expected=('darwin: cannot bind library /System/Library/Frameworks/Cocoa.framework/Versions/A/Cocoa');;
    *) expected=('darwin: process exit 127');;
  esac
  sed -n '/^space> darwinrun launch$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun launch' "${expected[@]}" 'space> halt')
  if [[ $variant == basic ]]; then
    # Corrupt a string after packaging so guest validation is exercised independently.
    python3 - "$BUILD_DIR/linked.bin" <<'PY'
from pathlib import Path
import sys
image = Path(sys.argv[1])
data = image.read_bytes()
assert data.count('© 東京 🌐'.encode()) == 1
image.write_bytes(data.replace('© 東京 🌐'.encode(), '© 東京 '.encode() + b'\xf0\x80\x80\x80'))
PY
    run_packed launch-invalid-utf8 "$BUILD_DIR/linked.bin" 'darwinrun launch\n'
    sed -n '/^space> darwinrun launch$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
      'space> darwinrun launch' 'darwin: process exit 127' 'space> halt')
  fi
done
echo 'PASS: NSApplicationMain connects the delegate before launch and refuses unsupported live graphs before init'

axvalue="$SPACE_DIR/fixtures/darwin-axvalue/axvalue.macho"
run_linked axvalue-missing-coregraphics "$axvalue" 'darwinrun axvalue\n' "${axproviders[@]}"
sed -n '/^space> darwinrun axvalue$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun axvalue' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
cp "$BUILD_DIR/corefoundation.bin" "$BUILD_DIR/cf-without-ax-element.bin"
dd if=/dev/zero of="$BUILD_DIR/cf-without-ax-element.bin" bs=1 seek=4084 count=4 conv=notrunc status=none
run_linked axelement-old-cf "$axvalue" 'darwinrun axvalue\n' "$libsystem" "22:$BUILD_DIR/coregraphics.bin" \
  "28:$BUILD_DIR/applicationservices.bin" "29:$BUILD_DIR/cf-without-ax-element.bin"
sed -n '/^space> darwinrun axvalue$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun axvalue' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
run_linked axvalue "$axvalue" 'darwinrun axvalue\ndarwinrun axvalue untrusted\n' "${axproviders[@]}" "22:$BUILD_DIR/coregraphics.bin"
sed -n '/^space> darwinrun axvalue$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun axvalue' 'AXValue: PASS' 'darwin: process exit 0' \
  'space> darwinrun axvalue untrusted' 'AXValue: PASS' 'darwin: process exit 0' 'space> halt')
echo 'PASS: AX values and application references preserve identity and lifetime without accessibility authority'

run_linked ax-attributes "$SPACE_DIR/fixtures/darwin-ax-attributes/attributes.macho" \
  'darwinrun ax\ndarwinrun ax\n' "${foundation[@]}" "28:$BUILD_DIR/applicationservices.bin" "29:$BUILD_DIR/corefoundation.bin"
ax_ok=('space> darwinrun ax' 'AX attribute access denied: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun ax$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${ax_ok[@]}" "${ax_ok[@]}" 'space> halt')

axworker="${axvalue%/*}/worker.macho"
cp "$BUILD_DIR/applicationservices.bin" "$BUILD_DIR/ax-main-only.bin"
dd if=/dev/zero of="$BUILD_DIR/ax-main-only.bin" bs=1 seek=4092 count=4 conv=notrunc status=none
for legacy in ax graphics; do
  providers=("28:$BUILD_DIR/applicationservices.bin" "22:$BUILD_DIR/coregraphics-main-only.bin")
  if [[ $legacy == ax ]]; then providers=("28:$BUILD_DIR/ax-main-only.bin" "22:$BUILD_DIR/coregraphics.bin"); fi
  run_linked "ax-worker-old-$legacy" "$axworker" 'darwinrun ax\n' "$libsystem" "${providers[@]}"
  sed -n '/^space> darwinrun ax$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun ax' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
  if [[ -n ${EXPAT_DIR:-} ]]; then
    run_linked "xml-ax-old-$legacy" "$readers/xml-ax-worker.macho" 'darwinrun xml --space\n' \
      "${xml_records[@]}" "$xml_parser" "${providers[@]}"
    sed -n '/^space> darwinrun xml --space$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
      'space> darwinrun xml --space' "$worker_denied" 'space> halt')
  fi
done
if [[ -n ${EXPAT_DIR:-} ]]; then
  run_linked xml-ax-worker "$readers/xml-ax-worker.macho" 'darwinrun xml --space\n' \
    "${xml_records[@]}" "$xml_parser" "28:$BUILD_DIR/applicationservices.bin" "22:$BUILD_DIR/coregraphics.bin"
  sed -n '/^space> darwinrun xml --space$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun xml --space' 'XML worker and main: XPath + AXValue + CGRectIntersection: PASS' \
    'darwin: process exit 0' 'space> halt')
fi
run_linked ax-worker "$axworker" 'darwinrun ax\ndarwinrun ax\n' "$libsystem" "28:$BUILD_DIR/applicationservices.bin" "22:$BUILD_DIR/coregraphics.bin"
sed -n '/^space> darwinrun ax$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  for _ in 1 2; do printf '%s\n' 'space> darwinrun ax' 'AXValue worker: PASS' 'darwin: process exit 0'; done
  echo 'space> halt')

# Same worker, with a required but unreferenced library before both used ordinals.
sc_unused="${axvalue%/*}/unused.macho"
sc_path=/System/Library/Frameworks/SystemConfiguration.framework/Versions/A/SystemConfiguration
run_linked sc-unused-absent "$sc_unused" 'darwinrun ax\n' "$libsystem" "28:$BUILD_DIR/applicationservices.bin"
sed -n '/^space> darwinrun ax$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun ax' "darwin: missing or invalid provider: $sc_path" 'space> halt')
run_linked sc-unused "$sc_unused" 'darwinrun ax\n' "$libsystem" "28:$BUILD_DIR/applicationservices.bin" "40:$BUILD_DIR/systemconfiguration.bin"
sed -n '/^space> darwinrun ax$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun ax' 'AXValue worker: PASS' 'darwin: process exit 0' 'space> halt')

run_linked cfdata "$SPACE_DIR/fixtures/darwin-cfdata/cfdata.macho" 'darwinrun data bounded\ndarwinrun data\n' \
  "$libsystem" "28:$BUILD_DIR/applicationservices.bin" "29:$BUILD_DIR/corefoundation.bin"
grep -E '^CFData:|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'CFData: PASS' 'darwin: process exit 0' 'CFData: PASS' 'darwin: process exit 0')
echo 'PASS: SDK client retains immutable CFData across AXValue allocation and data-slot reuse'

for fixture in nsdata mutable-data; do
  case $fixture in
    nsdata) class=NSData; before_refusal=() ;;
    mutable-data) class=NSMutableData; before_refusal=('NSMutableData: sending resetBytesInRange:') ;;
  esac
  run_linked "$fixture" "$SPACE_DIR/fixtures/darwin-$fixture/$fixture.macho" \
    'darwinrun data check\ndarwinrun data unsupported\ndarwinrun data check\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
  sed -n '/^space> darwinrun data check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun data check' "$class: PASS" 'darwin: process exit 0' \
    'space> darwinrun data unsupported' ${before_refusal[@]+"${before_refusal[@]}"} 'darwin: process exit 127' \
    'space> darwinrun data check' "$class: PASS" 'darwin: process exit 0' 'space> halt')
  echo "PASS: $class SDK client, unsupported selector and clean relaunch"
done

mutable_bundle="$BUILD_DIR/Mutable.app"
mkdir -p "$mutable_bundle/Contents/MacOS"
cp "$SPACE_DIR/fixtures/darwin-mutable-data/mutable-data.macho" "$mutable_bundle/Contents/MacOS/Probe"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Probe</string></dict></plist>' > "$mutable_bundle/Contents/Info.plist"
linked_cpu=Nehalem,+rdrand run_linked mutable-data-temp "$mutable_bundle" 'darwinrun data temp\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun data temp$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun data temp' 'NSMutableData: mkstemp PASS' 'darwin: process exit 0' 'space> halt')
linked_cpu=Nehalem,-rdrand run_linked mutable-data-no-rng "$mutable_bundle" 'darwinrun data no-rng\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun data no-rng$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun data no-rng' 'NSMutableData: mkstemp EIO' 'darwin: process exit 0' 'space> halt')
echo 'PASS: mkstemp on mutable bytes creates independent temporary files, rejects bundle writes and fails with EIO without entropy'

tempdir_bundle="$BUILD_DIR/Tempdir.app"
mkdir -p "$tempdir_bundle/Contents/MacOS"
cp "$SPACE_DIR/fixtures/darwin-tempdir/tempdir.macho" "$tempdir_bundle/Contents/MacOS/tempdir"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>tempdir</string></dict></plist>' > "$tempdir_bundle/Contents/Info.plist"
linked_cpu=Nehalem,+rdrand run_linked tempdir "$tempdir_bundle" 'darwinrun tempdir\ndarwinrun tempdir\n' "$libsystem"
sed -n '/^space> darwinrun tempdir$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun tempdir' 'tempdir: PASS' 'darwin: process exit 0' \
  'space> darwinrun tempdir' 'tempdir: PASS' 'darwin: process exit 0' 'space> halt')
linked_cpu=Nehalem,-rdrand run_linked tempdir-no-rng "$tempdir_bundle" 'darwinrun tempdir n\n' "$libsystem"
sed -n '/^space> darwinrun tempdir n$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun tempdir n' 'tempdir: no RNG' 'darwin: process exit 0' 'space> halt')
echo 'PASS: private temporary directories support nested files, reject invalid removals and reset between launches'

run_linked nsdate "$SPACE_DIR/fixtures/darwin-nsdate/nsdate.macho" \
  'darwinrun date check\ndarwinrun date unsupported\ndarwinrun date check\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
date_lines=(-63114076800 63113904000 'NSDate: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun date check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun date check' "${date_lines[@]}" 'space> darwinrun date unsupported' 'darwin: process exit 127' \
  'space> darwinrun date check' "${date_lines[@]}" 'space> halt')
echo 'PASS: NSDate/CFDate preserve fractional intervals and distant dates; wall-clock reads are unsupported'

check_dictionary() {
  local label=$1
  shift
  run_linked "$label" "$SPACE_DIR/fixtures/darwin-dictionary/dictionary.macho" \
    'darwinrun dictionary check\ndarwinrun dictionary unsupported\ndarwinrun dictionary conflict\ndarwinrun dictionary immutable\ndarwinrun dictionary check\n' "$@"
  local ok=('space> darwinrun dictionary check' 'NSDictionary: PASS' 'darwin: process exit 0')
  sed -n '/^space> darwinrun dictionary check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "${ok[@]}" 'space> darwinrun dictionary unsupported' 'NSDictionary: sorting keys by value' 'darwin: process exit 127' \
    'space> darwinrun dictionary conflict' 'NSDictionary: mutation during key retain' 'darwin: process exit 127' \
    'space> darwinrun dictionary immutable' 'NSDictionary: trying to mutate key array' 'darwin: process exit 127' \
    "${ok[@]}" 'space> halt')
  echo "PASS: $label key snapshots, pool ownership, guarded mutation and neighboring selector refusal"
}
check_dictionary dictionary "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"

check_large_dictionary() {
  local label=$1
  shift
  local fixture="$SPACE_DIR/fixtures/darwin-dictionary" pass='large snapshots: enumeration, indexed order, reverse lookup and last release PASS'
  run_linked "$label" "$fixture/large-graphical.macho" \
    'darwinrun large check\ndarwinrun large maximum\ndarwinrun large cursor\ndarwinrun large conflict\ndarwinrun large overflow-keys\ndarwinrun large overflow-pairs\n' \
    "$@" "27:$BUILD_DIR/appkit.bin"
  sed -n '/^space> darwinrun large check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun large check' "$pass" 'darwin: process exit 0' \
    'space> darwinrun large maximum' "$pass" 'darwin: process exit 0' \
    'space> darwinrun large cursor' 'large snapshot: mixed cursor PASS' 'darwin: process exit 0' \
    'space> darwinrun large conflict' 'mutation during large snapshot' 'darwin: process exit 127' \
    'space> darwinrun large overflow-keys' 'requesting out-of-profile snapshot' 'darwin: process exit 127' \
    'space> darwinrun large overflow-pairs' 'adding out-of-profile pair' 'darwin: process exit 127' 'space> halt')
}
check_large_dictionary large-dictionary "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
run_linked legacy-collections "$SPACE_DIR/fixtures/darwin-dictionary/large-console.macho" \
  'darwinrun large legacy-keys\ndarwinrun large legacy-pairs\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" "27:$BUILD_DIR/appkit.bin"
sed -n '/^space> darwinrun large legacy-keys$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun large legacy-keys' 'requesting out-of-profile snapshot' 'darwin: process exit 127' \
  'space> darwinrun large legacy-pairs' 'adding out-of-profile pair' 'darwin: process exit 127' 'space> halt')
if [[ -n ${EXPAT_DIR:-} ]]; then
  check_dictionary dictionary-xml "${xml_records[@]}" "$xml_parser"
  check_large_dictionary large-dictionary-xml "${xml_records[@]}" "$xml_parser"
fi

# The older mutable fixture's historically named 'unsupported' mode sends allKeys without a pool.
check_mutable_dictionary() {
  local label=$1
  shift
  run_linked "$label" "$SPACE_DIR/fixtures/darwin-mutable-dictionary/mutable-dictionary.macho" \
    'darwinrun mutable-dictionary conflict\ndarwinrun mutable-dictionary check\ndarwinrun mutable-dictionary unsupported\n' "$@"
  sed -n '/^space> darwinrun mutable-dictionary conflict$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun mutable-dictionary conflict' 'NSMutableDictionary: mutation during value retain' 'darwin: process exit 127' \
    'space> darwinrun mutable-dictionary check' 'NSMutableDictionary: PASS' 'darwin: process exit 0' \
    'space> darwinrun mutable-dictionary unsupported' 'NSMutableDictionary: sending allKeys' \
    'NSMutableDictionary: allKeys returned' 'darwin: process exit 90' 'space> halt')
}
check_mutable_dictionary mutable-dictionary "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
if [[ -n ${EXPAT_DIR:-} ]]; then
  check_mutable_dictionary mutable-dictionary-xml "${xml_records[@]}" "$xml_parser"
fi

# Exercise both sides of the negotiation independent of compiler output size.
python3 - "$BUILD_DIR" <<'PY'
from pathlib import Path
import struct, sys
out = Path(sys.argv[1])
cf = bytearray((out / 'corefoundation.bin').read_bytes())
assert cf[0x914:0x918] == b'FBR1'
cf[0x914:0x918] = bytes(4)
cf[0x984:0x988] = b'INS1'  # Recognizing a split instance arena does not extend the class range.
(out / 'cf-no-fbr1.bin').write_bytes(cf)
plain = (out / 'foundation.bin').read_bytes()
assert plain[4092:4096] == b'FND3' and len(plain) <= 17 * 4096
for pages in (16, 17, 18):
    # The NSData client selects Foundation but imports its class from CF. An
    # empty export directory keeps the legacy control independent of plain's size.
    image = bytearray(pages * 4096) if pages == 16 else bytearray(plain.ljust(pages * 4096, b'\0'))
    image[:8], image[4092:4096] = b'SPDYLIB1', b'FND3'
    struct.pack_into('<I', image, 4088, len(image))
    (out / f'foundation-{pages}.bin').write_bytes(image)
PY
edge=("$libsystem" "24:$BUILD_DIR/libobjc.bin")
run_linked foundation-16-old-cf "$SPACE_DIR/fixtures/darwin-nsdata/nsdata.macho" 'darwinrun data check\n' \
  "${edge[@]}" "23:$BUILD_DIR/foundation-16.bin" "29:$BUILD_DIR/cf-no-fbr1.bin"
sed -n '/^space> darwinrun data check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun data check' 'NSData: PASS' 'darwin: process exit 0' 'space> halt')
# This client checks CFGetTypeID, CFArrayGetCount and CFArrayGetValueAtIndex
# on an owned Foundation subclass, not just the presence of the FBR1 tag.
run_linked foundation-17-current-cf "$SPACE_DIR/fixtures/darwin-user-defaults/registered.macho" 'darwinrun defaults --space\n' \
  "${edge[@]}" "23:$BUILD_DIR/foundation-17.bin" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun defaults --space$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun defaults --space' 'NSUserDefaults: registration merged, app domains isolated, CF copy survived pool and replacement' 'darwin: process exit 0' 'space> halt')
run_linked foundation-17-old-cf "$SPACE_DIR/fixtures/darwin-mutable-dictionary/mutable-dictionary.macho" \
  'darwinrun dict check\n' "${edge[@]}" "23:$BUILD_DIR/foundation-17.bin" "29:$BUILD_DIR/cf-no-fbr1.bin"
sed -n '/^space> darwinrun dict check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun dict check' 'darwin: CoreFoundation needs FBR1' 'space> halt')
if python3 "$SCRIPT_DIR/pack-sci-image.py" "$KERNEL_BIN" "$BUILD_DIR/linked.bin" "23:$BUILD_DIR/foundation-18.bin" 2>"$BUILD_DIR/foundation-error.log"; then exit 1; fi
grep -qxF "invalid Darwin user library: $BUILD_DIR/foundation-18.bin" "$BUILD_DIR/foundation-error.log"

for fixture in nserror url-request notification-center null number value; do
  before_refusal=()
  case $fixture in
    nserror) marker='NSError: PASS' ;;
    url-request) marker='NSURLRequest: PASS'; before_refusal=('NSURLRequest: sending HTTPBodyStream') ;;
    notification-center) marker='NSNotificationCenter: PASS'; before_refusal=('NSNotificationCenter: sending addObserverForName:object:queue:usingBlock:') ;;
    null) marker='NSNull: PASS'; before_refusal=('NSNull: sending supportsSecureCoding') ;;
    number) marker='NSNumber: PASS'; before_refusal=('NSNumber: sending descriptionWithLocale:') ;;
    value) marker='NSValue: PASS'; before_refusal=('NSValue: sending valueWithBytes:objCType:') ;;
  esac
  run_linked "$fixture" "$SPACE_DIR/fixtures/darwin-$fixture/$fixture.macho" \
    "darwinrun $fixture check\ndarwinrun $fixture unsupported\ndarwinrun $fixture check\n" "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
  sed -n "/^space> darwinrun $fixture check$/,/^space> halt$/p" "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> darwinrun $fixture check" "$marker" 'darwin: process exit 0' \
    "space> darwinrun $fixture unsupported" ${before_refusal[@]+"${before_refusal[@]}"} 'darwin: process exit 127' \
    "space> darwinrun $fixture check" "$marker" 'darwin: process exit 0' 'space> halt')
  echo "PASS: $fixture SDK client, unsupported selector and clean relaunch"
done

run_linked cf-number-long "$SPACE_DIR/fixtures/darwin-number/cf-long.macho" \
  'darwinrun number check\ndarwinrun number controls\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun number check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun number check' 'CFNumber long: exact and fractional PASS' 'darwin: process exit 0' \
  'space> darwinrun number controls' 'CFNumber long: overflow and refusal PASS' 'darwin: process exit 0' 'space> halt')

run_linked number-pressure "$SPACE_DIR/fixtures/darwin-number/pressure.macho" \
  'darwinrun number pressure\ndarwinrun number pressure\n' "${foundation[@]}" "27:$BUILD_DIR/appkit.bin" "29:$BUILD_DIR/corefoundation.bin"
number_pressure=('space> darwinrun number pressure' '80 signed boxes, unsigned and double dictionary, JSON and final CF slot: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun number pressure$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${number_pressure[@]}" "${number_pressure[@]}" 'space> halt')

run_linked file-url "$SPACE_DIR/fixtures/darwin-file-url/client.macho" \
  'darwinrun file-url check\ndarwinrun file-url relative\ndarwinrun file-url check\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
file_url_ok=('space> darwinrun file-url check' 'NSURL file path: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun file-url check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${file_url_ok[@]}" 'space> darwinrun file-url relative' 'NSURL file path: trying relative path' \
  'darwin: process exit 127' "${file_url_ok[@]}" 'space> halt')
echo 'PASS: file URLs preserve literal paths and escape URL text; relative path refused, then check succeeds again'

run_linked download "$SPACE_DIR/fixtures/darwin-download/client.macho" \
  'darwinrun download check\ndarwinrun download start\ndarwinrun download check\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
download_ok=('space> darwinrun download check' 'NSURLDownload: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun download check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${download_ok[@]}" 'space> darwinrun download start' 'NSURLDownload: sending initWithRequest:delegate:' \
  'darwin: process exit 127' "${download_ok[@]}" 'space> halt')
echo 'PASS: NSURLDownload encoding query; unsupported transfer refuses before return or delegate callback'

for fixture in number value; do
  run_linked "$fixture-old-objc" "$SPACE_DIR/fixtures/darwin-$fixture/$fixture.macho" "darwinrun $fixture check\n" \
    "$libsystem" "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/objc-no-$fixture.bin" "29:$BUILD_DIR/corefoundation.bin"
  sed -n "/^space> darwinrun $fixture check$/,/^space> halt$/p" "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> darwinrun $fixture check" 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
  echo "PASS: $fixture import refuses libobjc without matching receiver support before entry"
done

run_linked exception "$SPACE_DIR/fixtures/darwin-exception/exception.macho" \
  'darwinrun exception check\ndarwinrun exception match\ndarwinrun exception raise\ndarwinrun exception check\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun exception check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun exception check' 'NSException: PASS' 'darwin: process exit 0' \
  'space> darwinrun exception match' 'NSException match: PASS' 'darwin: process exit 0' \
  'space> darwinrun exception raise' 'Update for Atlas stopped at 75%.' 'darwin: process exit 127' \
  'space> darwinrun exception check' 'NSException: PASS' 'darwin: process exit 0' 'space> halt')
echo 'PASS: exception objects preserve name, reason and user info; formatted raise terminates only the guest'

catch_fixture="$SPACE_DIR/fixtures/darwin-objc-catch"
run_linked objc-catch-missing "$catch_fixture/catch.macho" 'darwinrun catch\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun catch$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun catch' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
if [[ -n ${LIBUNWIND_DIR:-} ]]; then
  run_linked objc-catch "$catch_fixture/catch.macho" 'darwinrun catch\ndarwinrun catch\n' \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" "44:$BUILD_DIR/unwind.bin"
  sed -n '/^space> darwinrun catch$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
    for _ in 1 2; do
      echo 'space> darwinrun catch'; cat "$catch_fixture/expected.txt"; echo 'darwin: process exit 0'
    done
    echo 'space> halt')
  echo 'PASS: typed Objective-C catches, finally and rethrow match macOS twice'
fi

run_linked exception-class-mismatch "$SPACE_DIR/fixtures/darwin-exception/exception.macho" 'darwinrun exception match\n' \
  "$libsystem" "23:$BUILD_DIR/foundation-wrong-exception.bin" "24:$BUILD_DIR/libobjc.bin" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun exception match$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun exception match' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')

for probe in probes probes-cf; do
  # Package CoreFoundation in both cases. Only probes-cf imports it.
  run_linked "$probe" "$SPACE_DIR/fixtures/darwin-probes/$probe.macho" \
    "darwinrun $probe\ndarwinrun $probe\n" "$libsystem" "29:$BUILD_DIR/corefoundation.bin"
  sed -n "/^space> darwinrun $probe\$/,/^space> halt\$/p" "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> darwinrun $probe" 'guest probes: PASS' 'darwin: process exit 0' \
    "space> darwinrun $probe" 'guest probes: PASS' 'darwin: process exit 0' 'space> halt')
done
echo 'PASS: guest dlsym respects mapped providers; isatty distinguishes streams from closed descriptors'

uuid="$SPACE_DIR/fixtures/darwin-uuid/uuid.macho"
linked_cpu=Nehalem,+rdrand run_linked uuid "$uuid" 'darwinrun uuid\ndarwinrun uuid\n' \
  "$libsystem" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun uuid$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun uuid' 'CFUUID: PASS' 'darwin: process exit 0' \
  'space> darwinrun uuid' 'CFUUID: PASS' 'darwin: process exit 0' 'space> halt')
linked_cpu=Nehalem,-rdrand run_linked uuid-no-rng "$uuid" 'darwinrun uuid n\n' \
  "$libsystem" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun uuid n$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun uuid n' 'CFUUID: no RNG; CFData ok' 'darwin: process exit 0' 'space> halt')
echo 'PASS: distinct v4 UUIDs retain their bytes across slot reuse; without RDRAND creation returns NULL and CFData still works'

run_linked cfarray "$SPACE_DIR/fixtures/darwin-cfarray/cfarray.macho" 'darwinrun array\ndarwinrun array wrong-type\ndarwinrun array\n' \
  "$libsystem" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun array$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun array' 'CFArray + CFBoolean: PASS' 'darwin: process exit 0' \
  'space> darwinrun array wrong-type' 'darwin: process exit 127' \
  'space> darwinrun array' 'CFArray + CFBoolean: PASS' 'darwin: process exit 0' 'space> halt')
echo 'PASS: borrowed CFArray elements and Boolean singletons survive slot exhaustion; wrong-type Boolean read exits 127, then relaunch succeeds'

run_linked preferences "$SPACE_DIR/fixtures/darwin-preferences/preferences.macho" \
  'darwinrun prefs\ndarwinrun prefs\ndarwinrun prefs wrong-user\ndarwinrun prefs wrong-host\ndarwinrun prefs\n' \
  "$libsystem" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun prefs$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun prefs' 'CFPreferences: PASS' 'darwin: process exit 0' \
  'space> darwinrun prefs' 'CFPreferences: PASS' 'darwin: process exit 0' \
  'space> darwinrun prefs wrong-user' 'CFPreferences: trying named user' 'darwin: process exit 127' \
  'space> darwinrun prefs wrong-host' 'CFPreferences: trying named host' 'darwin: process exit 127' \
  'space> darwinrun prefs' 'CFPreferences: PASS' 'darwin: process exit 0' 'space> halt')
echo 'PASS: per-launch CFPreferences preserves Boolean and CFData ownership by key/domain; unsupported user and host each exit 127'

run_linked user-defaults "$SPACE_DIR/fixtures/darwin-user-defaults/user-defaults.macho" \
  'darwinrun defaults\ndarwinrun defaults\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun defaults$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun defaults' 'NSUserDefaults: PASS' 'darwin: process exit 0' \
  'space> darwinrun defaults' 'NSUserDefaults: PASS' 'darwin: process exit 0' 'space> halt')
echo 'PASS: NSUserDefaults shares current-application CFPreferences values and starts empty on relaunch'

run_linked defaults-registered "$SPACE_DIR/fixtures/darwin-user-defaults/registered.macho" \
  'darwinrun defaults --space\ndarwinrun defaults --space-full\ndarwinrun defaults --space-invalid\ndarwinrun defaults --space\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
registered_ok=('space> darwinrun defaults --space' 'NSUserDefaults: registration merged, app domains isolated, CF copy survived pool and replacement' 'darwin: process exit 0')
sed -n '/^space> darwinrun defaults --space$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${registered_ok[@]}" 'space> darwinrun defaults --space-full' 'NSUserDefaults: full store replaced existing key; now adding new key' 'darwin: process exit 127' \
  'space> darwinrun defaults --space-invalid' 'NSUserDefaults: refusing non-property-list value' 'darwin: process exit 127' "${registered_ok[@]}" 'space> halt')

run_linked defaults-return "$SPACE_DIR/fixtures/darwin-user-defaults/return-lifetime.macho" \
  'darwinrun defaults --space\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
sed -n '/^space> darwinrun defaults --space$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun defaults --space' 'NSUserDefaults: pool drain freed two data slots; unpooled reads held at most one' 'darwin: process exit 0' 'space> halt')

run_linked defaults-controller "$SPACE_DIR/fixtures/darwin-defaults-controller/defaults-controller.macho" \
  'darwinrun controller check\ndarwinrun controller kvo\ndarwinrun controller observe\ndarwinrun controller options\ndarwinrun controller nested\ndarwinrun controller wrong-context\ndarwinrun controller kvo\ndarwinrun controller check\n' \
  "${foundation[@]}" "27:$BUILD_DIR/appkit.bin" "29:$BUILD_DIR/corefoundation.bin"
controller_ok=('space> darwinrun controller check' 'NSUserDefaultsController: PASS' 'darwin: process exit 0')
controller_kvo=('space> darwinrun controller kvo' 'defaults KVO: committed value, controller, path, contexts, kind and removal PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun controller check$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "${controller_ok[@]}" "${controller_kvo[@]}" 'space> darwinrun controller observe' 'NSUserDefaultsController: testing addObserver:' \
  'darwin: process exit 127' 'space> darwinrun controller options' 'darwin: process exit 127' \
  'space> darwinrun controller nested' 'darwin: process exit 127' 'space> darwinrun controller wrong-context' 'darwin: process exit 127' \
  "${controller_kvo[@]}" "${controller_ok[@]}" 'space> halt')
echo 'PASS: process-local defaults KVO delivers committed values; unsupported registrations and unmatched removal refuse'

crypto="$SPACE_DIR/fixtures/darwin-commoncrypto"
check_sha1_refused() {
  sed -n '/^space> darwinrun sha1$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun sha1' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
}
run_linked missing-commoncrypto "$crypto/sha1.macho" 'darwinrun sha1\n' "$libsystem"
check_sha1_refused
if [[ -n ${MBEDTLS_DIR:-} ]]; then
  run_linked commoncrypto "$crypto/sha1.macho" 'darwinrun sha1\ndarwinrun sha1\n' \
    "$libsystem" "42:$BUILD_DIR/commoncrypto.bin"
  sed -n '/^space> darwinrun sha1$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun sha1' 'CommonCrypto SHA-1: PASS' 'darwin: process exit 0' \
    'space> darwinrun sha1' 'CommonCrypto SHA-1: PASS' 'darwin: process exit 0' 'space> halt')
  run_linked wrong-commoncrypto-ordinal "$crypto/wrong-ordinal.macho" 'darwinrun sha1\n' \
    "$libsystem" "24:$BUILD_DIR/libobjc.bin" "42:$BUILD_DIR/commoncrypto.bin"
  check_sha1_refused
  echo 'PASS: libSystem re-exports incremental SHA-1 across two launches; missing CommonCrypto and wrong library ordinal refused'
else
  echo 'SKIP: CommonCrypto execution and wrong ordinal (set MBEDTLS_DIR); missing-provider refusal tested'
fi

if [[ -n ${ZLIB_DIR:-} && -n ${MBEDTLS_DIR:-} ]]; then
  client="$crypto/dispatch-checksums.macho"
  run_linked checksum-worker "$client" 'darwinrun sha1\ndarwinrun sha1\n' "$libsystem" "38:$BUILD_DIR/zlib.bin" "42:$BUILD_DIR/commoncrypto.bin"
  sed -n '/^space> darwinrun sha1$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
    for _ in 1 2; do echo 'space> darwinrun sha1'; cat "$crypto/dispatch-checksums.expected.txt"; echo 'darwin: process exit 0'; done
    echo 'space> halt')
  if [[ -n ${EXPAT_DIR:-} ]]; then
    xml_sums="$readers/xml-checksums-worker.macho"
    run_linked xml-checksums "$xml_sums" 'darwinrun sha1\n' "${transition_records[@]}" "38:$BUILD_DIR/zlib.bin" "42:$BUILD_DIR/commoncrypto.bin"
    sed -n '/^space> darwinrun sha1$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
      'space> darwinrun sha1' 'XML worker and main: XPath + CRC32 + Adler32 + SHA-1: PASS' 'darwin: process exit 0' 'space> halt')
  fi
  for provider in zlib commoncrypto; do
    z="$BUILD_DIR/zlib.bin"; cc="$BUILD_DIR/commoncrypto.bin"
    legacy="$BUILD_DIR/$provider-main-only.bin"
    cp "$BUILD_DIR/$provider.bin" "$legacy"
    printf '\0\0\0\0' | dd of="$legacy" bs=1 seek=4092 conv=notrunc status=none
    if [[ $provider == zlib ]]; then z=$legacy; else cc=$legacy; fi
    run_linked "$provider-worker-legacy" "$client" 'darwinrun sha1\n' "$libsystem" "38:$z" "42:$cc"
    check_sha1_refused
    if [[ -n ${EXPAT_DIR:-} ]]; then
      run_linked "xml-$provider-legacy" "$xml_sums" 'darwinrun sha1\n' "${transition_records[@]}" "38:$z" "42:$cc"
      check_sha1_refused
    fi
  done
fi

digest="$SPACE_DIR/fixtures/darwin-security/digest.macho"
run_linked missing-security "$digest" 'darwinrun digest\n' "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin"
grep -qxF 'darwin: missing or invalid provider: /System/Library/Frameworks/Security.framework/Versions/A/Security' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
if [[ -n ${MBEDTLS_DIR:-} ]]; then
  run_linked digest-missing-foundation "$digest" 'darwinrun digest\n' "$libsystem" \
    "24:$BUILD_DIR/libobjc.bin" "29:$BUILD_DIR/corefoundation.bin" "39:$BUILD_DIR/security.bin"
  grep -qxF 'darwin: missing runtime dependency: /System/Library/Frameworks/Foundation.framework/Versions/C/Foundation' "$SERIAL_LOG"
  if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
  run_linked digest "$digest" 'darwinrun digest\ndarwinrun digest\n' \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" "39:$BUILD_DIR/security.bin"
  grep -E '^Security SHA-1:|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'Security SHA-1: PASS' 'darwin: process exit 0' 'Security SHA-1: PASS' 'darwin: process exit 0')
  echo 'PASS: SHA-1 of empty and nonempty data under the macOS Security transform ABI'
  run_linked authorization "$SPACE_DIR/fixtures/darwin-security/authorization.macho" \
    'darwinrun authorization\ndarwinrun authorization\n' \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" "39:$BUILD_DIR/security.bin"
  sed -n '/^space> darwinrun authorization$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'space> darwinrun authorization' 'Security Authorization: PASS' 'darwin: process exit 0' \
    'space> darwinrun authorization' 'Security Authorization: PASS' 'darwin: process exit 0' 'space> halt')
  echo 'PASS: independent no-rights authorization references, admin and execution denied, stale references refused twice'

  if [[ -n ${EXPAT_DIR:-} ]]; then
    security_worker="$SPACE_DIR/fixtures/darwin-security/security-worker.macho"
    security_records=("${xml_records[@]}" "43:$BUILD_DIR/xml.bin")
    run_linked security-worker "$security_worker" 'darwinrun sec --space\n' "${security_records[@]}" "39:$BUILD_DIR/security.bin"
    sed -n '/^space> darwinrun sec --space$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
      'space> darwinrun sec --space' 'Security worker: XML digest ready' \
      'Security worker: one SHA-1 result; both admin requests denied, no pipes' \
      'Security worker: reused all 64 slots: PASS' 'darwin: process exit 0' 'space> halt')
    cp "$BUILD_DIR/security.bin" "$BUILD_DIR/security-main-only.bin"
    dd if=/dev/zero of="$BUILD_DIR/security-main-only.bin" bs=1 seek=4092 count=4 conv=notrunc status=none
    run_linked security-worker-legacy "$security_worker" 'darwinrun sec --space\n' "${security_records[@]}" "39:$BUILD_DIR/security-main-only.bin"
    sed -n '/^space> darwinrun sec --space$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
      'space> darwinrun sec --space' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')
  fi

  run_linked shared-cf-slots "$SPACE_DIR/fixtures/darwin-cfdata/slot-reuse.macho" 'darwinrun slots\ndarwinrun slots\n' \
    "${foundation[@]}" "28:$BUILD_DIR/applicationservices.bin" "29:$BUILD_DIR/corefoundation.bin" "39:$BUILD_DIR/security.bin"
  grep -E '^CF/AX/Security|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'CF/AX/Security slot reuse: PASS' 'darwin: process exit 0' 'CF/AX/Security slot reuse: PASS' 'darwin: process exit 0')
  security="$SPACE_DIR/fixtures/darwin-security"
  cp "$security/code-requirement.macho" "$bundle/Contents/MacOS/Reader"
  cp "$security"/{TestCode,TestDR,authorization.macho} "$bundle/Contents/Resources/"
  printf '%s' 'identifier "org.space.RequirementProbe"' > "$bundle/Contents/Resources/Text"
  printf '%s' 'identifier "org.space.RequirementProbX"' > "$bundle/Contents/Resources/Changed"
  run_linked code-requirement "$bundle" \
    "darwinrun cs signed $resources/TestCode $resources/TestDR\ndarwinrun cs unsigned $resources/authorization.macho\ndarwinrun cs missing $resources/Omitted\ndarwinrun cs text $resources/TestCode $resources/Text\ndarwinrun cs text $resources/TestCode $resources/Changed\n" \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" "39:$BUILD_DIR/security.bin" \
    --bundle-resource TestCode --bundle-resource TestDR --bundle-resource authorization.macho --bundle-resource Text --bundle-resource Changed
  grep -E '^Security (code requirement |requirement text:)|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    'Security code requirement signed: PASS' 'darwin: process exit 0' \
    'Security code requirement unsigned: PASS' 'darwin: process exit 0' \
    'Security code requirement missing: PASS' 'darwin: process exit 0' \
    'Security requirement text: PASS' 'darwin: process exit 0' 'darwin: process exit 11')
  echo 'PASS: copied designated requirement matches csreq bytes and text; changed text, unsigned file and unselected sibling distinguished'

  cp "$security/signing-info.macho" "$bundle/Contents/MacOS/Reader"
  good_id="darwinrun cs signed $resources/TestCode org.space.RequirementProbe"
  bad_id="darwinrun cs signed $resources/TestCode org.space.RequirementProbX"
  unsigned_info="darwinrun cs unsigned $resources/authorization.macho"
  good_hash="darwinrun cs cdhash $resources/TestCode 3ab7106efdf2d6f62b1ad971e035ae5f34d0dae1"
  bad_hash="${good_hash%1}0"
  run_linked signing-info "$bundle" "$good_id\n$bad_id\n$unsigned_info\n$good_hash\n$bad_hash\n" \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" "39:$BUILD_DIR/security.bin" \
    --bundle-resource TestCode --bundle-resource authorization.macho
  sed -n '/^space> darwinrun cs signed /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> $good_id" 'Security signing info signed: PASS' 'darwin: process exit 0' \
    "space> $bad_id" 'darwin: process exit 5' \
    "space> $unsigned_info" 'Security signing info unsigned: PASS' 'darwin: process exit 0' \
    "space> $good_hash" 'Security signing info cdhash: PASS' 'darwin: process exit 0' \
    "space> $bad_hash" 'darwin: process exit 9' 'space> halt')
  echo 'PASS: flags-zero metadata returns the signed identifier and CDHash, omits both for unsigned files and distinguishes wrong digests'

  cp "$security/static-validity.macho" "$bundle/Contents/MacOS/Reader"
  # Toggle the last signed byte in the partial fourth page, not a byte in the signature.
  python3 - "$security/TestCode" "$bundle/Contents/Resources/ChangedCode" <<'PY'
from pathlib import Path
import sys
code = bytearray(Path(sys.argv[1]).read_bytes())
code[12879] ^= 1
Path(sys.argv[2]).write_bytes(code)
PY
  changed="darwinrun cs changed $resources/ChangedCode"
  unverified="darwinrun cs unverified $resources/TestCode"
  unsigned="darwinrun cs unsigned $resources/authorization.macho"
  wrong_status="darwinrun cs changed $resources/TestCode"
  run_linked static-validity "$bundle" "$changed\n$wrong_status\n$unverified\n$unsigned\n" \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" "39:$BUILD_DIR/security.bin" \
    --bundle-resource TestCode --bundle-resource ChangedCode --bundle-resource authorization.macho
  sed -n '/^space> darwinrun cs changed /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> $changed" 'Security static validity: PASS' 'darwin: process exit 0' \
    "space> $wrong_status" 'darwin: process exit 2' \
    "space> $unverified" 'Security static validity: PASS' 'darwin: process exit 0' \
    "space> $unsigned" 'Security static validity: PASS' 'darwin: process exit 0' 'space> halt')
  echo 'PASS: thin-file checks distinguish changed, unverified and unsigned inputs with retained OSStatus errors and with NULL errors'

  cp "$security/key-import.macho" "$bundle/Contents/MacOS/Reader"
  cp "$security/dsa-public.pem" "$bundle/Contents/Resources/Pem"
  cp "$security/dsa-public.der" "$bundle/Contents/Resources/Der"
  # Overwrite only the outer SEQUENCE tag: same length, not a valid SPKI.
  { printf '\061'; tail -c +2 "$security/dsa-public.der"; } > "$bundle/Contents/Resources/Bad"
  pem="darwinrun key valid $resources/Pem 128 $resources/Der"
  der="darwinrun key valid $resources/Der 128 $resources/Der"
  wrong_size="darwinrun key valid $resources/Pem 127 $resources/Der"
  wrong_der="darwinrun key valid $resources/Pem 128 $resources/Bad"
  malformed="darwinrun key malformed $resources/Bad"
  run_linked key-import "$bundle" "$pem\n$der\n$wrong_size\n$wrong_der\n$malformed\n" \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" "39:$BUILD_DIR/security.bin" \
    --bundle-resource Pem --bundle-resource Der --bundle-resource Bad
  sed -n '/^space> darwinrun key valid /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> $pem" 'Security key import valid: PASS' 'darwin: process exit 0' \
    "space> $der" 'Security key import valid: PASS' 'darwin: process exit 0' \
    "space> $wrong_size" 'darwin: process exit 6' \
    "space> $wrong_der" 'darwin: process exit 9' \
    "space> $malformed" 'Security key import malformed: PASS' 'darwin: process exit 0' 'space> halt')
  echo 'PASS: retained keys from PEM and DER export exact OpenSSL DER; wrong size, changed bytes and malformed input distinguished'

  cp "$security/stream-group.macho" "$bundle/Contents/MacOS/Reader"
  files="$bundle/Contents/Resources"
  python3 -c 'import hashlib, sys; sys.stdout.buffer.write(hashlib.shake_256(b"Space stream group").digest(131101))' > "$files/Archive"
  : > "$files/Empty"
  cp "$files/Archive" "$files/Omitted"
  archive_hash=$(sha1sum < "$files/Archive" | cut -c1-40)
  empty_hash=$(sha1sum < "$files/Empty" | cut -c1-40)
  good="darwinrun stream $resources/Archive $archive_hash"
  empty="darwinrun stream $resources/Empty $empty_hash"
  missing="darwinrun stream $resources/Omitted missing"
  cycle="darwinrun stream $resources/Archive cycle"
  wrong="${good%?}0"; [[ $wrong != "$good" ]]
  run_linked stream-group "$bundle" "$good\n$empty\n$missing\n$cycle\n$wrong\n" \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" "39:$BUILD_DIR/security.bin" \
    --bundle-resource Archive --bundle-resource Empty
  sed -n '/^space> darwinrun stream /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> $good" 'Security stream SHA-1: PASS' 'darwin: process exit 0' \
    "space> $empty" 'Security stream SHA-1: PASS' 'darwin: process exit 0' \
    "space> $missing" 'Security stream missing: PASS' 'darwin: process exit 0' \
    "space> $cycle" 'Security stream cycle: PASS' 'darwin: process exit 0' \
    "space> $wrong" 'darwin: process exit 5' 'space> halt')
  echo 'PASS: stream transform group hashes selected files, refuses an omitted file and a cycle, and distinguishes a wrong hash'

  cp "$security/verify-group.macho" "$bundle/Contents/MacOS/Reader"
  files="$bundle/Contents/Resources"
  cp "$security"/verify-{archive.zip,public.pem,signature.der,single.der} "$files/"
  cp "$security/dsa-public.pem" "$files/WrongKey"
  # The archive ends in a one-byte ZIP comment. Change it, not the length or any member.
  { head -c -1 "$files/verify-archive.zip"; printf B; } > "$files/ChangedZip"
  a="$resources/verify-archive.zip"; k="$resources/verify-public.pem"; s="$resources/verify-signature.der"
  good="darwinrun verify true $a $k $s"
  content="darwinrun verify false $resources/ChangedZip $k $s"
  signature="darwinrun verify false $a $k $resources/verify-single.der"
  key="darwinrun verify false $a $resources/WrongKey $s"
  wrong="darwinrun verify true $resources/ChangedZip $k $s"
  run_linked verify-group "$bundle" "$good\n$content\n$signature\n$key\n$wrong\n$good\n" \
    "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" "39:$BUILD_DIR/security.bin" \
    --bundle-resource verify-archive.zip --bundle-resource verify-public.pem --bundle-resource verify-signature.der \
    --bundle-resource verify-single.der --bundle-resource WrongKey --bundle-resource ChangedZip
  sed -n '/^space> darwinrun verify /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> $good" 'Security DSA verify: true' 'darwin: process exit 0' \
    "space> $content" 'Security DSA verify: false' 'darwin: process exit 0' \
    "space> $signature" 'Security DSA verify: false' 'darwin: process exit 0' \
    "space> $key" 'Security DSA verify: false' 'darwin: process exit 0' \
    "space> $wrong" 'darwin: process exit 4' \
    "space> $good" 'Security DSA verify: true' 'darwin: process exit 0' 'space> halt')
  echo 'PASS: Sparkle DSA group accepts the signed archive and rejects changed bytes, a single-hash signature and a wrong public key'
  if [[ -n ${EXPAT_DIR:-} ]]; then
    cp "$security/verify-group-worker.macho" "$bundle/Contents/MacOS/Reader"
    run_linked verify-worker "$bundle" "$good\n$content\n" "${security_records[@]}" "39:$BUILD_DIR/security.bin" \
      --bundle-resource verify-archive.zip --bundle-resource verify-public.pem --bundle-resource verify-signature.der --bundle-resource ChangedZip
    sed -n '/^space> darwinrun verify /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
      "space> $good" 'Security DSA verify: true' 'darwin: process exit 0' \
      "space> $content" 'Security DSA verify: false' 'darwin: process exit 0' 'space> halt')
  fi
else
  echo 'SKIP: Security digest, authorization, code requirement, signing info, static validity, key import, stream group and verify group execution (set MBEDTLS_DIR); missing-provider refusal tested'
fi

keys="$SPACE_DIR/fixtures/darwin-systemconfiguration/keys.macho"
run_linked keys-missing-foundation "$keys" 'darwinrun keys\n' "$libsystem" \
  "24:$BUILD_DIR/libobjc.bin" "29:$BUILD_DIR/corefoundation.bin" "40:$BUILD_DIR/systemconfiguration.bin"
grep -qxF 'darwin: missing runtime dependency: /System/Library/Frameworks/Foundation.framework/Versions/C/Foundation' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
run_linked systemconfiguration "$keys" 'darwinrun keys\ndarwinrun keys\n' \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" "40:$BUILD_DIR/systemconfiguration.bin"
grep -E '^SystemConfiguration keys:|^darwin: process exit' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'SystemConfiguration keys: PASS' 'darwin: process exit 0' 'SystemConfiguration keys: PASS' 'darwin: process exit 0')
echo 'PASS: SDK client retains and reads the four configuration keys and two domain constants on relaunch'

run_linked carbon "$SPACE_DIR/fixtures/darwin-carbon-event/event.macho" 'darwinrun event\ndarwinrun event\n' \
  "$libsystem" "30:$BUILD_DIR/carbon.bin"
[ "$(grep -cxF 'Carbon event: PASS' "$SERIAL_LOG")" = 2 ]
[ "$(grep -cxF 'darwin: process exit 0' "$SERIAL_LOG")" = 2 ]
echo 'PASS: macOS client creates, reads, replaces and releases process-local Carbon event values'

symbolic="$SPACE_DIR/fixtures/darwin-carbon-event/symbolic.macho"
run_linked carbon-symbolic "$symbolic" 'darwinrun symbolic\ndarwinrun symbolic\n' \
  "$libsystem" "29:$BUILD_DIR/corefoundation.bin" "30:$BUILD_DIR/carbon.bin"
symbolic_ok=('space> darwinrun symbolic' 'Carbon symbolic hot keys: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun symbolic$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${symbolic_ok[@]}" "${symbolic_ok[@]}" 'space> halt')

run_linked carbon-target "$SPACE_DIR/fixtures/darwin-carbon-event/target.macho" 'darwinrun targets\ndarwinrun targets\n' \
  "$libsystem" "30:$BUILD_DIR/carbon.bin"
targets_ok=('space> darwinrun targets' 'Carbon local target dispatch: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun targets$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${targets_ok[@]}" "${targets_ok[@]}" 'space> halt')

hotkey="$SPACE_DIR/fixtures/darwin-carbon-event/hotkey.macho"
run_linked carbon-hotkey "$hotkey" 'darwinrun keys\ndarwinrun --modal keys focused\ndarwinrun keys\n' \
  "$libsystem" "30:$BUILD_DIR/carbon.bin"
hotkey_denied=('space> darwinrun keys' 'Carbon: no seat, global hotkey denied' 'darwin: process exit 0')
sed -n '/^space> darwinrun keys$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${hotkey_denied[@]}" \
  'space> darwinrun --modal keys focused' 'Carbon: focused seat, global hotkey denied' 'darwin: process exit 0' \
  "${hotkey_denied[@]}" 'space> halt')

carbon_worker="$SPACE_DIR/fixtures/darwin-carbon-event/worker-event.macho"
run_linked carbon-worker "$carbon_worker" 'darwinrun event\ndarwinrun event\n' "$libsystem" "30:$BUILD_DIR/carbon.bin"
sed -n '/^space> darwinrun event$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  for _ in 1 2; do printf '%s\n' 'space> darwinrun event' 'Carbon worker event: PASS' 'darwin: process exit 0'; done
  echo 'space> halt')
cp "$BUILD_DIR/carbon.bin" "$BUILD_DIR/carbon-main-only.bin"
dd if=/dev/zero of="$BUILD_DIR/carbon-main-only.bin" bs=1 seek=192 count=4 conv=notrunc status=none
run_linked carbon-worker-legacy "$carbon_worker" 'darwinrun event\n' "$libsystem" "30:$BUILD_DIR/carbon-main-only.bin"
sed -n '/^space> darwinrun event$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun event' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')

if [[ -n ${EXPAT_DIR:-} ]]; then
  cp "$readers/xml-event-file-worker.macho" "$bundle/Contents/MacOS/Reader"
  cmd="darwinrun xml $resources"
  xml_event=("$libsystem" "$xml_foundation" "$xml_objc" "$xml_parser" --bundle-resource Data)
  run_linked xml-event-file "$bundle" "$cmd $resources/Data\n$cmd $resources\n$cmd $resources/Absent\n" \
    "${xml_event[@]}" "30:$BUILD_DIR/carbon.bin" "31:$BUILD_DIR/coreservices.bin"
  sed -n '/^space> darwinrun xml /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
    "space> $cmd $resources/Data" 'XML worker and main: XPath + FSRef + Carbon event parameters: PASS' 'darwin: process exit 0' \
    "space> $cmd $resources" 'darwin: process exit 10' "space> $cmd $resources/Absent" 'darwin: process exit 11' 'space> halt')
  for legacy in carbon coreservices; do
    carbon=carbon; coreservices=coreservices
    if [[ $legacy == carbon ]]; then carbon=carbon-main-only; else coreservices=coreservices-main-only; fi
    run_linked "xml-event-file-old-$legacy" "$bundle" "$cmd $resources/Data\n" \
      "${xml_event[@]}" "30:$BUILD_DIR/$carbon.bin" "31:$BUILD_DIR/$coreservices.bin"
    sed -n '/^space> darwinrun xml /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "space> $cmd $resources/Data" "$worker_denied" 'space> halt')
  done
fi

run_linked key-layout "$SPACE_DIR/fixtures/darwin-key-layout/key-layout.macho" 'darwinrun keys\ndarwinrun keys\n' \
  "$libsystem" "30:$BUILD_DIR/carbon.bin" "31:$BUILD_DIR/coreservices.bin"
[ "$(grep -cxF 'Key layout: PASS' "$SERIAL_LOG")" = 2 ]
[ "$(grep -cxF 'darwin: process exit 0' "$SERIAL_LOG")" = 2 ]
echo 'PASS: macOS client translates display keys using its own keyboard layout tables'

tis="$SPACE_DIR/fixtures/darwin-key-layout/input-source.macho"
tis_pages=("$libsystem" "30:$BUILD_DIR/carbon.bin" "31:$BUILD_DIR/coreservices.bin")
linked_cpu=Nehalem,+rdrand run_linked tis "$tis" 'darwinrun tis\ndarwinrun tis\n' "${tis_pages[@]}" "29:$BUILD_DIR/corefoundation.bin"
tis_ok=('space> darwinrun tis' 'TIS US ANSI layout: PASS' 'darwin: process exit 0')
sed -n '/^space> darwinrun tis$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "${tis_ok[@]}" "${tis_ok[@]}" 'space> halt')
cp "$BUILD_DIR/corefoundation.bin" "$BUILD_DIR/cf-no-tis.bin"
dd if=/dev/zero of="$BUILD_DIR/cf-no-tis.bin" bs=1 seek=$((0x988)) count=4 conv=notrunc status=none
linked_cpu=Nehalem,+rdrand run_linked tis-old-cf "$tis" 'darwinrun tis\n' "${tis_pages[@]}" "29:$BUILD_DIR/cf-no-tis.bin"
sed -n '/^space> darwinrun tis$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun tis' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')

quartz="$SPACE_DIR/fixtures/darwin-quartzcore/quartzcore.macho"
run_linked quartz-missing-foundation "$quartz" 'darwinrun transitions\n' \
  "$libsystem" "24:$BUILD_DIR/libobjc.bin" "33:$BUILD_DIR/quartzcore.bin"
grep -qxF 'darwin: missing runtime dependency: /System/Library/Frameworks/Foundation.framework/Versions/C/Foundation' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
run_linked quartzcore "$quartz" 'darwinrun transitions\ndarwinrun transitions custom\ndarwinrun transitions\n' \
  "$libsystem" "23:$BUILD_DIR/foundation.bin" "24:$BUILD_DIR/libobjc.bin" "33:$BUILD_DIR/quartzcore.bin"
[[ $(grep -cxF 'QuartzCore CATransition: PASS' "$SERIAL_LOG") = 2 && $(grep -cxF 'darwin: process exit 0' "$SERIAL_LOG") = 2 ]]
grep -qxF 'darwin: process exit 127' "$SERIAL_LOG"
echo 'PASS: macOS CATransition factories, independent properties, NSString constants and relaunch'

queue="$SPACE_DIR/fixtures/darwin-iokit/data-queue.macho"
run_linked missing-iokit "$queue" 'darwinrun queue\n' "$libsystem"
grep -qxF 'darwin: missing or invalid provider: /System/Library/Frameworks/IOKit.framework/Versions/A/IOKit' "$SERIAL_LOG"
if grep -qF 'darwin: process exit' "$SERIAL_LOG"; then exit 1; fi
run_linked iokit "$queue" 'darwinrun queue\ndarwinrun queue\n' "$libsystem" "35:$BUILD_DIR/iokit.bin"
[[ $(grep -cxF 'IODataQueue: PASS' "$SERIAL_LOG") = 2 && $(grep -cxF 'darwin: process exit 0' "$SERIAL_LOG") = 2 ]]
echo 'PASS: macOS IOKit queue peek, dequeue, short buffer, discard, wrap and relaunch'

queue_worker="$SPACE_DIR/fixtures/darwin-iokit/worker-queue.macho"
run_linked iokit-worker "$queue_worker" 'darwinrun queue\ndarwinrun queue\n' "$libsystem" "35:$BUILD_DIR/iokit.bin"
sed -n '/^space> darwinrun queue$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(
  for _ in 1 2; do printf '%s\n' 'space> darwinrun queue' 'IODataQueue worker: PASS' 'darwin: process exit 0'; done
  echo 'space> halt')
cp "$BUILD_DIR/iokit.bin" "$BUILD_DIR/iokit-main-only.bin"
dd if=/dev/zero of="$BUILD_DIR/iokit-main-only.bin" bs=1 seek=40 count=4 conv=notrunc status=none
run_linked iokit-worker-legacy "$queue_worker" 'darwinrun queue\n' "$libsystem" "35:$BUILD_DIR/iokit-main-only.bin"
sed -n '/^space> darwinrun queue$/,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  'space> darwinrun queue' 'darwin: unresolved symbol or unsupported fixup' 'space> halt')

# The same plain Foundation graph with an unused, required IOKit load command.
io_cmd='darwinrun probe /unused-iokit.macho'
for variant in missing legacy current; do
  io=(); result=()
  case $variant in
    missing) result=('darwin: missing or invalid provider: /System/Library/Frameworks/IOKit.framework/Versions/A/IOKit');;
    legacy) io=("35:$BUILD_DIR/iokit-main-only.bin"); result=('darwin: unresolved symbol or unsupported fixup');;
    current) io=("35:$BUILD_DIR/iokit.bin"); result=('/unused-iokit.macho' 'Foundation worker and main met in notification callbacks' 'darwin: process exit 0');;
  esac
  run_linked "foundation-unused-iokit-$variant" "$readers/unused-iokit.macho" "$io_cmd\n" "${foundation[@]}" ${io[@]+"${io[@]}"}
  sed -n '/^space> darwinrun probe /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' "space> $io_cmd" "${result[@]}" 'space> halt')
done

# No OSA service is bound. A real bundle file and a missing file must give
# different diagnostics, even when ARC writes back repeatedly through a pool.
cp "$SPACE_DIR/fixtures/darwin-applescript/client.macho" "$bundle/Contents/MacOS/Reader"
run_linked applescript "$bundle" "darwinrun probe $resources/Data\n" \
  "${foundation[@]}" "29:$BUILD_DIR/corefoundation.bin" --bundle-resource Data
sed -n '/^space> darwinrun probe /,/^space> halt$/p' "$SERIAL_LOG" | cmp - <(printf '%s\n' \
  "space> darwinrun probe $resources/Data" 'NSAppleScript: independent source, missing file and unavailable component PASS' \
  'darwin: process exit 0' 'space> halt')
