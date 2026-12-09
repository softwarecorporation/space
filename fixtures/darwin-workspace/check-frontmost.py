"""Usage: python3 check-frontmost.py KERNEL PROVIDERS APPKIT OUT"""
import asyncio
from pathlib import Path
import shutil
import subprocess
import sys


async def check(kernel, providers, appkit, out):
    here = Path(__file__).resolve().parent
    root = here.parents[1]
    out.mkdir(parents=True, exist_ok=True)
    client = here / 'frontmost.macho'
    bundle = out / 'Probe.app'
    contents = bundle / 'Contents'
    (contents / 'MacOS').mkdir(parents=True, exist_ok=True)
    (contents / 'Resources').mkdir(exist_ok=True)
    launch = here.parent / 'darwin-application-main'
    shutil.copyfile(launch / 'Info.plist', contents / 'Info.plist')
    shutil.copyfile(client, contents / 'MacOS/LaunchProbe')
    with (contents / 'Resources/Startup.nib').open('wb') as f:
        subprocess.run([sys.executable, launch / 'make-nib.py'], stdout=f, check=True)

    denied = 'NSWorkspace: no observable frontmost application'
    focused = 'NSWorkspace: focused current PID and bundle checked; nil after destroy'
    for name, image, identifier in [('standalone', client, '-'), ('bundled', bundle, 'org.space.LaunchProbe')]:
        packed = out / f'{name}.bin'
        subprocess.run([sys.executable, root / 'scripts/pack-sci-image.py', kernel, packed,
                        f'20:{image}', f'21:{providers}/libsystem.bin', f'23:{providers}/foundation.bin',
                        f'24:{providers}/libobjc.bin', f'27:{appkit}', f'29:{providers}/corefoundation.bin'], check=True)
        vm = await asyncio.create_subprocess_exec('qemu-system-x86_64', '-kernel', packed, '-cpu', 'Nehalem',
                    '-m', '512M', '-display', 'none', '-monitor', 'none', '-serial', 'stdio', '-no-reboot',
                    stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE)
        try:
            with (out / f'{name}.log').open('wb') as log:
                log.write(await asyncio.wait_for(vm.stdout.readuntil(b'space> '), 40))
                for command, expected in [('alias denied', denied), ('--surface alias denied', denied),
                                          (f'--modal alias focused {identifier}', focused), ('alias denied', denied)]:
                    command = f'darwinrun {command}'
                    vm.stdin.write(f'{command}\n'.encode())
                    reply = await asyncio.wait_for(vm.stdout.readuntil(b'space> '), 40)
                    log.write(reply)
                    assert reply.decode().replace('\r', '') == f'{command}\n{expected}\ndarwin: process exit 0\nspace> ', reply
        finally:
            if vm.returncode is None:
                vm.kill()
            await vm.wait()
        print(f'{name}: PASS')


if __name__ == '__main__':
    asyncio.run(check(*map(Path, sys.argv[1:])))
