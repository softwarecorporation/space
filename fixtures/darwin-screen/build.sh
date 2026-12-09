#!/usr/bin/env bash
set -euo pipefail
sdk=$(realpath "${1:?usage: build.sh MacOSX10.12.sdk out}"); out=$(realpath -m "${2:?}")
here=$(dirname "$(realpath "$0")"); mkdir -p "$out"; export TMPDIR="$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
  -fno-objc-arc -fno-stack-protector -c "$here/client.m" -o "$out/screen.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
  "$out/screen.o" -framework AppKit -framework Foundation -lobjc -lSystem -o "$out/screen.macho"
