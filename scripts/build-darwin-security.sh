#!/usr/bin/env bash
set -euo pipefail
if (($# < 1 || $# > 2)); then
    echo "usage: MBEDTLS_DIR=... $0 security.bin [commoncrypto.bin]" >&2; exit 2
fi
mbedtls=$(realpath "${MBEDTLS_DIR:?set MBEDTLS_DIR to an mbedtls checkout}")
out=$(realpath -m "$1")
commoncrypto=
if (($# == 2)); then commoncrypto=$(realpath -m "$2"); fi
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
"$cc" "${flags[@]}" -Wall -Wextra -Werror -c "$src/mbedtls_runtime.c" -o runtime.o
"$cc" "${flags[@]}" -Wall -Wextra -Werror -c "$src/transform.c" -o transform.o
"$cc" "${flags[@]}" -Wall -Wextra -Werror -c "$src/authorization.c" -o authorization.o
"$cc" "${flags[@]}" -Wall -Wextra -Werror -c "$src/static-code.c" -o static-code.o
"$cc" "${flags[@]}" -Wall -Wextra -Werror -c "$src/designated.c" -o designated.o
"${NASM:-nasm}" -I "$src/../" -f elf64 "$src/provider.asm" -o entries.o
link_image() {
    local base=$1 output=$2; shift 2
    ld.bfd --gc-sections --orphan-handling=error --build-id=none --defsym "provider_base=$base" \
        -T "$src/provider.ld" "$@" sha1.o runtime.o -o image.elf
    objcopy -O binary -j .header -j .text -j .rodata image.elf image.bin
    size -A -x image.elf >&2
    mv image.bin "$output"
}
link_image 0x500ae000 "$out" entries.o transform.o authorization.o static-code.o designated.o
if [[ -n $commoncrypto ]]; then
    common="$src/../darwin-commoncrypto"
    "$cc" "${flags[@]}" -Wall -Wextra -Werror -c "$common/sha1.c" -o digest.o
    "${NASM:-nasm}" -f elf64 "$common/provider.asm" -o common.o
    link_image 0x500c0000 "$commoncrypto" common.o digest.o
fi
