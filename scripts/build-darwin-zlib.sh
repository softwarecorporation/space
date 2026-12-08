#!/usr/bin/env bash
set -euo pipefail
if (($# != 1)); then
    echo "usage: ZLIB_DIR=... $0 OUTPUT.bin" >&2; exit 2
fi
upstream=$(realpath "${ZLIB_DIR:?set ZLIB_DIR to a zlib checkout}")
pin=da607da739fa6047df13e66a2af6b8bec7c2a498
out=$(realpath -m "$1")
src=$(cd "$(dirname "$0")/../services/darwin-zlib" && pwd)
cc=${CLANG:-clang}
mkdir -p "$(dirname "$out")"
build=$(mktemp -d "$(dirname "$out")/zlib-build.XXXXXXXX")
trap 'rm -rf -- "$build"' EXIT
cd "$build"
export LC_ALL=C TMPDIR=$build
git -C "$upstream" archive "$pin" LICENSE adler32.c crc32.{c,h} zutil.{c,h} zlib.h zconf.h \
    inflate.{c,h} inffast.{c,h} inftrees.{c,h} inffixed.h | tar -x

# Z_SOLO needs no system headers. Select the word types for the x86-64 LP64 ABI.
flags=(-target x86_64-unknown-none -std=c11 -Os -ffreestanding -nostdinc -fno-pic
       -ffunction-sections -fdata-sections -fno-stack-protector -mno-red-zone
       -fno-unwind-tables -fno-asynchronous-unwind-tables -DZ_SOLO
       -DZ_U4=unsigned '-DZ_U8=unsigned long')
for file in zutil crc32 adler32 inflate inffast inftrees; do
    "$cc" "${flags[@]}" -c "$file.c" -o "$file.o"
done
"$cc" "${flags[@]}" -isystem "$("$cc" -print-resource-dir)/include" -I. -c "$src/inflate-init.c" -o init.o
"$cc" -target x86_64-unknown-none -c "$src/provider.S" -o entries.o
ld.bfd --gc-sections --orphan-handling=error --build-id=none -T "$src/provider.ld" *.o -o image.elf
objcopy -O binary -j .header -j .text -j .rodata image.elf image.bin
size -A -x image.elf >&2
mv image.bin "$out"
