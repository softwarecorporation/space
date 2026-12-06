"""Generate the two 16x16 classic ICNS resources and a broken container."""

import struct
import sys
from pathlib import Path


def chunk(name, payload):
    return name + struct.pack(">I", len(payload) + 8) + payload


def icon(k):
    # is32 stores R, G, B planes. Each red row is a 16-byte repeat;
    # each green/blue row is a 16-byte literal in classic ICNS RLE.
    red = bytes(v for y in range(16) for v in (128 + 16 - 3, (31 + 9*y + 71*k) % 256))
    green = b"".join(b"\x0f" + bytes((7*x + 3*y + 29*k) % 256 for x in range(16))
                     for y in range(16))
    blue = b"".join(b"\x0f" + bytes((189 - 3*x - 5*y + 23*k) % 256 for x in range(16))
                    for y in range(16))
    mask = bytes((17*x + 37*y + 43*k) % 256 for y in range(16) for x in range(16))
    return chunk(b"icns", chunk(b"is32", red + green + blue) + chunk(b"s8mk", mask))


if __name__ == "__main__":
    dest = Path(sys.argv[1])
    dest.mkdir(parents=True, exist_ok=True)
    for index, name in enumerate(("First.icns", "Second.icns")):
        (dest / name).write_bytes(icon(index))
    # Valid outer size, but the first element extends past the end of file.
    (dest / "Broken.icns").write_bytes(chunk(b"icns", b"is32\x00\x00\x10\x00"))
