#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

for name in assertion-handler substitution; do
  clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
    -fno-objc-arc -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -fmacro-prefix-map="$here/"= -c "$here/$name.m" -o "$out/$name.o"
  ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/$name.o" -lobjc -framework Foundation -framework CoreFoundation \
    -lSystem -o "$out/$name.macho"
  cmp "$out/$name.macho" "$here/$name.macho"
done
