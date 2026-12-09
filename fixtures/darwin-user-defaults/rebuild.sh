#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
image="$out/user-defaults.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
    -fno-objc-arc -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -c "$here/user-defaults.m" -o "$out/user-defaults.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/user-defaults.o" -lobjc -framework Foundation -framework CoreFoundation -lSystem -o "$image"

llvm-objdump-19 --macho --bind "$image" > "$out/bindings.txt"
grep -Eq '__objc_classrefs .* CoreFoundation +_OBJC_CLASS_\$_NSUserDefaults$' "$out/bindings.txt"
grep -Eq '__got .* CoreFoundation +_kCFPreferencesCurrentApplication$' "$out/bindings.txt"
cmp "$image" "$here/user-defaults.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fno-objc-arc -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -c "$here/return-lifetime.m" -o "$out/return-lifetime.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/return-lifetime.o" -lobjc -framework Foundation -framework CoreFoundation -lSystem -o "$out/return-lifetime.macho"
llvm-objdump-19 --macho --bind --lazy-bind "$out/return-lifetime.macho" > "$out/lifetime-bindings.txt"
grep -Eq 'libobjc +_objc_autoreleasePoolPush$' "$out/lifetime-bindings.txt"
grep -Eq 'libobjc +_objc_autoreleasePoolPop$' "$out/lifetime-bindings.txt"
cmp "$out/return-lifetime.macho" "$here/return-lifetime.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fblocks -fno-objc-arc -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -c "$here/return-worker.m" -o "$out/return-worker.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/return-worker.o" -lobjc -framework Foundation -framework CoreFoundation -lSystem -o "$out/return-worker.macho"
llvm-objdump-19 --macho --dylibs-used "$out/return-worker.macho" | awk 'NR > 1 {print $1}' | cmp - <(printf '%s\n' \
    /usr/lib/libobjc.A.dylib /System/Library/Frameworks/Foundation.framework/Versions/C/Foundation \
    /System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation /usr/lib/libSystem.B.dylib)
llvm-objdump-19 --macho --bind --lazy-bind "$out/return-worker.macho" > "$out/worker-bindings.txt"
for bind in 'libobjc _objc_autoreleasePoolPush' 'libobjc _objc_autoreleasePoolPop' \
    'libSystem _dispatch_async' 'libSystem _dispatch_get_global_queue' 'CoreFoundation _CFDataCreate' \
    'CoreFoundation _OBJC_CLASS_$_NSUserDefaults' 'CoreFoundation _OBJC_CLASS_$_NSURL' \
    'Foundation _OBJC_CLASS_$_NSXMLDocument' 'Foundation _OBJC_CLASS_$_NSThread'; do
    awk -v bind="$bind" 'NF >= 2 && $(NF-1) " " $NF == bind {found=1} END {exit !found}' "$out/worker-bindings.txt"
done
cmp "$out/return-worker.macho" "$here/return-worker.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fno-objc-arc -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -c "$here/registered.m" -o "$out/registered.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/registered.o" -lobjc -framework Foundation -framework CoreFoundation -lSystem -o "$out/registered.macho"
cmp "$out/registered.macho" "$here/registered.macho"
