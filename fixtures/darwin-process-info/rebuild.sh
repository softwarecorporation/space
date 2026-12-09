#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
    -fno-objc-arc -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -c "$here/process-info.m" -o "$out/process-info.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/process-info.o" -lobjc -framework Foundation -lSystem -o "$out/process-info.macho"
cmp "$out/process-info.macho" "$here/process-info.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -std=c11 -fblocks -Os -Wall -Wextra -Werror \
    -fno-stack-protector -c "$here/waitpid.c" -o "$out/waitpid.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/waitpid.o" -lSystem -o "$out/waitpid.macho"
cmp "$out/waitpid.macho" "$here/waitpid.macho"
