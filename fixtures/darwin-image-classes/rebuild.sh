#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
app=ImageClasses.app/Contents
framework=Markers.framework/Versions/A/Markers
lib=$app/Frameworks/$framework
exe=$app/MacOS/ImageClasses
mkdir -p "$(dirname "$out/$lib")" "$(dirname "$out/$exe")"
cp "$here/$app/Info.plist" "$out/$app/Info.plist"
cc=(clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror -fno-stack-protector)
ld=(ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk")
"${cc[@]}" -fno-asynchronous-unwind-tables -c "$here/framework.m" -o "$out/framework.o"
"${ld[@]}" -dylib -install_name "@rpath/$framework" "$out/framework.o" -lobjc -o "$out/$lib"
"${cc[@]}" -c "$here/main.m" -o "$out/main.o"
"${ld[@]}" -rpath '@executable_path/../Frameworks' "$out/main.o" "$out/$lib" -lobjc -lSystem -o "$out/$exe"
for image in "$out/$exe" "$out/$lib"; do
    # Each linked image must list its own definition, not just import a name.
    llvm-objdump-19 --macho --objc-meta-data "$image" | awk '
        /^Contents of / { list = ($0 == "Contents of (__DATA,__objc_protolist) section"); next }
        list && $2 ~ /^0x[1-9a-fA-F][[:xdigit:]]*$/ && $3 == "__OBJC_PROTOCOL_$_ImageIndexedAccess" { n++ }
        END { exit n != 1 }'
done
cmp "$out/$lib" "$here/$lib"
cmp "$out/$exe" "$here/$exe"
