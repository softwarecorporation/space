#!/usr/bin/env bash
set -euo pipefail
sdk=$(realpath "${1:?usage: check.sh MacOSX10.12.sdk kernel.bin libsystem.bin output-directory}")
kernel=$(realpath "${2:?}"); lib=$(realpath "${3:?}"); out=$(realpath -m "${4:?}")
here=$(dirname "$(realpath "$0")"); root=$(realpath "$here/../..")
mkdir -p "$out"; export TMPDIR="$out"
for file in client.c traps.S; do
    clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror \
        -ffreestanding -fno-stack-protector -c "$here/$file" -o "$out/${file%.*}.o"
done
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" -dead_strip \
    "$out/client.o" "$out/traps.o" -lSystem -o "$out/client.macho"
python3 "$root/scripts/pack-sci-image.py" "$kernel" "$out/guest.bin" "20:$out/client.macho" "21:$lib"
python3 "$here/check-serial.py" "$out"
