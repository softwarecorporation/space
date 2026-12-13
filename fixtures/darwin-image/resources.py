"""Generate two classic or 2x PNG ICNS resources and one broken icon."""

import argparse
import struct
import zlib
from pathlib import Path


def chunk(name, payload):
    return name + struct.pack(">I", len(payload) + 8) + payload


def pixel(x, y, k):
    return bytes(((31 + 9*y + 71*k) % 256, (7*x + 3*y + 29*k) % 256,
                  (189 - 3*x - 5*y + 23*k) % 256, (17*x + 37*y + 43*k) % 256))


def icon(k):
    # is32 stores R, G, B planes. Each red row is a 16-byte repeat;
    # each green/blue row is a 16-byte literal in classic ICNS RLE.
    rows = [b"".join(pixel(x, y, k) for x in range(16)) for y in range(16)]
    red = bytes(v for row in rows for v in (128 + 16 - 3, row[0]))
    green = b"".join(b"\x0f" + row[1::4] for row in rows)
    blue = b"".join(b"\x0f" + row[2::4] for row in rows)
    mask = b"".join(row[3::4] for row in rows)
    return chunk(b"icns", chunk(b"is32", red + green + blue) + chunk(b"s8mk", mask))


def png_chunk(name, payload, bad_crc=False):
    data = name + payload
    crc = zlib.crc32(data) ^ int(bad_crc)
    return struct.pack(">I", len(payload)) + data + struct.pack(">I", crc)


def png_icon(k, bad_crc=False):
    scanlines = bytearray()
    previous = bytes(32 * 4)
    for y in range(32):
        row = b"".join(pixel(x, y // 2, k) * 2 for x in range(16))
        mode = y % 5
        scanlines.append(mode)
        for i, value in enumerate(row):
            left = row[i - 4] if i >= 4 else 0
            up = previous[i]
            corner = previous[i - 4] if i >= 4 else 0
            estimate = left + up - corner
            paeth = min((left, up, corner), key=lambda v: abs(estimate - v))
            predictor = (0, left, up, (left + up) // 2, paeth)[mode]
            scanlines.append((value - predictor) % 256)
        previous = row

    data = zlib.compress(scanlines)
    split = len(data) // 2
    png = (b"\x89PNG\r\n\x1a\n"
           + png_chunk(b"IHDR", struct.pack(">IIBBBBB", 32, 32, 8, 6, 0, 0, 0))
           + png_chunk(b"IDAT", data[:split], bad_crc)
           + png_chunk(b"IDAT", data[split:])
           + png_chunk(b"IEND", b""))
    return chunk(b"icns", chunk(b"icnV", struct.pack(">f", 1.0)) + chunk(b"ic11", png))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dest", type=Path)
    parser.add_argument("--png", action="store_true", help="encode 2x PNG icons instead of classic RLE")
    args = parser.parse_args()
    dest = args.dest
    dest.mkdir(parents=True, exist_ok=True)
    encode = png_icon if args.png else icon
    for index, name in enumerate(("First.icns", "Second.icns")):
        (dest / name).write_bytes(encode(index))
    if args.png:
        broken = png_icon(0, bad_crc=True)
    else:
        # Valid outer size, but the first element extends past the end of file.
        broken = chunk(b"icns", b"is32\x00\x00\x10\x00")
    (dest / "Broken.icns").write_bytes(broken)
