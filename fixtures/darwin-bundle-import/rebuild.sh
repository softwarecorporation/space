#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
app=RectProbe.app/Contents
framework=RectCheck.framework/Versions/A/RectCheck
lib=$app/Frameworks/$framework
exe=$app/MacOS/RectProbe
mkdir -p "$(dirname "$out/$lib")" "$(dirname "$out/$exe")"
cp "$here/$app/Info.plist" "$out/$app/Info.plist"

cc=(clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror)
ld=(ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk")
rect_flags=(-fno-asynchronous-unwind-tables -fno-slp-vectorize)
"${cc[@]}" "${rect_flags[@]}" -c "$here/rect.c" -o "$out/rect.o"
"${ld[@]}" -dylib -install_name "@rpath/$framework" -headerpad 1000 -data_const -no_fixup_chains \
    "$out/rect.o" -framework CoreGraphics -lSystem -o "$out/$lib"
"${cc[@]}" -c "$here/main.c" -o "$out/main.o"
"${ld[@]}" -rpath '@executable_path/../Frameworks' "$out/main.o" "$out/$lib" -lSystem -o "$out/$exe"
cmp "$out/$lib" "$here/$lib"
cmp "$out/$exe" "$here/$exe"

mkdir -p "$out/stabs"
stabs=$(realpath "$out/stabs")
"${cc[@]}" "${rect_flags[@]}" -g -fdebug-compilation-dir=. -fdebug-prefix-map="$here/=" \
    -c "$here/rect.c" -o "$stabs/rect.o"
ZERO_AR_DATE=1 "${ld[@]}" -dylib -install_name "@rpath/$framework" -headerpad 1000 -data_const -no_fixup_chains \
    -oso_prefix "$stabs/" "$stabs/rect.o" -framework CoreGraphics -lSystem -o "$stabs/RectCheck"
cmp "$stabs/RectCheck" "$here/RectCheck.stabs"

for section in __got __nl_symbol_ptr; do
    rename=()
    if [[ $section != __got ]]; then rename=(-rename_section __DATA __got __DATA "$section"); fi
    mkdir -p "$out/$section"
    "${ld[@]}" -dylib -install_name "@rpath/$framework" -headerpad 1000 -no_data_const -no_fixup_chains \
        "${rename[@]}" "$out/rect.o" -framework CoreGraphics -lSystem -o "$out/$section/RectCheck"
    cmp "$out/$section/RectCheck" "$here/RectCheck.$section"
done

mkdir -p "$out/__const"
"${cc[@]}" "${rect_flags[@]}" -DRECT_REBASE_TABLE -c "$here/rect.c" -o "$out/rect-const.o"
"${ld[@]}" -dylib -install_name "@rpath/$framework" -headerpad 1000 -no_data_const -no_fixup_chains \
    "$out/rect-const.o" -framework CoreGraphics -lSystem -o "$out/__const/RectCheck"
cmp "$out/__const/RectCheck" "$here/RectCheck.__const"

# At -O2 Clang folds the known CFSTR bytes into immediates, erasing the records.
mkdir -p "$out/__cfstring"
"${cc[@]}" -O0 -fno-asynchronous-unwind-tables -c "$here/cfstring.c" -o "$out/cfstring.o"
"${ld[@]}" -dylib -install_name "@rpath/$framework" -headerpad 1000 -no_data_const -no_fixup_chains \
    "$out/cfstring.o" -framework CoreFoundation -lobjc -lSystem -o "$out/__cfstring/RectCheck"
cmp "$out/__cfstring/RectCheck" "$here/RectCheck.__cfstring"

for variant in static-class class-load category protocol class-refs; do
    mkdir -p "$out/$variant"
    frameworks=()
    if [[ $variant == category || $variant == class-refs ]]; then frameworks=(-framework Foundation); fi
    "${cc[@]}" -fno-exceptions -fno-objc-exceptions -fno-asynchronous-unwind-tables \
        -c "$here/$variant.m" -o "$out/$variant.o"
    "${ld[@]}" -dylib -install_name "@rpath/$framework" -headerpad 1000 -no_data_const -no_fixup_chains \
        "$out/$variant.o" -lobjc "${frameworks[@]}" -lSystem -o "$out/$variant/RectCheck"
    cmp "$out/$variant/RectCheck" "$here/RectCheck.$variant"
done

public=$out/public-class
mkdir -p "$public"
public_cc=("${cc[@]}" -fno-exceptions -fno-objc-exceptions -fno-asynchronous-unwind-tables)
"${public_cc[@]}" -DFRAMEWORK -c "$here/public-class.m" -o "$public/framework.o"
"${ld[@]}" -no_fixup_chains -no_data_const -dylib -install_name "@rpath/$framework" \
    "$public/framework.o" -lobjc -lSystem -o "$public/RectCheck"
"${public_cc[@]}" -c "$here/public-class.m" -o "$public/client.o"
"${ld[@]}" -no_fixup_chains -no_data_const -rpath '@executable_path/../Frameworks' \
    "$public/client.o" "$public/RectCheck" -lobjc -lSystem -o "$public/RectProbe"
cmp "$public/RectCheck" "$here/RectCheck.public-class"
cmp "$public/RectProbe" "$here/RectProbe.public-class"

guard=$out/stack-guard
mkdir -p "$guard"
guard_cc=("${cc[@]}" -fno-asynchronous-unwind-tables -fstack-protector-all)
"${guard_cc[@]}" -DBUILD_FRAMEWORK -c "$here/stack-guard.c" -o "$guard/framework.o"
"${ld[@]}" -dylib -install_name "@rpath/$framework" -headerpad 1000 -no_data_const -no_fixup_chains \
    "$guard/framework.o" -lSystem -o "$guard/RectCheck"
"${guard_cc[@]}" -c "$here/stack-guard.c" -o "$guard/main.o"
"${ld[@]}" -rpath '@executable_path/../Frameworks' "$guard/main.o" "$guard/RectCheck" -lSystem -o "$guard/RectProbe"
cmp "$guard/RectCheck" "$here/RectCheck.stack-guard"
cmp "$guard/RectProbe" "$here/RectProbe.stack-guard"

worker=$out/dispatch-worker
mkdir -p "$worker"
worker_cc=("${cc[@]}" -fblocks -fno-asynchronous-unwind-tables)
"${worker_cc[@]}" -DFRAMEWORK -c "$here/dispatch-worker.c" -o "$worker/framework.o"
"${ld[@]}" -dylib -install_name "@rpath/$framework" -no_data_const -no_fixup_chains \
    "$worker/framework.o" -lSystem -o "$worker/RectCheck"
"${worker_cc[@]}" -c "$here/dispatch-worker.c" -o "$worker/main.o"
"${ld[@]}" -rpath '@executable_path/../Frameworks' "$worker/main.o" "$worker/RectCheck" -lSystem -o "$worker/RectProbe"
cmp "$worker/RectCheck" "$here/RectCheck.dispatch-worker"
cmp "$worker/RectProbe" "$here/RectProbe.dispatch-worker"

geometry=$out/geometry-worker
mkdir -p "$geometry"
"${worker_cc[@]}" -DFRAMEWORK -DGEOMETRY_WORKER -c "$here/dispatch-worker.c" -o "$geometry/framework.o"
"${ld[@]}" -dylib -install_name "@rpath/$framework" -no_data_const -no_fixup_chains \
    "$geometry/framework.o" -framework CoreGraphics -lSystem -o "$geometry/RectCheck"
cmp "$geometry/RectCheck" "$here/RectCheck.geometry-worker"
