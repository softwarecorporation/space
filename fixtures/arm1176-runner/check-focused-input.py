"""Exercise the focused seat with real QEMU PS/2 input, not a serial event stub."""
import asyncio
import json
import sys
from pathlib import Path


async def check(image, out):
    sock=out/'seat.sock'
    vm=await asyncio.create_subprocess_exec('qemu-system-x86_64','-kernel',str(image),'-cpu','Nehalem',
        '-m','512M','-display','none','-vga','std','-serial','stdio','-no-reboot',
        '-qmp','unix:seat.sock,server=on,wait=off',cwd=out,
        stdin=asyncio.subprocess.PIPE,stdout=asyncio.subprocess.PIPE)
    with (out/'seat.log').open('wb') as log:
        async def read(end):
            data=await asyncio.wait_for(vm.stdout.readuntil(end),30)
            log.write(data); log.flush(); return data
        try:
            await read(b'space> ')
            reader,writer=await asyncio.open_unix_connection(sock)
            await reader.readline()
            async def qmp(cmd,**args):
                writer.write(json.dumps(dict(execute=cmd,arguments=args)).encode()+b'\n')
                while True:
                    reply=json.loads(await asyncio.wait_for(reader.readline(),10))
                    if 'return' in reply: return
                    assert 'event' in reply,reply
            await qmp('qmp_capabilities')
            for mode,action,status in [('N',None,113),('H',None,114),('B',None,1),('K','sendkey k',107),
                        ('K','sendkey z',122),('M','mouse_move 5 -7',116),('N',None,113),('F','sendkey tab',115)]:
                loan='--work-surface' if mode=='N' else '--focused-work-surface'
                vm.stdin.write(f'darwinrun --display-info {loan} seat {mode}\n'.encode())
                # Read one line at a time so premature guest exit is diagnosed.
                if action:
                    while True:
                        line=await read(b'\n')
                        if line==b'!\n': break
                        assert b'process exit' not in line,line
                    await qmp('human-monitor-command',**{'command-line':action})
                end=await read(b'space> ')
                assert f'darwin: process exit {status}\n'.encode() in end,end
                if mode=='F': assert b'launcher opened' in end,end
                if mode=='B': assert b'ARM memory denied' in end,end
                print(f'PASS {loan} {mode} {action or "control"}: {status}')
            writer.close(); await writer.wait_closed()
        finally:
            if vm.returncode is None: vm.kill()
            await vm.wait(); sock.unlink(missing_ok=True)


if __name__=='__main__':
    asyncio.run(check(*map(lambda p:Path(p).resolve(),sys.argv[1:])))
