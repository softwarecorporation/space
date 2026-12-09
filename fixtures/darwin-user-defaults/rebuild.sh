#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
image="$out/user-defaults.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
    -fno-objc-arc -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -c "$here/user-defaults.m" -o "$out/user-defaults.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/user-defaults.o" -lobjc -framework Foundation -framework CoreFoundation -lSystem -o "$image"

llvm-objdump-19 --macho --bind "$image" > "$out/bindings.txt"
grep -Eq '__objc_classrefs .* CoreFoundation +_OBJC_CLASS_\$_NSUserDefaults$' "$out/bindings.txt"
grep -Eq '__got .* CoreFoundation +_kCFPreferencesCurrentApplication$' "$out/bindings.txt"
cmp "$image" "$here/user-defaults.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fno-objc-arc -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -c "$here/return-lifetime.m" -o "$out/return-lifetime.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/return-lifetime.o" -lobjc -framework Foundation -framework CoreFoundation -lSystem -o "$out/return-lifetime.macho"
llvm-objdump-19 --macho --bind --lazy-bind "$out/return-lifetime.macho" > "$out/lifetime-bindings.txt"
grep -Eq 'libobjc +_objc_autoreleasePoolPush$' "$out/lifetime-bindings.txt"
grep -Eq 'libobjc +_objc_autoreleasePoolPop$' "$out/lifetime-bindings.txt"
cmp "$out/return-lifetime.macho" "$here/return-lifetime.macho"
