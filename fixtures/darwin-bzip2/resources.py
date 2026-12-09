import bz2
import sys
from pathlib import Path

resources = Path(sys.argv[1])
resources.mkdir(parents=True, exist_ok=True)
stream = bz2.compress(bytes(reversed(range(256))) + b'S', compresslevel=1)
(resources / 'Valid.bz2').write_bytes(stream)
(resources / 'Worker.bz2').write_bytes(bz2.compress(
    bytes((73 * i + 19) % 256 for i in range(521)), compresslevel=9))
(resources / 'Main.xml.bz2').write_bytes(bz2.compress(b'<feed><main/></feed>', compresslevel=1))
(resources / 'Worker.xml.bz2').write_bytes(bz2.compress(b'<feed><worker/></feed>', compresslevel=9))
(resources / 'Short.bz2').write_bytes(stream[:-6])
corrupt = bytearray(stream)
corrupt[10] ^= 1  # First byte of the block CRC, after the header and block magic.
(resources / 'BadCRC.bz2').write_bytes(corrupt)
