#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
app=SelectorProbe.app/Contents
framework=SelectorMixer.framework/Versions/A/SelectorMixer
lib=$app/Frameworks/$framework
exe=$app/MacOS/SelectorProbe
mkdir -p "$(dirname "$out/$lib")" "$(dirname "$out/$exe")"
export TMPDIR="$(realpath "$out")"
cp "$here/$app/Info.plist" "$out/$app/Info.plist"
cc=(clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror
    -fno-exceptions -fno-asynchronous-unwind-tables)
objc=(-DOBJC_OLD_DISPATCH_PROTOTYPES=0 -fno-objc-exceptions)
ld=(ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk")
"${cc[@]}" "${objc[@]}" -c "$here/bundled.m" -o "$out/bundled.o"
"${ld[@]}" -dylib -install_name "@rpath/$framework" -no_data_const -no_fixup_chains \
    "$out/bundled.o" -lobjc -lSystem -o "$out/$lib"
"${cc[@]}" "${objc[@]}" -c "$here/main.m" -o "$out/main.o"
"${ld[@]}" -rpath '@executable_path/../Frameworks' "$out/main.o" "$out/$lib" \
    -framework CoreFoundation -framework Foundation -lobjc -lSystem -o "$out/$exe"
"${cc[@]}" -fno-stack-protector -c "$here/uid.c" -o "$out/uid.o"
"${ld[@]}" -rpath '@executable_path/../Frameworks' "$out/uid.o" "$out/$lib" \
    -lobjc -lSystem -o "$out/uid.macho"
cmp "$out/$lib" "$here/$lib"
cmp "$out/$exe" "$here/$exe"
cmp "$out/uid.macho" "$here/uid.macho"
