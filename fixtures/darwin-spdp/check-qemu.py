"""Drive the real Mach-O client and compare every guest pixel in QEMU scanout."""
import asyncio
import json
from pathlib import Path
import re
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
        def check_modal(frame, last=None, cleared=False):
            for y in range(360):
                start = ((128+y)*1920+101)*3
                expected = (bytes((11,9,9))*780 if cleared else
                            b''.join(bytes((x & 255, y & 255, (x^y) & 255)) for x in range(780)))
                if last and y == 359: expected = expected[:-3] + last
                assert frame[start:start+780*3] == expected, ('modal scanout', y)

        vm.stdin.write(b'darwinrun --modal client Worker\n')
        await exit_status(0)
        vm.stdin.write(b'darwinrun --modal client modal\n')
        await expect(b'modal ready\n')
        first = await shot('modal-committed')
        check_modal(first)
        async def input_command(command, marker=None):
            await qmp('human-monitor-command', **{'command-line':command})
            if marker:
                line = await expect(b'\n')
                assert line == marker+b'\n', (command, line)
        # A press outside content does not become a client release if dragged in.
        await input_command('mouse_button 1')
        await asyncio.sleep(.1)
        await input_command('mouse_move -100 -90', b'enter')
        await input_command('mouse_button 0')
        await asyncio.sleep(.1)
        await input_command('mouse_move -10 -10', b'motion')
        await input_command('mouse_button 1', b'down')
        await input_command('mouse_button 0', b'up')
        await input_command('mouse_move 110 100', b'leave')
        await input_command('sendkey k', b'modal changed')
        changed = await shot('modal-input')
        check_modal(changed, bytes.fromhex('836ad4'))
        i = (487*1920+880)*3
        assert first[:i] == changed[:i] and first[i+3:] == changed[i+3:]
        await input_command('sendkey esc')
        await exit_status(44)
        check_modal(await shot('modal-dismissed'), cleared=True)
        async def unallocated():
            vm.stdin.write(b'mem\n')
            return int(re.search(rb'kernel heap unallocated: (\d+)', await expect(b'space> '))[1])
        after_first = await unallocated()
        for mode, status in [('Fault', -1), ('Return', 45), ('Xdestroy', -1)]:
            vm.stdin.write(f'darwinrun --modal client {mode}\n'.encode())
            await exit_status(status)
            check_modal(await shot('modal-'+mode+'-exit'), cleared=True)
            for probe in ('Unmapped-last', 'B-ring'):
                vm.stdin.write(f'darwinrun client {probe}\n'.encode())
                await exit_status(-1)
            assert await unallocated() == after_first, 'modal relaunch allocated new frames rather than reusing them'
        print('modal: all 280800 pixels, real PS/2 enter/motion/down/up/leave/key, outside click ignored; Escape dismissed, fault/exit/destroy unmapped and cleared')

        vm.stdin.write(b'darwinrun --modal client Lose-focus\n')
        await expect(b'await minimize\n')
        for dx, dy in [(0,-100)]*4 + [(0,-26),(-120,0)]:
            await input_command(f'mouse_move {dx} {dy}')
            await asyncio.sleep(.1)
        await input_command('mouse_button 1', b'focus lost')
        await input_command('mouse_button 0')
        await input_command('sendkey k')
        vm.stdin.write(b'x')  # release the test barrier, not a seat event
        await exit_status(46)
        print('native minimize: live guest denied query, poll and submit; no key frame published after focus loss')

        work_heap=None
        for mode, expected_exit in [('attach',58),('aX',-1),('attach',58)]:
            vm.stdin.write(f'darwinrun --work-surface client {mode}\n'.encode())
            await exit_status(expected_exit)
            vm.stdin.write(b'darwinrun client q\n'); await exit_status(-1)
            remaining=await unallocated()
            if work_heap is None: work_heap=remaining
            assert remaining==work_heap, 'work surface frames not reused'
        print('native work-area: exact attachment, full damage, stale generation and seat denied; last page unmapped on destroy and not inherited, steady heap')

        vm.stdin.write(b'comp\n')
        assert b'comp: rendered OK' in await expect(b'space> ')
        occupied = await shot('occupied')
        vm.stdin.write(b'darwinrun --display-info client info\n')
        await exit_status(49)
        assert await shot('metadata-only') == occupied
        vm.stdin.write(b'darwinrun --surface client denied\n')
        await exit_status(13)
        assert await shot('occupied-denied') == occupied
        vm.stdin.write(b'darwinrun --modal client denied\n')
        await exit_status(13)
        assert await shot('occupied-modal-denied') == occupied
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
