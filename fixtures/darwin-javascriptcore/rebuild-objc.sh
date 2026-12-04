#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild-objc.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O0 -fno-objc-arc \
    -fno-objc-convert-messages-to-runtime-calls -Wall -Wextra -Werror \
    -c "$here/javascriptcore-objc.m" -o "$out/javascriptcore-objc.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/javascriptcore-objc.o" -framework CoreFoundation -framework JavaScriptCore \
    -lobjc -framework Foundation -lSystem -o "$out/javascriptcore-objc.macho"
cmp "$out/javascriptcore-objc.macho" "$here/javascriptcore-objc.macho"
