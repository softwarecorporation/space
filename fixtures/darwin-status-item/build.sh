#!/usr/bin/env bash
set -euo pipefail
sdk=$(realpath "${1:?SDK}"); car=$(realpath "${2:?release Assets.car}"); out=$(realpath -m "${3:?out}")
here=$(dirname "$(realpath "$0")"); app="$out/StatusProbe.app/Contents"
mkdir -p "$app/MacOS" "$app/Resources"; export TMPDIR="$out"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
  -fno-objc-arc -fno-stack-protector -c "$here/client.m" -o "$out/client.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" "$out/client.o" \
  -framework AppKit -framework Foundation -lobjc -lSystem -o "$app/MacOS/StatusProbe"
cp "$here/Info.plist" "$app/Info.plist"; cp "$car" "$app/Resources/Assets.car"
