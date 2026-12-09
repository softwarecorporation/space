#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fblocks -fno-objc-arc \
    -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -O2 -Wall -Wextra -Werror -c "$here/main-bundle.m" -o "$out/main-bundle.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/main-bundle.o" -lobjc -framework Foundation -lSystem -o "$out/main-bundle.macho"
cmp "$out/main-bundle.macho" "$here/main-bundle.macho"
