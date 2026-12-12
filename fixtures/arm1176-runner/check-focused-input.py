"""Exercise the focused seat with real QEMU PS/2 input, not a serial event stub."""
import asyncio
import json
import struct
import sys
from pathlib import Path


async def check_pointer(case,vm,read,qmp):
    mode,scale=case
    if scale==1.5:
        vm.stdin.write(b'fb scale 3\n'); assert b'text scale 3' in await read(b'space> ')
    option={'I':'--display-info --work-surface','D':'--focused-work-surface'}.get(mode,'--display-info --focused-work-surface')
    vm.stdin.write(f'darwinrun {option} pointer {mode}\n'.encode())
    def encode(x,y): return struct.pack('>ff',x,y).hex().encode()+b'\n'
    if mode=='D':
        assert b'ARM display metadata denied\ndarwin: process exit 1' in await read(b'space> '); return
    while (line:=await read(b'\n'))!=b'L'+encode(0,28):
        assert b'process exit' not in line and not line.startswith(b'L'),line
    if mode=='I':
        assert b'ARM focused application event source unavailable\ndarwin: process exit 1' in await read(b'space> '); return
    # PS/2 starts at physical screen (960,540). The work window starts at
    # screen y=28 or 42. Move and click in a single synchronized QMP packet.
    def rel(axis,v): return {'type':'rel','data':{'axis':axis,'value':v}}
    def left(down): return {'type':'btn','data':{'button':'left','down':down}}
    async def inject(*events): await qmp('input-send-event',events=events)
    # Launch prints the window marker before WAIT consumes the initial ENTER.
    for _ in range(100):
        regs=await qmp('human-monitor-command',**{'command-line':'info registers'})
        if 'HLT=1' in regs and 'CPL=0' in regs: break
        await asyncio.sleep(.01)
    else: raise AssertionError('UIKit did not block for PS/2')
    if mode=='K': await qmp('human-monitor-command',**{'command-line':'sendkey k'})
    else: await inject(rel('x',17),rel('y',-31),left(True))
    if mode in 'PST':
        expected=b'1'+encode(977/scale,509/scale-28)
        assert await read(b'\n')==expected,expected
        print(f'{scale:g}x: press screen (977,509) -> window ({977/scale:g},{509/scale-28:g})')
        if mode=='T': await qmp('human-monitor-command',**{'command-line':'sendkey tab'})
        else: await inject(rel('x',-43),rel('y',13))
    if mode=='P':
        p=encode(934/scale,522/scale-28)
        assert await read(b'\n')==b'6'+p
        await inject(left(False)); assert await read(b'\n')==b'2'+p
        print(f'{scale:g}x: drag and release screen (934,522) -> window ({934/scale:g},{522/scale-28:g})')
        expected=b'ARM interpreted _exit\ndarwin: process exit 0'
    else:
        why={'B':'memory denied','T':'focused application event source unavailable'}.get(mode,'pointer event denied')
        expected=f'ARM {why}\ndarwin: process exit 1'.encode()
    end=await read(b'space> '); assert expected in end,end
    if mode=='T': assert b'launcher opened' in end,end


async def check(image, out, launch=False, pointer=None):
    sock=out/'seat.sock'
    vm=await asyncio.create_subprocess_exec('qemu-system-x86_64','-kernel',str(image),'-cpu','Nehalem',
        '-m','512M','-display','none','-vga','std','-serial','stdio','-no-reboot',
        '-qmp','unix:seat.sock,server=on,wait=off',cwd=out,
        stdin=asyncio.subprocess.PIPE,stdout=asyncio.subprocess.PIPE)
    name=f'pointer-{pointer[0]}-{pointer[1]}.log' if pointer else 'launch.log' if launch else 'seat.log'
    with (out/name).open('wb') as log:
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
            if pointer:
                await check_pointer(pointer,vm,read,qmp)
                print(f'PASS focused pointer {pointer}')
                writer.close(); await writer.wait_closed(); return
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
                        if key!='tab': assert await read(b'\n')==key.upper().encode()+b'\n'
                    end=await read(b'space> ')
                    if keys in ('krsz','kx'):
                        child='E' if keys=='krsz' else 'H'
                        assert end==f'{child}\nT\nA\nARM interpreted _exit\ndarwin: process exit {int(keys=="kx")}\nspace> '.encode(),end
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
    image,out=map(lambda s:Path(s).resolve(),sys.argv[1:3])
    if sys.argv[3:]==['--pointer']:
        for case in [('P',1),('P',1.5),*((m,1) for m in 'IDNFSHBKT')]: asyncio.run(check(image,out,pointer=case))
    else: asyncio.run(check(image,out,sys.argv[3:]==['--launch']))
