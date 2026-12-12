#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?MacOSX10.12.sdk}; out=${2:?build directory}; here=$(dirname "$(realpath "$0")")
mkdir -p "$out"; export TMPDIR="$(realpath "$out")"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fno-objc-arc -fno-stack-protector -fno-objc-convert-messages-to-runtime-calls \
    -c "$here/client.m" -o "$out/scanner.o"
# Match Sloth's Foundation ordinal rather than the SDK's implicit CFNetwork.
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/scanner.o" -no_implicit_dylibs -lobjc -framework CoreFoundation -framework Foundation \
    -framework AppKit -lSystem -o "$out/scanner.macho"
llvm-objdump-19 --macho --bind "$out/scanner.macho" | awk \
    '$NF ~ /^_OBJC_(META)?CLASS_\$_NSScanner$/ {if ($(NF-1)!="Foundation") bad=1; n++} END {exit bad || n!=2}'
cmp "$out/scanner.macho" "$here/scanner.macho"
