#!/usr/bin/env bash
set -euo pipefail

scripts="$(cd "$(dirname "$0")" && pwd)"
export BUILD_DIR="${BUILD_DIR:-/tmp/space-deep-soak}"
bash "$scripts/build-runtime-components.sh" >/dev/null

python3 -u - "$scripts" <<'PY'
from contextlib import contextmanager
import os
from pathlib import Path
import select
import subprocess
import sys
import tempfile
import time

build = Path(os.environ['BUILD_DIR'])


@contextmanager
def boot(label, disk):
    print(f'Boot {label}: {build}/boot-{label}.log')
    with subprocess.Popen([
        'qemu-system-x86_64', '-kernel', build / 'combined.bin', '-m', '512M',
        '-display', 'none', '-serial', 'stdio', '-no-reboot',
        '-drive', f'file={disk},if=none,id=nvme0,format=raw',
        '-device', 'nvme,drive=nvme0,serial=volsoak',
    ], stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0) as vm:
        log = bytearray()

        def prompt():
            start = len(log)
            deadline = time.monotonic() + 60
            while not log.endswith(b'space> ') or len(log) == start:
                remaining = deadline - time.monotonic()
                if remaining <= 0 or not select.select([vm.stdout], [], [], remaining)[0]:
                    raise TimeoutError(f'boot {label}: no prompt: {log[-256:]!r}')
                chunk = vm.stdout.read(4096)
                if not chunk:
                    raise RuntimeError(f'boot {label}: QEMU exited: {log[-256:]!r}')
                log.extend(chunk)
            return log[start:-7].decode().splitlines()

        def command(cmd, expected):
            vm.stdin.write((cmd + '\r').encode())
            lines = prompt()
            if lines != [cmd, expected]:
                raise AssertionError(f'{label}: {cmd}: expected {expected!r}, got {lines!r}')

        try:
            startup = prompt()
            for marker in ('volume: persistent mount passed', 'volume: client bound',
                           'volume: filesystem op via Volume RPC'):
                if marker not in startup:
                    raise AssertionError(f'{label}: missing {marker}')
            command('cat volume', 'volume')
            yield command
        finally:
            vm.terminate()
            vm.wait(5)
            (build / f'boot-{label}.log').write_bytes(log)


def allocations(disk):
    with disk.open('rb') as image:
        base = 65536 * 512
        image.seek(base + 4096)
        bitmap = image.read(32)
        image.seek(base + 4 * 4096)
        types = image.read(256 * 256)[::256]
    return bitmap, types


# 256 blocks minus 20 metadata and four directory blocks (/, data, sub x2).
# Each payload crosses the 96-byte inline boundary and needs one data block.
files = {f'data/sub/f{i}': f'{i:03d}:' + 'x' * 93 for i in range(232)}
growth = 'y' * 97
replacement = 'retry:' + 'z' * 96
full = '  write: disk full or read-only'
missing = '  cat: file not found'

with tempfile.TemporaryDirectory(dir=build) as temp:
    disk = Path(temp) / 'nvme.img'
    with disk.open('xb') as image:
        image.truncate(64 * 1024 * 1024)
    subprocess.run([sys.executable, Path(sys.argv[1]) / 'check-volume-preservation.sh',
                    '--seed', disk], check=True)

    with boot('A', disk) as run:
        run('mkdir data', '  created')
        run('mkdir data/sub', '  created')
        run('mkdir empty', '  created')
        run('write data/greeting hello', '  written')
        run('write data/greeting hello-updated', '  written')
        for path, value in files.items():
            run(f'write {path} {value}', '  written')
        run('cat data/sub/f0', files['data/sub/f0'])
        occupied = allocations(disk)
        if occupied[0] != b'\xff' * 32:
            raise AssertionError('fixture did not fill the disk')
        # Each RPC flushes 256 blocks. Cross the 16-bit NVMe command ID wrap.
        for _ in range(32):
            run(f'write data/greeting {growth}', full)
        run('cat data/greeting', 'hello-updated')
        # Failed first writes must not turn the remaining inodes into empty files.
        for i in range(24):
            run(f'write data/new{i} {replacement}', full)
        run('write data/sub/f0 edit', '  written')
        files['data/sub/f0'] = 'edit' + files['data/sub/f0'][4:]
        run(f'write data/sub/f231 {replacement}', '  written')
        files['data/sub/f231'] = replacement

    with boot('B', disk) as run:
        if allocations(disk) != occupied:
            raise AssertionError('failed creates or overwrites changed block or inode allocation')
        for i in range(24):
            run(f'cat data/new{i}', missing)
        for path, value in files.items():
            run(f'cat {path}', value)
        run(f'write data/greeting {growth}', full)
        run('cat data/greeting', 'hello-updated')
        run('rm data/sub/f128', '  deleted')
        run('cat data/sub/f128', missing)
        del files['data/sub/f128']
        # The first entry in an empty directory needs a second block for its name.
        reclaimed = allocations(disk)
        run(f'write empty/item {replacement}', full)
        run('cat empty/item', missing)
        if allocations(disk) != reclaimed:
            raise AssertionError('failed directory growth consumed reclaimed space')
        run(f'write data/greeting {growth}', '  written')
        run('cat data/greeting', growth)
        run('rm data/sub/f129', '  deleted')
        del files['data/sub/f129']
        run(f'write data/new0 {replacement}', '  written')
        run(f'write data/new1 {growth}', full)

    with boot('C', disk) as run:
        if allocations(disk)[0] != occupied[0]:
            raise AssertionError('retry did not reuse both blocks')
        run('cat data/sub/f128', missing)
        run('cat data/sub/f129', missing)
        run('cat empty/item', missing)
        run('cat data/new0', replacement)
        run('cat data/new1', missing)
        run('cat data/greeting', growth)
        for path, value in files.items():
            run(f'cat {path}', value)

print('PASS: Volume RPC preserved 232 payloads, rejected failed creates and reused both reclaimed blocks')
PY
