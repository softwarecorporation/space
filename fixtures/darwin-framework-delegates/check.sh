#!/usr/bin/env bash
set -euo pipefail
sdk=$(realpath "${1:?usage: check.sh SDK Spectacle.nib kernel.bin providers-directory out}")
nib=$(realpath "${2:?}"); kernel=$(realpath "${3:?}"); p=$(realpath "${4:?}")
out=$(realpath -m "${5:?}"); here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../..")
[[ $(sha256sum "$nib" | cut -d' ' -f1) == 05db1252c7787601fbeed032835166ca0a97731317f760587c3509e57efb1e5e ]]
app="$out/Framework.app/Contents"; mkdir -p "$app/MacOS" "$app/Resources"; export TMPDIR="$out"
flags=(-Os -Wall -Wextra -Werror -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-stack-protector -I"$root/services")
clang-19 "${flags[@]}" -DSPACE_NIB_STARTUP_PLAN -c "$root/services/darwin-nib-reader.c" -o "$out/reader.o"
clang-19 "${flags[@]}" -c "$root/services/darwin-nib-binding.m" -o "$out/bind.o"
clang-19 "${flags[@]}" -fno-objc-arc -c "$here/probe.m" -o "$out/probe.o"
ld64.lld-19 -dead_strip -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/probe.o" "$out/reader.o" "$out/bind.o" -framework AppKit -framework Foundation -lobjc -lSystem -o "$app/MacOS/Probe"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Probe</string></dict></plist>' >"$app/Info.plist"
cp "$nib" "$app/Resources/Original.nib"
python3 "$root/scripts/pack-sci-image.py" "$kernel" "$out/guest.bin" "20:$out/Framework.app" "21:$p/libsystem.bin" \
    "23:$p/foundation.bin" "24:$p/libobjc.bin" "27:$p/appkit.bin" "29:$p/corefoundation.bin" --bundle-resource Original.nib
python3 "$here/check-serial.py" "$out"
