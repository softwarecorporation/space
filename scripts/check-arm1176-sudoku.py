#!/usr/bin/env python3
"""Run Sudoku 1.0.2's ARM ZBCell accessors, not the app, in a Space guest process."""
import argparse
import hashlib
from pathlib import Path
import plistlib
import re
import selectors
import shutil
import struct
import subprocess
import sys
import time


PACK = Path(__file__).with_name('pack-sci-image.py')
SUDOKU_SHA256 = '1e6599a692bf3882d40c321515d730ebca98e37cba80489ad44ffaffddf3624c'
DATA = 0x100000
NUMBER, EDITABLE = 0x14, 0x18


def release_text(binary):
    raw = binary.read_bytes()
    if hashlib.sha256(raw).hexdigest() != SUDOKU_SHA256:
        raise ValueError('expected unchanged Sudoku.app/Sudoku from sudoku-1.0.2.zip')
    objdump = shutil.which('llvm-objdump') or 'llvm-objdump-19'
    listing = subprocess.check_output([objdump, '--macho', '--private-headers', '--syms', binary],
                                      text=True)
    section = re.search(r'^  sectname __text\n   segname __TEXT\n      addr (0x\w+)\n'
                        r'      size (0x\w+)\n    offset (\d+)\n', listing, re.M)
    if not section:
        raise ValueError('missing __TEXT,__text section in LLVM output')
    base, size, offset = (int(field, 0) for field in section.groups())
    if not 0 < size <= 65536 or offset + size > len(raw):
        raise ValueError('invalid release text extent')
    pcs = {name: int(addr, 16) for addr, name in re.findall(
        r'^([0-9a-fA-F]+)\s+l\s+F __TEXT,__text _-\[ZBCell (\S+)\]$', listing, re.M)}
    for name in ('number', 'setNumber:', 'editable', 'setEditable:'):
        pc = pcs[name]
        if pc % 4 or not base <= pc <= base + size - 4:
            raise ValueError(f'{name}: symbol outside A32 text')
    return base, raw[offset:offset + size], pcs


def vector(base, text, pc, r0, r1, r2, steps, offset=0, initial=0):
    header = struct.pack('<9I', base, len(text), pc, r0, r1, r2, 0xffff0000, steps, offset)
    page = bytearray(4096)
    struct.pack_into('<I', page, offset, initial)
    return header + text + page


def vectors(base, text, pcs):
    # __text disassembly: number is a word, editable reads a signed byte and
    # writes only its low byte. Both release setters leave r0 (self) unchanged.
    # No objc_msgSend, dyld stub or replacement code is needed for these methods.
    cases = [  # file, selector, self, argument, result offset, initial word, final r0, final word
        ('number', 'number', DATA, 0, NUMBER, 9, 9, 9),
        ('negative-number', 'number', DATA, 0, NUMBER, 0xfffffff9, 0xfffffff9, 0xfffffff9),
        ('set-number', 'setNumber:', DATA, 0x12345678, NUMBER, 9, DATA, 0x12345678),
        ('editable', 'editable', DATA, 0, EDITABLE, 0x12345601, 1, 0x12345601),
        ('negative-editable', 'editable', DATA, 0, EDITABLE, 0x12345680, 0xffffff80, 0x12345680),
        ('set-editable', 'setEditable:', DATA, 0x102030ff, EDITABLE, 0x12345600, DATA, 0x123456ff),
        # The same release store and load as above, but aimed at RX and past RW respectively.
        ('text-write', 'setNumber:', base, 7, NUMBER, 42, None, None),
        ('invalid-read', 'number', DATA + 4096 - NUMBER, 0, NUMBER, 42, None, None),
    ]
    for label, method, self_addr, arg, offset, initial, r0, final in cases:
        if r0 is None:
            expected = 'ARM memory denied\ndarwin: process exit 1'
        else:
            expected = f'return r0={r0:08x} data={final:08x}\ndarwin: process exit 0'
        yield label, vector(base, text, pcs[method], self_addr, 0, arg, 64, offset, initial), expected

    # Synthetic controls, separate from the release section. A32 BX r1 enters
    # Thumb at 0x4004, REV r0,r0 swaps the bytes, then BX lr returns to A32.
    mixed = struct.pack('<IHH', 0xe12fff11, 0xba00, 0x4770)
    for label, steps, expected in [('short-budget', 2, 'ARM budget exhausted\ndarwin: process exit 1'),
                                   ('thumb-rev', 3, 'return r0=78563412 data=00000000\ndarwin: process exit 0')]:
        yield label, vector(0x4000, mixed, 0x4000, 0x12345678, 0x4005, 0, steps), expected
    svc = struct.pack('<II', 0xef000000, 0xe12fff1e)  # A32 SVC #0; BX lr must not return
    yield 'svc', vector(0x4000, svc, 0x4000, 0, 0, 0, 8), 'ARM exception\ndarwin: process exit 1'


def boot(image, commands, log_path):
    prompt = b'space> '
    with subprocess.Popen(['qemu-system-x86_64', '-cpu', 'Nehalem', '-kernel', image, '-m', '512M',
                           '-display', 'none', '-monitor', 'none', '-serial', 'stdio', '-no-reboot'],
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          bufsize=0) as vm, selectors.DefaultSelector() as sel, log_path.open('wb') as log:
        sel.register(vm.stdout, selectors.EVENT_READ)

        def until(marker):
            out = bytearray()
            deadline = time.monotonic() + 30
            while not out.endswith(marker):
                if not sel.select(max(0, deadline - time.monotonic())) or time.monotonic() >= deadline:
                    raise TimeoutError(f'missing {marker!r}; see {log_path}')
                chunk = vm.stdout.read(4096)
                if not chunk:
                    raise RuntimeError(f'guest stopped before {marker!r}; see {log_path}')
                out.extend(chunk)
                log.write(chunk)
            return out

        try:
            until(prompt)
            for command, expected in commands:
                vm.stdin.write(command.encode() + b'\n')
                reply = until(prompt)
                wanted = f'{command}\n{expected}\n'.encode() + prompt
                if reply != wanted:
                    raise AssertionError(f'{command}: expected {wanted!r}, got {reply!r}; see {log_path}')
                print(f'PASS {command.rsplit("/", 1)[-1]}: {expected.splitlines()[0]}', flush=True)
            vm.stdin.write(b'halt\n')
            until(b'halting on request\n')
        finally:
            vm.terminate()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('runner', 'kernel', 'libsystem', 'sudoku', 'build-dir'):
        parser.add_argument('--' + name, required=True, type=Path)
    args = parser.parse_args()
    base, text, pcs = release_text(args.sudoku)
    build = args.build_dir.resolve()
    app = build / 'Probe.app'
    contents = app / 'Contents'
    resources = contents / 'Resources'
    resources.mkdir(parents=True, exist_ok=True)
    (contents / 'MacOS').mkdir(exist_ok=True)
    (contents / 'Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable': 'probe'}))
    shutil.copyfile(args.runner, contents / 'MacOS/probe')
    image = build / 'arm1176-sudoku.bin'
    pack = [sys.executable, PACK, args.kernel, image, f'20:{app}', f'21:{args.libsystem}']
    commands = []
    for label, vector, expected in vectors(base, text, pcs):
        (resources / label).write_bytes(vector)
        pack.extend(['--bundle-resource', label])
        commands.append((f'darwinrun probe /Applications/{app.name}/Contents/Resources/{label}', expected))
    subprocess.run(pack, check=True)
    boot(image, commands, build / 'arm1176-sudoku-serial.log')


if __name__ == '__main__':
    main()
