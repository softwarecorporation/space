"""Exercise the focused seat with real QEMU PS/2 input, not a serial event stub."""
import asyncio
import json
import sys
from pathlib import Path


async def check(image, out, launch=False):
    sock=out/'seat.sock'
    vm=await asyncio.create_subprocess_exec('qemu-system-x86_64','-kernel',str(image),'-cpu','Nehalem',
        '-m','512M','-display','none','-vga','std','-serial','stdio','-no-reboot',
        '-qmp','unix:seat.sock,server=on,wait=off',cwd=out,
        stdin=asyncio.subprocess.PIPE,stdout=asyncio.subprocess.PIPE)
    with (out/('launch.log' if launch else 'seat.log')).open('wb') as log:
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
                    if 'return' in reply: return reply['return']
                    assert 'event' in reply,reply
            await qmp('qmp_capabilities')
            if launch:
                async def halted():
                    for _ in range(50):
                        regs=await qmp('human-monitor-command',**{'command-line':'info registers'})
                        if 'HLT=1' in regs and 'CPL=0' in regs:
                            log.write(next(l for l in regs.splitlines() if 'HLT=1' in l).encode()+b'\n'); return
                        await asyncio.sleep(.01)
                    raise AssertionError('wait did not halt the virtual CPU')
                for loan,keys in [('work-surface',''),('focused-work-surface','krsz'),('focused-work-surface','kx'),('focused-work-surface','tab')]:
                    vm.stdin.write(f'darwinrun --display-info --{loan} launch A\n'.encode())
                    await read(b'\nL\n')
                    for key in ([keys] if keys=='tab' else keys):
                        await halted()
                        await qmp('human-monitor-command',**{'command-line':'sendkey '+key})
                        if key!='tab': assert await read(b'\n')==key.encode()+b'\n'
                    end=await read(b'space> ')
                    if keys in ('krsz','kx'):
                        assert end==f'T\nA\nARM interpreted _exit\ndarwin: process exit {int(keys=="kx")}\nspace> '.encode(),end
                    else:
                        assert b'ARM focused application event source unavailable\ndarwin: process exit 1' in end and b'T\n' not in end and b'A\n' not in end,end
                        assert (b'launcher opened' in end)==(keys=='tab'),end
                    print(f'PASS ordinary launch {loan}, keys={keys!r}: {end!r}')
                writer.close(); await writer.wait_closed(); return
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
    asyncio.run(check(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve(),sys.argv[3:]==['--launch']))
