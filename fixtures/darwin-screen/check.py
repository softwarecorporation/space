"""Run against an already packed screen fixture; never rebuild the kernel."""
import asyncio
from pathlib import Path
import sys


async def run(image, log):
    vm = await asyncio.create_subprocess_exec(
        'qemu-system-x86_64', '-cpu', 'Nehalem', '-m', '512M', '-kernel', image,
        '-vga', 'std', '-no-reboot', '-display', 'none', '-monitor', 'none', '-serial', 'stdio',
        stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE)
    transcript = bytearray()
    denied = 'NSScreen: nil main, empty NSArray; no surface or seat'
    unit = 'NSScreen: frame 0,0,1920,1080; visible 0,28,1920,1024; scale 1; no surface or seat'
    scaled = 'NSScreen: frame 0,0,1280,720; visible 0,28,1280,664; scale 1.5; no surface or seat'
    try:
        transcript.extend(await asyncio.wait_for(vm.stdout.readuntil(b'space> '), 45))
        for command, expected in [
            ('darwinrun screen denied', denied), ('darwinrun --display-info screen unit', unit),
            ('fb scale 3', 'space: text scale 3'), ('darwinrun --display-info screen scaled', scaled),
            ('darwinrun --display-info screen native', 'NSScreen: primary origin, visible bounds, scale and enumeration agree'),
            ('darwinrun screen denied', denied),
        ]:
            vm.stdin.write((command + '\n').encode())
            reply = (await asyncio.wait_for(vm.stdout.readuntil(b'space> '), 45)).replace(b'\r', b'')
            transcript.extend(reply)
            status = 'darwin: process exit 0\n' if command.startswith('darwinrun') else ''
            assert reply.decode() == f'{command}\n{expected}\n{status}space> ', reply
            print(reply.decode().removesuffix('space> '), end='')
    finally:
        Path(log).write_bytes(transcript)
        if vm.returncode is None: vm.kill()
        await vm.wait()


if __name__ == '__main__':
    asyncio.run(run(*sys.argv[1:]))
