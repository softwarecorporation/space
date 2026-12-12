#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
image=$out/search-dirs.macho

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-objc-arc \
    -fno-objc-convert-messages-to-runtime-calls -O0 -fno-stack-protector \
    -Wall -Wextra -Werror -c "$here/search-dirs.m" -o "$out/search-dirs.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/search-dirs.o" -lobjc -framework Foundation -lSystem -o "$image"

llvm-objdump-19 --macho --bind --lazy-bind "$image" > "$out/bindings.txt"
grep -Eq ' Foundation +_NSSearchPathForDirectoriesInDomains$' "$out/bindings.txt"
grep -Eq ' Foundation +_NSTemporaryDirectory$' "$out/bindings.txt"
grep -Eq ' Foundation +_NSHomeDirectory$' "$out/bindings.txt"
grep -Eq ' libobjc +_objc_msgSend$' "$out/bindings.txt"
for symbol in open read write lseek close unlink rmdir; do
    grep -Eq " libSystem +_${symbol}$" "$out/bindings.txt"
done
cmp "$image" "$here/search-dirs.macho"
