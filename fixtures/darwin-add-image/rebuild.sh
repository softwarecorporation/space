#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
unwind=$here/../darwin-unwind-sections
app=AddImageProbe.app/Contents
framework=UnwindSite.framework/Versions/A/UnwindSite
lib=$app/Frameworks/$framework
exe=$app/MacOS/AddImageProbe
mkdir -p "$(dirname "$out/$exe")" "$(dirname "$out/$lib")"
cp "$here/$app/Info.plist" "$out/$app/Info.plist"
cp "$unwind/UnwindProbe.app/Contents/Frameworks/$framework" "$out/$lib"

cc=(clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror)
ld=(ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk")
"${cc[@]}" -c "$here/main.c" -o "$out/main.o"
"${ld[@]}" "$out/main.o" -lSystem -o "$out/add-image.macho"
"${cc[@]}" -DLINK_FRAMEWORK -I"$unwind" -c "$here/main.c" -o "$out/linked.o"
"${ld[@]}" -rpath '@executable_path/../Frameworks' "$out/linked.o" "$out/$lib" -lSystem -o "$out/$exe"

for file in add-image.macho "$exe"; do
    imports=(__dyld_register_func_for_add_image)
    libs=()
    if [[ $file == "$exe" ]]; then
        imports+=(_framework_pc)
        libs+=("@rpath/$framework")
    fi
    imports+=(_puts _strcmp dyld_stub_binder)
    libs+=(/usr/lib/libSystem.B.dylib)
    llvm-nm-19 --undefined-only --just-symbol-name "$out/$file" | cmp - <(printf '%s\n' "${imports[@]}")
    llvm-objdump-19 --macho --dylibs-used "$out/$file" | awk 'NR > 1 {print $1}' | cmp - <(printf '%s\n' "${libs[@]}")
    llvm-objdump-19 --macho --lazy-bind "$out/$file" | grep -Eq 'libSystem +__dyld_register_func_for_add_image$'
    cmp "$out/$file" "$here/$file"
done
