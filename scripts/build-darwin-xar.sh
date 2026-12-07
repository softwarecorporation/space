#!/usr/bin/env bash
set -euo pipefail
if (($# != 1)); then
    echo "usage: EXPAT_DIR=... ZLIB_DIR=... MBEDTLS_DIR=... $0 OUTPUT.bin" >&2; exit 2
fi
expat=$(realpath "${EXPAT_DIR:?set EXPAT_DIR to a libexpat checkout}")
zlib=$(realpath "${ZLIB_DIR:?set ZLIB_DIR to a zlib checkout}")
mbedtls=$(realpath "${MBEDTLS_DIR:?set MBEDTLS_DIR to an mbedtls checkout}")
out=$(realpath -m "$1")
src=$(cd "$(dirname "$0")/../services/darwin-xar" && pwd)
cc=${CLANG:-clang}
mkdir -p "$(dirname "$out")"
build=$(mktemp -d "$(dirname "$out")/xar-build.XXXXXXXX")
trap 'rm -rf -- "$build"' EXIT
cd "$build"
export LC_ALL=C TMPDIR=$build
mkdir expat zlib mbedtls
git -C "$expat" archive a76b1174c1ea52abb639a4c69d52b630a8a106a2 expat/lib expat/COPYING | tar -x -C expat
git -C "$zlib" archive da607da739fa6047df13e66a2af6b8bec7c2a498 | tar -x -C zlib
git -C "$mbedtls" archive 2fc8413bfcb51354c8e679141b17b3f1a5942561 LICENSE include library/common.h library/sha1.c | tar -x -C mbedtls
flags=(-target x86_64-linux-gnu -std=c11 -Os -ffreestanding -fno-pic
       -ffunction-sections -fdata-sections -fno-stack-protector -mno-red-zone
       -fno-unwind-tables -fno-asynchronous-unwind-tables -DNDEBUG -DNO_GZIP
       '-DMBEDTLS_CONFIG_FILE="mbedtls_config.h"' -I"$src" -I"$src/../darwin-xml" -Iexpat/expat/lib -Izlib -Imbedtls/include)
for name in xmlparse xmlrole xmltok xcs; do
    "$cc" "${flags[@]}" -c "expat/expat/lib/$name.c" -o "$name.o"
done
for name in adler32 inflate inffast inftrees uncompr zutil; do
    "$cc" "${flags[@]}" -c "zlib/$name.c" -o "$name.o"
done
"$cc" "${flags[@]}" -c mbedtls/library/sha1.c -o sha1.o
for name in runtime libsystem reader; do
    "$cc" "${flags[@]}" -Wall -Wextra -Werror -c "$src/$name.c" -o "$name.o"
done
"$cc" "${flags[@]}" -Wall -Wextra -Werror -c "$src/../darwin-xml/parser-runtime.c" -o parser-runtime.o
"$cc" -target x86_64-linux-gnu -c "$src/provider.S" -o entries.o
ld.bfd --gc-sections --orphan-handling=error --build-id=none -T "$src/provider.ld" *.o -o image.elf
objcopy -O binary -j .header -j .text -j .rodata image.elf image.bin
size -A -x image.elf >&2
mv image.bin "$out"
