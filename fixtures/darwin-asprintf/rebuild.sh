#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -c "$here/asprintf.c" -o "$out/asprintf.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/asprintf.o" -lSystem -o "$out/asprintf.macho"
cmp "$out/asprintf.macho" "$here/asprintf.macho"
