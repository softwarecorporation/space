"""Exercise the trusted flat XML provider directly, without Foundation's lock."""
import ctypes as c
import mmap
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import struct
import sys
from threading import Barrier


def main(path):
    image = Path(path).read_bytes()
    symbol, entry = struct.unpack_from('<II', image, 16)
    assert image[symbol:symbol + 20] == b'_space_xml_parse_v2\0'
    assert image[4092:4096] == b'XML2'
    rx, heap = 0x50100000, 0x60652000
    map_page = c.CDLL(None).mmap
    map_page.restype = c.c_void_p
    with open(path, 'rb') as f:
        assert map_page(rx, len(image), mmap.PROT_READ | mmap.PROT_EXEC, mmap.MAP_PRIVATE, f.fileno(), 0) == rx
    assert map_page(heap, 256 * 1024, mmap.PROT_READ | mmap.PROT_WRITE,
                    mmap.MAP_PRIVATE | mmap.MAP_ANONYMOUS, -1, 0) == heap
    parse = c.CFUNCTYPE(c.c_int, c.c_char_p, c.c_size_t, c.c_void_p)(rx + entry)
    start = Barrier(4)

    def client(i):
        name = f'node{i}'.encode()
        good = b'<r><' + name + b" a='ok'/></r>"
        bad = good[:-1]
        tree = c.create_string_buffer(3716)
        start.wait()
        for n in range(1500):
            data = bad if n % 5 == 0 else good
            ok = parse(data, len(data), tree)
            out = tree.raw
            count, = struct.unpack_from('<H', out)
            attrs, = struct.unpack_from('<H', out, 1282)
            assert (ok, count, attrs) == ((0, 0, 0) if data is bad else (1, 2, 1))
            if ok:
                assert out[258:266] == b'r\0' + name + b'\0'
                assert out[1668:1673] == b'a\0ok\0'

    with ThreadPoolExecutor(max_workers=4) as workers:
        list(workers.map(client, range(4)))
    print('XML worker: four concurrent callers retained independent trees and parse errors')


if __name__ == '__main__':
    main(sys.argv[1])
