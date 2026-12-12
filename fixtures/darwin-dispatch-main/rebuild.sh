#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fblocks -Os -Wall -Wextra -Werror \
    -c "$here/dispatch-main.c" -o "$out/dispatch-main.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/dispatch-main.o" -lSystem -o "$out/dispatch-main.macho"
cmp "$out/dispatch-main.macho" "$here/dispatch-main.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fblocks -Os -Wall -Wextra -Werror \
    -fno-objc-arc -c "$here/operations.m" -o "$out/operations.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/operations.o" -framework Foundation -lobjc -lSystem -o "$out/operations.macho"
cmp "$out/operations.macho" "$here/operations.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fblocks -Os -Wall -Wextra -Werror \
    -c "$here/serial.c" -o "$out/serial.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/serial.o" -lSystem -o "$out/serial.macho"
cmp "$out/serial.macho" "$here/serial.macho"
