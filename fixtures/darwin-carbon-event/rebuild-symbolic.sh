#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild-symbolic.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -std=c11 -Os \
    -Wall -Wextra -Werror -fno-stack-protector -c "$here/symbolic.c" -o "$out/symbolic.o"
image="$out/symbolic.macho"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    -no_implicit_dylibs "$out/symbolic.o" -framework CoreFoundation -framework Carbon -lSystem -o "$image"
llvm-objdump-19 --macho --dylibs-used "$image" | awk '/^\t/ {print $1}' | cmp - <(printf '%s\n' \
    /System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation \
    /System/Library/Frameworks/Carbon.framework/Versions/A/Carbon /usr/lib/libSystem.B.dylib)
llvm-objdump-19 --macho --bind --lazy-bind "$image" | awk '$1 == "__DATA" {print $(NF-1), $NF}' | LC_ALL=C sort | \
    cmp - <(printf '%s\n' 'Carbon _CopySymbolicHotKeys' 'Carbon _CreateEvent' \
    'Carbon _GetSymbolicHotKeyMode' 'Carbon _PopSymbolicHotKeyMode' 'Carbon _PushSymbolicHotKeyMode' \
    'Carbon _ReleaseEvent' 'Carbon _SetEventParameter' 'CoreFoundation _CFArrayGetCount' 'CoreFoundation _CFArrayGetTypeID' \
    'CoreFoundation _CFDataCreate' 'CoreFoundation _CFGetTypeID' 'CoreFoundation _CFRelease' \
    'CoreFoundation _CFRetain' 'libSystem _puts' 'libSystem dyld_stub_binder')
cmp "$image" "$here/symbolic.macho"
