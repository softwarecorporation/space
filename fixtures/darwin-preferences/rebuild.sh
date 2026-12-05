#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
image=$out/preferences.macho

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
    -fno-stack-protector -c "$here/preferences.c" -o "$out/preferences.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/preferences.o" -framework CoreFoundation -lSystem -o "$image"

llvm-objdump-19 --macho --bind --lazy-bind "$image" > "$out/bindings.txt"
for symbol in kCFPreferencesCurrentUser kCFPreferencesAnyHost kCFBooleanTrue kCFBooleanFalse; do
    grep -Eq "__got .* CoreFoundation +_$symbol$" "$out/bindings.txt"
done
grep -Eq '__cfstring .* CoreFoundation +___CFConstantStringClassReference$' "$out/bindings.txt"
for symbol in CFPreferencesSetValue CFPreferencesCopyAppValue CFPreferencesSynchronize \
              CFStringGetCStringPtr CFStringGetCString; do
    grep -Eq "__la_symbol_ptr .* CoreFoundation +_$symbol$" "$out/bindings.txt"
done
cmp "$image" "$here/preferences.macho"
