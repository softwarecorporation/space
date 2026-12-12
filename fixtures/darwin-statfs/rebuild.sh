#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fno-builtin -fno-stack-protector \
    -Wall -Wextra -Werror -c "$here/statfs.c" -o "$out/statfs.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/statfs.o" -lSystem -o "$out/statfs.macho"
llvm-nm-19 --undefined-only --just-symbol-name "$out/statfs.macho" | cmp - <(printf '%s\n' \
    ___bzero ___error _close '_getfsstat$INODE64' _memcmp _memset _open _puts '_statfs$INODE64' _strcmp _unlink dyld_stub_binder)
cmp "$out/statfs.macho" "$here/statfs.macho"
