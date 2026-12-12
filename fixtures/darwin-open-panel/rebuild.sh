#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?MacOSX10.12.sdk}; out=${2:?build directory}; here=$(dirname "$(realpath "$0")")
mkdir -p "$out"; export TMPDIR="$(realpath "$out")"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fno-objc-arc -fno-stack-protector -fno-objc-convert-messages-to-runtime-calls \
    -c "$here/client.m" -o "$out/open-panel.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/open-panel.o" -no_implicit_dylibs -lobjc -framework CoreFoundation -framework Foundation \
    -framework CoreServices -framework AppKit -lSystem -o "$out/open-panel.macho"
llvm-objdump-19 --macho --bind "$out/open-panel.macho" | awk \
    '$NF ~ /^_OBJC_(META)?CLASS_\$_NS(OpenPanel|SavePanel|Panel|Window)$/ {if ($(NF-1)!="AppKit") bad=1; n++}
     $NF == "_kUTTypeApplicationBundle" && $(NF-1)=="CoreServices" {uti++}
     END {exit bad || n!=5 || uti!=1}'
cmp "$out/open-panel.macho" "$here/open-panel.macho"
