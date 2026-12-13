#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

for name in pipe graphical; do
    flags=() libs=()
    if [[ $name == graphical ]]; then flags=(-DGRAPHICAL); libs=(-needed_framework AppKit); fi
    clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
        -fno-objc-arc -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
        "${flags[@]}" -c "$here/pipe.m" -o "$out/$name.o"
    ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
        "$out/$name.o" -lobjc -framework Foundation "${libs[@]}" -lSystem -o "$out/$name.macho"
    cmp "$out/$name.macho" "$here/$name.macho"
done
