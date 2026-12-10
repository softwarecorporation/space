#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -O2 -Wall -Wextra -Werror \
    -fno-objc-arc -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -c "$here/dictionary.m" -o "$out/dictionary.o"
ld64.lld-19 -arch x86_64 -pie -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/dictionary.o" -lobjc -framework Foundation -framework CoreFoundation -lSystem -o "$out/dictionary.macho"
cmp "$out/dictionary.macho" "$here/dictionary.macho"

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fno-objc-arc -fno-objc-exceptions -fno-objc-convert-messages-to-runtime-calls -fno-stack-protector \
    -fno-builtin-malloc -fno-builtin-free -c "$here/large.m" -o "$out/large.o"
for profile in graphical console; do
    framework=()
    if [[ $profile == graphical ]]; then framework=(-needed_framework AppKit); fi
    ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
        "$out/large.o" "${framework[@]}" -lobjc -framework Foundation -framework CoreFoundation -lSystem \
        -o "$out/large-$profile.macho"
    cmp "$out/large-$profile.macho" "$here/large-$profile.macho"
done
