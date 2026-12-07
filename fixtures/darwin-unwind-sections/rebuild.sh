#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
app=UnwindProbe.app/Contents
framework=UnwindSite.framework/Versions/A/UnwindSite
lib=$app/Frameworks/$framework
exe=$app/MacOS/UnwindProbe
mkdir -p "$(dirname "$out/$lib")" "$(dirname "$out/$exe")"
cp "$here/$app/Info.plist" "$out/$app/Info.plist"

cc=(clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror)
ld=(ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk")
"${cc[@]}" -femit-dwarf-unwind=no-compact-unwind -c "$here/framework.c" -o "$out/framework.o"
"${ld[@]}" -dylib -install_name "@rpath/$framework" "$out/framework.o" -o "$out/$lib"
"${cc[@]}" -c "$here/main.c" -o "$out/main.o"
"${ld[@]}" -rpath '@executable_path/../Frameworks' "$out/main.o" "$out/$lib" -lSystem -o "$out/$exe"
llvm-nm-19 --undefined-only --just-symbol-name "$out/$lib" | cmp - /dev/null
llvm-nm-19 --undefined-only --just-symbol-name "$out/$exe" | \
    cmp - <(printf '%s\n' __dyld_find_unwind_sections _framework_pc _puts dyld_stub_binder)
llvm-objdump-19 --macho --dylibs-used "$out/$exe" | awk 'NR > 1 {print $1}' | \
    cmp - <(printf '%s\n' "@rpath/$framework" /usr/lib/libSystem.B.dylib)
llvm-objdump-19 --macho --lazy-bind "$out/$exe" | grep -Eq 'libSystem +__dyld_find_unwind_sections$'
cmp "$out/$lib" "$here/$lib"
cmp "$out/$exe" "$here/$exe"
