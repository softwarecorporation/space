#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?MacOSX10.12.sdk}; out=${2:?build directory}; here=$(dirname "$(realpath "$0")")
mkdir -p "$out"; export TMPDIR="$(realpath "$out")"
for ordinal in CoreFoundation Foundation; do
    flags=(); libs=(-framework CoreFoundation -framework Foundation)
    if [[ $ordinal == Foundation ]]; then
        flags=(-DSET_UMBRELLA_PROBE); libs=(-no_implicit_dylibs -framework Foundation)
    fi
    clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fno-omit-frame-pointer \
        -Wall -Wextra -Werror -fno-objc-arc -fobjc-exceptions -fno-stack-protector \
        -fno-objc-convert-messages-to-runtime-calls "${flags[@]}" -c "$here/client.m" -o "$out/$ordinal.o"
    ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
        "$out/$ordinal.o" -lobjc "${libs[@]}" -lSystem -o "$out/sets-$ordinal"
    llvm-objdump-19 --macho --bind "$out/sets-$ordinal" | awk -v owner="$ordinal" \
        '$NF ~ /^_OBJC_(META)?CLASS_\$_NS(Mutable)?Set$/ {if ($(NF-1)!=owner) bad=1; n++} END {exit bad || n!=4}'
done
