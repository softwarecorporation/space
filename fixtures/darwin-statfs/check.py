"""Run the SDK caller with real selected records and both legacy pairings."""
import argparse
import asyncio
from pathlib import Path
import plistlib
import shutil
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
for name in ('kernel', 'libsystem', 'legacy_kernel', 'legacy_libsystem', 'out'):
    parser.add_argument(name, type=Path)
args = parser.parse_args()
here = Path(__file__).resolve().parent
app = args.out / 'Stats.app'
contents = app / 'Contents'
resources = contents / 'Resources'
(contents / 'MacOS').mkdir(parents=True, exist_ok=True)
shutil.copyfile(here / 'statfs.macho', contents / 'MacOS/Stats')
(contents / 'Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable': 'Stats'}))
files = {'nest/One': b'12', 'Volume': b'Space', 'nest/OneMore': b'xyz', 'n/Empty': b''}
for name, data in files.items():
    dest = resources / name
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_bytes(data)


async def check(label, kernel, provider, selection, arg, expected):
    image = args.out / f'{label}.bin'
    cmd = ['python3', here.parents[1] / 'scripts/pack-sci-image.py', kernel, image,
           f'20:{app}', f'21:{provider}']
    for name in selection:
        cmd.extend(('--bundle-resource', name))
    subprocess.run(cmd, check=True)
    vm = await asyncio.create_subprocess_exec(
        'qemu-system-x86_64', '-cpu', 'Nehalem', '-kernel', str(image), '-m', '512M',
        '-display', 'none', '-monitor', 'none', '-serial', 'stdio', '-no-reboot',
        stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE)
    with (args.out / f'{label}.log').open('wb') as log:
        try:
            log.write(await asyncio.wait_for(vm.stdout.readuntil(b'space> '), 40))
            command = f'darwinrun volume {arg}\n'.encode()
            for _ in range(2):
                vm.stdin.write(command)
                got = await asyncio.wait_for(vm.stdout.readuntil(b'space> '), 40)
                log.write(got)
                if got != command + expected.encode() + b'\nspace> ':
                    raise ValueError(f'{label}: {got!r}')
        finally:
            vm.kill()
            await vm.wait()
    print(f'PASS {label}: exact output on launch and relaunch')


async def main():
    path = '/Applications/Stats.app/Contents/Resources/Volume'
    success = 'darwin: process exit 0'
    await check('legacy-provider', args.kernel, args.legacy_libsystem, ['Volume'], path,
                'darwin: unresolved symbol or unsupported fixup')
    await check('legacy-kernel', args.legacy_kernel, args.libsystem, ['Volume'], 'no-service',
                'statfs64: ENOSYS, output untouched\n' + success)
    await check('single', args.kernel, args.libsystem, ['Volume'], path,
                'statfs64: sealed bytes, scratch capacity and pinned rows\n' + success)
    await check('mixed', args.kernel, args.libsystem, files, 'mixed', success)
    await check('empty', args.kernel, args.libsystem, [], 'empty', success)


asyncio.run(main())
