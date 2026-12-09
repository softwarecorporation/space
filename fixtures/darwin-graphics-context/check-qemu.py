"""Check selection, refusal, clipping and saved colors on a real modal loan."""
import asyncio
import json
import sys
from pathlib import Path


async def check(image, out):
    out.mkdir(parents=True, exist_ok=True)
    sock = out/'qmp.sock'
    sock.unlink(missing_ok=True)
    vm = await asyncio.create_subprocess_exec('qemu-system-x86_64', '-kernel', image,
        '-cpu', 'Nehalem,+rdrand', '-m', '512M', '-display', 'none', '-vga', 'std',
        '-no-reboot', '-serial', 'stdio', '-qmp', f'unix:{sock},server=on,wait=off',
        stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE)
    with (out/'serial.log').open('wb') as log:
        async def expect(marker):
            data = await asyncio.wait_for(vm.stdout.readuntil(marker), 15)
            log.write(data); log.flush()
            return data

        def launch(args):
            vm.stdin.write(('darwinrun '+args+'\n').encode())

        async def status(n, marker=None):
            data = await expect(b'space> ')
            assert f'darwin: process exit {n}\n'.encode() in data, data
            assert marker is None or marker in data, data

        try:
            await expect(b'space> ')
            reader, writer = await asyncio.open_unix_connection(sock)
            await reader.readline()

            async def qmp(op, **args):
                writer.write(json.dumps({'execute':op, 'arguments':args}).encode()+b'\n')
                while True:
                    reply=json.loads(await asyncio.wait_for(reader.readline(), 10))
                    if 'return' in reply: return
                    assert 'event' in reply, reply

            await qmp('qmp_capabilities')
            async def capture(name):
                p=out/(name+'.ppm')
                await qmp('screendump',filename=str(p))
                hdr,size,depth,pixels=p.read_bytes().split(b'\n',3)
                assert (hdr,size,depth)==(b'P6',b'1920 1080',b'255')
                return pixels

            def pixel(image,x,y):
                i=(1920*(128+y)+101+x)*3
                return image[i:i+3]

            for grant in ('','--surface ','--modal '):
                launch(grant+'context'); await status(0,b'NSGraphicsContext nil: PASS')
                launch(grant+'context detached'); await status(127,b'detached factory')
            for mode,marker in [('unbacked',b'unbacked selection'),('overflow',b'class stack limit'),
                                ('underflow',b'empty class stack')]:
                launch('context '+mode); await status(127,marker)
            for grant in ('','--surface '):
                launch(grant+'context window'); await status(127,b'Context window ready')

            for mode in ('pixels','stale'):
                launch('--modal context '+mode); await expect(b'Context window ready\n')
                for _ in range(100):
                    if pixel(await capture('window'),0,0)==bytes.fromhex('f4f1eb'): break
                    await asyncio.sleep(.05)
                else: raise AssertionError('modal did not present')
                for key in ('tab','spc'):
                    await qmp('human-monitor-command',**{'command-line':'sendkey '+key})
                    await asyncio.sleep(.15)
                if mode=='pixels':
                    await expect(b'Committed blue and restored red\n')
                    img=await capture('paint')
                    for y in range(331,353):
                        for x in range(66):
                            rgb='f4f1eb'
                            if 332<=y<352 and x<64: rgb='0000ff' if x<40 else 'ff0000'
                            assert pixel(img,x,y)==bytes.fromhex(rgb),(x,y,pixel(img,x,y),rgb)
                    vm.stdin.write(b'x'); await status(0,b'NSGraphicsContext window: PASS')
                else: await status(127,b'closed context')
                assert pixel(await capture('closed'),0,350)==bytes.fromhex('0b0909')
            launch('context'); await status(0,b'NSGraphicsContext nil: PASS')
            vm.stdin.write(b'halt\n'); await expect(b'halting on request')
        finally:
            vm.kill(); await vm.wait(); sock.unlink(missing_ok=True)


if __name__=='__main__':
    asyncio.run(check(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve()))
