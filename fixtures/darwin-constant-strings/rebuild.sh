#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
image=$out/constant-strings.macho

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-objc-arc \
    -O0 -fno-stack-protector -Wall -Wextra -Werror \
    -c "$here/constant-strings.m" -o "$out/constant-strings.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/constant-strings.o" -framework CoreFoundation -framework Foundation \
    -lobjc -lSystem -o "$image"

llvm-objdump-19 --macho --bind "$image" > "$out/bindings.txt"
llvm-objdump-19 --macho -d "$image" > "$out/disassembly.txt"
test "$(grep -Ec '__cfstring .* CoreFoundation +___CFConstantStringClassReference$' "$out/bindings.txt")" = 8
grep -Eq ' libobjc +_objc_msgSend$' "$out/bindings.txt"
check_sends() {
    test "$(grep -aFc "Objc message: -[%rdi $1]" "$out/disassembly.txt")" = "$2"
}
check_sends length 1
check_sends characterAtIndex: 2
check_sends UTF8String 8
check_sends getCString:maxLength:encoding: 2
cmp "$image" "$here/constant-strings.macho"
