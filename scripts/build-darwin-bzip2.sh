#!/usr/bin/env bash
set -euo pipefail
if (($# != 2)); then
    echo "usage: $0 BZIP2_GIT_DIRECTORY OUTPUT.bin" >&2; exit 2
fi
upstream=$(realpath "$1")
out=$(realpath -m "$2")
src=$(cd "$(dirname "$0")/../services/darwin-bzip2" && pwd)
pin=6a8690fc8d26c815e798c588f796eabe9d684cf0
cc=${CLANG:-clang}
mkdir -p "$(dirname "$out")"
build=$(mktemp -d "$(dirname "$out")/bz2-build.XXXXXXXX")
trap 'rm -rf -- "$build"' EXIT
cd "$build"
export LC_ALL=C TMPDIR=$build
git -C "$upstream" archive "$pin" | tar -x
flags=(-target x86_64-linux-gnu -std=c11 -Os -ffreestanding -fno-pic
       -ffunction-sections -fdata-sections -fno-stack-protector -mno-red-zone
       -fno-unwind-tables -fno-asynchronous-unwind-tables -DBZ_NO_STDIO -I.)
for file in bzlib decompress huffman crctable randtable; do
    "$cc" "${flags[@]}" -c "$file.c" -o "$file.o"
done
"$cc" "${flags[@]}" -Wall -Wextra -Werror -c "$src/provider.c" -o provider.o
"$cc" -target x86_64-linux-gnu -c "$src/provider.S" -o entries.o
ld.bfd --gc-sections --orphan-handling=error --build-id=none -T "$src/provider.ld" *.o -o image.elf
objcopy -O binary -j .header -j .text -j .rodata image.elf image.bin
size -A -x image.elf >&2
mv image.bin "$out"
