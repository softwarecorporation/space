#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
image=$out/nslog.macho

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-objc-arc \
    -fno-objc-convert-messages-to-runtime-calls -O0 -fno-stack-protector \
    -Wall -Wextra -Werror -c "$here/nslog.m" -o "$out/nslog.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/nslog.o" -lobjc -framework CoreFoundation -framework Foundation -lSystem -o "$image"

llvm-objdump-19 --macho --dylibs-used --bind --lazy-bind "$image" > "$out/bindings.txt"
test "$(grep -Ec '__cfstring .* CoreFoundation +___CFConstantStringClassReference$' "$out/bindings.txt")" = 10
awk '$1 == "__DATA" {print $(NF-1), $NF}' "$out/bindings.txt" | LC_ALL=C sort -u > "$out/imports.txt"
diff -u - "$out/imports.txt" <<'EOF'
CoreFoundation ___CFConstantStringClassReference
Foundation _NSLog
Foundation _OBJC_CLASS_$_NSString
libSystem _strcmp
libSystem dyld_stub_binder
libobjc _OBJC_CLASS_$_NSObject
libobjc _OBJC_METACLASS_$_NSObject
libobjc __objc_empty_cache
libobjc _objc_autoreleasePoolPop
libobjc _objc_autoreleasePoolPush
libobjc _objc_msgSend
EOF
llvm-objdump-19 --macho -d "$image" > "$out/disassembly.txt"
grep -FB4 'Objc message: +[NSString stringWithFormat:]' "$out/disassembly.txt" | grep -Eq 'movq[[:space:]]+%rax, 0x10\(%rsp\)'
test "$(grep -Fc 'symbol stub for: _NSLog' "$out/disassembly.txt")" = 3
grep -A1 'Objc cfstring ref: @"stack-six"' "$out/disassembly.txt" | grep -Eq 'movq[[:space:]]+%rax, \(%rsp\)'
cmp "$image" "$here/nslog.macho"

clang-19 -target x86_64-apple-macos10.11 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fno-stack-protector -c "$here/asl.c" -o "$out/asl.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.11 10.12 -syslibroot "$sdk" \
    "$out/asl.o" -lSystem -o "$out/asl.macho"
cmp "$out/asl.macho" "$here/asl.macho"

clang-19 -target x86_64-apple-macos10.11 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fno-stack-protector -c "$here/oslog.m" -o "$out/oslog.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.11 10.12 -syslibroot "$sdk" \
    "$out/oslog.o" -lobjc -framework CoreFoundation -framework Foundation -lSystem -o "$out/oslog.macho"
cmp "$out/oslog.macho" "$here/oslog.macho"
