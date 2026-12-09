#!/usr/bin/env bash
set -euo pipefail
sdk=$(realpath "${1:?usage: check-connected.sh SDK Spectacle.nib kernel.bin providers-dir out}")
nib=$(realpath "${2:?}"); kernel=$(realpath "${3:?}"); p=$(realpath "${4:?}"); out=$(realpath -m "${5:?}")
here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../..")
mkdir -p "$out"; export TMPDIR="$out"
python3 "$here/connected-nib.py" "$nib" header > "$out/expected.h"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror -fobjc-arc -fno-stack-protector \
    -I"$out" -c "$here/connected.m" -o "$out/client.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" "$out/client.o" \
    -framework AppKit -framework Foundation -lobjc -lSystem -o "$out/LaunchProbe"
for mode in connected remapped bad-action wrong-type missing-class missing-method; do
    run="$out/$mode"; app="$run/LaunchProbe.app/Contents"; mkdir -p "$app/MacOS" "$app/Resources"
    cp "$here/Info.plist" "$app/Info.plist"; cp "$out/LaunchProbe" "$app/MacOS/LaunchProbe"
    python3 "$here/connected-nib.py" "$nib" "$mode" > "$app/Resources/Startup.nib"
    python3 "$root/scripts/pack-sci-image.py" "$kernel" "$run/guest.bin" "20:$run/LaunchProbe.app" \
        "21:$p/libsystem.bin" "23:$p/foundation.bin" "24:$p/libobjc.bin" "27:$p/appkit.bin" "29:$p/corefoundation.bin"
    python3 "$here/check-connected.py" "$run" "$mode"
done
