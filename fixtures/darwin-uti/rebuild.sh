#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
for variant in types worker; do
    worker=0; if [[ $variant == worker ]]; then worker=1; fi
    clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fblocks -fno-objc-arc \
        -fno-objc-exceptions -fno-stack-protector -Wall -Wextra -Werror -Wno-deprecated-declarations \
        -DWORKER=$worker -c "$here/types.m" -o "$out/$variant.o"
    ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
        "$out/$variant.o" -no_implicit_dylibs -framework CoreFoundation -framework CoreServices -lobjc -lSystem -o "$out/$variant.macho"
    llvm-objdump-19 --macho --bind "$out/$variant.macho" | awk '$NF ~ /^_kUTType/ {print $2, $(NF-1), $NF}' | LC_ALL=C sort |
        cmp - <(printf '%s\n' '__got CoreServices _kUTTypeApplication' '__got CoreServices _kUTTypeBundle')
    cmp "$out/$variant.macho" "$here/$variant.macho"
done
