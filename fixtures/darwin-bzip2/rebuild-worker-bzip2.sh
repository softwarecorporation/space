#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild-worker-bzip2.sh /path/to/MacOSX10.12.sdk output-directory [xml]}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

includes=()
if [[ ! -f $sdk/usr/include/bzlib.h ]]; then
    header="${BZIP2_DIR:?SDK lacks bzlib.h; set BZIP2_DIR to the bzip2 1.0.8 checkout}/bzlib.h"
    echo "6ac62e811669598ee30c9e1c379b9e627f6ff17a5a3dc1e0b4fa8b8ea75e580d  $header" | sha256sum -c -
    includes=(-I"$(dirname "$header")")
fi
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" "${includes[@]}" \
    -std=c11 -fblocks -Os -Wall -Wextra -Werror -fno-stack-protector \
    -c "$here/worker-bzip2.c" -o "$out/worker-bzip2.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/worker-bzip2.o" -lSystem -lbz2 -o "$out/worker-bzip2.macho"
cmp "$out/worker-bzip2.macho" "$here/worker-bzip2.macho"

[[ ${3:-} == xml ]] || exit 0
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" "${includes[@]}" -DXML_BZIP2 \
    -fblocks -fno-objc-arc -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls \
    -fno-stack-protector -Os -Wall -Wextra -Werror -c "$here/../darwin-foundation-worker/xml-worker.m" -o "$out/xml-bzip2.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/xml-bzip2.o" -lobjc -framework Foundation -lSystem -lbz2 -o "$out/xml-bzip2.macho"
cmp "$out/xml-bzip2.macho" "$here/xml-bzip2.macho"
