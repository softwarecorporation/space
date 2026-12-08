#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
flags=(-target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror -fno-stack-protector)
clang-19 "${flags[@]}" -ffreestanding -c "$here/../../services/darwin-nib-reader.c" -o "$out/reader.o"
clang-19 "${flags[@]}" -fno-objc-arc -c "$here/client.m" -o "$out/client.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/client.o" "$out/reader.o" -lobjc -framework AppKit -framework Foundation -lSystem -o "$out/nib.macho"
cmp "$out/nib.macho" "$here/nib.macho"
