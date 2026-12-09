#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk out}
out=${2:?missing output directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
  -fno-objc-arc -fno-stack-protector -c "$here/text-keys.m" -o "$out/text-keys.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
  "$out/text-keys.o" -framework AppKit -lobjc -lSystem -o "$out/text-keys.macho"
cmp "$out/text-keys.macho" "$here/text-keys.macho"
