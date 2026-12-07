"""Host parser test. Build designated.c with cc -fPIC -shared, then pass the
resulting .so and optionally the path to a Spectacle 1.2 app bundle.
"""
import ctypes as c
from pathlib import Path
from struct import pack
import sys


u32 = c.c_uint32
reader = c.CFUNCTYPE(c.c_int, c.c_int, u32, c.c_void_p, u32)
lib = c.CDLL(str(Path(sys.argv[1]).resolve()))
parse = lib.signing_identity_read
parse.argtypes = c.c_int, u32, reader, c.c_void_p, u32
class Directory(c.Structure):
    _fields_ = [(k, u32) for k in ('offset', 'length', 'hashes', 'limit', 'signature_start')] + [
        (k, c.c_uint8) for k in ('type', 'width', 'page_shift')]


select = lib.signing_directory_read
select.argtypes = c.c_int, u32, reader, c.POINTER(Directory)
unsupported, unsigned, unreadable = -67072, -67062, -67060
bad_macho, bad_signature, small_buffer = -67049, -67045, -25301


def check(data, status, name=b'', cap=256, fail=0):
    calls = 0
    outside = []

    @reader
    def read(fd, off, out, size):
        nonlocal calls
        calls += 1
        if fd != 7 or off + size > len(data):
            outside.append((fd, off, size))
            return 0
        if calls == fail:
            return 0
        c.memmove(out, data[off:off + size], size)
        return 1

    out = c.create_string_buffer(b'!' * (cap + 4), cap + 4)
    rc = parse(7, len(data), read, out, cap)
    assert rc == status and not outside, (rc, status, outside)
    copied = name + b'\0' if rc == 0 else b''
    assert out.raw == copied + b'!' * (len(out) - len(copied))
    return calls


def directory(name=b'primary\0', algorithm=1):
    # One special and one ordinary slot; hashes deliberately not genuine.
    width = {1: 20, 2: 32, 4: 48}[algorithm]
    hash_off = 52 + len(name) + width
    return (pack('>9I4B3I', 0xfade0c02, hash_off + width, 0x20200, 0, hash_off,
                 52, 1, 1, 48, width, algorithm, 0, 12, 0, 0, 0) + name + bytes(2 * width))


def image(*entries):
    start = 12 + 8 * len(entries)
    indexes = b''
    for slot, child in entries:
        indexes += pack('>2I', slot, start)
        start += len(child)
    blob = pack('>3I', 0xfade0cc0, start, len(entries)) + indexes + b''.join(b for _, b in entries)
    return (pack('<8I', 0xfeedfacf, 0x01000007, 3, 2, 1, 16, 0, 0) +
            pack('<4I', 29, 16, 48, len(blob)) + blob)


def field(blob, offset, value):
    return blob[:offset] + pack('>I', value) + blob[offset + 4:]


primary = directory()
sha256 = directory(algorithm=2)
for entries, status in [(((0, primary), (4096, sha256)), 0),
                        (((4096, primary), (0, sha256)), 0),
                        (((0, sha256), (4096, directory(algorithm=4))), unsupported)]:
    blob = image(*entries)

    @reader
    def read(fd, off, out, size):
        if fd != 7 or off + size > len(blob): return 0
        c.memmove(out, blob[off:off + size], size)
        return 1

    cd = Directory()
    assert select(7, len(blob), read, c.byref(cd)) == status
    if status == 0:
        assert cd.type == 2 and blob[cd.offset:cd.offset + cd.length] == sha256
        assert cd.limit == cd.signature_start == 48 and cd.width == 32 and cd.page_shift == 12
        assert cd.hashes == cd.offset + len(sha256) - cd.width
    else:
        assert bytes(cd) == bytes(Directory())

valid = image((4096, directory(b'alternate\0')), (0, primary))
calls = check(valid, 0, b'primary', cap=8)
for fail in range(1, calls + 1):
    check(valid, unreadable, fail=fail)
check(valid, small_buffer, cap=7)
check(valid, small_buffer, cap=0)
check(image((4096, primary)), unsupported)
check(image((0, primary), (0, primary)), bad_signature)
check(field(valid, 48 + 24, 28), bad_signature)  # overlapping children
check(pack('<8I', 0xfeedfacf, 0x01000007, 3, 2, 0, 0, 0, 0), unsigned)
check(valid[:-1], bad_macho)
check(b'\xca\xfe\xba\xbe', unsupported)
for off, value, status in [(0, 0xfade0c01, bad_signature), (8, 0x20700, unsupported),
                           (16, 0xffffffff, bad_signature), (20, 44, bad_signature),
                           (20, 60, bad_signature), (24, 0xffffffff, bad_signature),
                           (28, 0xffffffff, bad_signature), (36, 0x0101000c, bad_signature),
                           (44, 52, unsupported), (48, 59, bad_signature)]:
    check(image((0, field(primary, off, value))), status)
check(image((0, directory(b'unterminated'))), bad_signature)  # NUL in hashes is not a terminator
check(image((0, directory(b'\0'))), bad_signature)
check(image((0, directory(b'a' * 255 + b'\0'))), 0, b'a' * 255)
check(image((0, directory(b'a' * 256 + b'\0'))), unsupported, cap=1024)

fixture = Path(__file__).resolve().parents[2] / 'fixtures/darwin-security/TestCode'
check(fixture.read_bytes(), 0, b'org.space.RequirementProbe')
if len(sys.argv) == 3:
    app = Path(sys.argv[2]) / 'Contents'
    for path, name in [('MacOS/Spectacle', b'com.divisiblebyzero.Spectacle'),
                       ('Frameworks/Sparkle.framework/Versions/A/Sparkle', b'org.sparkle-project.Sparkle')]:
        check((app / path).read_bytes(), 0, name)
        print(path, name.decode())
print('CodeDirectory identity checks passed')
