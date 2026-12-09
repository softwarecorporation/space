#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -std=c++11 \
    -fno-objc-arc -fno-exceptions -fno-rtti -O2 -Wall -Wextra -Werror \
    -c "$here/construct-instance.mm" -o "$out/construct-instance.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/construct-instance.o" -lobjc -lSystem -o "$out/construct-instance.macho"
cmp "$out/construct-instance.macho" "$here/construct-instance.macho"
