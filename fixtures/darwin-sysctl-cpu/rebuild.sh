#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fno-stack-protector \
    -Wall -Wextra -Werror -c "$here/cpu.c" -o "$out/cpu.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/cpu.o" -lSystem -o "$out/cpu.macho"
llvm-nm-19 --undefined-only --just-symbol-name "$out/cpu.macho" | cmp - <(printf '%s\n' \
    ___error _puts _sysctlbyname dyld_stub_binder)
cmp "$out/cpu.macho" "$here/cpu.macho"
