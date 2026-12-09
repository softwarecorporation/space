#!/usr/bin/env bash
set -euo pipefail
here=$(dirname "$(realpath "$0")")
sdk=${1:?usage: bash rebuild-xml-worker.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fblocks -fno-objc-arc -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls \
    -fno-stack-protector -c "$here/xml-worker.m" -o "$out/xml-worker.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/xml-worker.o" -no_implicit_dylibs -lobjc -framework Foundation -lSystem \
    -framework AppKit -framework WebKit -o "$out/xml-worker.macho"
cmp "$out/xml-worker.macho" "$here/xml-worker.macho"
