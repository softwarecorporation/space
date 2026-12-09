#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fno-builtin -fno-stack-protector \
    -Wall -Wextra -Werror -c "$here/diagnostics.c" -o "$out/diagnostics.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/diagnostics.o" -lSystem -o "$out/diagnostics.macho"
llvm-nm-19 --undefined-only --just-symbol-name "$out/diagnostics.macho" | cmp - <(printf '%s\n' \
    ___error _close _perror _warn _warnx dyld_stub_binder)
cmp "$out/diagnostics.macho" "$here/diagnostics.macho"
