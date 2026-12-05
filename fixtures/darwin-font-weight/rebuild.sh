#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

clang-19 -target x86_64-apple-macos10.10 -isysroot "$sdk" -fno-objc-arc \
    -Os -fno-stack-protector -Wall -Wextra -Werror \
    -c "$here/font-weight.m" -o "$out/font-weight.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.10 10.12 -syslibroot "$sdk" \
    "$out/font-weight.o" -framework AppKit -lSystem -o "$out/font-weight.macho"
cmp "$out/font-weight.macho" "$here/font-weight.macho"
