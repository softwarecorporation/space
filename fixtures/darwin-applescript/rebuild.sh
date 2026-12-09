#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk out}
out=${2:?missing output directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
  -fno-objc-arc -fno-stack-protector -c "$here/client.m" -o "$out/client.o"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
  -fobjc-arc -fno-stack-protector -c "$here/arc.m" -o "$out/arc.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
  "$out/client.o" "$out/arc.o" -framework Foundation -framework CoreFoundation -lobjc -lSystem -o "$out/client.macho"
cmp "$out/client.macho" "$here/client.macho"
