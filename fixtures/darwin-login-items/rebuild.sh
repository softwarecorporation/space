#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
    -Wno-deprecated-declarations -fobjc-arc -fno-stack-protector \
    -c "$here/login-items.m" -o "$out/login-items.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/login-items.o" -framework CoreServices -framework CoreFoundation -framework Foundation \
    -lobjc -lSystem -o "$out/login-items.macho"
cmp "$out/login-items.macho" "$here/login-items.macho"
