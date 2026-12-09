#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
cc=(clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fblocks
    -fno-objc-exceptions -fno-stack-protector -Wall -Wextra -Werror)
"${cc[@]}" -fobjc-arc -c "$here/arc.m" -o "$out/arc.o"
"${cc[@]}" -fno-objc-arc -fobjc-weak -c "$here/main.m" -o "$out/main.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/main.o" "$out/arc.o" -lobjc -lSystem -o "$out/object-ivar.macho"
cmp "$here/object-ivar.macho" "$out/object-ivar.macho"
