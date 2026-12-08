#!/usr/bin/env bash
set -euo pipefail
sdk=$(realpath "${1:?usage: check.sh SDK Spectacle.nib kernel.bin providers-directory out}")
nib=$(realpath "${2:?}"); kernel=$(realpath "${3:?}"); providers=$(realpath "${4:?}")
out=$(realpath -m "${5:?}"); here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../..")
[[ $(sha256sum "$nib" | cut -d' ' -f1) == 05db1252c7787601fbeed032835166ca0a97731317f760587c3509e57efb1e5e ]]
mkdir -p "$out"; export TMPDIR="$out"
flags=(-Os -Wall -Wextra -Werror -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-stack-protector -I"$root/services")
clang-19 "${flags[@]}" -DSPACE_NIB_STARTUP_PLAN -c "$root/services/darwin-nib-reader.c" -o "$out/reader.o"
clang-19 "${flags[@]}" -c "$root/services/darwin-nib-binding.m" -o "$out/bind.o"
for selector in forwardParcel deliver; do
    run="$out/$selector"; app="$run/Actions.app/Contents"; mkdir -p "$app/MacOS" "$app/Resources"
    variant=(); if [[ $selector == deliver ]]; then variant=(-DRENAMED); fi
    clang-19 "${flags[@]}" "${variant[@]}" -c "$here/probe.m" -o "$run/probe.o"
    ld64.lld-19 -dead_strip -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
        "$run/probe.o" "$out/reader.o" "$out/bind.o" -framework AppKit -framework Foundation -lobjc -lSystem -o "$app/MacOS/Probe"
    printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Probe</string></dict></plist>' >"$app/Info.plist"
    cp "$nib" "$app/Resources/Original.nib"
    python3 "$root/scripts/pack-sci-image.py" "$kernel" "$run/guest.bin" "20:$run/Actions.app" \
        "21:$providers/libsystem.bin" "23:$providers/foundation.bin" "24:$providers/libobjc.bin" \
        "27:$providers/appkit.bin" "29:$providers/corefoundation.bin" --bundle-resource Original.nib
    python3 "$here/check-serial.py" "$run" "$selector"
done
