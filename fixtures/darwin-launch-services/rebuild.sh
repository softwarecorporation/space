#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -Wno-deprecated-declarations -fno-objc-arc -fno-objc-exceptions -fno-stack-protector \
    -c "$here/kinds.m" -o "$out/kinds.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/kinds.o" -lobjc -framework Foundation -framework CoreFoundation -framework CoreServices \
    -lSystem -o "$out/kinds.macho"
cmp "$out/kinds.macho" "$here/kinds.macho"
