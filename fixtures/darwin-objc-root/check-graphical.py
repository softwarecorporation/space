"""Usage: python3 check-graphical.py KERNEL PROVIDERS OUT"""
import asyncio
from pathlib import Path
import plistlib
import shutil
import struct
import subprocess
import sys


async def run(kernel, out, name, images, client, command, expected, *, options=(), status=0):
    here = Path(__file__).resolve().parent
    image = out / f'{name}.bin'
    subprocess.run([sys.executable, here.parents[1] / 'scripts/pack-sci-image.py', kernel, image,
                    f'20:{here / client}', *(f'{kind}:{path}' for kind, path in images.items()), *options], check=True)
    vm = await asyncio.create_subprocess_exec('qemu-system-x86_64', '-kernel', image, '-cpu', 'Nehalem',
            '-m', '512M', '-display', 'none', '-monitor', 'none', '-serial', 'stdio', '-no-reboot',
            stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE)
    try:
        with (out / f'{name}.log').open('wb') as log:
            log.write(await asyncio.wait_for(vm.stdout.readuntil(b'space> '), 40))
            for _ in range(2):  # same VM, previously exhausted activation
                vm.stdin.write(f'{command}\n'.encode())
                reply = await asyncio.wait_for(vm.stdout.readuntil(b'space> '), 40)
                log.write(reply)
                if reply.decode().replace('\r', '') != f'{command}\n{expected}\ndarwin: process exit {status}\nspace> ':
                    raise RuntimeError(f'{name}: {reply!r}')
    finally:
        if vm.returncode is None:
            vm.kill()
        await vm.wait()
    print(f'{name}: PASS (2 launches)')


async def main(kernel, providers, out):
    out.mkdir(parents=True, exist_ok=True)
    libs = {21: 'libsystem', 23: 'foundation', 24: 'libobjc', 27: 'appkit', 29: 'corefoundation'}
    current = {k: providers / f'{v}.bin' for k, v in libs.items()}
    await run(kernel, out, 'current', current, 'graphical.macho', 'darwinrun graphical large',
              '!# 48 KiB graphical instances: PASS')
    await run(kernel, out, 'readonly-directory', current, 'graphical.macho', 'darwinrun graphical readonly',
              'Checking instance descriptor is read-only', status=-1)
    for kind, offset in [(24, 4092), (23, 0x608), (29, 0xc76)]:
        blob = bytearray(current[kind].read_bytes())
        if kind == 24:
            bits, = struct.unpack_from('<I', blob, offset)
            assert bits & (1 << 18)
            struct.pack_into('<I', blob, offset, bits & ~(1 << 18))
        else:
            assert blob[offset:offset+4] == b'INS2'
            blob[offset:offset+4] = bytes(4)
        path = out / f'{libs[kind]}-without-ins2.bin'
        path.write_bytes(blob)
        await run(kernel, out, f'ins1-{libs[kind]}', {**current, kind: path}, 'graphical.macho',
                  'darwinrun graphical extended', '!# 16 KiB graphical instances: PASS')
    for kind, offset in [(24, 4092), (23, 0x60c), (29, 0x984)]:
        blob = bytearray(current[kind].read_bytes())
        if kind == 24:
            bits, = struct.unpack_from('<I', blob, offset)
            assert bits & (1 << 16)
            struct.pack_into('<I', blob, offset, bits & ~(1 << 16))
        else:
            assert blob[offset:offset+4] == b'INS1'
            blob[offset:offset+4] = bytes(4)
        path = out / f'{libs[kind]}-without-arena.bin'
        path.write_bytes(blob)
        await run(kernel, out, f'legacy-{libs[kind]}', {**current, kind: path}, 'graphical.macho',
                  'darwinrun graphical legacy', '! 4 KiB legacy instances: PASS')
    # Pack AppKit but do not import it. Packaging alone must not select the new arena.
    await run(kernel, out, 'console', current, 'root.macho', 'darwinrun root arena', 'NSObject arena: PASS')

    app = (out / 'Reader.app').resolve()
    resources = app / 'Contents/Resources'
    resources.mkdir(parents=True, exist_ok=True)
    executable = app / 'Contents/MacOS/Reader'
    executable.parent.mkdir(exist_ok=True)
    shutil.copyfile(Path(__file__).with_name('graphical-heap.macho'), executable)
    (app / 'Contents/Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable': 'Reader'}))
    options = []
    for i, length in enumerate([5679, *([995] * 18), 987]):
        name = chr(65 + i)
        (resources / name).write_bytes(name.encode() * length)
        options.extend(('--bundle-resource', name))
    await run(kernel, out, 'malloc-files', current, app, 'darwinrun reader files',
              '! 20 live files: 24576 bytes, largest 5679; released and reused 32768', options=options)
    await run(kernel, out, 'malloc-small', current, app, 'darwinrun reader small',
              '2048 live small runs; fragmented pair refused; full 32768 reclaimed')
    await run(kernel, out, 'malloc-interior', current, app, 'darwinrun reader interior',
              'Reject interior free', status=127)
    for kind, offset in [(21, 4080), (24, 4092), (29, 0x980)]:
        blob = bytearray(current[kind].read_bytes())
        if kind == 24:
            bits, = struct.unpack_from('<I', blob, offset)
            assert bits & (1 << 17)
            struct.pack_into('<I', blob, offset, bits & ~(1 << 17))
        else:
            assert blob[offset:offset+4] == b'GHP1'
            blob[offset:offset+4] = bytes(4)
        path = out / f'{libs[kind]}-without-graphical-malloc.bin'
        path.write_bytes(blob)
        await run(kernel, out, f'malloc-legacy-{libs[kind]}', {**current, kind: path}, app,
                  'darwinrun reader legacy', 'Legacy malloc: 3840 + 2048; graphical payload denied')

    pools = '../darwin-arc-ownership/graphical-pools.macho'
    pool_libs = {k: current[k] for k in (21, 24, 27)}
    for mode, expected, status in [
        ('nested', 'Main and worker: independent 161-entry pools, each drained 3,4,2,1; heap reclaimed', 0),
        ('capacity', '1024 deferred returns drained exactly once', 0),
        ('overflow', 'Graphical: deferring item 1025', 127),
    ]:
        await run(kernel, out, f'pools-{mode}', pool_libs, pools, f'darwinrun pools {mode}', expected, status=status)
    await run(kernel, out, 'pools-legacy', {**pool_libs, 21: out / 'libsystem-without-graphical-malloc.bin'},
              pools, 'darwinrun pools legacy', 'Legacy: deferring item 129', status=127)


if __name__ == '__main__':
    asyncio.run(main(*map(Path, sys.argv[1:])))
