#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -c "$here/key-layout.c" -o "$out/key-layout.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/key-layout.o" -framework CoreServices -framework Carbon -lSystem -o "$out/key-layout.macho"
llvm-objdump-19 --macho --bind --lazy-bind "$out/key-layout.macho" | \
    awk '$1 == "__DATA" {print $(NF-1), $NF}' | LC_ALL=C sort | cmp - <(printf '%s\n' \
    'Carbon _LMGetKbdType' 'CoreServices _UCKeyTranslate' 'libSystem _puts' 'libSystem dyld_stub_binder')
cmp "$out/key-layout.macho" "$here/key-layout.macho"
