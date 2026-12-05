#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-objc-arc \
    -O2 -Wall -Wextra -Werror -c "$here/app-notifications.m" -o "$out/app-notifications.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/app-notifications.o" -framework AppKit -lobjc -lSystem -o "$out/app-notifications.macho"
cmp "$out/app-notifications.macho" "$here/app-notifications.macho"
