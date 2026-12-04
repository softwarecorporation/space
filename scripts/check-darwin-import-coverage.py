#!/usr/bin/env python3
"""Run the compiled x86-64 binder on private staging pages (Linux x86-64)."""
import argparse
import ctypes as C
import mmap
from pathlib import Path
import struct
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
PAGE = 4096
VA = 0x100000000
EMPTY = 0xa5a5a5a5a5a5a5a5
pack = struct.pack_into


def ordinal(i):
    return i % 204 + 1


def number(i):
    return 0 if i == 1 else i  # two providers export the same spelling


def stub(i):
    return 0x40000000 + PAGE * ordinal(i) + 8 * number(i)


def name(i):
    return f'_s{number(i):03d}\0'.encode()


def uleb(value):
    out = bytearray()
    while value >= 128:
        out.append((value & 127) | 128)
        value >>= 7
    return out + bytes([value])


def check(bind, frames, seen, n, *, hole=None, wrong_ordinal=False, swap=False,
          weak=False):
    commands = bytearray(32)
    count = 0

    def cmd(tag, length):
        nonlocal count
        count += 1
        off = len(commands)
        commands.extend(bytes(length))
        pack('<II', commands, off, tag, length)
        return off

    plan = C.create_string_buffer(336)
    pack('<Q', plan, 0, 3)
    for i in range(3):
        at = cmd(0x19, 152 if i == 1 else 72)
        pack('<Q', commands, at + 24, VA + i * PAGE)
        pack('<4Q', plan, 32 + 32*i, VA + i*PAGE, PAGE, i*PAGE, PAGE)
        pack('<I', plan, 288 + 4*i, 3 if i == 1 else 1)
        if i == 1:
            pack('<I', commands, at + 64, 1)
            pack('<QQ', commands, at + 72 + 32, VA + PAGE, n * 8)
            pack('<I', commands, at + 72 + 64, 6)  # nonlazy indirect pointers
    for i in range(min(n, 204)):
        at = cmd(12, 32)
        pack('<I', commands, at + 8, 24)
        commands[at + 24:at + 28] = f'{i:03d}\0'.encode()
    info = cmd(0x80000022, 48)
    sym = cmd(2, 24)
    dysym = cmd(11, 80)
    pack('<II', commands, 16, count, len(commands) - 32)
    image = commands + bytes(3 * PAGE - len(commands))

    def append(payload):
        off = len(image)
        image.extend(payload)
        return off

    strings = bytearray()
    entries = bytearray()
    regular = bytearray(b'\x51')
    lazy = bytearray()
    for i in range(n):
        entries.extend(struct.pack('<IBBBBQ', len(strings), 1, 0,
                                   0x40 if weak and i == n - 1 else 0, ordinal(i), 0))
        strings.extend(name(i))
        # A hole repeats a *valid* bind to slot zero. Even the action count
        # and indirect pointer values are correct: only symbol coverage fails.
        j = 0 if i == hole else i
        lib = 1 if wrong_ordinal and i == n - 1 else ordinal(j)
        record = b'\x72' + uleb(8*j)
        if i == 0:
            # A canonical backwards regular delta from byte 8 back to slot 0.
            record = b'\x72\x08\x80' + uleb(2**64 - 8)
        record += b'\x40' + name(j) + b'\x20' + uleb(lib) + b'\x90'
        if i % 2:
            lazy.extend(record + b'\0')
        else:
            regular.extend(record)
    pack('<II', image, info + 16, append(regular + b'\0'), len(regular) + 1)
    pack('<II', image, info + 32, append(lazy), len(lazy))
    pack('<4I', image, sym + 8, append(entries), n, append(strings), len(strings))
    indices = list(range(n))
    if swap:
        indices[63], indices[64] = indices[64], indices[63]
    pack('<II', image, dysym + 56, append(struct.pack(f'<{n}I', *indices)), n)

    data = C.create_string_buffer(bytes(image))
    pack('<QQ', plan, 16, C.addressof(data) + info, C.addressof(data) + sym)
    pack('<QQ', plan, 320, min(n, 204), C.addressof(data) + dysym)
    phys = C.addressof(C.c_char.from_buffer(frames))
    assert phys + len(frames) <= 2**32
    pages = (C.c_uint64 * 3)(phys, phys + PAGE, phys + 2*PAGE)
    frames[:] = b'\xa5' * len(frames)
    if hole is not None:
        pack('<Q', frames, PAGE + hole*8, stub(hole))
    rc = bind(C.addressof(data), len(image), C.addressof(plan), C.addressof(pages),
              C.addressof(seen) + 1)
    assert (seen[0], seen[-1]) == (0xda, 0xda), 'coverage scratch overrun'
    early = weak or n > 256
    expected = [EMPTY if early or (wrong_ordinal and i == n-1) else stub(i) for i in range(n)]
    actual = struct.unpack_from(f'<{n}Q', frames, PAGE)
    assert tuple(expected) == actual, (n, next(i for i in range(n) if actual[i] != expected[i]))
    assert frames[:PAGE] == b'\xa5' * PAGE and frames[PAGE+n*8:] == b'\xa5' * (2*PAGE-n*8)
    refused = early or wrong_ordinal or hole is not None or swap
    assert rc == (-8 if refused else 0), (n, hole, rc)
    reason = ('capacity' if n > 256 else 'weak nlist' if weak else 'wrong ordinal' if wrong_ordinal
              else 'swapped indirect entries' if swap else f'missing import {hole}')
    print(f'{n} imports: {"refused: " + reason if refused else "accepted"}; '
          f'{sum(x != EMPTY for x in actual)}/{n} slots match guest stubs; guards intact')


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--in', dest='compiler', type=Path, required=True)
args = parser.parse_args()
with tempfile.TemporaryDirectory() as tmp, mmap.mmap(-1, 3*PAGE, flags=(
        mmap.MAP_PRIVATE | mmap.MAP_ANONYMOUS | 0x40)) as frames:  # Linux MAP_32BIT
    build = Path(tmp)
    harness = build / 'binder.in'
    harness.write_text(f'''package space.kernel
import "{ROOT}/components/darwin-linked-bind.in"
fn darwin-ordinal-symbol(ordinal: Int, name: Int, len: Int) -> Int {{
  if len != 5 || load8(name) != 95 || load8(name + 1) != 115 {{ return 0 }}
  let n = 0
  for i in 2..5 {{
    let digit = load8(name + i) - 48
    if digit < 0 || digit > 9 {{ return 0 }}
    n = n * 10 + digit
  }}
  return 0x40000000 + ordinal * 4096 + n * 8
}}
''')
    obj, lib = build / 'bind.o', build / 'bind.so'
    subprocess.run([args.compiler.resolve(), 'compile', '--target', 'native', '--target-triple',
                    'x86_64-unknown-none', '--linkage', 'static-lib', '--entry', 'darwin-linked-bind',
                    '--path', harness, '--out', obj], check=True)
    # No libc/allocator fallback when executing freestanding code on the host.
    subprocess.run(['cc', '-nostdlib', '-shared', '-Wl,-z,defs,-z,noexecstack', obj, '-o', lib], check=True)
    bind = getattr(C.CDLL(str(lib)), 'darwin-linked-bind')
    bind.argtypes, bind.restype = [C.c_int64] * 5, C.c_int64
    seen = (C.c_ubyte * 258)(*([0xda] * 258))  # reused, not cleared by the caller
    for n in (32, 33, 64, 204, 256, 257):
        check(bind, frames, seen, n)
    for hole in (63, 64, 65):
        check(bind, frames, seen, 204, hole=hole)
    check(bind, frames, seen, 204, wrong_ordinal=True)
    check(bind, frames, seen, 204, swap=True)
    check(bind, frames, seen, 204, weak=True)
    check(bind, frames, seen, 204)
