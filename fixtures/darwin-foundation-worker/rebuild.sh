#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
for variant in main worker retire weak-observer weak-runtime bundle-worker xml-worker; do
    source=$variant; if [[ $variant == main || $variant == worker ]]; then source=readers; fi
    flag=0; if [[ $variant == worker ]]; then flag=1; fi
    libs=(-framework Foundation -lobjc)
    if [[ $variant == weak-runtime ]]; then libs=(-lobjc); fi
    if [[ $variant == bundle-worker || $variant == xml-worker ]]; then libs=(-lobjc -framework Foundation); fi
    clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -DWORKER=$flag -fblocks -fno-objc-arc \
        -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
        -Os -Wall -Wextra -Werror -c "$here/$source.m" -o "$out/$variant.o"
    ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
        "$out/$variant.o" "${libs[@]}" -lSystem -o "$out/$variant.macho"
    cmp "$out/$variant.macho" "$here/$variant.macho"
done
for variant in bundle-worker xml-worker; do
    llvm-objdump-19 --macho --dylibs-used "$out/$variant.macho" | awk 'NR > 1 {print $1}' | cmp - <(printf '%s\n' \
        /usr/lib/libobjc.A.dylib /System/Library/Frameworks/Foundation.framework/Versions/C/Foundation /usr/lib/libSystem.B.dylib)
done
