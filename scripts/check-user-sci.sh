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

# A boot-table guest ends at its first INT80 or SYSCALL, and that result becomes
# its exit status. One raw guest per refused syscall; three per image.
python3 - "$BUILD_DIR" "$SCRIPT_DIR/pack-sci-image.py" <<'PY'
from pathlib import Path
import re
import struct
import subprocess
import sys

build, pack = Path(sys.argv[1]), sys.argv[2]
REFUSED = 0xffffffffffffffff

def syscall(number, arg1=0, arg2=0, arg3=0, trap=b'\xcd\x80'):
    return (b'\xb8' + struct.pack('<I', number) + b'\xbf' + struct.pack('<I', arg1)
            + b'\xbe' + struct.pack('<I', arg2) + b'\xba' + struct.pack('<I', arg3) + trap)

def guest(caps, code):
    return struct.pack('<4Q', 0x5343490000000001, caps, 0x40000020, 32 + len(code)) + code

# A guest without serial lacks capability 1. Send, receive and close refuse a
# channel the guest does not own, whatever its capabilities, and a one-shot
# guest never owns one. Mint, revoke and unknown numbers are never served, and
# write refuses any buffer outside the shared page. A boot-table guest has no
# shared page mapped, so write and read are refused even with serial declared.
# Each entry is (name, image, kernel lines, status).
images = [
    [('write without serial', guest(0, syscall(0, 1, 0x70000000, 4)), [], REFUSED),
     ('read without serial', guest(0, syscall(1, 0, 0x70000000, 4)), [], REFUSED),
     ('send to an unowned channel', guest(1, syscall(6, 1, 0, 0, b'\x0f\x05')), [], REFUSED)],
    [('receive from an unowned channel', guest(1, syscall(7, 1)), [], REFUSED),
     ('close an unowned channel', guest(1, syscall(8, 1)), [], REFUSED),
     ('mint', guest(1, syscall(9, 0, 0)), [], REFUSED)],
    [('revoke', guest(1, syscall(10, 0)), [], REFUSED),
     ('unknown number', guest(1, syscall(0x7f)), ['space: unknown syscall 0x000000000000007f'], REFUSED),
     ('write outside the shared page', guest(1, syscall(0, 1, 0x40000000, 4)), [], REFUSED)],
    [('write without a shared page', guest(1, syscall(0, 1, 0x70000000, 4)), [], REFUSED),
     ('read without a shared page', guest(1, syscall(1, 0, 0x70000000, 4)), [], REFUSED),
     ('create a channel without graph', guest(1, syscall(5, 1)), [], 0)],
]
for index, probes in enumerate(images):
    records = []
    for kind, (_, image, _, _) in zip((1, 5, 6), probes):
        path = build / f'syscall-{index}-{kind}.sci'
        path.write_bytes(image)
        records.append(f'{kind}:{path}')
    packed = build / f'syscall-{index}.bin'
    subprocess.run([sys.executable, pack, build / 'kernel.bin', packed, *records], check=True, stdout=subprocess.DEVNULL)
    serial = build / f'syscall-{index}.log'
    with serial.open('wb') as out:
        # The boot UART can consume the first character. A zero guest exit encodes as 1.
        result = subprocess.run([
            'qemu-system-x86_64', '-kernel', packed, '-m', '256M', '-no-reboot',
            '-device', 'isa-debug-exit,iobase=0xf4', '-display', 'none', '-serial', 'stdio',
        ], input=b'\rsci\rhello\ruecho\rhalt\r', stdout=out, timeout=60)
    text = serial.read_bytes().decode(errors='replace')
    boot, shell, session = text.partition('space interactive shell')
    if result.returncode != 1 or not shell or not session.rstrip().endswith('halting on request'):
        raise SystemExit(f'FAIL: syscall image {index} did not boot and halt cleanly (QEMU {result.returncode})\n{text[-1600:]}')
    commands = [part.strip().splitlines() for part in session.split('space> ')[1:] if part.strip()]
    if [lines[0] for lines in commands] != ['sci', 'hello', 'uecho', 'halt']:
        raise SystemExit(f'FAIL: unexpected command sequence in {serial}\n{session}')
    for (name, image, kernel_lines, status), lines in zip(probes, commands):
        caps, = struct.unpack_from('<Q', image, 8)
        expected = [f'SCI: manifest ok, caps 0x{caps:016x} entry 0x0000000040000020',
                    r'SCI: domain 0x[0-9a-f]+, mapped 0x0000000000000001 pages, cap check passed',
                    r'SCI: registered component object id 0x[0-9a-f]+', *kernel_lines,
                    f'SCI: component returned status 0x{status:016x}']
        reply = [line.strip() for line in lines[1:] if line.strip()]
        if not re.fullmatch('\n'.join(expected), '\n'.join(reply)):
            raise SystemExit(f'FAIL: unexpected {name} response in {serial}\n{session}')
PY

echo "PASS: hello and uecho ran with libspace and refused missing imports before domain mapping"
echo "PASS: twelve syscalls a boot-table guest cannot use each returned their documented refusal"
python3 "$SCRIPT_DIR/check-user-sci-reclaim.py" "$BUILD_DIR"
