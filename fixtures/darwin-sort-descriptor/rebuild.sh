#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?MacOSX10.12.sdk}; out=${2:?build directory}; here=$(dirname "$(realpath "$0")")
mkdir -p "$out"; export TMPDIR="$(realpath "$out")"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fblocks -fno-objc-arc -fno-stack-protector -fno-objc-convert-messages-to-runtime-calls \
    -c "$here/client.m" -o "$out/sort-descriptor.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/sort-descriptor.o" -no_implicit_dylibs -lobjc -framework CoreFoundation -framework Foundation \
    -framework AppKit -lSystem -o "$out/sort-descriptor.macho"
llvm-objdump-19 --macho --bind "$out/sort-descriptor.macho" | awk '
    $NF ~ /^_OBJC_CLASS_\$_NS(SortDescriptor|MutableString)$/ {
        if ($(NF-1)!="Foundation") bad=1
        seen[$NF]=1
    }
    $NF ~ /^_OBJC_CLASS_\$_NSTree(Controller|Node)$/ {
        if ($(NF-1)!="AppKit") bad=1
        seen[$NF]=1
    }
    $NF == "__NSConcreteStackBlock" {stack=1}
    END {exit bad || length(seen)!=4 || !stack}'
cmp "$out/sort-descriptor.macho" "$here/sort-descriptor.macho"
