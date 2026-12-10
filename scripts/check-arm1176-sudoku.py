#!/usr/bin/env python3
"""Run Sudoku 1.0.2's ARM ZBCell hit and accessors, not the app, in a Space guest process."""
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
from typing import NamedTuple


PACK = Path(__file__).with_name('pack-sci-image.py')
SUDOKU_SHA256 = '1e6599a692bf3882d40c321515d730ebca98e37cba80489ad44ffaffddf3624c'
DATA = 0x100000
MSG_SEND = 0x90000
NUMBER, EDITABLE = 0x14, 0x18
R, RX = 1, 5


class Region(NamedTuple):
    base: int
    payload: bytes
    perm: int


def release_image(binary):
    raw = binary.read_bytes()
    if hashlib.sha256(raw).hexdigest() != SUDOKU_SHA256:
        raise ValueError('expected unchanged Sudoku.app/Sudoku from sudoku-1.0.2.zip')
    objdump = shutil.which('llvm-objdump') or 'llvm-objdump-19'
    listing = subprocess.check_output([objdump, '--macho', '--private-headers', '--syms',
                                       '--indirect-symbols', binary], text=True)
    wanted = {'__TEXT,__text': RX, '__TEXT,__picsymbolstub4': RX, '__TEXT,__cstring': R,
              '__OBJC,__class': R, '__OBJC,__inst_meth': R, '__OBJC,__message_refs': R,
              '__DATA,__la_symbol_ptr': R}
    sections = {}
    for name, seg, addr, size, off in re.findall(
            r'^  sectname (\S+)\n   segname (\S+)\n      addr (0x\w+)\n'
            r'      size (0x\w+)\n    offset (\d+)$', listing, re.M):
        key = f'{seg},{name}'
        if key in wanted:
            base, length, offset = int(addr, 16), int(size, 16), int(off)
            if not 0 < length <= 65536 or offset + length > len(raw):
                raise ValueError(f'invalid release section extent: {key}')
            sections[key] = Region(base, raw[offset:offset + length], wanted[key])
    if sections.keys() != wanted.keys():
        raise ValueError(f'missing release sections: {wanted.keys() - sections.keys()}')
    pcs = {name: int(addr, 16) for addr, name in re.findall(
        r'^([0-9a-fA-F]+)\s+l\s+F __TEXT,__text _-\[ZBCell (\S+)\]$', listing, re.M)}
    text = sections['__TEXT,__text']
    for name in ('hit', 'number', 'setNumber:', 'editable', 'setEditable:'):
        pc = pcs[name]
        if pc % 4 or not text.base <= pc <= text.base + len(text.payload) - 4:
            raise ValueError(f'{name}: symbol outside A32 text')

    nm = shutil.which('llvm-nm') or 'llvm-nm-19'
    imports = subprocess.check_output([nm, '-m', binary], text=True)
    if not re.search(r'\(undefined \[lazy bound\]\) external _objc_msgSend \(from libobjc\)$', imports, re.M):
        raise ValueError('expected release lazy _objc_msgSend import from libobjc')
    # LLVM lists both the stub and pointer. Identify each by its containing section.
    addresses = [int(a, 16) for a in re.findall(r'^(0x\w+)\s+\d+ _objc_msgSend$', listing, re.M)]
    def indirect(key):
        region = sections[key]
        addr, = [a for a in addresses if region.base <= a <= region.base + len(region.payload) - 4]
        return addr

    return sections, pcs, indirect('__DATA,__la_symbol_ptr'), indirect('__TEXT,__picsymbolstub4')


def vector(regions, pc, r0, r1, r2, steps, offset=0, words=()):
    page = bytearray(4096)
    for addr, value in words:
        struct.pack_into('<I', page, addr, value)
    out = bytearray(struct.pack('<7I', len(regions), pc, r0, r1, r2, steps, offset)) + page
    end = 0
    for base, payload, perm in sorted(regions, key=lambda r: r.base):
        if base < end or not payload or base + len(payload) > DATA or perm not in (R, RX):
            raise ValueError(f'invalid input region at {base:#x}')
        out.extend(struct.pack('<3I', base, len(payload), perm))
        out.extend(payload)
        end = base + len(payload)
    return out


def hit_vectors(sections, pcs, slot, stub, provider):
    strings = sections['__TEXT,__cstring']
    def string_addr(name):
        return strings.base + strings.payload.index(b'\0' + name + b'\0') + 1

    classes = sections['__OBJC,__class']
    # The release ObjC1 class record contains 12 words; word 2 points to its name.
    cell, = [classes.base + 48 * i for i, record in enumerate(struct.iter_unpack('<12I', classes.payload))
             if record[2] == string_addr(b'ZBCell')]
    lazy = sections['__DATA,__la_symbol_ptr']
    bound = bytearray(lazy.payload)
    struct.pack_into('<I', bound, slot - lazy.base, MSG_SEND)
    original = [*sections.values(), Region(MSG_SEND, provider, RX)]
    linked = [r._replace(payload=bytes(bound)) if r == lazy else r for r in original]
    hit = pcs['hit']
    cmd = string_addr(b'hit')
    denied = 'ARM memory denied\ndarwin: process exit 1'
    for label, regions, pc, sel, number, editable, expected in [
            # hit leaves the last send's r0: self from setNumber:, or 0 from editable when locked.
            ('hit', linked, hit, cmd, 3, 1, 'return r0=00100000 data=00000004\ndarwin: process exit 0'),
            ('hit-wrap', linked, hit, cmd, 9, 1, 'return r0=00100000 data=00000000\ndarwin: process exit 0'),
            ('hit-locked', linked, hit, cmd, 6, 0, 'return r0=00000000 data=00000006\ndarwin: process exit 0'),
            # Same code and provider, but leave the original dyld lazy pointer untouched.
            ('hit-unbound', original, hit, cmd, 3, 1, denied),
            # A real board-view selector sent to a cell through the same bound release stub.
            ('missing-method', linked, stub, string_addr(b'drawRect:'), 3, 1, 'ARM exception\ndarwin: process exit 1')]:
        words = [(0, cell), (NUMBER, number), (EDITABLE, editable)]
        yield label, vector(regions, pc, DATA, sel, 0, 8192, NUMBER, words), expected


def vectors(sections, pcs, slot, stub, provider):
    text = sections['__TEXT,__text']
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
        ('text-write', 'setNumber:', text.base, 7, NUMBER, 42, None, None),
        ('invalid-read', 'number', DATA + 4096 - NUMBER, 0, NUMBER, 42, None, None),
    ]
    for label, method, self_addr, arg, offset, initial, r0, final in cases:
        if r0 is None:
            expected = 'ARM memory denied\ndarwin: process exit 1'
        else:
            expected = f'return r0={r0:08x} data={final:08x}\ndarwin: process exit 0'
        yield label, vector([text], pcs[method], self_addr, 0, arg, 64, offset, [(offset, initial)]), expected

    yield from hit_vectors(sections, pcs, slot, stub, provider)

    # Unchanged VLDR/VADD/VDIV/VSTR sequence in -[ZBBoardView drawRect:].
    # Supply just its frame and original PC-relative literals, then return
    # before the first CoreGraphics call. The release divides width by nine
    # and (height - 48) by nine. No board or graphics context is synthesized.
    def release_part(start, end):
        return text.payload[start-text.base:end-text.base]
    code = struct.pack('<II', 0xeee11a10, 0xe1a07000)  # VMSR FPSCR,r1; MOV r7,r0
    code += release_part(0x2f04, 0x2f2c) + struct.pack('<I', 0xe12fff1e)
    calc = [Region(0x2efc, code, RX), Region(0x3194, release_part(0x3194, 0x31a0), R)]
    bits = lambda x: struct.unpack('<I', struct.pack('<f', x))[0]
    for label, width, offset, mode, answer in [
            ('cell-width',157.5,16,0,bits(17.5)), ('cell-height',157.5,12,0,bits(22.5)),
            ('width-round-down',1,16,2<<22,0x3de38e38), ('width-round-up',1,16,1<<22,0x3de38e39)]:
        yield label, vector(calc, 0x2efc, DATA+80, mode, 0, 32, offset,
                            [(48,bits(width)), (52,bits(250.5))]), f'return r0=00100050 data={answer:08x}\ndarwin: process exit 0'
    yield 'vfp-store-denied', vector(calc, 0x2efc, DATA+32, 0, 0, 32), 'ARM memory denied\ndarwin: process exit 1'
    fpexc = struct.pack('<II', 0xeee80a10, 0xe12fff1e)  # VMSR FPEXC,r0; BX lr
    yield 'vfp-privileged', vector([Region(0x4000,fpexc,RX)],0x4000,0,0,0,8), 'ARM exception\ndarwin: process exit 1'

    # Synthetic controls, separate from the release section. A32 BX r1 enters
    # Thumb at 0x4004, REV r0,r0 swaps the bytes, then BX lr returns to A32.
    mixed = struct.pack('<IHH', 0xe12fff11, 0xba00, 0x4770)
    for label, steps, expected in [('short-budget', 2, 'ARM budget exhausted\ndarwin: process exit 1'),
                                   ('thumb-rev', 3, 'return r0=78563412 data=00000000\ndarwin: process exit 0')]:
        yield label, vector([Region(0x4000, mixed, RX)], 0x4000, 0x12345678, 0x4005, 0, steps), expected
    svc = struct.pack('<II', 0xef000000, 0xe12fff1e)  # A32 SVC #0; BX lr must not return
    yield 'svc', vector([Region(0x4000, svc, RX)], 0x4000, 0, 0, 0, 8), 'ARM exception\ndarwin: process exit 1'


def boot(image, commands, log_path, *, qemu_args=()):
    prompt = b'space> '
    with subprocess.Popen(['qemu-system-x86_64', '-cpu', 'Nehalem', '-kernel', image, '-m', '512M',
                           '-display', 'none', '-monitor', 'none', '-serial', 'stdio', '-no-reboot', *qemu_args],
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

            def transact(command):
                vm.stdin.write(command.encode() + b'\n')
                reply = until(prompt)[:-len(prompt)].decode()
                if not reply.startswith(command+'\n'):
                    raise AssertionError(f'unexpected command echo: {reply!r}')
                return reply[len(command)+1:]

            if callable(commands):
                commands(transact)
            else:
                for command, expected in commands:
                    reply = transact(command)
                    if reply != expected+'\n':
                        raise AssertionError(f'{command}: expected {expected!r}, got {reply!r}; see {log_path}')
                    print(f'PASS {command.rsplit("/", 1)[-1]}: {expected.splitlines()[0]}', flush=True)
            vm.stdin.write(b'halt\n')
            until(b'halting on request\n')
        finally:
            vm.terminate()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('runner', 'kernel', 'libsystem', 'sudoku', 'msg-send', 'build-dir'):
        parser.add_argument('--' + name, required=True, type=Path)
    args = parser.parse_args()
    release = release_image(args.sudoku)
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
    for label, vector, expected in vectors(*release, args.msg_send.read_bytes()):
        (resources / label).write_bytes(vector)
        pack.extend(['--bundle-resource', label])
        commands.append((f'darwinrun probe /Applications/{app.name}/Contents/Resources/{label}', expected))
    subprocess.run(pack, check=True)
    boot(image, commands, build / 'arm1176-sudoku-serial.log')


if __name__ == '__main__':
    main()
