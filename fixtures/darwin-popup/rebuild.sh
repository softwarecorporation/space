#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?MacOSX10.12.sdk}; out=${2:?build directory}; here=$(dirname "$(realpath "$0")")
mkdir -p "$out"; export TMPDIR="$(realpath "$out")"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fno-objc-arc -fno-stack-protector -fno-objc-convert-messages-to-runtime-calls \
    -c "$here/client.m" -o "$out/popup.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/popup.o" -no_implicit_dylibs -lobjc -framework CoreFoundation -framework Foundation \
    -framework AppKit -lSystem -o "$out/popup.macho"
llvm-objdump-19 --macho --bind "$out/popup.macho" | awk \
    '$NF ~ /^_OBJC_(META)?CLASS_\$_NSPopUpButton$/ {
        if ($(NF-1)!="AppKit") bad=1
        if ($2=="__objc_data") seen[$NF]=1
    } END {exit bad || length(seen)!=2}'
cmp "$out/popup.macho" "$here/popup.macho"
