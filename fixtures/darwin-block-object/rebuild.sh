#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"

for client in block-object worker; do
    clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -fblocks -fno-objc-arc \
        -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
        -Os -Wall -Wextra -Werror -c "$here/$client.m" -o "$out/$client.o"
    ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
        "$out/$client.o" -lobjc -lSystem -o "$out/$client.macho"
    cmp "$here/$client.macho" "$out/$client.macho"
done
llvm-nm-19 --undefined-only --just-symbol-name "$out/block-object.macho" | cmp - <(printf '%s\n' \
    '_OBJC_CLASS_$_NSObject' '_OBJC_METACLASS_$_NSObject' __Block_copy __Block_object_assign \
    __Block_object_dispose __Block_release __NSConcreteStackBlock __objc_empty_cache _exit \
    _objc_msgSend _objc_msgSendSuper2 _puts dyld_stub_binder)
llvm-objdump-19 --macho --dylibs-used "$out/block-object.macho" | awk 'NR > 1 {print $1}' | \
    cmp - <(printf '%s\n' /usr/lib/libobjc.A.dylib /usr/lib/libSystem.B.dylib)
