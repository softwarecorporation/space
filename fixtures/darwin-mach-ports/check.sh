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

clang-19 -target x86_64-apple-macos10.12 -isysroot "$sdk" -Os -Wall -Wextra -Werror -fblocks \
    -fno-stack-protector -c "$here/worker.c" -o "$out/worker.o"
ld64.lld-19 -arch x86_64 -platform_version macos 10.12 10.12 -syslibroot "$sdk" -dead_strip \
    "$out/worker.o" "$out/traps.o" -lSystem -o "$out/worker.macho"
python3 "$root/scripts/pack-sci-image.py" "$kernel" "$out/worker.bin" "20:$out/worker.macho" "21:$lib"
python3 - "$root" "$out" <<'PY'
from pathlib import Path
import runpy, sys
root, out = map(Path, sys.argv[1:])
boot = runpy.run_path(str(root/'scripts/check-arm1176-sudoku.py'))['boot']
boot(out/'worker.bin', [('darwinrun worker', 'darwin: process exit 71')], out/'worker.log')
PY
