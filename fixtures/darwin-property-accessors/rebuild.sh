#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?MacOSX10.12.sdk} out=${2:?output directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
cc=(clang-19 -isysroot "$sdk" -Os -fno-objc-arc -fno-objc-exceptions -fblocks
    -fno-stack-protector -Wall -Wextra -Werror)
"${cc[@]}" -target x86_64-apple-macos10.7 -c "$here/legacy.m" -o "$out/legacy.o"
"${cc[@]}" -target x86_64-apple-macos10.12 -c "$here/main.m" -o "$out/main.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/main.o" "$out/legacy.o" -lobjc -lSystem -o "$out/accessors.macho"
cmp "$here/accessors.macho" "$out/accessors.macho"
