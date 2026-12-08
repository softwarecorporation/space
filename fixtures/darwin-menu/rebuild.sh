#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")"); services="$here/../../services"
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
flags=(-target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror -fno-stack-protector)
clang-19 "${flags[@]}" -ffreestanding -DSPACE_NIB_MENU_PROJECTION -c "$services/darwin-nib-reader.c" -o "$out/menu-reader.o"
clang-19 "${flags[@]}" -I "$services" -fno-objc-arc -c "$here/client.m" -o "$out/menu-client.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/menu-client.o" "$out/menu-reader.o" -framework AppKit -framework Foundation -lobjc -lSystem -o "$out/menu.macho"
cmp "$out/menu.macho" "$here/menu.macho"
clang-19 "${flags[@]}" -ffreestanding -DSPACE_NIB_STARTUP_PLAN -c "$services/darwin-nib-reader.c" -o "$out/plan.o"
clang-19 "${flags[@]}" -I "$services" -fno-objc-arc -c "$here/state.m" -o "$out/state.o"
ld64.lld-19 -dead_strip -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/state.o" "$out/plan.o" -framework AppKit -framework Foundation -lobjc -lSystem -o "$out/state.macho"
