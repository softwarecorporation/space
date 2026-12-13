"""Exercise the focused seat with real QEMU PS/2 input, not a serial event stub."""
import asyncio
import hashlib
import json
import runpy
import struct
import sys
from pathlib import Path


def check_focus_loss(end):
    assert 0 <= end.find(b'launcher opened') < end.find(b'launcher dismissed'),end
    assert 0 <= end.find(b'ARM focused application event source unavailable') < end.find(b'darwin: process exit 1\n'),end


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
    elif mode=='T':
        check_focus_loss(await read(b'space> '))
        return
    else:
        why='memory denied' if mode=='B' else 'pointer event denied'
        expected=f'ARM {why}\ndarwin: process exit 1'.encode()
    end=await read(b'space> '); assert expected in end,end


async def check_terminal(vm,read,qmp,out,version):
    shell_view=version in (53,54)
    size={19:b'0 0',53:b'19 50',54:b'19 50',69:b'19 50',73:b'15 41',85:b'15 41'}[version]
    project=runpy.run_path(str(Path(__file__).with_name('check-work-scanout.py')))['text_run']
    vm.stdin.write(b'fb mode 640 480\n')
    assert b'640x480' in await read(b'space> ')
    async def keys(word):
        for c in word:
            key={' ':'spc','\n':'ret','\b':'backspace'}.get(c,c)
            assert not await qmp('human-monitor-command',**{'command-line':'sendkey '+key+' 30'})
            await asyncio.sleep(.075)
    async def screen(name,lines):
        path=out/(name+'.ppm')
        color=(255,255,255) if shell_view else (0,0,0) if version==19 else (26,230,26)
        expected=bytearray(640*18*len(lines)*3)
        for channel,ink in enumerate(color):
            plane=bytearray(len(expected))
            if version==19:
                plane=bytearray(b'\xff'*960+b'\0'*960)*(18*len(lines))
            for i,line in enumerate(lines):
                project(plane,640,0,1,(640,18*len(lines)),'sans',line,(5,13+i*18),13/8,1,ink,1)
            expected[channel::3]=plane[channel::3]
        for _ in range(60):
            await qmp('screendump',filename=str(path))
            pixels=path.read_bytes().split(b'\n',3)[3]
            if pixels[28*640*3:28*640*3+len(expected)]==expected: return
            await asyncio.sleep(.08)
        raise AssertionError(f'Missing terminal output {lines!r} in {path}')
    first=b'$ ls: not found' if version==19 else b'Welcome!' if shell_view else None
    for attempt in range(3 if version!=19 else 2):
        vm.stdin.write(b'darwinrun --display-info --focused-work-surface Terminal\n')
        await read(b'Child process: 2\nmaster fd: 7\n')
        await screen(f'prompt-{attempt}',[first,b'$ '] if first else [b'$ ',b''])
        if version==19:
            # The pointer stays over the lower editor across launches, focus does not.
            await keys('x')
            if not attempt: await qmp('human-monitor-command',**{'command-line':'mouse_move -430 -230'})
            for cmd in ('mouse_button 1','mouse_button 0'):
                await qmp('human-monitor-command',**{'command-line':cmd})
                await asyncio.sleep(.12)
        if not attempt:
            await keys('echo fresh\n')
            await screen('before-quit',([first] if first else [])+[b'$ fresh',b'$ '])
            await keys('echo pending')
            await qmp('human-monitor-command',**{'command-line':'sendkey ctrl-q'})
            reply=await read(b'space> ')
            assert reply.endswith(b'ARM interpreted _exit\ndarwin: process exit 0\nspace> '),reply[-200:]
            continue
        if first:
            await keys('echo hello\n' if version==19 else 'echo hellox\b\n')
            await screen('output',[first,b'$ hello',b'$ '])
            await keys('stty size\n')
            await screen('size',[first,b'$ hello',b'$ '+size,b'$ '])
            if shell_view:
                await keys('test\n')
                await screen('unknown',[first,b'$ hello',b'$ '+size,b'$ test: not found',b'$ '])
            await qmp('human-monitor-command',**{'command-line':'sendkey tab'})
            check_focus_loss(await read(b'space> '))
        elif attempt==2:
            await keys('stty size\n')
            # Each release supplies its own forkpty size, independent of scanout.
            await screen('size',[b'$ '+size,b'$ '])
            await keys('test\n')
            await screen('unknown',[b'$ '+size,b'$ test: not found',b'$ '])
            await qmp('human-monitor-command',**{'command-line':'sendkey tab'})
            assert b'event source unavailable' in await read(b'space> ')
        else:
            await keys('echo fish\n')
            await screen('output',[b'$ fish',b'$ '])
            await keys('echo sky\n')
            await screen('second',[b'$ fish',b'$ sky',b'$ '])
            await keys('\becho redx\b\n')
            await screen('corrected',[b'$ fish',b'$ sky',b'$ red',b'$ '])
            await keys('exit 256\n')
            await screen('invalid-status',[b'$ fish',b'$ sky',b'$ red',b'$ invalid status',b'$ '])
            await keys('echo still here\n')
            await screen('recovered',[b'$ fish',b'$ sky',b'$ red',b'$ invalid status',b'$ still here',b'$ '])
            await keys('exit 43\n')
            # These releases reap the child but their SIGCHLD handlers exit 1.
            assert await read(b'space> ')==b'ARM interpreted _exit\ndarwin: process exit 1\nspace> '
    print(f'PASS MobileTerminal {version}: guest PTY output, clean Ctrl-Q, fresh input on relaunch and focus revocation')


async def check_textedit(vm,read,qmp,out,version):
    project=runpy.run_path(str(Path(__file__).with_name('check-work-scanout.py')))['text_run']
    split_bars=version.startswith('0.3.')
    top=72 if split_bars else 68
    vm.stdin.write(b'fb mode 640 480\n')
    assert b'640x480' in await read(b'space> ')
    async def input_event(command):
        assert not await qmp('human-monitor-command',**{'command-line':command})
        await asyncio.sleep(.12)
    async def screen(name,text,pressed=False,saved=False):
        path=out/('editor-'+name+'.ppm')
        lines=text.split(b'\n')
        height=18*len(lines)
        row=bytearray(b'\xff'*(320*height*3))
        for i,line in enumerate(lines):
            project(row,320,0,1,(320,height),'sans',line,(5,13+18*i),13/8,1,0,1)
        for _ in range(60):
            await qmp('screendump',filename=str(path))
            pixels=path.read_bytes().split(b'\n',3)[3]
            def rgb(x,y):
                pos=3*(640*y+x)
                return pixels[pos:pos+3].hex()
            if saved:
                # Inspected 1x sheet: Saved / File Saved / Close, pointer over Save.
                sheet=b''.join(pixels[1920*y+624:1920*y+1296] for y in range(192,288))
                if hashlib.sha256(sheet).hexdigest()!='9632a9913d8a197a99e9ef4fb58ab948d74adc868ec2b423ec9ab188c94da2fc':
                    await asyncio.sleep(.08)
                    continue
            new=rgb(596,420) if split_bars else rgb(130,36)
            if (new==('236878' if pressed else '415869') and
                all(pixels[1920*(top+i):1920*(top+i)+960]==row[960*i:960*(i+1)] for i in range(height))): return
            await asyncio.sleep(.08)
        raise AssertionError(path)
    if split_bars:
        # The app embeds an editing view four points inside its bordered field.
        async def picker(name,filename=None):
            if filename:
                field=bytearray(b'\xff'*(594*18*3))
                field[:594*3]=bytes.fromhex('415869')*594
                project(field,594,0,1,(594,18),'sans',filename,(1,13),13/8,1,0,1)
            path=out/('editor-'+name+'.ppm')
            for _ in range(60):
                await qmp('screendump',filename=str(path))
                pixels=path.read_bytes().split(b'\n',3)[3]
                if filename:
                    if b''.join(pixels[y*1920+69:y*1920+1851] for y in range(82,100))==field: return
                else:
                    # RGB crop (70,5,200,35) from each original 300x46 PNG, away from the pointer.
                    digest='325e48ae96ca9b352d93aaf23350ffd42acff0baddcbf3204ea733ad3e358198' if name=='finder-down' else '658f77a1674cb18da12d68fc41db07587898705d15f8748d9c80c8e3f04a5b8a'
                    crop=b''.join(pixels[y*1920+240:y*1920+840] for y in range(82,117))
                    if hashlib.sha256(crop).hexdigest()==digest: return
                await asyncio.sleep(.08)
            raise AssertionError(path)
        async def click(dx,dy):
            await input_event(f'mouse_move {dx} {dy}')
            await input_event('mouse_button 1'); await input_event('mouse_button 0')
        for attempt,word in enumerate(('space','again')):
            vm.stdin.write(b'darwinrun --display-info --focused-work-surface TextEdit\n')
            await read(b'relocations 59\n')
            await screen(f'launch-{attempt}',b'')
            await input_event('sendkey x')
            await screen('unfocused',b'')
            if attempt: await click(135,90)
            else: await click(-480,-340)
            for key in word: await input_event('sendkey '+key)
            await screen(word,word.encode())
            if not attempt:
                await input_event('mouse_move 450 290'); await input_event('mouse_button 1')
                await screen('pressed',b'space',True)
                await input_event('mouse_button 0'); await screen('new',b'')
                for key in ('d','r','a','x','backspace','f','t'): await input_event('sendkey '+key)
                await screen('draft',b'draft')
                await click(-585,0); await picker('open')
                await input_event('sendkey x')  # Detached editor must not take input.
                await input_event('mouse_move 20 -335'); await input_event('mouse_button 1')
                await picker('finder-down')
                await input_event('mouse_move -20 -45'); await input_event('mouse_button 0')
                await picker('finder-cancelled')
                await click(0,0); await screen('open-cancelled',b'draft')
                await click(580,0); await picker('save-as',b'/var/root/Untitled.txt')
                await click(-580,0); await screen('save-cancelled',b'draft')
                await input_event('sendkey s'); await screen('resumed',b'drafts')
            else:
                async def save_as(leaf,text):
                    await click(450,-90); await picker('save-as-'+leaf,b'/var/root/Untitled.txt')
                    await click(-420,40)
                    for _ in 'var/root/Untitled.txt': await input_event('sendkey backspace')
                    for key in ('t','m','p','slash',leaf): await input_event('sendkey '+key)
                    await input_event('mouse_move 420 -40'); await picker('destination-'+leaf,b'/tmp/'+leaf.encode())
                    await click(0,0); await screen('saved-'+leaf,text)
                    await click(0,380); await screen('cleared-'+leaf,b'')
                async def reopen(suffix,expected,row=0):
                    await click(-450,-290)
                    await input_event('mouse_move 450 290')
                    await click(-580,0); await picker('recents'+suffix)
                    await click(120,-280+36*row)
                    await click(460,-100-36*row); await screen('reopened'+suffix,expected)
                await save_as('a',b'again')
                await reopen('',b'again')
                await click(-450,90)
                for key in ('backspace','backspace','backspace','o'): await input_event('sendkey '+key)
                await screen('shorter',b'ago')
                # Place the insertion point after the first glyph, then move
                # the pointer clear of the scanout crop before comparing it.
                await click(-147,-50)
                await input_event('mouse_move 147 50')
                await input_event('sendkey l'); await screen('inserted',b'algo')
                await input_event('sendkey backspace'); await screen('removed',b'ago')
                await click(0,0)
                await click(450,-90); await screen('overwritten',b'ago')
                await input_event('sendkey x'); await screen('unsaved',b'agox')
                await click(0,380); await screen('cleared-overwrite',b'')
                await click(-450,-290)
                for key in 'blue': await input_event('sendkey '+key)
                await screen('blue',b'blue')
                await save_as('b',b'blue')
                await reopen('-two',b'blue',1)
                await click(0,380); await screen('cleared-two',b'')
                await reopen('-overwrite',b'ago')
            await input_event('sendkey ctrl-q')
            assert await read(b'space> ')==b'ARM interpreted _exit\ndarwin: process exit 0\nspace> '
        print(f'PASS MobileTextEdit {version}: focused edits, Finder drag cancellation, Save As cancellation, relaunch, truncate /tmp/a, discard unsaved edit, reopen /tmp/b then /tmp/a and clean exits')
        return
    # At 13 points, 29 w's fit the 310-point line but the next x does not.
    wide=b'w'*29
    named=b'--keep-tmp /tmp/ideas TextEdit /tmp/ideas'
    launches=(
        (b'--keep-tmp /tmp/mynewfile.txt TextEdit',b''),
        (b'--keep-tmp /tmp/note --scratch-copy TextEdit note',b'read me'),
        (b'TextEdit /Applications/TextEdit.app/note',b'read me'),
        # Save precedes the period. Reopen only the committed text.
        (b'--keep-tmp /tmp/note TextEdit /tmp/note',b'read me again'),
        (b'TextEdit /tmp/note',b''),
        (b'--keep-tmp /tmp/mynewfile.txt TextEdit /tmp/mynewfile.txt',b'draft'),
        (named,b''),
        (named,b'ideas\n'+wide+b'\nx'),
    )
    # 0.2.0 reads MobileStudio launch information instead of process arguments.
    if version=='0.2.0': launches=((b'TextEdit',b''),)*2
    relocations=b'relocations 33\n' if version=='0.2.0' else b'relocations 22\n'
    for attempt,(command,initial) in enumerate(launches):
        if attempt==3:
            # The translator overwrites the private copy before UIKit refuses
            # the unfocused loan. A failed launch must not replace the save.
            vm.stdin.write(b'darwinrun --display-info --work-surface --keep-tmp /tmp/note --scratch-copy TextEdit note\n')
            await read(relocations)
            assert await read(b'space> ')==b'ARM focused application event source unavailable\ndarwin: process exit 1\nspace> '
        vm.stdin.write(b'darwinrun --display-info --focused-work-surface '+command+b'\n')
        await read(relocations)
        await screen(f'launch-{attempt}',initial)
        await input_event('sendkey x')
        await screen('unfocused',initial)
        if attempt and version=='0.2.0':
            await input_event('mouse_move 0 91')
            await input_event('mouse_button 1'); await input_event('mouse_button 0')
            for c in 'again': await input_event('sendkey '+c)
            await screen('relaunch',b'again')
        elif command==named:
            await input_event('mouse_button 1'); await input_event('mouse_button 0')
            if not initial:
                for key in (*'ideas','ret',*wide.decode(),'x'):
                    await input_event('sendkey '+key)
                await screen('wrapped',b'ideas\n'+wide+b'\nx')
                await input_event('mouse_move 130 -91')
                await input_event('mouse_button 1'); await input_event('mouse_button 0')
                await screen('named-save',b'ideas\n'+wide+b'\nx',saved=True)
                await input_event('mouse_move 30 219')
                await input_event('mouse_button 1'); await input_event('mouse_button 0')
                await input_event('mouse_move -160 -128')
            else:
                # The first column of the wrapped row is immediately before x.
                await input_event('mouse_move -155 -20')
                await input_event('mouse_button 1'); await input_event('mouse_button 0')
                await input_event('mouse_move 155 20')
                await input_event('sendkey y'); await screen('wrap-insert',b'ideas\n'+wide+b'\nyx')
                await input_event('sendkey backspace')
                await input_event('mouse_button 1'); await input_event('mouse_button 0')
                # A visual wrap must not add a newline to the saved text.
                for _ in range(2): await input_event('sendkey backspace')
                await screen('reflow',b'ideas\n'+wide[:-1]+b'\n')
        elif attempt==4:
            # The missing-file error must leave a usable editor, not just a blank frame.
            await input_event('mouse_button 1'); await input_event('mouse_button 0')
            await input_event('sendkey a'); await screen('missing',b'a')
        elif attempt<3:
            # The pointer starts at the lower right and returns to New after each Save.
            await input_event('mouse_move 0 91' if attempt else 'mouse_move -480 -340')
            await input_event('mouse_button 1'); await input_event('mouse_button 0')
            word='space' if not attempt else 'again'
            if attempt: await input_event('sendkey spc')
            for c in word: await input_event('sendkey '+c)
            await screen(word,b'read me again' if attempt else b'space')
        if not attempt:
            await input_event('mouse_move 0 -91'); await input_event('mouse_button 1')
            await screen('pressed',word.encode(),True)
            await input_event('mouse_button 0'); await screen('new',b'')
            # New gives the document a scratch destination. The guest has
            # no confirmation sheet for this branch, so edit again after Save.
            for c in ('backspace','d','r','a','x','backspace','f','t'):
                await input_event('sendkey '+c)
            await screen('draft',b'draft')
            await input_event('mouse_move 130 0')
            await input_event('mouse_button 1'); await input_event('mouse_button 0')
            await input_event('sendkey s'); await screen('continued',b'drafts')
            await input_event('mouse_move -130 0')
        elif attempt==1 and version=='0.1':
            await input_event('mouse_move 130 -91')
            await input_event('mouse_button 1'); await input_event('mouse_button 0')
            await screen('saved',b'read me again',saved=True)
            await input_event('sendkey x')
            await input_event('mouse_move 30 219')
            await input_event('mouse_button 1'); await input_event('mouse_button 0')
            await input_event('sendkey dot'); await screen('dismissed',b'read me again.')
            await input_event('mouse_move -160 -219')
        await input_event('sendkey ctrl-q')
        assert await read(b'space> ')==b'ARM interpreted _exit\ndarwin: process exit 0\nspace> '
    if version=='0.2.0':
        print('PASS MobileTextEdit 0.2.0: focus, New, correction, continued editing after Save, clean exits and fresh relaunch')
    else:
        print('PASS MobileTextEdit: focus, New, Save sheet, dismissal, clean exits, unchanged original and opt-in saved document relaunch')


async def check(image, out, launch=False, pointer=None, terminal=False, textedit=False):
    sock=out/'seat.sock'
    vm=await asyncio.create_subprocess_exec('qemu-system-x86_64','-kernel',str(image),'-cpu','Nehalem',
        '-m','512M','-display','none','-vga','std','-serial','stdio','-no-reboot',
        '-qmp','unix:seat.sock,server=on,wait=off',cwd=out,
        stdin=asyncio.subprocess.PIPE,stdout=asyncio.subprocess.PIPE)
    name='terminal.log' if terminal else f'pointer-{pointer[0]}-{pointer[1]}.log' if pointer else 'launch.log' if launch else 'seat.log'
    with (out/('editor.log' if textedit else name)).open('wb') as log:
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
            if textedit:
                await check_textedit(vm,read,qmp,out,textedit)
                writer.close(); await writer.wait_closed(); return
            if terminal:
                await check_terminal(vm,read,qmp,out,terminal)
                writer.close(); await writer.wait_closed(); return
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
                    if keys: assert await read(b'\n')==b'D\n'
                    for key in ([keys] if keys=='tab' else keys):
                        await halted()
                        await qmp('human-monitor-command',**{'command-line':'sendkey '+key})
                        if key!='tab': assert await read(b'\n')==key.upper().encode()+b'\n'
                    end=await read(b'space> ')
                    if keys in ('krsz','kx'):
                        child='E' if keys=='krsz' else 'H'
                        assert end==f'{child}\nT\nA\nARM interpreted _exit\ndarwin: process exit {int(keys=="kx")}\nspace> '.encode(),end
                    else:
                        assert b'T\n' not in end and b'A\n' not in end,end
                        if keys=='tab': check_focus_loss(end)
                        else:
                            assert b'ARM focused application event source unavailable\ndarwin: process exit 1' in end,end
                            assert b'launcher opened' not in end,end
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
    elif sys.argv[3:]==['--textedit']: asyncio.run(check(image,out,textedit='0.1'))
    elif sys.argv[3:]==['--textedit-020']: asyncio.run(check(image,out,textedit='0.2.0'))
    elif sys.argv[3:] in (['--textedit-030'],['--textedit-031']): asyncio.run(check(image,out,textedit='0.3.'+sys.argv[3][-1]))
    elif sys.argv[3:]==['--terminal']: asyncio.run(check(image,out,terminal=85))
    elif sys.argv[3:]==['--terminal-r73']: asyncio.run(check(image,out,terminal=73))
    elif sys.argv[3:]==['--terminal-v69']: asyncio.run(check(image,out,terminal=69))
    elif sys.argv[3:]==['--terminal-r53']: asyncio.run(check(image,out,terminal=53))
    elif sys.argv[3:]==['--terminal-r54']: asyncio.run(check(image,out,terminal=54))
    elif sys.argv[3:]==['--terminal-v19']: asyncio.run(check(image,out,terminal=19))
    else: asyncio.run(check(image,out,sys.argv[3:]==['--launch']))
