#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: bash rebuild.sh MacOSX10.12.sdk output-directory [large|renumbered|other-object|other-outlet]}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
app="$out/LaunchProbe.app/Contents"
mkdir -p "$app/MacOS" "$app/Resources/Base.lproj"
export TMPDIR="$(realpath "$out")"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
    -fno-objc-arc -fno-stack-protector -c "$here/client.m" -o "$out/client.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/client.o" -framework AppKit -framework Foundation -lobjc -lSystem -o "$app/MacOS/LaunchProbe"
cmp "$app/MacOS/LaunchProbe" "$here/application-main.macho"
cp "$here/Info.plist" "$app/Info.plist"
python3 "$here/make-nib.py" "${@:3}" > "$app/Resources/Base.lproj/Startup.nib"
