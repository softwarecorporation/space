#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-objc-arc \
    -O2 -Wall -Wextra -Werror -c "$here/objc.m" -o "$out/objc.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/objc.o" -framework Foundation -lobjc -lSystem -o "$out/objc.macho"
cmp "$out/objc.macho" "$here/objc.macho"
