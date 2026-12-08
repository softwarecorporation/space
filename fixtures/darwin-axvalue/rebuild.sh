#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
    -c "$here/axvalue.c" -o "$out/axvalue.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" -no_implicit_dylibs \
    "$out/axvalue.o" -framework CoreFoundation -framework ApplicationServices -lSystem \
    -o "$out/axvalue.macho"
llvm-objdump-19 --macho --lazy-bind "$out/axvalue.macho" > "$out/bindings.txt"
grep -Eq '__la_symbol_ptr .* ApplicationServices +_CGWindowLevelForKey$' "$out/bindings.txt"
cmp "$out/axvalue.macho" "$here/axvalue.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -std=c11 -fblocks -Os \
    -Wall -Wextra -Werror -fno-stack-protector -c "$here/worker.c" -o "$out/worker.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    -no_implicit_dylibs "$out/worker.o" -framework ApplicationServices -lSystem -o "$out/worker.macho"
cmp "$out/worker.macho" "$here/worker.macho"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    -no_implicit_dylibs "$out/worker.o" -needed_framework SystemConfiguration -framework ApplicationServices -lSystem -o "$out/unused.macho"
cmp "$out/unused.macho" "$here/unused.macho"
