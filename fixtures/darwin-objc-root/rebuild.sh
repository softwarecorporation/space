#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-objc-arc \
    -fno-objc-convert-messages-to-runtime-calls -O2 -Wall -Wextra -Werror \
    -c "$here/root.m" -o "$out/root.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/root.o" -lobjc -lSystem -o "$out/root.macho"
cmp "$out/root.macho" "$here/root.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-objc-arc -fobjc-weak \
    -fobjc-runtime=macosx-10.7 -fno-objc-convert-messages-to-runtime-calls -fno-objc-exceptions -fno-stack-protector \
    -O2 -Wall -Wextra -Werror -c "$here/graphical.m" -o "$out/graphical.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/graphical.o" -lobjc -framework AppKit -framework Foundation -framework CoreFoundation \
    -lSystem -o "$out/graphical.macho"
cmp "$out/graphical.macho" "$here/graphical.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-stack-protector -Os \
    -Wall -Wextra -Werror -c "$here/graphical-heap.c" -o "$out/graphical-heap.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/graphical-heap.o" -needed_framework AppKit -lSystem -o "$out/graphical-heap.macho"
cmp "$out/graphical-heap.macho" "$here/graphical-heap.macho"
