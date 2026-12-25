#!/usr/bin/env python3
"""Stop QEMU at actual NVMe write boundaries during promotion, deletion and moves."""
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


def bitmap(disk):
    with disk.open('rb') as image:
        image.seek(bitmap_offset)
        return int.from_bytes(image.read(32), 'little')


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
        inode_write = bitmap_offset + 3 * 4096 <= offset < bitmap_offset + 19 * 4096 and data != block
        if cut == 'before-unlink' and inode_write:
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
        if cut == 'cleared-inode' and inode_write:
            raise Cut(offset)
        if cut == 'removed-name' and b'victim' in data and b'victim' not in block:
            raise Cut(offset)
        if cut == 'first-name' and ((b'origin' in data and b'origin' not in block) or
                                    (b'arrival' not in data and b'arrival' in block)):
            raise Cut(offset)
        if cut == 'last-name' and b'origin' in data and b'origin' not in block:
            raise Cut(offset)
        data = b''
    client.sendall(struct.pack('>IIQ', 0x67446698, 0, tag) + data)


@contextmanager
def boot(disk, label, interrupt=False, reject=False):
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
                    disk.with_suffix('.sock').unlink()
                    sources.append(client)
                    client.settimeout(10)
                    client.sendall(struct.pack('>8sQQI124x', b'NBDMAGIC', 0x420281861253, 64 << 20, 1))
                startup = prompt()
                if reject:
                    if b'volume: NVMe backing loaded' not in startup or b'volume: client bound' in startup:
                        raise AssertionError(f'{label}: expected refusal after loading backing')
                    yield None
                    return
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


def check_ownership(disk):
    # Keep a detached inode with twelve direct blocks and one indirect leaf.
    # Only the extra reservation at 255 is unowned. Never follow a bad pointer.
    base = 65536 * 512
    with disk.open('rb') as image:
        image.seek(base)
        volume = bytearray(image.read(1 << 20))
    inode = 4 * 4096 + 255 * 256
    struct.pack_into('<I', volume, inode, 1)
    struct.pack_into('<Q', volume, inode + 16, 13 * 4096)
    struct.pack_into('<13Q', volume, inode + 64, *range(100, 113))
    owned = bitmap(disk) | (((1 << 14) - 1) << 100)
    volume[4096:4128] = (owned | (1 << 255)).to_bytes(32, 'little')
    for label, leaf in [('duplicate', 100), ('outside', 256), ('unallocated', 114), ('valid', 113)]:
        struct.pack_into('<Q', volume, 112 * 4096, leaf)
        with disk.open('r+b') as image:
            image.seek(base)
            image.write(volume)
        with boot(disk, label, reject=label != 'valid') as run:
            if run:
                run(b'cat guard', guard)
                run(b'cat target', old)
                run(b'cat probe', probe)
        if label == 'valid':
            if bitmap(disk) != owned:
                raise AssertionError('incorrect recovery of indirect or detached allocations')
        else:
            with disk.open('rb') as image:
                image.seek(base)
                if image.read(len(volume)) != volume:
                    raise AssertionError(f'{label}: modified ambiguous backing')
    print('PASS: retained detached direct and indirect owners; refused ambiguous backing unchanged')


def seed(disk):
    with disk.open('xb') as image:
        image.truncate(64 << 20)
    subprocess.run([sys.executable, scripts / 'check-volume-preservation.sh', '--seed', disk],
                   check=True, stdout=subprocess.DEVNULL)


def check_delete(disk, point):
    seed(disk)
    missing = b'  cat: file not found'
    try:
        with boot(disk, 'delete-' + point, interrupt=True) as run:
            run(b'write guard ' + guard, b'  written')
            baseline = bitmap(disk)
            run(b'write victim ' + new, b'  written')
            occupied = bitmap(disk)
            run(b'rm victim', b'  deleted', point)
            if point != 'acknowledged':
                raise AssertionError(f'{point}: missed delete interruption')
    except Cut as stopped:
        print(f'delete-{point}: killed QEMU at byte {stopped}', flush=True)
    with boot(disk, f'delete-{point}-restart') as run:
        run(b'cat guard', guard)
        if point == 'before-unlink':
            run(b'cat victim', new)
            run(b'rm victim', b'  deleted')
        run(b'cat victim', missing)
        if bitmap(disk) != baseline:
            raise AssertionError('deleted block not recovered')
        run(b'write replacement ' + probe, b'  written')
        run(b'cat victim', missing)
        run(b'cat replacement', probe)
        run(b'cat guard', guard)
        if bitmap(disk) != occupied:
            raise AssertionError('replacement did not reuse the deleted block')
    print(f'PASS: delete-{point}', flush=True)


def check_move(disk, order, point):
    seed(disk)
    label = f'move-{order}-{point}'
    try:
        with boot(disk, label, interrupt=True) as run:
            parents = (b'dst', b'src') if order == 'dst-first' else (b'src', b'dst')
            for parent in parents:
                run(b'mkdir ' + parent, b'  created')
            if order == 'dst-first':
                run(b'write dst/keep ' + old, b'  written')
            run(b'write src/guard ' + guard, b'  written')
            run(b'mkdir src/origin', b'  created')
            run(b'write src/origin/item ' + new, b'  written')
            if order == 'src-first':
                run(b'write dst/keep ' + old, b'  written')
            baseline = bitmap(disk)
            target = b'src/arrival' if order == 'same' else b'dst/arrival'
            move = b'mv src/origin ' + target
            run(move, b'  renamed', point)
            if point != 'acknowledged':
                raise AssertionError(f'{label}: missed move interruption')
    except Cut as stopped:
        print(f'{label}: killed QEMU at byte {stopped}', flush=True)
    missing = b'  cat: file not found'
    rollback = point == 'first-name' and order in ('src-first', 'fresh')
    # First-fit allocation sets the lowest clear bit for each new block.
    committed = baseline | (baseline + 1) if order == 'fresh' else baseline
    expected = baseline if rollback else committed
    with boot(disk, label + '-restart') as run:
        run(b'cat src/guard', guard)
        if order in ('src-first', 'dst-first'):
            run(b'cat dst/keep', old)
        if bitmap(disk) != expected:
            raise AssertionError(f'{label}: changed block ownership')
        if rollback:
            run(b'cat src/origin/item', new)
            run(b'cat ' + target + b'/item', missing)
            run(move, b'  renamed')
        run(b'cat src/origin/item', missing)
        run(b'cat ' + target + b'/item', new)
        run(b'mv ' + target + b' ' + target + b'/loop', b'  mv: not found or destination exists')
        run(b'write src/origin ' + probe, b'  written')
    with boot(disk, label + '-again') as run:
        run(b'cat src/origin', probe)
        run(b'cat ' + target + b'/item', new)
        run(b'cat src/guard', guard)
        if bitmap(disk) != committed | (committed + 1):
            raise AssertionError(f'{label}: unexpected allocation after reuse')
    print(f'PASS: {label}', flush=True)


subprocess.run(['bash', scripts / 'build-runtime-components.sh'], check=True,
               env=dict(os.environ, BUILD_DIR=str(build)), stdout=subprocess.DEVNULL)
with tempfile.TemporaryDirectory(dir=build) as temp:
    for order in ('src-first', 'dst-first', 'fresh', 'same'):
        check_move(Path(temp) / f'{order}.img', order, 'first-name')
    check_move(Path(temp) / 'last.img', 'fresh', 'last-name')
    check_move(Path(temp) / 'done.img', 'src-first', 'acknowledged')
    for point in ('after-bitmap', 'cleared-inode', 'removed-name', 'before-unlink', 'acknowledged'):
        check_delete(Path(temp) / f'del-{point}.img', point)
    for point in ('after-bitmap', 'before-data', 'after-data', 'after-inode', 'acknowledged'):
        disk = Path(temp) / f'{point}.img'
        seed(disk)
        # The oracle lives outside the VM and advances only on an exact shell acknowledgement.
        oracle = {}
        recovered = []
        for attempt in range(5 if point == 'after-bitmap' else 1):
            try:
                with boot(disk, f'{point}-{attempt}', interrupt=True) as run:
                    if attempt == 0:
                        for path, value in ((b'guard', guard), (b'target', old)):
                            run(b'write ' + path + b' ' + value, b'  written')
                            oracle[path] = value
                        baseline = bitmap(disk)
                    else:
                        for path, value in oracle.items():
                            run(b'cat ' + path, value)
                        recovered.append(bitmap(disk))
                    run(b'write target ' + new, b'  written', point)
                    oracle[b'target'] = new
                    if point != 'acknowledged':
                        raise AssertionError(f'{point}: missed interruption')
            except Cut as stopped:
                interrupted = bitmap(disk)
                print(f'{point}: killed QEMU at byte {stopped}, allocated={interrupted.bit_count()}', flush=True)
        with boot(disk, point + '-restart') as run:
            run(b'cat guard', oracle[b'guard'])
            # Once the inode was published the pending write may already be visible.
            expected = new if point == 'after-inode' else oracle[b'target']
            run(b'cat target', expected)
            if expected == old:
                recovered.append(bitmap(disk))
            run(b'write probe ' + probe, b'  written')
            run(b'cat probe', probe)
            run(b'cat target', expected)
            run(b'cat guard', oracle[b'guard'])
        allocated = bitmap(disk).bit_count()
        if any(bits != baseline for bits in recovered):
            raise AssertionError(f'{point}: expected {baseline:#x}, recovered {[hex(b) for b in recovered]}')
        if allocated != baseline.bit_count() + 1 + (expected == new):
            raise AssertionError(f'{point}: wrong allocation count after probe: {allocated}')
        if point == 'after-bitmap' and bitmap(disk) != interrupted:
            raise AssertionError('probe did not reuse the stranded block')
        print(f'PASS: {point}, target={len(expected)} bytes, {allocated} blocks allocated', flush=True)
        if point == 'after-bitmap':
            check_ownership(disk)
