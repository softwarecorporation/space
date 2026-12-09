#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O0 -fno-objc-arc \
    -fno-objc-convert-messages-to-runtime-calls -Wall -Wextra -Werror \
    -c "$here/quartzcore.m" -o "$out/quartzcore.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/quartzcore.o" -framework QuartzCore -lobjc -lSystem -o "$out/quartzcore.macho"
cmp "$out/quartzcore.macho" "$here/quartzcore.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fblocks -fno-objc-arc \
    -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -Wall -Wextra -Werror -c "$here/transition-worker.m" -o "$out/transition-worker.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/transition-worker.o" -lobjc -framework Foundation -framework QuartzCore -lSystem -o "$out/transition-worker.macho"
cmp "$out/transition-worker.macho" "$here/transition-worker.macho"
llvm-objdump-19 --macho --dylibs-used "$out/transition-worker.macho" | awk 'NR > 1 {print $1}' | cmp - <(printf '%s\n' \
    /usr/lib/libobjc.A.dylib /System/Library/Frameworks/Foundation.framework/Versions/C/Foundation \
    /System/Library/Frameworks/QuartzCore.framework/Versions/A/QuartzCore /usr/lib/libSystem.B.dylib)
