"""Call the exports of a trusted, locally built provider on x86-64 Linux."""
import ctypes as c
import mmap
from pathlib import Path
import struct
import sys
import zlib


base = 0x5009e000
with Path(sys.argv[1]).open("rb") as f:
    image = f.read()
    assert 0 < len(image) <= 65536 and len(image) % 4096 == 0
    assert struct.unpack_from("<8sII", image) == (b"SPDYLIB1", 0, 6)
    entries = {}
    for name, target in struct.iter_unpack("<II", image[16:64]):
        assert 64 <= name < 4096 and 64 <= target < 4096
        entries[image[name:image.index(b"\0", name, 4096)]] = base + target
    assert entries.keys() == {b"_zlibVersion", b"_crc32", b"_adler32", b"_inflateInit2_", b"_inflate", b"_inflateEnd"}

    # A non-fixed address hint never replaces an existing mapping. Refuse to
    # execute elsewhere: upstream code references the linked constant tables.
    map_image = c.CDLL(None, use_errno=True).mmap
    map_image.argtypes = (c.c_void_p, c.c_size_t, c.c_int, c.c_int, c.c_int, c.c_long)
    map_image.restype = c.c_void_p
    addr = map_image(base, len(image), mmap.PROT_READ | mmap.PROT_EXEC,
                     mmap.MAP_PRIVATE, f.fileno(), 0)
    if addr != base:
        sys.exit("could not map the image RX at its linked base")

assert c.CFUNCTYPE(c.c_char_p)(entries[b"_zlibVersion"])() == b"1.3.2"
checksum = c.CFUNCTYPE(c.c_ulong, c.c_ulong, c.c_char_p, c.c_uint)
for name, reference, initial in [(b"_crc32", zlib.crc32, 0), (b"_adler32", zlib.adler32, 1)]:
    fn = checksum(entries[name])
    assert fn(0, None, 0) == initial
    for data in [b"", b"a", b"123456789", bytes(range(256)) * 100]:
        split = len(data) // 2
        seed = fn(initial, data[:split], split)
        assert seed == reference(data[:split])
        assert fn(seed, data[split:], len(data) - split) == reference(data)
print("RX provider: version 1.3.2, crc32 and adler32 matched reference checksums")
