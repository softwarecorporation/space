#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -O2 -Wall -Wextra -Werror -target x86_64-apple-macos10.12 -isysroot "$sdk" \
    -c "$here/geometry.c" -o "$out/geometry.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/geometry.o" -framework CoreGraphics -lSystem -o "$out/geometry.macho"
nasm -f bin "$here/../../services/darwin-coregraphics.asm" -o "$out/coregraphics.bin"
cmp "$out/geometry.macho" "$here/geometry.macho"
