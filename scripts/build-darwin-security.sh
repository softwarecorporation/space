#!/usr/bin/env bash
set -euo pipefail
if (($# != 1)); then
    echo "usage: MBEDTLS_DIR=... $0 OUTPUT.bin" >&2; exit 2
fi
mbedtls=$(realpath "${MBEDTLS_DIR:?set MBEDTLS_DIR to an mbedtls checkout}")
out=$(realpath -m "$1")
src=$(cd "$(dirname "$0")/../services/darwin-security" && pwd)
cc=${CLANG:-clang}
mkdir -p "$(dirname "$out")"
build=$(mktemp -d "$(dirname "$out")/security-build.XXXXXXXX")
trap 'rm -rf -- "$build"' EXIT
cd "$build"
export LC_ALL=C TMPDIR=$build
mkdir mbedtls
git -C "$mbedtls" archive 2fc8413bfcb51354c8e679141b17b3f1a5942561 LICENSE include library/common.h library/sha1.c | tar -x -C mbedtls
flags=(-target x86_64-linux-gnu -std=c11 -Os -ffreestanding -fno-pic
       -ffunction-sections -fdata-sections -fno-stack-protector -mno-red-zone
       -fno-unwind-tables -fno-asynchronous-unwind-tables
       '-DMBEDTLS_CONFIG_FILE="mbedtls_config.h"' -I"$src" -Imbedtls/include)
"$cc" "${flags[@]}" -c mbedtls/library/sha1.c -o sha1.o
"$cc" "${flags[@]}" -Wall -Wextra -Werror -c "$src/transform.c" -o transform.o
"$cc" "${flags[@]}" -Wall -Wextra -Werror -c "$src/authorization.c" -o authorization.o
"${NASM:-nasm}" -I "$src/../" -f elf64 "$src/provider.asm" -o entries.o
ld.bfd --gc-sections --orphan-handling=error --build-id=none -T "$src/provider.ld" *.o -o image.elf
objcopy -O binary -j .header -j .text -j .rodata image.elf image.bin
size -A -x image.elf >&2
mv image.bin "$out"
