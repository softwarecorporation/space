#!/usr/bin/env bash
set -euo pipefail
sdk=$(realpath "${1:?usage: check.sh SDK Spectacle.nib kernel.bin libsystem.bin out}"); nib=$(realpath "${2:?}")
kernel=$(realpath "${3:?}"); system=$(realpath "${4:?}"); out=$(realpath -m "${5:?}")
here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../.."); app="$out/Plan.app/Contents"
mkdir -p "$app/MacOS" "$app/Resources"; export TMPDIR="$out"
flags=(-std=c11 -Os -Wall -Wextra -Werror -DSPACE_NIB_STARTUP_PLAN -I"$root/services")
clang-19 "${flags[@]}" -fPIC -shared "$root/services/darwin-nib-reader.c" -o "$out/reader.so"
python3 "$here/check-reader.py" "$out/reader.so" "$nib" "$app/Resources" "$out/release-rows.tsv"
cp "$nib" "$app/Resources/Original.nib"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Probe</string></dict></plist>' >"$app/Info.plist"
flags+=(-target x86_64-apple-macos10.12 -isysroot "$sdk" -fno-stack-protector)
clang-19 "${flags[@]}" -c "$here/probe.c" -o "$out/probe.o"
clang-19 "${flags[@]}" -c "$root/services/darwin-nib-reader.c" -o "$out/reader.o"
ld64.lld-19 -dead_strip -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" \
    "$out/probe.o" "$out/reader.o" -lSystem -o "$app/MacOS/Probe"
python3 "$root/scripts/pack-sci-image.py" "$kernel" "$out/plan-guest.bin" "20:$out/Plan.app" "21:$system" \
    --bundle-resource Original.nib --bundle-resource Permuted.nib --bundle-resource Expanded.nib \
    --bundle-resource Switches.nib --bundle-resource BadSwitch.nib --bundle-resource Gray.nib \
    --bundle-resource Search.nib --bundle-resource BadSearch.nib --bundle-resource Boxes.nib \
    --bundle-resource Scroll.nib --bundle-resource BadScroll.nib --bundle-resource Column.nib \
    --bundle-resource Reusable.nib --bundle-resource Prototype.nib --bundle-resource BadReusable.nib --bundle-resource Tree.nib \
    --bundle-resource BoundTree.nib --bundle-resource Return.nib --bundle-resource Invalid.nib --bundle-resource Popups.nib --bundle-resource Dense.nib
python3 "$here/check-serial.py" "$out"
