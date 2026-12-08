#!/usr/bin/env bash
set -euo pipefail
sdk=$(realpath "${1:?usage: check-qemu.sh SDK Assets.car kernel.bin out libsystem.bin}"); car=$(realpath "${2:?}"); kernel=$(realpath "${3:?}")
out=$(realpath -m "${4:?}"); here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../..")
system=$(realpath "${5:?missing built Darwin libsystem.bin}")
[[ $(sha256sum "$car" | cut -d' ' -f1) == 9d31655d6fdc663f27af0945c815d47a46b86b78635d9c7cac80d204fb68eec5 ]]
app="$out/AssetProbe.app/Contents"; mbed="$out/car-hash"; mkdir -p "$app/MacOS" "$app/Resources" "$mbed"
export TMPDIR="$out"
bash "$here/build-reader.sh" "$sdk" "$out"
z="$out/car-zlib"
clang -std=c11 -Os -fPIC -shared -Wl,-Bsymbolic -DZ_SOLO -I"$z" "$root/services/darwin-asset-catalog.c" \
    "$z"/{adler32,crc32,inflate,inffast,inftrees,zutil}.c -o "$out/car-reader.so"
python3 "$here/check-reader.py" "$out/car-reader.so" "$car"
git -C "${MBEDTLS_DIR:-$root/.amp/in/orb-backup/mbedtls}" archive 2fc8413bfcb51354c8e679141b17b3f1a5942561 \
    LICENSE include library/{common.h,sha256.c} | tar -x -C "$mbed"
cp "$mbed/LICENSE" "$app/Resources/LICENSE.MbedTLS"; cp "$z/LICENSE" "$app/Resources/LICENSE.zlib"
flags=(-target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -fno-stack-protector -D_FORTIFY_SOURCE=0
    '-DMBEDTLS_CONFIG_FILE="mbedtls_config.h"' -I"$root/services/darwin-security" -I"$mbed/include")
clang-19 "${flags[@]}" -c "$mbed/library/sha256.c" -o "$out/sha256.o"
clang-19 "${flags[@]}" -Wall -Wextra -Werror -c "$here/client.c" -o "$out/car-client.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" -dead_strip \
    "$out/car-client.o" "$out/sha256.o" "$out/libspacecar.a" -lSystem -o "$app/MacOS/AssetProbe"
printf '%s\n' '<plist version="1.0"><dict><key>CFBundleExecutable</key><string>AssetProbe</string></dict></plist>' >"$app/Info.plist"
cp "$car" "$app/Resources/Assets.car"; cmp "$car" "$app/Resources/Assets.car"
python3 "$root/scripts/pack-sci-image.py" --bundle-resource Assets.car "$kernel" "$out/asset-guest.bin" "20:$out/AssetProbe.app" "21:$system"
python3 "$here/check-serial.py" "$out"
