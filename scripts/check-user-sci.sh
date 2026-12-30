#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
BUILD_DIR="${BUILD_DIR:-/tmp/space-user-sci-check}"

BUILD_DIR="$BUILD_DIR" "$SCRIPT_DIR/build-user-sci.sh"
# Reuse both compiler outputs unchanged, omitting only the shared library.
python3 "$SCRIPT_DIR/pack-sci-image.py" "$BUILD_DIR/kernel.bin" "$BUILD_DIR/no-library.bin" \
  "5:$BUILD_DIR/user-hello.sci" "6:$BUILD_DIR/user-echo.sci"

python3 - "$BUILD_DIR" <<'PY'
from pathlib import Path
import re
import subprocess
import sys

build = Path(sys.argv[1])
guests = [
    ('hello', 0x70000040, 2, ['hello from user SCI'], 0x4849),
    ('uecho', 0x71000040, 3, ['user echo SCI', '0000000000004543'], 0x4543),
]
for linked, image, log in [(True, 'combined.bin', 'serial.log'), (False, 'no-library.bin', 'no-library.log')]:
    serial = build / log
    with serial.open('wb') as out:
        # The boot UART can consume the first character. A zero guest exit encodes as 1.
        result = subprocess.run([
            'qemu-system-x86_64', '-kernel', build / image, '-m', '256M', '-no-reboot',
            '-device', 'isa-debug-exit,iobase=0xf4', '-display', 'none', '-serial', 'stdio',
        ], input=b'\rhello\ruecho\rhalt\r', stdout=out, timeout=60)
    text = serial.read_text()
    boot, shell, session = text.partition('space interactive shell')
    if result.returncode != 1 or not shell or not session.rstrip().endswith('halting on request'):
        raise SystemExit(f'FAIL: {image} did not boot and halt cleanly (QEMU {result.returncode})\n{text[-1600:]}')
    if ('SCI: library registered at 0x000000003f000040' in boot) != linked:
        raise SystemExit(f'FAIL: unexpected libspace registration in {serial}')

    commands = [part.strip().splitlines() for part in session.split('space> ')[1:] if part.strip()]
    if [lines[0] for lines in commands] != ['hello', 'uecho', 'halt']:
        raise SystemExit(f'FAIL: unexpected command sequence in {serial}\n{session}')
    for (name, entry, count, output, status), lines in zip(guests, commands):
        reply = [line.strip() for line in lines[1:] if line.strip()]
        expected = [f'SCI: manifest ok, caps 0x0000000000000001 entry 0x{entry:016x}']
        if linked:
            expected += [
                r'SCI: domain 0x[0-9a-f]+, mapped 0x[0-9a-f]+ pages, cap check passed',
                f'SCI: bound {count} imports', r'SCI: registered component object id 0x[0-9a-f]+',
                *output, rf'space: sys_exit\(code=0x{status:016x}\) from thread 0x[0-9a-f]+',
                f'SCI: component returned status 0x{status:016x}',
            ]
        else:
            # Both guests call lib-write first. Refusal must precede domain mapping.
            expected.append('SCI: DENIED unresolved import lib-write')
        if not re.fullmatch('\n'.join(expected), '\n'.join(reply)):
            raise SystemExit(f'FAIL: unexpected {name} response in {serial}\n{session}')
PY

echo "PASS: hello and uecho ran with libspace and refused missing imports before domain mapping"
python3 "$SCRIPT_DIR/check-user-sci-reclaim.py" "$BUILD_DIR"
