#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: rebuild.sh /path/to/MacOSX10.12.sdk output-directory}
out=${2:?missing output-directory}
here=$(dirname "$(realpath "$0")")
framework="$here/../darwin-image-classes/ImageClasses.app/Contents/Frameworks/Markers.framework/Versions/A/Markers"
mkdir -p "$out"
export TMPDIR="$(realpath "$out")"
# Use the synthesized objc_setProperty/getProperty calls used by SUHost.
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
  -fobjc-runtime=macosx-10.7 -fno-objc-exceptions -fno-stack-protector -c "$here/main.m" -o "$out/main.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
  -rpath '@executable_path/../Frameworks' "$out/main.o" "$framework" -lobjc -framework Foundation \
  -framework CoreFoundation -lSystem -o "$out/client.macho"
cmp "$out/client.macho" "$here/client.macho"
