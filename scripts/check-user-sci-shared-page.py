#!/usr/bin/env python3
"""Check write and read for a caller that has a shared page, in a disposable kernel.

The stock loader gives a boot-table guest no shared page, so
scripts/check-user-sci.sh can only show that such a guest is refused. This
check copies the sources and instruments the copy of the loader to give an
entering guest a shared page and report its first and last words. A caller with a
page mapped is served inside the window and refused outside it, both before
the window and across its end. A refusal writes nothing and consumes no input.
The kernel runs the guest in the first boot-table slot once more during boot,
so that slot holds a refusal in both images.

Usage, with a new or empty output directory:
  python3 scripts/check-user-sci-shared-page.py --in /path/to/in --out /tmp/shared-page

The serial transcripts are written to the output directory. Nothing in the
stock kernel or loader is changed.
"""
import argparse
import os
from pathlib import Path
import re
import select
import shutil
import struct
import subprocess
import sys
import time

parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
parser.add_argument('--in', dest='compiler', required=True)
parser.add_argument('--out', type=Path, required=True)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
out = args.out.resolve()
if out.exists() and any(out.iterdir()):
    parser.error('--out must be new or empty')
out.mkdir(parents=True, exist_ok=True)

ENTRY = 0x40000020
PAGE = 0x70000000
REFUSED = 0xffffffffffffffff


def syscall(number, arg1=0, arg2=0, arg3=0):
    return (b'\xb8' + struct.pack('<I', number) + b'\xbf' + struct.pack('<I', arg1)
            + b'\xbe' + struct.pack('<I', arg2) + b'\xba' + struct.pack('<I', arg3) + b'\xcd\x80')


def guest(caps, code):
    return struct.pack('<4Q', 0x5343490000000001, caps, ENTRY, 32 + len(code)) + code


# mov dword [PAGE], imm32: the guest fills its own shared page.
put = b'\xc7\x04\x25' + struct.pack('<I', PAGE) + b'ABCD'
# One raw guest per slot, each declared with serial. The kernel also runs the
# guest in slot 1 once during boot, so that slot holds a refusal, which returns
# at once; a served read there would wait for input before the shell exists.
# Each entry is (label, expected status, bytes the guest writes before its
# status line, expected first word). The read starts one byte in so there are
# sentinels on both sides. The fourth requested byte must survive the newline.
untouched = b'ZZZZZZZZ'
images = {
    'write': (b'sci\rhello\ruecho\rhalt\r', [
        ('before the window', REFUSED, b'', untouched),
        ('inside the window', 4, b'ABCD', b'ABCDZZZZ'),
        ('across the window end', REFUSED, b'', untouched)]),
    'read': (b'sci\rhello\rab\nuecho\rhalt\r', [
        ('before the window', REFUSED, b'', untouched),
        ('inside the window', 3, b'', b'Zab\nZZZZ'),
        ('across the window end', REFUSED, b'', untouched)]),
}
probes = {
    'write': [syscall(0, 1, ENTRY, 4), put + syscall(0, 1, PAGE, 4), syscall(0, 1, PAGE + 4094, 4)],
    'read': [syscall(1, 0, ENTRY, 4), syscall(1, 0, PAGE + 1, 4), syscall(1, 0, PAGE + 4094, 4)],
}

tree = out / 'tree'
for name in ('boot', 'kernel', 'components', 'services', 'protocol'):
    shutil.copytree(root / name, tree / name, ignore=shutil.ignore_patterns('.sdt'))
loader = tree / 'components/runtime/sci-loader.in'
text = loader.read_text()
anchor = '  let status = domain-enter-user(entry, cap-info, domain)\n'
if text.count(anchor) != 1:
    raise SystemExit('the loader entry point changed; update this check')
# The before-window destination is the guest's entry, not the shared page.
loader.write_text(text.replace(anchor, '''  let shared = domain-create-shared-page(0, domain, COMP-SHARED-VIRT, COMP-SHARED-VIRT)
  if shared == 0 { return -1 }
  mem-fill64(shared, 0x5a5a5a5a5a5a5a5a, 512)
  let original = load64(load-addr + header)
''' + anchor + '''  if load64(load-addr + header) != original { serial-line(port, "entry changed") }
  serial-write-cstr(port, "  page edges: ")
  serial-write-hex(port, load64(shared))
  serial-write-cstr(port, " ")
  serial-write-hex(port, load64(shared + 4088))
  serial-nl(port)
'''))
subprocess.run(['nasm', '-f', 'bin', str(tree / 'boot/multiboot.asm'), '-o', str(out / 'trampoline.bin')], check=True)
subprocess.run([args.compiler, 'compile', '--path', str(tree / 'kernel/kernel-root.in'), '--entry', 'kernel-entry',
                '--emit', 'boot', '--trampoline', str(out / 'trampoline.bin'), '--target', 'native',
                '--target-triple', 'x86_64-unknown-none', '--linkage', 'static-lib', '--out', str(out / 'kernel.bin')],
               check=True, stdout=subprocess.DEVNULL)

def boot(packed, feed):
    """Run one image and return its serial output with the emulator's exit status.
    Commands go in only after the shell greets: bytes sent during boot may be
    consumed before the shell reads. Output is read until the emulator ends."""
    vm = subprocess.Popen(['qemu-system-x86_64', '-kernel', str(packed), '-m', '256M', '-no-reboot',
                           '-device', 'isa-debug-exit,iobase=0xf4', '-display', 'none', '-serial', 'stdio'],
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    received = bytearray()
    ended = False
    try:
        def read_output(seconds, marker):
            """Read until the marker appears, the emulator ends or the time is up."""
            nonlocal ended
            deadline = time.monotonic() + seconds
            start = len(received)
            while marker is None or marker not in received[start:]:
                remaining = deadline - time.monotonic()
                if remaining <= 0 or not select.select([vm.stdout], [], [], remaining)[0]:
                    break
                block = os.read(vm.stdout.fileno(), 65536)
                if not block:
                    ended = True
                    break
                received.extend(block)
            return marker is not None and marker in received[start:]
        if not read_output(90, b'space interactive shell'):
            raise SystemExit(f'the shell did not greet\n{ascii(bytes(received[-500:]))}')
        vm.stdin.write(feed)
        vm.stdin.flush()
        if not read_output(30, b'  halting on request\n'):
            raise SystemExit(f'the shell did not halt\n{ascii(bytes(received[-500:]))}')
        # Output after the halt line belongs to the transcript, so read until the
        # emulator ends. Reaching the time limit means some of it may be missing.
        read_output(20, None)
        if not ended:
            raise SystemExit(f'the emulator did not end within 20 seconds of the halt line\n{ascii(bytes(received[-500:]))}')
        try:
            status = vm.wait(timeout=5)
        except subprocess.TimeoutExpired:
            raise SystemExit(f'the emulator did not end after the halt line\n{ascii(bytes(received[-500:]))}')
    except BaseException:
        (out / 'failed.serial.txt').write_bytes(bytes(received))
        vm.kill()
        vm.wait()
        raise
    return bytes(received), status

for name, (feed, expected) in images.items():
    records = []
    for kind, image in zip((1, 5, 6), probes[name]):
        path = out / f'{name}-{kind}.sci'
        path.write_bytes(guest(1, image))
        records.append(f'{kind}:{path}')
    packed = out / f'{name}.bin'
    subprocess.run([sys.executable, root / 'scripts/pack-sci-image.py', out / 'kernel.bin', packed, *records],
                   check=True, stdout=subprocess.DEVNULL)
    transcript = out / f'{name}.serial.txt'
    output, qemu_exit = boot(packed, feed)
    transcript.write_bytes(output)
    boot_bytes, shell, session = output.partition(b'space interactive shell')
    # Keep every piece between two prompts: a repeated prompt is output too.
    replies = session.split(b'space> ')[1:]
    sent = [b'sci', b'hello', b'uecho', b'halt']
    # The emulator must end by itself with the status a zero guest exit encodes as.
    if (qemu_exit != 1 or not shell or len(replies) != len(sent)
            or [reply.partition(b'\n')[0] for reply in replies] != sent):
        raise SystemExit(f'FAIL: the {name} image did not answer exactly the commands sent and halt cleanly '
                         f'(QEMU {qemu_exit})\n{ascii(session[-600:])}')
    for (label, status, written, first), command, reply in zip(expected, sent, replies):
        # Loader lines end with one line feed. The domain and object numbers vary.
        edges = b'  page edges: %016x %016x\n' % (int.from_bytes(first, 'little'), int.from_bytes(untouched, 'little'))
        pattern = (command + rb'\n  SCI: manifest ok, caps 0x0000000000000001 entry 0x0000000040000020\n'
                   rb'  SCI: domain 0x[0-9a-f]+, mapped 0x0000000000000001 pages, cap check passed\n'
                   rb'  SCI: registered component object id 0x[0-9a-f]+\n'
                   + re.escape(written + edges) + rb'  SCI: component returned status 0x%016x\n') % status
        if not re.fullmatch(pattern, reply):
            raise SystemExit(f'FAIL: unexpected reply for {name} {label}\n{ascii(reply)}')
        print(f'ok: {name} {label}: ' + ('served' if status != REFUSED else 'refused'))
    if replies[-1] != b'halt\n  halting on request\n':
        raise SystemExit(f'FAIL: unexpected end of the {name} session\n{ascii(replies[-1])}')
    print(f'PASS: {name} by a caller with a shared page is served inside the window and refused outside it')
