"""Run the same SDK executable through the real loader with both libobjc images."""
import argparse
import os
from pathlib import Path
import select
import subprocess
import time

parser = argparse.ArgumentParser(description=__doc__)
for arg in ('kernel', 'libsystem', 'old_libobjc', 'libobjc', 'client', 'out'):
    parser.add_argument(arg, type=Path)
args = parser.parse_args()
root = Path(__file__).resolve().parents[2]
args.out.mkdir(parents=True, exist_ok=True)
refusal = 'darwin: process exit 127'
clean = '3,2,1,4\ndarwin: process exit 0'
cases = [('good', clean), ('worker', '2,1\ndarwin: process exit 0'),
         ('boundary', 'one final dealloc\ndarwin: process exit 0'), ('xthread', refusal),
         ('no-pool', refusal), ('out-of-order', refusal), ('stale', refusal),
         ('depth', refusal), ('full', refusal), ('good', clean)]

for label, provider in [('old', args.old_libobjc), ('new', args.libobjc)]:
    image = args.out / f'{label}.bin'
    subprocess.run(['python3', root / 'scripts/pack-sci-image.py', args.kernel, image,
                    f'20:{args.client}', f'21:{args.libsystem}', f'24:{provider}'], check=True)
    proc = subprocess.Popen(['qemu-system-x86_64', '-kernel', image, '-cpu', 'Nehalem',
                             '-m', '512M', '-no-reboot', '-display', 'none', '-monitor', 'none',
                             '-serial', 'stdio'], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    with (args.out / f'{label}.log').open('wb') as log:
        def read_to(marker):
            data = bytearray()
            deadline = time.monotonic() + 20
            while marker not in data:
                if not select.select([proc.stdout], [], [], max(0, deadline - time.monotonic()))[0]:
                    raise TimeoutError(f'{label}: {data!r}')
                part = os.read(proc.stdout.fileno(), 4096)
                if not part:
                    raise EOFError(data)
                log.write(part)
                log.flush()
                data.extend(part)
            return bytes(data)

        try:
            read_to(b'space> ')
            for mode, expected in ([('good', 'darwin: unresolved symbol or unsupported fixup')]
                                   if label == 'old' else cases):
                proc.stdin.write(f'darwinrun arc {mode}\n'.encode())
                proc.stdin.flush()
                reply = read_to(b'space> ')
                assert expected.encode() in reply, reply
            proc.stdin.write(b'halt\n')
            proc.stdin.flush()
            read_to(b'halting on request')
        finally:
            proc.terminate()
            proc.wait(timeout=5)
