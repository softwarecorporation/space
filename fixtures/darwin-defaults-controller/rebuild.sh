#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
image="$out/defaults-controller.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
    -fno-objc-arc -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -c "$here/defaults-controller.m" -o "$out/defaults-controller.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/defaults-controller.o" -framework AppKit -lobjc -framework Foundation -framework CoreFoundation \
    -lSystem -o "$image"
cmp "$image" "$here/defaults-controller.macho"
