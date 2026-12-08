#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild-worker.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -std=c11 -fblocks -Os \
    -Wall -Wextra -Werror -fno-stack-protector -c "$here/worker.c" -o "$out/worker.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/worker.o" -framework JavaScriptCore -lSystem -o "$out/worker.macho"
cmp "$out/worker.macho" "$here/worker.macho"
