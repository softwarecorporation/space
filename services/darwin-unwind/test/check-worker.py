"""Run the real RX provider's exception ABI against Clang-generated landing pads."""
from pathlib import Path
import struct
import subprocess
import sys

if len(sys.argv) != 3:
    sys.exit("usage: python3 check-worker.py unwind.bin output-directory")
src = Path(__file__).resolve().parent
image, out = map(Path, sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
data = image.read_bytes()
assert data[:8] == b"SPDYLIB1" and data[4092:4096] == b"UNW2"
assert struct.unpack_from("<I", data, 4088)[0] == len(data)
symbols = []
count, = struct.unpack_from("<I", data, 12)
for name, entry in struct.iter_unpack("<II", data[16:16 + 8 * count]):
    assert name < 4096 and entry < 4096
    symbol = data[name:data.index(0, name, 4096)].decode()[1:]  # Mach-O leading underscore
    symbols.append(f"-Wl,--defsym,{symbol}={0x50123000 + entry}")
exe = out / "check-worker"
subprocess.run(["clang", "-O1", "-fPIC", "-no-pie", "-fexceptions", "-fobjc-exceptions",
                "-fobjc-runtime=macosx-10.12", "-Wall", "-Wextra", "-Werror",
                src / "catches.m", src / "providers.S", "-fuse-ld=bfd",
                "-Wl,--section-start=.test_system=0x50000000,--section-start=.test_tag=0x50000ffc",
                "-Wl,--section-start=.test_objc=0x50003000,--defsym,frames=ADDR(.eh_frame)",
                "-Wl,--defsym,frames_end=ADDR(.eh_frame)+SIZEOF(.eh_frame)",
                *symbols, "-o", exe], check=True)
subprocess.run([exe.resolve(), image.resolve()], check=True, timeout=15)
assert data[4084:4088] == b"EHW1", "working per-context chains must be marked for future admission"
