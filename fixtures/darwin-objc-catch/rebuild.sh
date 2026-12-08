#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

for client in catch worker; do
    frameworks=()
    if [[ $client == catch ]]; then frameworks=(-framework Foundation -framework CoreFoundation); fi
    clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fno-omit-frame-pointer \
        -Wall -Wextra -Werror -fblocks -fno-objc-arc -fobjc-exceptions \
        -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
        -c "$here/$client.m" -o "$out/$client.o"
    ld64.lld-19 -arch x86_64 -pie -dead_strip -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
        "$out/$client.o" -lobjc "${frameworks[@]}" -lSystem -o "$out/$client.macho"
    cmp "$here/$client.macho" "$out/$client.macho"
done
llvm-objdump-19 --macho --dylibs-used "$out/worker.macho" | awk 'NR > 1 {print $1}' | \
    cmp - <(printf '%s\n' /usr/lib/libobjc.A.dylib /usr/lib/libSystem.B.dylib)
