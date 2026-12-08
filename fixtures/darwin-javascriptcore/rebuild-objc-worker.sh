#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild-objc-worker.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fblocks -fno-objc-arc \
    -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -Os -Wall -Wextra -Werror -c "$here/objc-worker.m" -o "$out/objc-worker.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/objc-worker.o" -framework JavaScriptCore -lobjc -lSystem -o "$out/objc-worker.macho"
cmp "$here/objc-worker.macho" "$out/objc-worker.macho"
llvm-objdump-19 --macho --dylibs-used "$out/objc-worker.macho" | awk 'NR > 1 {print $1}' | \
    cmp - <(printf '%s\n' /System/Library/Frameworks/JavaScriptCore.framework/Versions/A/JavaScriptCore \
    /usr/lib/libobjc.A.dylib /usr/lib/libSystem.B.dylib)
