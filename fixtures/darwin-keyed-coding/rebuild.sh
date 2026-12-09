#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")"); mkdir -p "$out"; export TMPDIR="$(realpath "$out")"
xxd -i -n apple "$here/apple.bplist" | sed 's/^unsigned/static const unsigned/; /apple_len =/d' > "$out/apple.inc"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -I "$out" -O2 -Wall -Wextra -Werror \
  -fno-objc-arc -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector -c "$here/client.m" -o "$out/client.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
  "$out/client.o" -lobjc -framework Foundation -framework CoreFoundation -lSystem -o "$out/client.macho"
cmp "$out/client.macho" "$here/client.macho"
