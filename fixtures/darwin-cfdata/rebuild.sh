#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror -fno-stack-protector \
    -c "$here/cfdata.c" -o "$out/cfdata.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/cfdata.o" -framework ApplicationServices -framework CoreFoundation -lSystem \
    -o "$out/cfdata.macho"
cmp "$out/cfdata.macho" "$here/cfdata.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror -fno-stack-protector \
    -c "$here/slot-reuse.c" -o "$out/slot-reuse.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" -no_implicit_dylibs \
    "$out/slot-reuse.o" -framework CoreFoundation -framework ApplicationServices -framework Security -lSystem \
    -o "$out/slot-reuse.macho"
cmp "$out/slot-reuse.macho" "$here/slot-reuse.macho"
