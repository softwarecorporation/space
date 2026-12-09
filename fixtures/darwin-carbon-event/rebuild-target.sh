#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild-target.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -std=c11 -fblocks -Os \
    -Wall -Wextra -Werror -fno-stack-protector -c "$here/target.c" -o "$out/target.o"
image="$out/target.macho"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/target.o" -framework Carbon -lSystem -o "$image"
llvm-objdump-19 --macho --dylibs-used "$image" | awk '/^\t/ {print $1}' | cmp - <(printf '%s\n' \
    /System/Library/Frameworks/Carbon.framework/Versions/A/Carbon /usr/lib/libSystem.B.dylib)
llvm-nm-19 --undefined-only --just-symbol-name "$image" | cmp - <(printf '%s\n' \
    _CallNextEventHandler _CreateEvent _GetApplicationEventTarget _GetEventDispatcherTarget _GetEventKind \
    _GetEventParameter _InstallEventHandler _ReleaseEvent _RemoveEventHandler _SendEventToEventTarget \
    _SetEventParameter __NSConcreteStackBlock ___error _dispatch_async _dispatch_get_global_queue \
    _exit _puts dyld_stub_binder)
cmp "$image" "$here/target.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -std=c11 -fblocks -Os \
    -Wall -Wextra -Werror -fno-stack-protector -c "$here/hotkey.c" -o "$out/hotkey.o"
image="$out/hotkey.macho"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/hotkey.o" -framework Carbon -lSystem -o "$image"
llvm-objdump-19 --macho --bind --lazy-bind "$image" | awk '$1 == "__DATA" && $(NF-1) == "Carbon" {print $NF}' | \
    LC_ALL=C sort | cmp - <(printf '%s\n' _GetApplicationEventTarget _GetEventDispatcherTarget \
        _GetSymbolicHotKeyMode _PopSymbolicHotKeyMode _PushSymbolicHotKeyMode _RegisterEventHotKey _UnregisterEventHotKey)
cmp "$image" "$here/hotkey.macho"
