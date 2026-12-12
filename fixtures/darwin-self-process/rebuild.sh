#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fno-builtin -fno-stack-protector \
    -Wall -Wextra -Werror -c "$here/self-process.c" -o "$out/self-process.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/self-process.o" -lSystem -o "$out/self-process.macho"
llvm-nm-19 --undefined-only --just-symbol-name "$out/self-process.macho" | cmp - <(printf '%s\n' \
    ___error _free _getpid _kill _malloc _memcmp _proc_name _proc_pidpath _puts _strcmp _strlen _sysctl dyld_stub_binder)
cmp "$out/self-process.macho" "$here/self-process.macho"
