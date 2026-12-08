#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild-worker-event.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -std=c11 -fblocks -Os \
    -Wall -Wextra -Werror -fno-stack-protector -c "$here/worker-event.c" -o "$out/worker-event.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/worker-event.o" -framework Carbon -lSystem -o "$out/worker-event.macho"

image="$out/worker-event.macho"
llvm-objdump-19 --macho --dylibs-used "$image" | awk '/^\t/ {print $1}' | cmp - <(printf '%s\n' \
    /System/Library/Frameworks/Carbon.framework/Versions/A/Carbon /usr/lib/libSystem.B.dylib)
llvm-nm-19 --undefined-only --just-symbol-name "$image" | cmp - <(printf '%s\n' \
    _CreateEvent _GetEventClass _GetEventKind _GetEventParameter _ReleaseEvent _RetainEvent \
    _SetEventParameter __NSConcreteStackBlock ___error _dispatch_async _dispatch_get_global_queue \
    _exit _puts dyld_stub_binder)
cmp "$image" "$here/worker-event.macho"
