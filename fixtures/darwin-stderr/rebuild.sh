#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fno-builtin -Wall -Wextra -Werror \
    -c "$here/stderr.c" -o "$out/stderr.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/stderr.o" -lSystem -o "$out/stderr.macho"
cmp "$out/stderr.macho" "$here/stderr.macho"
