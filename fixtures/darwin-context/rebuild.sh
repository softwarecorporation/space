#!/usr/bin/env bash
set -euo pipefail
sdk=$(realpath "${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}")
mkdir -p "${2:?missing output-directory}"
out=$(realpath "$2")
cd "$(dirname "$0")/../.."
# The assertion includes __FILE__; use the same relative source path on every host.
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fstack-protector-strong -c fixtures/darwin-context/context.c -o "$out/context.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/context.o" -lSystem -o "$out/context.macho"
cmp "$out/context.macho" fixtures/darwin-context/context.macho
