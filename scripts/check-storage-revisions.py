#!/usr/bin/env python3
"""Run the native revision codec on disposable file-backed media (Linux x86-64)."""

import argparse
import ctypes as C
import mmap
from pathlib import Path
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CHUNK = 4096
SECTOR = 512
FORMAT, MOUNT, COMMIT, READ = range(4)


def compile_codec(compiler, build, code):
    libc = (ROOT / 'components/core/libc.in').read_text()
    start = libc.index('fn memcmp(')
    memcmp = libc[start:libc.index('\n}', start) + 2]
    harness = build / 'codec.in'
    harness.write_text(f'''package space.kernel
import "{ROOT}/components/storage/revisions.in"
{memcmp}
fn run(op: Int, disk: Int, size: Int, root: Int, buf: Int, n: Int) -> Int {{
  if op == {FORMAT} {{ return rev-format(disk, size) }}
  if op == {MOUNT} {{ return rev-mount(disk, size) }}
  if op == {COMMIT} {{ return rev-commit(disk, size, root, buf, n) }}
  return rev-read(disk, size, root, buf, n)
}}
''')
    base = C.addressof(C.c_char.from_buffer(code))
    image = build / 'codec.sci'
    subprocess.run([compiler.resolve(), 'compile', '--target', 'native', '--target-triple',
                    'x86_64-unknown-none', '--emit', 'sci', '--base', hex(base), '--entry',
                    'run', '--path', harness, '--out', image], check=True)
    raw = image.read_bytes()
    magic, caps, entry, size, _, _, imports, _ = struct.unpack_from('<8Q', raw)
    assert (magic, caps, entry, size, imports) == (0x5343490000000002, 0, base + 64, len(raw), 0)
    code.write(raw)
    if C.CDLL(None).mprotect(C.c_void_p(base), len(code), mmap.PROT_READ | mmap.PROT_EXEC):
        raise OSError('cannot seal revision code RX')
    return C.CFUNCTYPE(C.c_int64, C.c_int64, C.c_void_p, C.c_int64,
                       C.c_int64, C.c_void_p, C.c_int64)(entry)


def check(run, path):
    a = bytes(range(256)) * 16
    b = b'B' * CHUNK
    versions = [a + b'old', a + b'new', b'old', b'', a * 60]
    size = 3 * CHUNK + 6 * SECTOR
    with path.open('w+b') as f:
        f.truncate(size)
        with mmap.mmap(f.fileno(), size) as disk:
            addr = C.addressof(C.c_char.from_buffer(disk))
            for offset, marker in [(0, b'FAPS\x01'), (size - 1, b'!')]:
                disk[offset:offset + len(marker)] = marker
                before = disk[:]
                for op in (FORMAT, MOUNT, COMMIT):
                    assert run(op, addr, size, 0, None, 0) == -1 and disk[:] == before
                disk[:] = bytes(size)
            assert run(FORMAT, addr, size, 0, None, 0) == 0
            assert run(MOUNT, addr, size, 0, None, 0) == 0
            assert run(COMMIT, addr, size, 0, None, 60 * CHUNK + 1) == -1
            for parent, data in enumerate(versions):
                before = disk[:]
                assert run(COMMIT, addr, size, parent, data, len(data)) == parent + 1
                assert disk[SECTOR:(parent + 1) * SECTOR] == before[SECTOR:(parent + 1) * SECTOR]
                assert run(COMMIT, addr, size, parent, data, len(data)) == -1
            # At exact capacity, all 60 references in root 5 share the first chunk.
            assert struct.unpack_from('<3Q', disk, SECTOR * 2) == (1, CHUNK + 3, 3)
            assert struct.unpack_from('<2Q', disk, SECTOR * 2 + 32) == (1, 3)
            assert struct.unpack_from('<60Q', disk, SECTOR * 5 + 32) == (1,) * 60
            assert run(COMMIT, addr, size, 5, None, 0) == -1
            disk.flush()

    # At least one of the two new mappings must have a different base.
    with path.open('r+b') as f, mmap.mmap(f.fileno(), size) as first, mmap.mmap(f.fileno(), size) as second:
        disk = second if C.addressof(C.c_char.from_buffer(first)) == addr else first
        fresh = C.addressof(C.c_char.from_buffer(disk))
        assert fresh != addr
        assert run(MOUNT, fresh, size, 0, None, 0) == 5
        for root, data in enumerate(versions, 1):
            out = C.create_string_buffer(len(data) + 1)
            assert run(READ, fresh, size, root, out, len(data) - 1) == -1
            assert out.raw == bytes(len(out))
            assert run(READ, fresh, size, root, out, len(data)) == len(data)
            assert out.raw == data + b'\0'
        for root in (-1, 0, 6):
            assert run(READ, fresh, size, root, None, 0) == -1
        assert run(MOUNT, fresh, size - SECTOR, 0, None, 0) == -1
        for offset in (16, SECTOR, SECTOR + 15, SECTOR + 16, SECTOR + 32, size - 1):
            disk[offset] ^= 0x80
            before = disk[:]
            assert run(MOUNT, fresh, size, 0, None, 0) == -1
            assert run(COMMIT, fresh, size, 5, None, 0) == -1 and disk[:] == before
            disk[offset] ^= 0x80

    # Fail midway through allocation; a subsequent smaller commit must still fit.
    small = 2 * CHUNK + 3 * SECTOR
    buf = C.create_string_buffer(small)
    assert run(FORMAT, buf, small, 0, None, 0) == 0
    assert run(COMMIT, buf, small, 0, a, len(a)) == 1
    assert run(COMMIT, buf, small, 1, b + b'x', CHUNK + 1) == -1
    assert run(MOUNT, buf, small, 0, None, 0) == 1
    assert run(COMMIT, buf, small, 1, b, CHUNK) == 2
    out = C.create_string_buffer(CHUNK)
    assert run(READ, buf, small, 1, out, CHUNK) == CHUNK and out.raw == a


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--in', dest='compiler', type=Path, required=True)
args = parser.parse_args()
with tempfile.TemporaryDirectory() as tmp, mmap.mmap(-1, 256 * 1024) as code:
    check(compile_codec(args.compiler, Path(tmp), code), Path(tmp) / 'revisions.img')
print('PASS: 5 roots, 3 chunks, relocated remount, corruption, preservation and capacity')
