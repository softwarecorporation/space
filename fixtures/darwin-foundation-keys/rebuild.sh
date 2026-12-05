#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-objc-arc \
    -Os -fno-stack-protector -Wall -Wextra -Werror \
    -c "$here/foundation-keys.m" -o "$out/foundation-keys.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/foundation-keys.o" -framework Foundation -lobjc -lSystem -o "$out/foundation-keys.macho"
cmp "$out/foundation-keys.macho" "$here/foundation-keys.macho"
