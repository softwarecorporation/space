#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk out}
out=${2:?missing output directory}
here=$(realpath "$(dirname "$0")")  # each fixture links to this recipe
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
  -fno-objc-arc -fno-stack-protector -c "$here/client.m" -o "$out/client.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
  "$out/client.o" -framework AppKit -lobjc -lSystem -o "$out/client.macho"
cmp "$out/client.macho" "$here/client.macho"
