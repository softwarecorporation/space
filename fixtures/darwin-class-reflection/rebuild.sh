#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fobjc-arc \
    -fno-stack-protector -O2 -Wall -Wextra -Werror \
    -c "$here/class-reflection.m" -o "$out/class-reflection.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    --icf=all "$out/class-reflection.o" -lobjc -lSystem -o "$out/class-reflection.macho"
cmp "$out/class-reflection.macho" "$here/class-reflection.macho"
