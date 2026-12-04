#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O0 -fno-objc-arc \
    -fno-objc-convert-messages-to-runtime-calls -Wall -Wextra -Werror \
    -c "$here/quartzcore.m" -o "$out/quartzcore.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/quartzcore.o" -framework QuartzCore -lobjc -lSystem -o "$out/quartzcore.macho"
cmp "$out/quartzcore.macho" "$here/quartzcore.macho"
