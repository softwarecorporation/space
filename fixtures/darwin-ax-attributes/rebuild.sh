#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -c "$here/attributes.m" -o "$out/attributes.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" -no_implicit_dylibs \
    "$out/attributes.o" -lobjc -framework CoreFoundation -framework ApplicationServices \
    -framework Foundation -lSystem -o "$out/attributes.macho"
llvm-objdump-19 --macho --lazy-bind "$out/attributes.macho" > "$out/bindings.txt"
for op in Copy Set; do
    grep -Eq "__la_symbol_ptr .* ApplicationServices +_AXUIElement${op}AttributeValue$" "$out/bindings.txt"
done
cmp "$out/attributes.macho" "$here/attributes.macho"
