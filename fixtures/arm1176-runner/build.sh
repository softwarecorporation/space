#!/usr/bin/env bash
set -euo pipefail
src=$(realpath "${1:?usage: build.sh S5LBox-checkout MacOSX10.12.sdk output-directory}")
sdk=$(realpath "${2:?missing SDK}"); out=$(realpath -m "${3:?missing output directory}")
here=$(dirname "$(realpath "$0")")
pin=e2da92f6c8a97bf5a2dec72fc3378e46fc721fc5
mkdir -p "$out"
build=$(mktemp -d "$out/build.XXXXXX")
trap 'rm -rf -- "$build"' EXIT
git -C "$src" archive "$pin" LICENSE core/include core/src/mmu.c core/src/arm/arm_interp.c | tar -x -C "$build"
export TMPDIR=$build
flags=(-target x86_64-apple-macos10.12 -isysroot "$sdk" -I"$build/core/include" -std=c11 -Os
       -ffreestanding -fno-stack-protector -fno-jump-tables)
for unit in "$build/core/src/mmu.c" "$build/core/src/arm/arm_interp.c" "$here/../../services/darwin-armv6-macho.c" "$here/runner.c"; do
    clang-19 "${flags[@]}" -c "$unit" -o "$build/$(basename "$unit" .c).o"
done
ld64.lld-19 -arch x86_64 -pie -dead_strip -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$build"/*.o -lSystem -o "$out/runner.macho"
clang-19 "${flags[@]}" -DSPACE_ARM_TRANSLATOR_V1 -c "$here/runner.c" -o "$build/runner.o"
ld64.lld-19 -arch x86_64 -pie -dead_strip -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$build"/*.o -lSystem -o "$build/translator.macho"
{ printf 'SPARMv1\0'; cat "$build/translator.macho"; } > "$out/arm1176-v1.translator"
cp "$build/LICENSE" "$out/S5LBox-LICENSE"
clang-19 -target armv6-none-eabi -c "$here/../../services/darwin-armv6-msgsend.S" -o "$build/msg-send.o"
llvm-objcopy-19 -O binary --only-section=.text "$build/msg-send.o" "$out/msg-send.bin"
