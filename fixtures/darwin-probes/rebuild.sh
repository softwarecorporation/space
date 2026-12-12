#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
for name in probes probes-cf; do
    flags=() libs=()
    if [[ $name == probes-cf ]]; then flags=(-DWITH_CF); libs=(-framework CoreFoundation); fi
    clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
        -fno-stack-protector "${flags[@]}" -c "$here/probes.c" -o "$out/$name.o"
    ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
        "$out/$name.o" "${libs[@]}" -lSystem -o "$out/$name.macho"
    cmp "$out/$name.macho" "$here/$name.macho"
done
