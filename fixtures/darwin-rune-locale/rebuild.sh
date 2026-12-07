#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fno-builtin-isdigit -fno-builtin-isxdigit -c "$here/rune-locale.c" -o "$out/rune-locale.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/rune-locale.o" -lSystem -o "$out/rune-locale.macho"
llvm-nm-19 --undefined-only --just-symbol-name "$out/rune-locale.macho" | \
    cmp - <(printf '%s\n' __DefaultRuneLocale _puts dyld_stub_binder)
llvm-objdump-19 --macho --dylibs-used "$out/rune-locale.macho" | awk 'NR > 1 {print $1}' | \
    cmp - <(echo /usr/lib/libSystem.B.dylib)
llvm-objdump-19 --macho --bind "$out/rune-locale.macho" | \
    grep -Eq '__got +[^ ]+ +pointer +0 libSystem +__DefaultRuneLocale$'
cmp "$out/rune-locale.macho" "$here/rune-locale.macho"
