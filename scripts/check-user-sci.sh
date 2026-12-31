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
import os
from pathlib import Path
import re
import select
import struct
import subprocess
import sys
import time

build, pack = Path(sys.argv[1]), sys.argv[2]
REFUSED = 0xffffffffffffffff

def syscall(number, arg1=0, arg2=0, arg3=0, trap=b'\xcd\x80'):
    return (b'\xb8' + struct.pack('<I', number) + b'\xbf' + struct.pack('<I', arg1)
            + b'\xbe' + struct.pack('<I', arg2) + b'\xba' + struct.pack('<I', arg3) + trap)

def guest(caps, code):
    return struct.pack('<4Q', 0x5343490000000001, caps, 0x40000020, 32 + len(code)) + code

def run(image, commands):
    """Boot an image, send the commands once the shell has greeted, and return the
    serial output with the emulator's exit status. Bytes sent during boot can be
    consumed before the shell reads them. Output is read until the emulator ends."""
    vm = subprocess.Popen([
        'qemu-system-x86_64', '-kernel', image, '-m', '256M', '-no-reboot',
        '-device', 'isa-debug-exit,iobase=0xf4', '-display', 'none', '-serial', 'stdio',
    ], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    output = bytearray()
    ended = False
    try:
        def read_output(seconds, marker):
            """Read until the marker appears, the emulator ends or the time is up."""
            nonlocal ended
            deadline = time.monotonic() + seconds
            start = len(output)
            while marker is None or marker not in output[start:]:
                remaining = deadline - time.monotonic()
                if remaining <= 0 or not select.select([vm.stdout], [], [], remaining)[0]:
                    break
                block = os.read(vm.stdout.fileno(), 65536)
                if not block:
                    ended = True
                    break
                output.extend(block)
            return marker is not None and marker in output[start:]
        if not read_output(90, b'space interactive shell'):
            raise SystemExit(f'FAIL: the shell did not greet\n{ascii(bytes(output[-600:]))}')
        vm.stdin.write(commands)
        vm.stdin.flush()
        if not read_output(30, b'  halting on request\n'):
            raise SystemExit(f'FAIL: the shell did not halt\n{ascii(bytes(output[-600:]))}')
        # Output after the halt line belongs to the transcript, so read until the
        # emulator ends. Reaching the time limit means some of it may be missing.
        read_output(20, None)
        if not ended:
            raise SystemExit(f'FAIL: the emulator did not end within 20 seconds of the halt line\n{ascii(bytes(output[-600:]))}')
        try:
            status = vm.wait(timeout=5)
        except subprocess.TimeoutExpired:
            raise SystemExit(f'FAIL: the emulator did not end after the halt line\n{ascii(bytes(output[-600:]))}')
    except BaseException:
        vm.kill()
        vm.wait()
        raise
    return bytes(output), status

# A guest without serial lacks capability 1. Send, receive and close refuse a
# channel the guest does not own, whatever its capabilities, and a one-shot
# guest never owns one. Mint, revoke and unknown numbers are never served, and
# write refuses any buffer outside the shared page. A boot-table guest has no
# shared page mapped, so write and read are refused even with serial declared.
# The kernel also runs the guest in slot 1 once during boot, so that slot must hold
# a refusal that returns at once. A caller with a page mapped is checked by
# scripts/check-user-sci-shared-page.py.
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
    transcript = build / f'syscall-{index}.log'
    output, qemu_exit = run(packed, b'sci\rhello\ruecho\rhalt\r')
    transcript.write_bytes(output)
    # Loader lines end with one line feed. Every reply is compared as raw bytes,
    # so a space, a blank line, a repeated prompt or any other byte fails the check.
    boot, shell, session = output.partition(b'space interactive shell')
    replies = session.split(b'space> ')[1:]
    # The emulator must end by itself with the status a zero guest exit encodes as.
    if qemu_exit != 1 or not shell or len(replies) != 4:
        raise SystemExit(f'FAIL: syscall image {index} did not boot, answer four commands and halt cleanly (QEMU {qemu_exit})\n{ascii(output[-600:])}')
    if ([reply.partition(b'\n')[0] for reply in replies] != [b'sci', b'hello', b'uecho', b'halt']
            or replies[-1] != b'halt\n  halting on request\n'):
        raise SystemExit(f'FAIL: unexpected command sequence in {transcript}\n{ascii(session)}')
    for (name, image, kernel_lines, status), reply in zip(probes, replies):
        caps, = struct.unpack_from('<Q', image, 8)
        # The domain and object numbers vary between boots.
        pattern = (reply.partition(b'\n')[0]
                   + rb'\n  SCI: manifest ok, caps 0x%016x entry 0x0000000040000020\n'
                   rb'  SCI: domain 0x[0-9a-f]+, mapped 0x0000000000000001 pages, cap check passed\n'
                   rb'  SCI: registered component object id 0x[0-9a-f]+\n'
                   + b''.join(re.escape(line.encode()) + b'\n' for line in kernel_lines)
                   + rb'  SCI: component returned status 0x%016x\n') % (caps, status)
        if not re.fullmatch(pattern, reply):
            raise SystemExit(f'FAIL: unexpected {name} response in {transcript}\n{ascii(reply)}')
PY

echo "PASS: hello and uecho ran with libspace and refused missing imports before domain mapping"
echo "PASS: twelve syscalls a boot-table guest cannot use each returned their documented refusal"
python3 "$SCRIPT_DIR/check-user-sci-reclaim.py" "$BUILD_DIR"
