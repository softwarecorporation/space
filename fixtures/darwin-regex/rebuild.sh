#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?MacOSX10.12.sdk}; out=${2:?build directory}; here=$(dirname "$(realpath "$0")")
mkdir -p "$out"; export TMPDIR="$(realpath "$out")"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fno-objc-arc -fno-stack-protector -fno-objc-convert-messages-to-runtime-calls \
    -c "$here/client.m" -o "$out/regex.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/regex.o" -no_implicit_dylibs -lobjc -framework CoreFoundation -framework Foundation \
    -framework AppKit -lSystem -o "$out/regex.macho"
llvm-objdump-19 --macho --bind "$out/regex.macho" | awk \
    '$NF ~ /^_OBJC_CLASS_\$_NS(RegularExpression|TextCheckingResult)$/ {
        if ($(NF-1)!="Foundation") bad=1
        seen[$NF]=1
    } END {exit bad || length(seen)!=2}'
cmp "$out/regex.macho" "$here/regex.macho"
