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
python3 - "$root" "$out" "$kernel" "$lib" <<'PY'
from pathlib import Path
import runpy, struct, subprocess, sys
root, out, kernel, lib = map(Path, sys.argv[1:])
boot = runpy.run_path(str(root/'scripts/check-arm1176-sudoku.py'))['boot']
boot(out/'worker.bin', [('darwinrun worker', 'darwin: process exit 71')], out/'worker.log')

# This LLD worker ends with a nonzero skip operand, then DONE and padding.
# Change only rebase_size. The zero just outside the stream must not count.
worker = bytearray((out/'worker.macho').read_bytes())
cmd = 32
for _ in range(struct.unpack_from('<I', worker, 16)[0]):
    kind, size = struct.unpack_from('<II', worker, cmd)
    if kind == 0x80000022:  # LC_DYLD_INFO_ONLY
        break
    cmd += size
else:
    raise AssertionError('worker lacks classic dyld info')
offset, size = struct.unpack_from('<II', worker, cmd + 8)
actions = worker[offset:offset+size].rstrip(b'\0')
assert 0 < len(actions) < size, 'expected a terminated worker rebase stream'
for name, extra, expected in [('no-done', 0, 'darwin: unresolved symbol or unsupported fixup'),
                              ('one-done', 1, 'darwin: process exit 71')]:
    struct.pack_into('<I', worker, cmd + 12, len(actions) + extra)
    client, image = out/f'{name}.macho', out/f'{name}.bin'
    client.write_bytes(worker)
    subprocess.run([sys.executable, root/'scripts/pack-sci-image.py', kernel, image,
                    f'20:{client}', f'21:{lib}'], check=True)
    boot(image, [('darwinrun worker', expected)], out/f'{name}.log')
PY
