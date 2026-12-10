#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?MacOSX10.12.sdk} out=${2:?output directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
cflags=(-target x86_64-apple-macos10.12 -isysroot "$sdk" -fblocks -fno-objc-exceptions
        -fno-stack-protector -Os -Wall -Wextra -Werror)
clang-19 "${cflags[@]}" -fobjc-arc -c "$here/producer.m" -o "$out/producer.o"
clang-19 "${cflags[@]}" -fno-objc-arc -c "$here/ownership.m" -o "$out/ownership.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/ownership.o" "$out/producer.o" -lobjc -lSystem -o "$out/ownership.macho"
cmp "$here/ownership.macho" "$out/ownership.macho"

clang-19 "${cflags[@]}" -fno-objc-arc -fno-objc-convert-messages-to-runtime-calls \
    -c "$here/graphical-pools.m" -o "$out/graphical-pools.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/graphical-pools.o" -lobjc -needed_framework AppKit -lSystem -o "$out/graphical-pools.macho"
cmp "$here/graphical-pools.macho" "$out/graphical-pools.macho"
