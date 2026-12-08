#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -std=c11 -fblocks -Os -Wall -Wextra -Werror \
    -c "$here/dispatch-worker.c" -o "$out/dispatch-worker.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/dispatch-worker.o" -lSystem -o "$out/dispatch-worker.macho"
llvm-nm-19 --undefined-only --just-symbol-name "$out/dispatch-worker.macho" | cmp - <(printf '%s\n' \
    __NSConcreteStackBlock ___error __dispatch_main_q _dispatch_async _dispatch_get_global_queue _dispatch_main \
    _exit _puts _strcmp dyld_stub_binder)
cmp "$out/dispatch-worker.macho" "$here/dispatch-worker.macho"
