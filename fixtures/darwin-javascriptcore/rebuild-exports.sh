#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild-exports.sh MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fblocks -fno-objc-arc \
    -fno-objc-exceptions -fno-stack-protector -fno-objc-convert-messages-to-runtime-calls \
    -Wall -Wextra -Werror -c "$here/exports.m" -o "$out/exports.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/exports.o" -framework CoreFoundation -framework JavaScriptCore -lobjc -framework Foundation \
    -lSystem -o "$out/exports.macho"
cmp "$out/exports.macho" "$here/exports.macho"
