#!/usr/bin/env bash
set -euo pipefail
sdk=$(realpath "${1:?usage: check.sh SDK Spectacle.app kernel.bin providers-directory out}")
release=$(realpath "${2:?}"); kernel=$(realpath "${3:?}"); providers=$(realpath "${4:?}")
out=$(realpath -m "${5:?}"); here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../..")
mkdir -p "$out"; export TMPDIR="$out"
python3 "$here/check-release.py" "$release"
flags=(-Os -Wall -Wextra -Werror -DSPACE_NIB_STARTUP_PLAN -I"$root/services" -target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-stack-protector)
clang-19 "${flags[@]}" -c "$root/services/darwin-nib-reader.c" -o "$out/reader.o"
clang-19 "${flags[@]}" -c "$root/services/darwin-nib-binding.m" -o "$out/binding.o"
for key in envelope mailbox; do
    app="$out/$key/Bind.app/Contents"
    mkdir -p "$app/Resources" "$app/MacOS"
    cp "$release/Contents/Resources/Base.lproj/Spectacle.nib" "$app/Resources/Original.nib"
    printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Probe</string></dict></plist>' >"$app/Info.plist"
    variant=(); if [[ $key == mailbox ]]; then variant=(-DRENAMED); fi
    clang-19 "${flags[@]}" "${variant[@]}" -fobjc-arc -c "$here/probe.m" -o "$out/$key/probe.o"
    ld64.lld-19 -dead_strip -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
        "$out/$key/probe.o" "$out/reader.o" "$out/binding.o" -framework AppKit -framework Foundation -lobjc -lSystem -o "$app/MacOS/Probe"
    python3 "$root/scripts/pack-sci-image.py" "$kernel" "$out/$key/guest.bin" "20:$out/$key/Bind.app" \
        "21:$providers/libsystem.bin" "24:$providers/libobjc.bin" "23:$providers/foundation.bin" \
        "27:$providers/appkit.bin" "29:$providers/corefoundation.bin" --bundle-resource Original.nib
    python3 "$here/check-serial.py" "$out/$key" "$key"
done
