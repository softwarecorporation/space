#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror -fno-stack-protector -fno-objc-arc \
    -c "$here/digest.m" -o "$out/digest.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/digest.o" -framework Security -framework CoreFoundation -lSystem -lobjc -o "$out/digest.macho"
cmp "$out/digest.macho" "$here/digest.macho"
