#!/usr/bin/env bash
set -euo pipefail
sdk=${1:?usage: check-qemu.sh SDK Spectacle-1.2.nib kernel.bin output-directory [Assets.car]}
nib=${2:?}; kernel=${3:?}; out=${4:?}; car=${5:-}
here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../..")
[[ $(sha256sum "$nib" | cut -d' ' -f1) == 05db1252c7787601fbeed032835166ca0a97731317f760587c3509e57efb1e5e ]]
codecs=()
if [[ -n $car ]]; then
    : "${ZLIB_DIR:?set ZLIB_DIR to the pinned source checkout for the catalog reader}"
    [[ $(sha256sum "$car" | cut -d' ' -f1) == 9d31655d6fdc663f27af0945c815d47a46b86b78635d9c7cac80d204fb68eec5 ]]
fi
mkdir -p "$out/providers"; out=$(realpath "$out"); export TMPDIR="$out"
app="$out/DialogProbe.app/Contents"
mkdir -p "$app/MacOS" "$app/Resources/Base.lproj"
clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Wall -Wextra -Werror -Os -fno-objc-arc \
    -fno-stack-protector -c "$here/client.m" -o "$out/client.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" "$out/client.o" \
    -framework AppKit -framework Foundation -lobjc -lSystem -o "$app/MacOS/DialogProbe"
cp "$here/Info.plist" "$app/Info.plist"; cp "$nib" "$app/Resources/Base.lproj/Dialog.nib"
cmp "$nib" "$app/Resources/Base.lproj/Dialog.nib"
clang -std=c11 -Os -fPIC -shared -DSPACE_NIB_WINDOW_PROJECTION "$root/services/darwin-nib-reader.c" -o "$out/reader.so"
python3 "$here/check-reader.py" "$out/reader.so" "$nib"
source "$root/scripts/darwin-providers.sh"; build_darwin_providers "$out/providers"
p="$out/providers"
[[ -z $car ]] || codecs=("38:$p/zlib.bin")
providers=("21:$p/libsystem.bin" "23:$p/foundation.bin" "24:$p/libobjc.bin" "27:$p/appkit.bin" "29:$p/corefoundation.bin")
python3 "$root/scripts/pack-sci-image.py" "$kernel" "$out/guest.bin" "20:$out/DialogProbe.app" "${providers[@]}" "${codecs[@]}"
python3 "$here/check-serial.py" "$out"
python3 "$here/check-modal.py" "$out/guest.bin" "$out/missing-live" missing

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Wall -Wextra -Werror -Os -fno-objc-arc \
    -fno-stack-protector -c "$here/sdk-modal.m" -o "$out/sdk.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" "$out/sdk.o" \
    -framework AppKit -framework Foundation -lobjc -lSystem -o "$out/sdk.macho"
python3 "$root/scripts/pack-sci-image.py" "$kernel" "$out/sdk-kernel.bin" "20:$out/sdk.macho" "${providers[@]}"
python3 "$here/check-modal.py" "$out/sdk-kernel.bin" "$out/sdk-live" sdk
if [[ -n $car ]]; then
    cp "$car" "$app/Resources/Assets.car"
    python3 "$root/scripts/pack-sci-image.py" --bundle-resource Assets.car "$kernel" "$out/catalog.bin" \
        "20:$out/DialogProbe.app" "${providers[@]}" "${codecs[@]}"
    python3 "$here/check-modal.py" "$out/catalog.bin" "$out/catalog-live" catalog "$car"
    # Same client and assets. Remove only the codec from the package.
    python3 "$root/scripts/pack-sci-image.py" --bundle-resource Assets.car "$kernel" "$out/no-codec.bin" \
        "20:$out/DialogProbe.app" "${providers[@]}"
    python3 "$here/check-modal.py" "$out/no-codec.bin" "$out/no-codec-live" no-codec
fi
