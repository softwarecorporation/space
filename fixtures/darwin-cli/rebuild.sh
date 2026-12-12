#!/usr/bin/env bash
set -euo pipefail

sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

# The 1993 K&R source calls exit without including its header.
cflags=(-O2 -std=gnu89 -include stdlib.h -Wno-deprecated-non-prototype -Wno-parentheses)
clang-19 "${cflags[@]}" "$here/ppt.c" -o "$out/ppt-native"
python3 "$here/check-output.py" "$out/ppt-native"

for utility in ppt echo; do
    clang-19 "${cflags[@]}" -target x86_64-apple-macos10.12 -isysroot "$sdk" \
        -c "$here/$utility.c" -o "$out/$utility.o"
    ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 \
        -syslibroot "$sdk" -lSystem "$out/$utility.o" -o "$out/$utility.macho"
    cmp "$out/$utility.macho" "$here/$utility.macho"
done
