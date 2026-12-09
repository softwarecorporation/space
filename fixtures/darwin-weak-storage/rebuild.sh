#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?MacOSX10.12.sdk} out=${2:?output directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
cc=(clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fblocks
    -fno-objc-exceptions -fno-stack-protector -Wall -Wextra -Werror)
"${cc[@]}" -fobjc-arc -c "$here/weak.m" -o "$out/weak.o"
"${cc[@]}" -fno-objc-arc -c "$here/main.m" -o "$out/main.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/main.o" "$out/weak.o" -lobjc -lSystem -o "$out/weak-storage.macho"
cmp "$out/weak-storage.macho" "$here/weak-storage.macho"
