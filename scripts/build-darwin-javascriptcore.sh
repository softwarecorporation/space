#!/usr/bin/env bash
# Build a flat guest provider; no native host library is linked into the image.
set -euo pipefail
if (($# != 2)); then
    echo "usage: $0 MQUICKJS_GIT_DIRECTORY OUTPUT.bin" >&2; exit 2
fi
engine=$(realpath "$1")
out=$(realpath -m "$2")
src=$(cd "$(dirname "$0")/../services/darwin-javascriptcore" && pwd)
pin=7dbcb772e3370951dda120de9ce38a749b5ca6eb
cc=${CLANG:-clang}
mkdir -p "$(dirname "$out")"
build=$(mktemp -d "$(dirname "$out")/jsc-build.XXXXXXXX")
trap 'rm -rf -- "$build"' EXIT
cd "$build"
export LC_ALL=C TMPDIR=$build
git -C "$engine" archive "$pin" | tar -x
"$cc" -O2 -I. "$src/globals.c" mquickjs_build.c -o gen
./gen -m64 -a > mquickjs_atom.h
./gen -m64 > rom.h

flags=(-target x86_64-linux-gnu -std=gnu11 -Os -ffreestanding -fno-pic
       -ffunction-sections -fdata-sections -fno-stack-protector -mno-red-zone
       -fno-unwind-tables -fno-asynchronous-unwind-tables -fno-math-errno
       -DNDEBUG= -I. -I"$src")
"$cc" "${flags[@]}" -c "$src/engine.c" -o engine.o
for file in dtoa libm cutils; do
    "$cc" "${flags[@]}" -c "$file.c" -o "$file.o"
done
for file in provider support objc; do
    "$cc" "${flags[@]}" -Wall -Wextra -Werror -c "$src/$file.c" -o "$file.o"
done
# Include the distinct source-level notices as well as the engine's LICENSE.
awk 'BEGIN { RS="\\*/" } /Copyright/ { sub(/^.*\/\*/, "/*"); if (!seen[$0]++) print $0 "*/" }' \
    cutils.c dtoa.c libm.c > source-notices
"$cc" -target x86_64-linux-gnu -c "$src/provider.S" -o entries.o
ld.bfd --gc-sections --orphan-handling=error --build-id=none -T "$src/provider.ld" *.o -o image.elf
objcopy -O binary -j .header -j .text -j .rodata image.elf image.bin
size -A -x image.elf >&2
mv image.bin "$out"
