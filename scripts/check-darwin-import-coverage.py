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
DYLIB_VA = 0x51000000
EMPTY = 0xa5a5a5a5a5a5a5a5
pack = struct.pack_into


def ordinal(i):
    return i % 204 + 1


def number(i):
    return 0 if i == 1 else i  # two providers export the same spelling


def stub(i, dylib):
    return 0x40000000 + dylib * 0x100000 + PAGE * ordinal(i) + 8 * number(i)


def name(i):
    return f'_s{number(i):03d}\0'.encode()


def uleb(value):
    out = bytearray()
    while value >= 128:
        out.append((value & 127) | 128)
        value >>= 7
    return out + bytes([value])


def check(bind, frames, seen, n, *, hole=None, wrong_ordinal=False, swap=False,
          weak_nlist=False, symbol_flags=0, unresolved=False, weak_then_strong=False,
          dylib=False, bad_addend=0, missing_done=False, locals=0, absolute=None,
          extra_weak=None, pointer_kind=6, wrong_slot=False, optional_ok=None, mixed=None,
          classref=None):
    base = 0 if dylib else VA
    second_slot = extra_weak in ('bound', 'omitted')
    slots = n + (absolute is not None) + second_slot + (mixed is not None)
    data_segment = bytes([0x71 if dylib else 0x72])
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
    if not dylib:
        cmd(0x19, 72)  # PAGEZERO is in the executable commands, not the plan.
    for i in range(3):
        sections = (1 + (mixed is not None)) if i == 1 else 0
        at = cmd(0x19, 72 + sections * 80)
        pack('<Q', commands, at + 24, base + i * PAGE)
        pack('<4Q', plan, 32 + 32*i, base + i*PAGE, PAGE, i*PAGE, PAGE)
        pack('<I', plan, 288 + 4*i, 3 if i == 1 else 1)
        if i == 1:
            pack('<I', commands, at + 64, sections)
            pack('<QQ', commands, at + 72 + 32, base + PAGE, (n if mixed else slots) * 8)
            pack('<I', commands, at + 72 + 64, absolute[0] if absolute else pointer_kind)
            if classref:
                pack('<16s16s', commands, at + 72,
                     b'__objc_superrefs' if classref == 'section' else b'__objc_classrefs',
                     b'__TEXT' if classref == 'segment' else b'__DATA')
            if mixed:
                pack('<QQ', commands, at + 152 + 32, base + PAGE + n*8, 8)
                pack('<II', commands, at + 152 + 64, 7, n)  # strong lazy use, same nlist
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
    entries = bytearray(struct.pack('<IBBHQ', 0, 0x64, 0, 0, 0) * locals)
    regular = bytearray(b'\x51')
    lazy = bytearray()
    for i in range(n):
        # The regular stream visits 0 then 2 without DONE between them.
        first_weak = weak_then_strong and i == 0
        last = i == n - 1
        symbol = name(0) if unresolved and last else name(i)
        if last and classref and classref != 'function':
            symbol = b'_OBJC_CLASS_$_Optional\0'
        entries.extend(struct.pack('<IBBBBQ', len(strings), 1, 0,
                                   0x40 if first_weak or (weak_nlist and last) else 0, ordinal(i), 0))
        strings.extend(symbol)
        # A hole repeats a *valid* bind to slot zero. Even the action count
        # and indirect pointer values are correct: only symbol coverage fails.
        j = 0 if i == hole else i
        lib = 1 if wrong_ordinal and last else ordinal(j)
        record = data_segment + uleb(8*(slots if wrong_slot and last else j))
        if i == 0:
            # A canonical backwards regular delta from byte 8 back to slot 0.
            record = data_segment + b'\x08\x80' + uleb(2**64 - 8)
        if last:
            record += b'\x60' + bytes([bad_addend])
        flags = symbol_flags if last else int(first_weak)
        bind_symbol = name(0) if i == hole else symbol
        record += bytes([0x40 | flags]) + bind_symbol + b'\x20' + uleb(lib) + b'\x90'
        if i % 2:
            lazy.extend(record + b'\0')
        else:
            regular.extend(record)
        if last and extra_weak == 'bound':
            regular.extend(data_segment + uleb(8*n) + b'\x90')
        if last and extra_weak == 'other-import':
            # The later lazy bind would hide this stray write to another import.
            regular.extend(data_segment + uleb(8) + b'\x90')
        if last and mixed and mixed != 'missing-strong':
            lazy.extend(data_segment + uleb(8*n) + b'\x40' + symbol + b'\x20' + uleb(lib) + b'\x90\0')
    if missing_done:
        lazy.pop()
    pack('<II', image, info + 16, append(regular + b'\0'), len(regular) + 1)
    pack('<II', image, info + 32, append(lazy), len(lazy))
    pack('<4I', image, sym + 8, append(entries), locals + n, append(strings), len(strings))
    pack('<6I', image, dysym + 8, 0, locals, locals, 0, locals, n)
    indices = list(range(locals, locals + n))
    if second_slot or mixed:
        indices.append(indices[-1])
    if mixed == 'wrong-indirect':
        indices[n-1] -= 1
    if absolute is not None:
        indices.append(0x40000000)  # INDIRECT_SYMBOL_ABS, no nlist or bind action
    if swap:
        indices[63], indices[64] = indices[64], indices[63]
    pack('<II', image, dysym + 56, append(struct.pack(f'<{slots}I', *indices)), slots)

    data = C.create_string_buffer(bytes(image))
    pack('<QQ', plan, 16, C.addressof(data) + info, C.addressof(data) + sym)
    pack('<QQ', plan, 320, min(n, 204), C.addressof(data) + dysym)
    phys = C.addressof(C.c_char.from_buffer(frames))
    if phys + len(frames) > 2**32:
        raise AssertionError('scratch frames exceed the 32-bit address range')
    pages = (C.c_uint64 * 3)(phys, phys + PAGE, phys + 2*PAGE)
    frames[:] = b'\xa5' * len(frames)
    if classref and classref != 'occupied':
        pack('<Q', frames, PAGE + (n-1)*8, 0)
    if second_slot:
        pack('<Q', frames, PAGE + n*8, 0)  # zero alone must not prove a bind
    if mixed == 'missing-strong':
        # Even the correct final lazy pointer cannot substitute for the strong action.
        pack('<Q', frames, PAGE + n*8, stub(n-1, dylib))
    if absolute is not None:
        pack('<Q', frames, PAGE + n*8, absolute[1])
    if hole is not None:
        pack('<Q', frames, PAGE + hole*8, stub(hole, dylib))
    lookups.value = 0
    rc = bind(C.addressof(data), len(image), C.addressof(plan), C.addressof(pages),
              C.addressof(seen) + 1)
    if (seen[0], seen[-1]) != (0xda, 0xda):
        raise AssertionError('coverage scratch overrun')
    if lookups.value != (n if n <= 512 else 0):
        raise AssertionError('unexpected lookup count', ('preflight lookup count', n, lookups.value))
    if mixed:
        accepted = mixed == 'paired' and pointer_kind == 6 and not (unresolved or bad_addend or wrong_ordinal)
        if rc != (0 if accepted else -8):
            raise AssertionError('unexpected mixed bind status', (mixed, pointer_kind, unresolved, bad_addend, wrong_ordinal, rc))
        pair = struct.unpack_from('<QQ', frames, PAGE + (n-1)*8)
        expected = stub(n-1, dylib)
        if pair != ((expected, expected) if accepted or mixed == 'missing-strong' else (EMPTY, EMPTY)):
            raise AssertionError('unexpected bound pair', (mixed, pair))
        if not (frames[:PAGE] == b'\xa5' * PAGE and frames[PAGE+slots*8:] == b'\xa5' * (2*PAGE-slots*8)):
            raise AssertionError('failed bind overwrote a guard region')
        print(f'mixed weak GOT / strong nlist and lazy use: {mixed}, {pointer_kind=}, '
              f'{unresolved=}, {bad_addend=}, {wrong_ordinal=}: {"accepted" if accepted else "refused"}')
        return
    if optional_ok is not None:
        if rc != (0 if optional_ok else -8):
            raise AssertionError('unexpected optional bind status', ('absent weak', n, dylib, extra_weak, pointer_kind, wrong_slot, rc))
        if optional_ok:
            expected = [stub(i, dylib) for i in range(n - 1)] + [0] * (slots - n + 1)
            if struct.unpack_from(f'<{slots}Q', frames, PAGE) != tuple(expected):
                raise AssertionError('unexpected bound slot values')
        if not (frames[:PAGE] == b'\xa5' * PAGE and frames[PAGE+slots*8:] == b'\xa5' * (2*PAGE-slots*8)):
            raise AssertionError('successful bind overwrote a guard region')
        print(f'{"dylib" if dylib else "executable"}, absent weak ordinal {n}, '
              f'flags={symbol_flags}, section={pointer_kind}, addend={bad_addend}, '
              f'extra={extra_weak}, wrong_slot={wrong_slot}: {"accepted" if optional_ok else "refused"}')
        return
    preflight = unresolved or n > 512
    last_unbound = wrong_ordinal or bad_addend or symbol_flags != int(weak_nlist)
    if preflight:
        kind = 'weak' if weak_nlist else 'strong'
        reason = f'preflight: {kind} import absent from named ordinal' if unresolved else 'preflight: capacity'
    elif last_unbound:
        detail = 'wrong ordinal' if wrong_ordinal else 'nonzero addend' if bad_addend else (
            f'N_WEAK_REF={int(weak_nlist)}, SET_SYMBOL=0x{0x40 | symbol_flags:x}')
        reason = f'bind: {detail}'
    else:
        reason = ('missing DONE' if missing_done else 'swapped indirect entries' if swap
                  else f'missing import {hole}' if hole is not None else 'weak to strong' if weak_then_strong
                  else 'resolved weak import' if weak_nlist else 'strong imports')
    expected = [EMPTY if preflight or (last_unbound and i == n-1) else stub(i, dylib) for i in range(n)]
    if last_unbound and n % 2:  # The last regular bind failed before any lazy bind ran.
        expected[1::2] = [EMPTY] * (n // 2)
    actual = struct.unpack_from(f'<{n}Q', frames, PAGE)
    if tuple(expected) != actual:
        raise AssertionError('bound slots differ', (reason, n, next(i for i in range(n) if actual[i] != expected[i])))
    if not (frames[:PAGE] == b'\xa5' * PAGE and frames[PAGE+slots*8:] == b'\xa5' * (2*PAGE-slots*8)):
        raise AssertionError('binding modified a guard region')
    refused = preflight or last_unbound or hole is not None or swap or missing_done
    if absolute is not None:
        if struct.unpack_from('<Q', frames, PAGE+n*8)[0] != absolute[1]:
            raise AssertionError('unexpected absolute slot value')
        refused = refused or absolute != (6, 0)
        reason = f'absolute pointer {absolute}'
    if rc != (-8 if refused else 0):
        raise AssertionError('unexpected bind status', (reason, n, rc))
    print(f'{"dylib" if dylib else "executable"}, {n} imports: {"refused" if refused else "accepted"}: {reason}; '
          f'{sum(x != EMPTY for x in actual)}/{n} slots match guest stubs; guards intact')


def check_rebase(bind, frames, seen, dylib, segment, offset, target, accepted, *, tail=b'\x51', advance=0):
    base = 0 if dylib else VA
    first = 0 if dylib else 1  # index of TEXT in the segment commands
    info = 32 + (first + 3) * 72
    ops = bytes([0x11, 0x20 + first + segment]) + uleb(offset) + tail + b'\0'
    image = C.create_string_buffer(3 * PAGE)
    plan = C.create_string_buffer(336)
    pack('<II', image, 16, first + 4, info + 48 - 32)
    pack('<Q', plan, 0, 3)
    pack('<Q', plan, 16, C.addressof(image) + info)
    if not dylib:
        pack('<II', image, 32, 0x19, 72)
    for i, relative in enumerate((0, 2*PAGE, 3*PAGE)):
        at = 32 + (first + i)*72
        pack('<II', image, at, 0x19, 72)
        pack('<Q', image, at + 24, base + relative)
        pack('<4Q', plan, 32 + 32*i, base + relative, PAGE, i*PAGE, PAGE if i != 1 else 16)
        pack('<I', plan, 288 + 4*i, 1 if i else 5)
    pack('<4I', image, info, 0x80000022, 48, 2*PAGE, len(ops))
    image[2*PAGE:2*PAGE+len(ops)] = ops
    phys = C.addressof(C.c_char.from_buffer(frames))
    pages = (C.c_uint64 * 4)(phys, 0, phys + PAGE, phys + 2*PAGE)
    frames[:] = b'\xa5' * len(frames)
    slot = segment * PAGE + offset + advance
    pack('<Q', frames, slot, base + target)
    expected = bytearray(frames)
    if accepted and dylib:
        pack('<Q', expected, slot, DYLIB_VA + target)
    rc = bind(C.addressof(image), len(image), C.addressof(plan), C.addressof(pages),
              C.addressof(seen) + 1)
    if rc != (0 if accepted else -8):
        raise AssertionError('unexpected import status', (dylib, segment, offset, target, tail, rc))
    if frames[:] != expected:
        raise AssertionError('import changed unexpected bytes', (dylib, segment, offset, target, 'wrong staging bytes'))


def check_rebase_limit(bind, seen, dylib, limit):
    # One run exactly fills the budget. An additional valid slot must fail
    # because of the cumulative action count, not the segment boundary.
    base = 0 if dylib else VA
    first = 0 if dylib else 1
    info = 32 + (first + 3) * 72
    data = limit * 8 + PAGE
    image = C.create_string_buffer(2 * PAGE + data)
    plan = C.create_string_buffer(336)
    pack('<II', image, 16, first + 4, info + 48 - 32)
    pack('<Q', plan, 0, 3)
    pack('<Q', plan, 16, C.addressof(image) + info)
    if first:
        pack('<II', image, 32, 0x19, 72)
    for i, (off, size) in enumerate(((0, PAGE), (PAGE, data), (PAGE + data, PAGE))):
        at = 32 + (first + i) * 72
        pack('<II', image, at, 0x19, 72)
        pack('<Q', image, at + 24, base + off)
        pack('<4Q', plan, 32 + i * 32, base + off, size, off, size)
        pack('<I', plan, 288 + 4 * i, 3 if i == 1 else 1)
    with mmap.mmap(-1, data, flags=mmap.MAP_PRIVATE | mmap.MAP_ANONYMOUS | 0x40) as buf:
        phys = C.addressof(C.c_char.from_buffer(buf))
        pages = (C.c_uint64 * (data // PAGE + 1))(0, *range(phys, phys + data, PAGE))
        for extra in (False, True):
            ops = bytes([0x11, 0x21 + first, 0, 0x60]) + uleb(limit) + (b'\x51' if extra else b'') + b'\0'
            pack('<4I', image, info, 0x80000022, 48, PAGE + data, len(ops))
            image[PAGE + data:PAGE + data + len(ops)] = ops
            buf[:] = struct.pack('<Q', base + 8) * (data // 8)
            rc = bind(C.addressof(image), len(image), C.addressof(plan), C.addressof(pages), C.addressof(seen) + 1)
            if rc != (-8 if extra else 0):
                raise AssertionError('unexpected limit status', (dylib, limit, extra, rc))
            if buf[:limit * 8] != struct.pack('<Q', (DYLIB_VA if dylib else base) + 8) * limit:
                raise AssertionError('incorrect binding before the slot limit')
            if buf[limit * 8:] != struct.pack('<Q', base + 8) * (PAGE // 8):
                raise AssertionError('binding changed slots past the limit')


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--in', dest='compiler', type=Path, required=True)
args = parser.parse_args()
with tempfile.TemporaryDirectory() as tmp, mmap.mmap(-1, 3*PAGE, flags=(
        mmap.MAP_PRIVATE | mmap.MAP_ANONYMOUS | 0x40)) as frames:  # Linux MAP_32BIT
    build = Path(tmp)
    harness = build / 'binder.in'
    lookups = C.c_uint64()
    harness.write_text(f'''package space.kernel
import "{ROOT}/components/darwin/darwin-linked-bind.in"
const DARWIN-DYLIB-VA = {DYLIB_VA}
fn memcmp(a: Int, b: Int, n: Int) -> Int {{
  for i in 0..n {{ if load8(a + i) != load8(b + i) {{ return load8(a + i) - load8(b + i) }} }}
  return 0
}}
// The nonlazy destination under test is the first data section after TEXT.
fn darwin-image-section(image: Int, va: Int, width: Int) -> Int {{
  let s = image + 32 + 72 + 72
  if va >= {VA} {{ s = s + 72 }}
  if va >= load64(s + 32) && va + width <= load64(s + 32) + load64(s + 40) {{ return s }}
  return 0
}}
// This harness resolves numbered synthetic function imports only.
fn darwin-dylib-import-use(image: Int, plan: Int, va: Int, ordinal: Int, name: Int, n: Int, importer: Int, mode: Int, idx: Int) -> Int {{ return 1 }}
fn darwin-ordinal-symbol(ordinal: Int, name: Int, len: Int, importer: Int) -> Int {{
  store64({C.addressof(lookups)}, load64({C.addressof(lookups)}) + 1)
  if len != 5 || load8(name) != 95 || load8(name + 1) != 115 {{ return 0 }}
  let n = 0
  for i in 2..5 {{
    let digit = load8(name + i) - 48
    if digit < 0 || digit > 9 {{ return 0 }}
    n = n * 10 + digit
  }}
  // _s000 is a real export in providers 1 and 2, but absent elsewhere.
  if n == 0 && ordinal > 2 {{
    if ordinal > 7 || (ordinal == 7 && importer == 0) {{ return -1 }}
    return 0
  }}
  return 0x40000000 + importer * 0x100000 + ordinal * 4096 + n * 8
}}
''')
    # SCI and boot use C strings for section and class names. Native objects
    # use length-prefixed strings, so they cannot exercise these comparisons.
    code = mmap.mmap(-1, 256 * 1024, flags=mmap.MAP_PRIVATE | mmap.MAP_ANONYMOUS)
    base = C.addressof(C.c_char.from_buffer(code))
    image = build / 'bind.sci'
    subprocess.run([args.compiler.resolve(), 'compile', '--target', 'native', '--target-triple',
                    'x86_64-unknown-none', '--emit', 'sci', '--base', hex(base), '--entry', 'darwin-linked-bind',
                    '--path', harness, '--out', image], check=True)
    raw = image.read_bytes()
    magic, caps, entry, size, _, _, imports, _ = struct.unpack_from('<8Q', raw)
    if (magic, caps, entry, size, imports) != (0x5343490000000002, 0, base + 64, len(raw), 0):
        raise AssertionError('unexpected SCI header or unresolved imports')
    code.write(raw)
    if C.CDLL(None).mprotect(C.c_void_p(base), len(code), mmap.PROT_READ | mmap.PROT_EXEC):
        raise OSError('cannot seal compiled binder RX')
    bind = C.CFUNCTYPE(C.c_int64, *([C.c_int64] * 5))(entry)
    seen = (C.c_ubyte * (512 * 32 + 2))()
    C.memset(seen, 0xda, C.sizeof(seen))  # reused, not cleared by the caller
    for dylib in (False, True):
        check_rebase_limit(bind, seen, dylib, 8192 if dylib else 4096)
        for case in ('vacant', 'function', 'section', 'segment', 'occupied', 'flags', 'lazy', 'addend'):
            check(bind, frames, seen, 4 if case == 'lazy' else 3, dylib=dylib,
                  classref=case, unresolved=True, weak_nlist=True, symbol_flags=1,
                  pointer_kind=0 if case == 'flags' else 0x10000000,
                  bad_addend=16 if case == 'addend' else 0,
                  optional_ok=dylib and case == 'vacant')
        for mode, options in (('paired', {}), ('missing-strong', {}), ('wrong-indirect', {}),
                              ('paired', {'pointer_kind': 7}), ('paired', {'unresolved': True}),
                              ('paired', {'bad_addend': 16}), ('paired', {'wrong_ordinal': True})):
            check(bind, frames, seen, 3, dylib=dylib, symbol_flags=1, mixed=mode, **options)
        # Odd final imports get a regular bind; even ones get a lazy bind.
        # Ordinal 7 is a failed bundle lookup for the executable only.
        for n, accepted, options in (
                (3, True, {}), (5, True, {'extra_weak': 'bound'}), (5, False, {'extra_weak': 'omitted'}),
                (3, False, {'extra_weak': 'other-import'}), (3, False, {'wrong_slot': True}),
                (3, False, {'pointer_kind': 7}), (3, False, {'bad_addend': 16}),
                (3, False, {'symbol_flags': 0}), (3, False, {'wrong_ordinal': True}),
                (4, False, {}), (7, dylib, {}), (9, False, {})):
            check(bind, frames, seen, n, unresolved=True, weak_nlist=True, optional_ok=accepted,
                  dylib=dylib, **({'symbol_flags': 1} | options))
        check(bind, frames, seen, 3, unresolved=True, dylib=dylib)  # selected provider, strong missing import
        for absolute in ((6, 0), (6, VA), (7, 0)):
            check(bind, frames, seen, 2, dylib=dylib, absolute=absolute)
        for n in (32, 33, 64, 204, 256, 257, 512, 513):
            check(bind, frames, seen, n, dylib=dylib)
        check(bind, frames, seen, 266, locals=4100, dylib=dylib)
        for hole in (63, 64, 65, 265):
            check(bind, frames, seen, 266, hole=hole, dylib=dylib)
        check(bind, frames, seen, 204, wrong_ordinal=True, dylib=dylib)
        check(bind, frames, seen, 204, swap=True, dylib=dylib)
        check(bind, frames, seen, 204, weak_nlist=True, symbol_flags=1, dylib=dylib)
        check(bind, frames, seen, 204, weak_then_strong=True, dylib=dylib)
        check(bind, frames, seen, 204, weak_nlist=True, dylib=dylib)
        check(bind, frames, seen, 204, symbol_flags=1, dylib=dylib)
        check(bind, frames, seen, 204, weak_nlist=True, symbol_flags=3, dylib=dylib)
        for weak in (False, True):
            check(bind, frames, seen, 204, unresolved=True, weak_nlist=weak,
                  symbol_flags=int(weak), dylib=dylib)
        check(bind, frames, seen, 32, bad_addend=1, dylib=dylib)
        check(bind, frames, seen, 33, bad_addend=16, dylib=dylib)  # regular bind, not the ObjC vtable
        check(bind, frames, seen, 32, missing_done=True, dylib=dylib)
        check(bind, frames, seen, 204, dylib=dylib)
        for target, accepted in ((0, True), (PAGE, False), (3*PAGE - 1, True),
                                 (3*PAGE, not dylib), (4*PAGE, False)):
            check_rebase(bind, frames, seen, dylib, 1, 8, target, accepted)
        for segment, offset in ((0, 0), (2, 0), (1, 1), (1, 16)):
            check_rebase(bind, frames, seen, dylib, segment, offset, 8, False)
        # Every shared/rebase-only action reaches the correct staging slot.
        for tail, advance in ((b'\x30\x08\x51', 8), (b'\x41\x51', 8), (b'\x60\x01', 0),
                              (b'\x70\x08', 0), (b'\x80\x01\x08', 0)):
            check_rebase(bind, frames, seen, dylib, 1, 0, 8, True, tail=tail, advance=advance)
        # Reserved immediates, unsupported rebase opcodes and a bind-only action.
        for tail in (b'\x31\x08\x51', b'\x61\x01', b'\x71\x08', b'\x81\x01\x08', b'\x90', b'\xd0'):
            check_rebase(bind, frames, seen, dylib, 1, 0, 8, False, tail=tail)
        print(f'{"dylib" if dylib else "executable"} rebases: targets, staging slots and guards OK')
