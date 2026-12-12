#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fno-builtin -fno-stack-protector \
    -Wall -Wextra -Werror -c "$here/lookup.c" -o "$out/lookup.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/lookup.o" -lSystem -o "$out/lookup.macho"
llvm-nm-19 --undefined-only --just-symbol-name "$out/lookup.macho" | cmp - <(printf '%s\n' \
    _getpwuid _getservbyname _getservbyport _getuid _group_from_gid _puts _strcmp _user_from_uid dyld_stub_binder)
cmp "$out/lookup.macho" "$here/lookup.macho"
