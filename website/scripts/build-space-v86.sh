#!/usr/bin/env bash
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
export BUILD_DIR="${BUILD_DIR:-/tmp/space-v86}/desktop"
bash "$root/../scripts/build-images.sh"

# v86 only supplies the physical memory map when Multiboot bit 1 is set.
# Change the browser copy after the SCI packer has validated the native header.
python3 - "$BUILD_DIR/standard.bin" "$root/public/v64/standard.bin" <<'PY'
import struct, sys
from pathlib import Path

image = bytearray(Path(sys.argv[1]).read_bytes())
magic, flags, checksum, header, start, end = struct.unpack_from('<6I', image)
if (magic != 0x1BADB002 or flags != 0x10800 or (magic + flags + checksum) % 2**32
        or header != start or end - start != len(image)):
    sys.exit('unexpected packed Space Multiboot header')
flags |= 2
struct.pack_into('<II', image, 4, flags, -(magic + flags) % 2**32)
Path(sys.argv[2]).write_bytes(image)
PY
