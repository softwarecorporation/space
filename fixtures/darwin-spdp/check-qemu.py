"""Drive the real Mach-O client and compare every guest pixel in QEMU scanout."""
import asyncio
import json
from pathlib import Path
import sys


async def check(image, out):
    out.mkdir(parents=True, exist_ok=True)
    sock = out / 'qmp.sock'
    sock.unlink(missing_ok=True)
    vm = await asyncio.create_subprocess_exec(
        'qemu-system-x86_64', '-kernel', image, '-cpu', 'Nehalem', '-m', '512M',
        '-display', 'none', '-vga', 'std', '-no-reboot', '-serial', 'stdio',
        '-qmp', f'unix:{sock},server=on,wait=off', stdin=asyncio.subprocess.PIPE,
        stdout=asyncio.subprocess.PIPE)
    log = (out / 'serial.log').open('wb')
    async def expect(want):
        data = await asyncio.wait_for(vm.stdout.readuntil(want), 45)
        log.write(data); log.flush()
        return data

    try:
        await expect(b'space> ')
        reader, writer = await asyncio.open_unix_connection(sock)
        await reader.readline()

        async def qmp(command, **args):
            writer.write(json.dumps({'execute': command, 'arguments': args}).encode() + b'\n')
            while True:
                reply = json.loads(await asyncio.wait_for(reader.readline(), 10))
                if 'return' in reply: return
                assert 'event' in reply, reply

        await qmp('qmp_capabilities')
        async def shot(name):
            path = out / (name + '.ppm')
            await qmp('screendump', filename=str(path))
            hdr, size, vmax, pixels = path.read_bytes().split(b'\n', 3)
            assert (hdr, size, vmax) == (b'P6', b'1920 1080', b'255')
            return pixels

        async def exit_status(status):
            data = await expect(b'space> ')
            assert f'darwin: process exit {status}\nspace> '.encode() in data, data

        for mode, expected_exit in (('close', 42), ('fault', -1), ('return', 43)):
            vm.stdin.write(f'darwinrun --surface client {mode}\n'.encode())
            for phase in (0, 1):
                await expect((b'frame A\n', b'frame B\n')[phase])
                pixels = await shot(f'{mode}-{phase}')
                for y in range(16):
                    for x in range(64):
                        i = ((128+y)*1920+101+x)*3
                        expected = bytes((3*x+phase*44, 11*y+phase*53, (x^y)+phase*61))
                        assert pixels[i:i+3] == expected, (mode, phase, x, y, pixels[i:i+3], expected)
                if phase:
                    for y in range(127,145):
                        for x in range(100,166):
                            if 128<=y<144 and 101<=x<165: continue
                            i=(y*1920+x)*3
                            assert pixels[i:i+3] == first[i:i+3], (x,y,'border')
                else:
                    first = pixels
                vm.stdin.write(b'x')
            await exit_status(expected_exit)
            cleared = await shot(mode+'-exit')
            for y in range(128,144):
                start = (y*1920+101)*3
                assert cleared[start:start+192] == bytes((11,9,9))*64
            vm.stdin.write(b'darwinrun client denied\n')
            await exit_status(13)
            assert await shot(mode+'-denied') == cleared
            vm.stdin.write(b'darwinrun client unmapped\n')
            await exit_status(-1)
            print(f'{mode}: two 1024-pixel commits, intact borders, cleared on return; ungranted launch denied with unchanged scanout and no mapped pixel page')
        vm.stdin.write(b'comp\n')
        assert b'comp: rendered OK' in await expect(b'space> ')
        occupied = await shot('occupied')
        vm.stdin.write(b'darwinrun --surface client denied\n')
        await exit_status(13)
        assert await shot('occupied-denied') == occupied
        print('occupied desktop: requested display loan refused; native windows and focus chrome unchanged')
        writer.close()
        await writer.wait_closed()
    finally:
        log.close()
        if vm.returncode is None: vm.kill()
        await vm.wait()
        sock.unlink(missing_ok=True)


if len(sys.argv) != 3: sys.exit('usage: python3 check-qemu.py packed-kernel output-directory')
asyncio.run(check(sys.argv[1], Path(sys.argv[2]).resolve()))
