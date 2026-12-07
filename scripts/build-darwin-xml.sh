#!/usr/bin/env bash
set -euo pipefail
if (($# != 1)); then
    echo "usage: EXPAT_DIR=... $0 OUTPUT.bin" >&2; exit 2
fi
expat=$(realpath "${EXPAT_DIR:?set EXPAT_DIR to a libexpat checkout}")
out=$(realpath -m "$1")
src=$(cd "$(dirname "$0")/../services/darwin-xml" && pwd)
cc=${CLANG:-clang}
mkdir -p "$(dirname "$out")"
build=$(mktemp -d "$(dirname "$out")/xml-build.XXXXXXXX")
trap 'rm -rf -- "$build"' EXIT
cd "$build"
export LC_ALL=C TMPDIR=$build
git -C "$expat" archive a76b1174c1ea52abb639a4c69d52b630a8a106a2 expat/lib expat/COPYING | tar -x
flags=(-target x86_64-linux-gnu -std=c11 -Os -ffreestanding -fno-pic
       -ffunction-sections -fdata-sections -fno-stack-protector -mno-red-zone
       -fno-unwind-tables -fno-asynchronous-unwind-tables -DNDEBUG -DXML_NS
       -I"$src" -Iexpat/lib)
for name in xmlparse xmlrole xmltok xcs; do
    "$cc" "${flags[@]}" -c "expat/lib/$name.c" -o "$name.o"
done
for name in parser-runtime parse; do
    "$cc" "${flags[@]}" -Wall -Wextra -Werror -c "$src/$name.c" -o "$name.o"
done
"$cc" -target x86_64-linux-gnu -c "$src/provider.S" -o entries.o
ld.bfd --gc-sections --orphan-handling=error --build-id=none -T "$src/provider.ld" *.o -o image.elf
objcopy -O binary -j .header -j .text -j .rodata image.elf image.bin
size -A -x image.elf >&2
mv image.bin "$out"
