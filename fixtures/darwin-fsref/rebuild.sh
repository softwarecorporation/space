#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -Wno-deprecated-declarations -fno-stack-protector -c "$here/fsref.c" -o "$out/fsref.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/fsref.o" -framework CoreServices -framework CoreFoundation -lSystem -o "$out/fsref.macho"
cmp "$out/fsref.macho" "$here/fsref.macho"
