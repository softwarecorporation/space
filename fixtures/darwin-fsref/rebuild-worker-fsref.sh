#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild-worker-fsref.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -std=c11 -fblocks -Os \
    -Wall -Wextra -Werror -Wno-deprecated-declarations -fno-stack-protector \
    -c "$here/worker-fsref.c" -o "$out/worker-fsref.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/worker-fsref.o" -framework CoreServices -lSystem -o "$out/worker-fsref.macho"
llvm-nm-19 --undefined-only --just-symbol-name "$out/worker-fsref.macho" | cmp - <(printf '%s\n' \
    _FSGetCatalogInfo _FSPathMakeRef __NSConcreteStackBlock _dispatch_async _dispatch_get_global_queue _puts dyld_stub_binder)
cmp "$out/worker-fsref.macho" "$here/worker-fsref.macho"
