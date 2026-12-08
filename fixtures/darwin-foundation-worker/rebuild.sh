#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
for variant in main worker retire; do
    source=readers; if [[ $variant == retire ]]; then source=retire; fi
    flag=0; if [[ $variant == worker ]]; then flag=1; fi
    clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -DWORKER=$flag -fblocks -fno-objc-arc \
        -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
        -Os -Wall -Wextra -Werror -c "$here/$source.m" -o "$out/$variant.o"
    ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
        "$out/$variant.o" -framework Foundation -lobjc -lSystem -o "$out/$variant.macho"
    cmp "$out/$variant.macho" "$here/$variant.macho"
done
