"""Append a null ABSOLUTE slot to the pinned LLD __nl_symbol_ptr fixture."""

import hashlib
from pathlib import Path
import struct
import sys

source, dest = map(Path, sys.argv[1:])
image = bytearray(source.read_bytes())
if hashlib.sha256(image).hexdigest() != 'cff211aa056fb08dd2eba3348cce7deed60098974d33df5bb493e7ad4abc6308':
    sys.exit('expected the unmodified RectCheck.__nl_symbol_ptr linker output')

# Extend the last __DATA section into its existing zero padding at 0x2020.
struct.pack_into('<Q', image, 0x290 + 40, 24)
# Indirect table: CGRectNull, binder, ABSOLUTE, CGRectIsNull (stub and lazy).
image[0x30d0:0x30d0] = struct.pack('<I', 0x40000000)
struct.pack_into('<I', image, 0xb8 + 68, 3)     # __stubs.reserved1
struct.pack_into('<I', image, 0x1f0 + 68, 4)    # __la_symbol_ptr.reserved1
struct.pack_into('<I', image, 0x370 + 60, 5)    # LC_DYSYMTAB.nindirectsyms
struct.pack_into('<I', image, 0x358 + 16, 0x30dc)  # LC_SYMTAB.stroff
struct.pack_into('<Q', image, 0x2e0 + 32, len(image) - 0x3000)  # __LINKEDIT.vmsize
struct.pack_into('<Q', image, 0x2e0 + 48, len(image) - 0x3000)  # __LINKEDIT.filesize
dest.write_bytes(image)
