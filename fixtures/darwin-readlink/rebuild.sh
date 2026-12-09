#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fno-builtin -fno-stack-protector \
    -Wall -Wextra -Werror -c "$here/readlink.c" -o "$out/readlink.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/readlink.o" -lSystem -o "$out/readlink.macho"
llvm-nm-19 --undefined-only --just-symbol-name "$out/readlink.macho" | cmp - <(printf '%s\n' \
    ___error _close _memcmp _memset _open _puts _read _readlink _strcmp _unlink _write dyld_stub_binder)
cmp "$out/readlink.macho" "$here/readlink.macho"
