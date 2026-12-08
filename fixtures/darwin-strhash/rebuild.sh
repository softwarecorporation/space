#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -std=c11 -fblocks -Os \
    -Wall -Wextra -Werror -fno-stack-protector -c "$here/cache.c" -o "$out/cache.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/cache.o" -lSystem -o "$out/cache.macho"
cmp "$out/cache.macho" "$here/cache.macho"
