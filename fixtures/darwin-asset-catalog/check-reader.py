"""Native mutation checks against copies of the release input (never modify it)."""
import ctypes as C
import hashlib
from pathlib import Path
import struct
import sys

lib = C.CDLL(sys.argv[1]); original = Path(sys.argv[2]).read_bytes()
name = b'Security & Privacy'; expected = '0ecbddee598341ae60a5d37d624346a4b55ac00c5e782fa01df7b3e7e58c1c9f'
read_fn = C.CFUNCTYPE(C.c_int, C.c_void_p, C.c_uint32, C.c_void_p, C.c_uint32)
row_fn = C.CFUNCTYPE(C.c_int, C.c_void_p, C.c_uint, C.c_uint, C.c_uint, C.c_void_p)


class File(C.Structure):
    _fields_ = [('ctx', C.c_void_p), ('read_at', read_fn), ('size', C.c_uint32)]


scratch = (C.c_uint64 * 8192)()
lib.space_car_decode.argtypes = [C.POINTER(File), C.c_char_p, C.c_uint, C.c_void_p, row_fn, C.c_void_p]


def decode(data, asset=name, scale=1, short=None, stop=None):
    digest = hashlib.sha256(); outside = []

    @read_fn
    def read_at(_, at, dst, n):
        if at+n > len(data):
            outside.append((at, n)); return -1
        if at == short: n -= 1
        C.memmove(dst, bytes(data[at:at+n]), n)
        return n

    @row_fn
    def row(_, y, w, h, ptr):
        if y == stop: return 0
        digest.update(C.string_at(ptr, w*4)); return 1

    ok = lib.space_car_decode(File(None, read_at, len(data)), asset, scale, scratch, row, None)
    assert not outside, outside
    return digest.hexdigest() if ok else None


assert decode(original) == expected
assert decode(original, scale=2) == 'a7c20a929b71fb6234f0067092c1e027921ebeeaedaeb093e163b844f56b68af'
assert decode(original, b'Spectacle Status Item') == 'a84186eee4b002f9bf143aeb8cf764829b08bd2ef2e41ce722edc23c88d3d7b1'
assert not decode(original, b'Security & Privacy.png') and not decode(original, scale=3)

# Mutations use block IDs of this pinned input, not offsets in the reader.
index = struct.unpack_from('>I', original, 16)[0]
def record(k): return index+4+8*k
def block(k): return struct.unpack_from('>II', original, record(k))
fmt, _ = block(12); image, size = block(20); facet, _ = block(8)
celm = image + 184 + struct.unpack_from('<I', original, image+168)[0]
other = b'Changed facet name'; assert len(other) == len(name)
changed = bytearray(original); changed[facet:facet+len(name)] = other
assert not decode(changed) and decode(changed, other) == expected

# Reorder KEYFORMAT, all rendition-key tuples, and relocate the CTSI. Its
# descriptive filename is intentionally false. The joined rendition is stable.
changed = bytearray(original)
for p, n in [(fmt+12, 4)] + [(block(k)[0], 2) for k in range(13, 30, 2)]:
    changed[p:p+5*n] = b''.join(changed[p+i*n:p+(i+1)*n] for i in reversed(range(5)))
changed[image+40:image+168] = bytes(128)
struct.pack_into('>II', changed, record(20), len(changed), size)
changed.extend(changed[image:image+size]); changed[image:image+size] = bytes(size)
assert decode(changed) == expected

for at, contents in [
        (16, b'\xff'*4), (record(20), b'\xff'*4), (fmt+12, original[fmt+16:fmt+20]),
        (block(3)[0]+2, b'\xff\xff'), (block(5)[0]+4, b'\0\0\0\5'),
        (block(9)[0]+4, b'\xff\xff'), (image+12, b'\xff'*4), (image+16, b'\x01\0\0\0'),
        (image+24, b'RGBA'), (image+168, b'\xff'*4), (image+188, b'\xff'*4),
        (celm-4, b'\0'*4), (celm+8, b'\x01\0\0\0'), (celm+12, b'\xff'*4),
        (image+size-8, b'\0'*4), (image+size-4, b'\0'*4)]:
    changed = bytearray(original); changed[at:at+len(contents)] = contents
    assert not decode(changed), at
for at in [0, index, fmt, facet, image, celm, celm+16, celm+16+4096]:
    assert not decode(original, short=at), at
assert not decode(original[:-1]) and not decode(original, stop=12)
print('asset catalog: name/scale joins, relocated CTSI, reordered keys, short reads and corruption checks passed')
