#!/usr/bin/env python3
"""Stop QEMU at actual NVMe write boundaries during inline-to-block promotion."""
from contextlib import contextmanager
import os
from pathlib import Path
import select
import socket
import struct
import subprocess
import sys
import tempfile
import time

scripts = Path(__file__).resolve().parent
build = Path(os.environ.get('BUILD_DIR', '/tmp/space-volume-interrupt')).resolve()
old = b'committed-inline-value'
new = b'pending:' + b'0123456789' * 11
guard = b'untouched:' + b'9876543210' * 12
probe = b'recovered:' + b'r' * 100
bitmap_offset = 65536 * 512 + 4096


class Cut(Exception):
    pass


def request(client, image, cut):
    # Local oldstyle NBD, no optional commands. Stall the selected write before
    # replying so QEMU cannot issue another request before the process dies.
    magic, flags, op, tag, offset, size = struct.unpack('>IHHQQI', client.recv(28, socket.MSG_WAITALL))
    if magic != 0x25609513 or flags or op not in (0, 1) or offset + size > 64 << 20:
        raise AssertionError((magic, flags, op, offset, size))
    image.seek(offset)
    data = image.read(size)
    if op == 1:
        block = client.recv(size, socket.MSG_WAITALL)
        if len(block) != size:
            raise EOFError('short NBD write')
        if cut == 'before-data' and block.startswith(new):
            raise Cut(offset)
        image.seek(offset)
        if image.write(block) != size:
            raise IOError('short backing write')
        if cut == 'after-data' and block.startswith(new):
            raise Cut(offset)
        if cut == 'after-bitmap' and offset == bitmap_offset and data != block:
            raise Cut(offset)
        if cut == 'after-inode' and old in data and old not in block:
            raise Cut(offset)
        data = b''
    client.sendall(struct.pack('>IIQ', 0x67446698, 0, tag) + data)


@contextmanager
def boot(disk, label, interrupt=False):
    with socket.socket(socket.AF_UNIX) as listener, disk.open('r+b', buffering=0) as image:
        drive = str(disk)
        if interrupt:
            listener.bind(str(disk.with_suffix('.sock')))
            listener.listen(1)
            listener.settimeout(10)
            drive = 'nbd:unix:' + listener.getsockname()
        with subprocess.Popen([
            'qemu-system-x86_64', '-kernel', build / 'combined.bin', '-m', '512M',
            '-display', 'none', '-serial', 'stdio', '-no-reboot',
            '-drive', f'file={drive},if=none,id=nvme0,format=raw',
            '-device', 'nvme,drive=nvme0,serial=interrupt',
        ], stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0) as vm:
            log = bytearray()
            sources = [vm.stdout]

            def prompt(cut=None):
                start = len(log)
                deadline = time.monotonic() + 60
                while len(log) == start or not log.endswith(b'space> '):
                    ready = select.select(sources, [], [], max(0, deadline - time.monotonic()))[0]
                    if not ready or time.monotonic() > deadline:
                        raise TimeoutError(log[-256:])
                    for source in ready:
                        if source is vm.stdout:
                            chunk = source.read(4096)
                            if not chunk:
                                raise EOFError(log[-256:])
                            log.extend(chunk)
                        else:
                            request(source, image, cut)
                return log[start:-7].splitlines()

            def command(cmd, expected, cut=None):
                vm.stdin.write(cmd + b'\r')
                lines = prompt(cut)
                if lines != [cmd, expected]:
                    raise AssertionError(f'{label}: {cmd!r}: expected {expected!r}, got {lines!r}')

            try:
                if interrupt:
                    client, _ = listener.accept()
                    sources.append(client)
                    client.settimeout(10)
                    client.sendall(struct.pack('>8sQQI124x', b'NBDMAGIC', 0x420281861253, 64 << 20, 1))
                startup = prompt()
                for marker in (b'volume: persistent mount passed', b'volume: client bound',
                               b'volume: filesystem op via Volume RPC'):
                    if marker not in startup:
                        raise AssertionError(f'{label}: missing {marker!r}')
                yield command
            finally:
                vm.kill()
                vm.wait(5)
                if len(sources) == 2:
                    client.close()
                (build / f'{label}.log').write_bytes(log)


subprocess.run(['bash', scripts / 'build-runtime-components.sh'], check=True,
               env=dict(os.environ, BUILD_DIR=str(build)), stdout=subprocess.DEVNULL)
with tempfile.TemporaryDirectory(dir=build) as temp:
    for point in ('before-data', 'after-data', 'after-bitmap', 'after-inode', 'acknowledged'):
        disk = Path(temp) / f'{point}.img'
        with disk.open('xb') as image:
            image.truncate(64 << 20)
        subprocess.run([sys.executable, scripts / 'check-volume-preservation.sh', '--seed', disk],
                       check=True, stdout=subprocess.DEVNULL)
        # The oracle lives outside the VM and advances only on an exact shell acknowledgement.
        oracle = {}
        try:
            with boot(disk, point, interrupt=True) as run:
                for path, value in ((b'guard', guard), (b'target', old)):
                    run(b'write ' + path + b' ' + value, b'  written')
                    oracle[path] = value
                run(b'write target ' + new, b'  written', point)
                oracle[b'target'] = new
                if point != 'acknowledged':
                    raise AssertionError(f'{point}: missed interruption')
        except Cut as stopped:
            print(f'{point}: killed QEMU at byte {stopped}', flush=True)
        with boot(disk, point + '-restart') as run:
            run(b'cat guard', oracle[b'guard'])
            # Once the inode was published the pending write may already be visible.
            expected = new if point == 'after-inode' else oracle[b'target']
            run(b'cat target', expected)
            run(b'write probe ' + probe, b'  written')
            run(b'cat probe', probe)
            run(b'cat target', expected)
            run(b'cat guard', oracle[b'guard'])
        with disk.open('rb') as image:
            image.seek(bitmap_offset)
            allocated = int.from_bytes(image.read(32), 'little').bit_count()
        print(f'PASS: {point}, target={len(expected)} bytes, {allocated} blocks allocated', flush=True)
