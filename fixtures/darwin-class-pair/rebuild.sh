#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-objc-arc \
    -fno-objc-convert-messages-to-runtime-calls -DOBJC_OLD_DISPATCH_PROTOTYPES=0 -O2 -Wall -Wextra -Werror \
    -c "$here/class-pair.m" -o "$out/class-pair.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/class-pair.o" -lobjc -lSystem -o "$out/class-pair.macho"
cmp "$out/class-pair.macho" "$here/class-pair.macho"
