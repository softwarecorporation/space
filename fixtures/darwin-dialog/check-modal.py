"""Drive guest modal and startup windows with actual QEMU PS/2 input."""
import hashlib
import json
from pathlib import Path
import re
import socket
import struct
import subprocess
import time
import zlib
from text_reference import references


def wait(check, description):
    end = time.monotonic() + 20
    while time.monotonic() < end:
        result = check()
        if result:
            return result
        time.sleep(.06)
    raise AssertionError('Timed out: ' + description)


def composite_catalog(raw,x,y,under):
    if not raw or y<90: return under
    i=((y-90)*780+x)*4; b,g,r,a=raw[i:i+4]
    return bytes(min(255,v+(p*(255-a)+127)//255) for v,p in zip((r,g,b),under))


def run(image, out, mode, car=None, scale=1, picker_visits=8):
    sloth = mode in ('sloth','sloth-main','sloth-picker')
    release = mode == 'release' or sloth
    if release:
        # An SDK probe can produce the same pixels. Pin the executable and
        # nested framework independently before driving the release.
        blob = image.read_bytes()
        table = struct.unpack_from('<Q', blob, 0xf00)[0] - 0x100000
        magic, count = struct.unpack_from('<QQ', blob, table)
        assert magic == 0x5350414345424f4f and len(blob) == table + 16 + count * 32
        expected = {20: (0, '5ba38f59dd1eabb539ec1cfd04be82286382e896eae9f0f43be7ad7861b061a2'),
                    34: (1, 'b84c5f88ee99c78191dc08d3a72e29896f4f60c61cabbab94004c9865dcc6b80')}
        if sloth:
            expected = {20: (0, '20a93850a099f95a76117b79f882a91106a7138e69f90541f633f441b52a515c'),
                        34: (1, '10eb116b6b4fa6086ebf2d082efdc4057d8ff99538793196cdada59ff24bddeb')}
        for kind, addr, size, flags in struct.iter_unpack('<4Q', blob[table+16:]):
            if kind in (20, 34):
                start = addr - 0x100000
                assert 0 <= start < start + size <= table
                assert expected.pop(kind) == (flags, hashlib.sha256(blob[start:start+size]).hexdigest()), 'wrong release image or provenance'
        assert not expected
        if not sloth:
            assert car and hashlib.sha256(car.read_bytes()).hexdigest() == '9d31655d6fdc663f27af0945c815d47a46b86b78635d9c7cac80d204fb68eec5'
    out.mkdir(parents=True, exist_ok=True)
    logfile = out/'serial.log'
    sock,guest=socket.socketpair()
    with guest, logfile.open('wb') as log:
        vm = subprocess.Popen(['qemu-system-x86_64', '-kernel', str(image), '-cpu','Nehalem,+rdrand' if release else 'Nehalem', '-m','512M',
            '-display','none','-vga','std','-no-reboot','-serial','stdio',
            '-chardev',f'socket,id=qmp,fd={guest.fileno()}','-mon','chardev=qmp,mode=control'],
            pass_fds=(guest.fileno(),), stdin=subprocess.PIPE, stdout=log, stderr=subprocess.STDOUT)
    try:
        sock.settimeout(10)
        with sock, sock.makefile('rwb',buffering=0) as io:
            wait(lambda: b'space> ' in logfile.read_bytes(), 'boot')
            io.readline()
            def qmp(command, **args):
                io.write(json.dumps({'execute':command,'arguments':args}).encode()+b'\n')
                while True:
                    row=json.loads(io.readline())
                    if 'return' in row: return row['return']
                    assert 'event' in row,row
            qmp('qmp_capabilities')
            def hmp(cmd): qmp('human-monitor-command', **{'command-line':cmd})
            def move(dx,dy):
                while dx or dy:
                    x=max(-95,min(95,dx)); y=max(-95,min(95,dy)); hmp(f'mouse_move {x} {y}'); dx-=x; dy-=y
                    time.sleep(.035)
            def shot(name):
                p=out/(name+'.ppm'); qmp('screendump', filename=str(p)); hdr,size,vmax,img=p.read_bytes().split(b'\n',3)
                assert (hdr,size,vmax)==(b'P6',b'1920 1080',b'255'); return img
            startup=mode in ('startup','popup-startup')
            # Center the archived content in the 1920x1024 work area below the top bar.
            left,top=((1920-780)//2,28+(1024-360)//2) if startup else (101,128)
            def pixel(img,x,y):
                i=(1920*(top+y)+left+x)*3; return img[i:i+3]
            def cmd(line):
                nonlocal mark
                mark=logfile.stat().st_size
                vm.stdin.write((line+'\n').encode()); vm.stdin.flush()
            def status(n):
                data=wait(lambda: (s if b'\nspace> ' in (s:=logfile.read_bytes()[mark:]) else None), 'guest return')
                assert f'darwin: process exit {n}\n'.encode() in data,data
                return data
            mark=0
            if mode in ('sloth-main','sloth-picker'):
                left=top=0
                focus=bytes.fromhex('2466a1')
                empty='fb7b85060e6d0aa5ea9fc482fee221723039a857866e55a7d0f101896bcf53ce'
                process='28bf54b8181ba98eb7e87ed767219a634f22919a23df792616049c682699251a'
                children='e37db212148bf8bae095504f221a4c16814421fbc030a9ba4bf88ed2b2a039a0'
                zero='3645ccf3a3d937af501e7bf8ca6b09b0d0c162513591ee0f04f499b11fce350f'
                both='93030543ddee1a15ed7d35d5d2f071aaeaf2ab00dbd39f0e793af9bac3792a16'
                def digest(img,x,y,w,h):
                    crop=b''.join(img[3*(j*1920+x):3*(j*1920+x+w)] for j in range(y,y+h))
                    return hashlib.sha256(crop).hexdigest()
                def state(name):
                    if b'darwin: process exit' in (s:=logfile.read_bytes()[mark:]): raise AssertionError(s)
                    img=shot(name)
                    # Three outline lines, guest result count, popup title and search focus.
                    return digest(img,538,320,136,66),digest(img,930,767,190,24),digest(img,824,267,38,15),pixel(img,1235,260)
                if mode=='sloth-picker':
                    def picker_shot(name):
                        data=logfile.read_bytes()[mark:]
                        if b'darwin: process exit' in data:
                            raise AssertionError(f'Visit {visit}/{picker_visits} at {name}: {data!r}')
                        return shot(name)

                    cmd('darwinrun --display-info --focused-work-surface Sloth -showProcessBinaries YES -showRegularFiles YES')
                    wait(lambda: state('binary')[1]=='dd33332392d9aec4bc26a857b60694c8547dc879d4968700c503bb81d1dcc578',
                         'one of three helper results')
                    move(-417,241)
                    hmp('mouse_button 1'); time.sleep(.2); hmp('mouse_button 0')
                    wait(lambda: digest(shot('expanded'),538,320,380,50)==
                         'e599b66f958845b070db2cdb238466e337af5b369d62fc6fcecf878b16fc5264',
                         'expanded path to the running executable')
                    move(67,-429)
                    hmp('mouse_button 1')
                    wait(lambda: pixel(shot('selected'),900,352)==focus,'selected executable')
                    hmp('mouse_button 0')
                    for visit in range(1,picker_visits+1):
                        key='esc' if visit%2 else 'ret'
                        hmp('mouse_button 2')
                        wait(lambda: digest(picker_shot('file-menu'),626,600,155,33)==
                             '9bef8eb4b99ad99603fbbb4bebda6e2e1e1f0278c4f3cc0d8c8c918655daeda1',
                             'Copy "Sloth"')
                        hmp('mouse_button 0')
                        hmp('sendkey down')
                        wait(lambda: pixel(picker_shot('open-with'),810,405)==focus,'Open With')
                        hmp('sendkey ret')
                        wait(lambda: digest(picker_shot('select'),626,360,160,17)==
                             '76d992259862422516f7cf9274d5ab8bd9356fb439795027f8fbf58270bdd242',
                             'Select...')
                        hmp('sendkey ret')
                        wait(lambda: digest(picker_shot('picker-'+key),600,412,725,145)==
                             '5076b277223af2cb3e61fc7ac69606990eb75effd3943c30c8723e7ef9180826',
                             'focused Sloth.app in /Applications')
                        hmp('sendkey '+key)
                        wait(lambda: pixel(picker_shot('restored-'+key),900,352)==focus,'restored executable selection')
                        print(f'Completed {visit}/{picker_visits} ({key})',flush=True)
                    move(350,188)  # Keep the pointer out of the relaunch outline crop.
                    hmp('sendkey ctrl-q'); status(0)
                    assert pixel(shot('picker-closed'),514,234)==bytes.fromhex('0b0909')
                for name in (('relaunch',) if mode=='sloth-picker' else ('initial','relaunch')):
                    cmd('darwinrun --display-info --focused-work-surface Sloth')
                    wait(lambda: state(name)==(empty,zero,'a67d0713464940d109e6fa8c41bc571742847e8c959264f1368baecc65667168',focus),
                         'completed refresh, Any with initial search focus')
                    if name=='initial':
                        for dx,dy,label,rows in [(-224,-289,'devices',process),(-193,530,'expanded',children)]:
                            move(dx,dy)
                            hmp('mouse_button 1')
                            time.sleep(.2)
                            hmp('mouse_button 0')
                            wait(lambda: state(label)[:2]==(rows,both),label)
                        def selection(label,row):
                            img=shot(label)
                            highlighted=[y for y in (330,352,374) if pixel(img,900,y)==focus]
                            # Sloth's own delegate disables Show in Finder for /dev paths,
                            # and Get Info when the selection is cleared.
                            disabled=bytes.fromhex('676f76')
                            return (highlighted==row and pixel(img,672,811)==disabled and
                                    pixel(img,563,811)==(bytes.fromhex('252b31') if row else disabled))
                        move(67,-429)
                        hmp('mouse_button 1')
                        wait(lambda: selection('selected',[352]),'first device and disabled Finder action')
                        hmp('mouse_button 0')
                        # Sloth names the selected process in menuWillOpen: and
                        # rebuilds the submenu with a disabled <None> for /dev.
                        hmp('mouse_button 2')
                        wait(lambda: digest(shot('context'),626,651,160,22)==
                             '45a6c4f4fc4cd5f702c88eff47c56e79167154a8521fc6195c4ba8c46befd3fc',
                             'Kill Process "Sloth" (1)')
                        hmp('mouse_button 0')
                        assert pixel(shot('open-with'),810,405)==focus
                        hmp('sendkey ret')
                        wait(lambda: digest(shot('no-handler'),626,360,160,17)==
                             '5d7bfb9b38b2f71778bc265d2d69aeb4c92608e57c345af33383521dbae6cdce',
                             'disabled <None> in Open With')
                        hmp('sendkey esc')
                        wait(lambda: selection('restored',[352]),'selection after dismissing Open With')
                        hmp('sendkey down')
                        wait(lambda: selection('next-device',[374]),'second device')
                        hmp('sendkey up')
                        wait(lambda: selection('previous-device',[352]),'first device again')
                        move(0,80)
                        hmp('mouse_button 1')
                        wait(lambda: selection('cleared',[]),'empty outline space clears selection')
                        hmp('mouse_button 0')
                        move(252,-160)
                        hmp('mouse_button 1')
                        wait(lambda: pixel(shot('pressed'),820,269)==bytes.fromhex('d3e3ef'),'pressed Access Mode')
                        hmp('mouse_button 0')
                        wait(lambda: pixel(shot('menu'),830,308)==focus,'Any highlighted')
                        hmp('sendkey down')
                        wait(lambda: pixel(shot('down'),830,352)==focus,'Read highlighted')
                        hmp('sendkey ret')
                        wait(lambda: state('read')[:3]==(empty,zero,'f80c3d3ed3e1e2105748ee4d2ec96447795ac7c6652142a3af86e27dc743dca3'),
                             'Read hides both devices')
                    hmp('sendkey ctrl-q')
                    status(0)
                    assert pixel(shot(name+'-closed'),514,234)==bytes.fromhex('0b0909')
                if mode=='sloth-picker':
                    print('Sloth: executable selection, Open With, picker cancellation and acceptance, Quit and fresh defaults passed.')
                else:
                    print('Sloth: refresh, Devices, Expand All, selection, Open With dismissal, delegate buttons, Read filter, Quit and fresh relaunch passed.')
                return
            if sloth:
                left,top=700,436
                def alert(name):
                    if b'darwin: process exit' in (s:=logfile.read_bytes()[mark:]): raise AssertionError(s)
                    img=shot(name)
                    return img if pixel(img,370,144)==bytes.fromhex('2466a1') else None
                for grant in ('','--display-info --work-surface '):
                    cmd('darwinrun '+grant+'Sloth'); status(127)
                for name in ('open','relaunch'):
                    cmd('darwinrun --display-info --focused-work-surface Sloth')
                    img=wait(lambda: alert(name),'focused alert')
                    # Inspected 1:1 text crop, excluding the pointer and button.
                    text=b''.join(img[3*(y*1920+728):3*(y*1920+1192)] for y in range(474,530))
                    assert hashlib.sha256(text).hexdigest()=='086b8edd41b8eb5d3154dffb60ad6a72744c9cfeadfa44fc596069495e4359b4', \
                        'expected System corrupt / No binary at path /usr/sbin/lsof'
                    if name=='open':
                        move(171,59)
                        hmp('mouse_button 1')
                        wait(lambda: pixel(shot('pressed'),380,154)==bytes.fromhex('d3e3ef'),'pressed OK')
                        hmp('mouse_button 0')
                    else:
                        hmp('sendkey ret')
                    status(0)
                    assert pixel(shot(name+'-closed'),0,0)==bytes.fromhex('0b0909')
                print('Sloth: missing dependency alert, pointer and Return dismissal, clean exits and relaunch passed.')
                return
            if scale==1.5:
                cmd('fb scale 3')
                wait(lambda: b'text scale 3' in logfile.read_bytes()[mark:] and logfile.read_bytes().endswith(b'space> '),'150% output')
            arg={'release':'Spectacle','sdk':'sdk','panel':'panel choose','lock':'launch modal','disclosure':'launch modal',
                 'initial-first-responder':'launch modal','startup':'launch startup',
                 'popup-startup':'launch popup-startup'}.get(mode,'dialog modal')
            if not release:
                denied=('','--surface ')
                if startup: denied+=('--display-info ','--display-info --work-surface ')
                for grant in denied:
                    cmd('darwinrun '+grant+arg); status(127)
            launch=('darwinrun --display-info --focused-work-surface ' if startup else 'darwinrun --modal ')+arg
            cmd(launch)
            if mode in ('missing','no-codec'):
                status(127)
                assert pixel(shot('missing'),0,0)==bytes.fromhex('0b0909')
                print(f'{mode}: refused modal and closed loan.'); return
            def opened(name='open'):
                if b'darwin: process exit' in (s:=logfile.read_bytes()[mark:]): raise AssertionError(s)
                img=shot(name)
                paper=bytes.fromhex('f4f1eb')
                # QMP can capture a window mid-scanout, before its controls appear.
                if pixel(img,779,359)!=paper: return None
                return img if pixel(img,0,0)==paper else None
            img=wait(opened,'committed window')
            paper,ink=bytes.fromhex('f4f1eb'),bytes.fromhex('252b31')
            if mode=='popup-startup':
                edge,focus,pressed=map(bytes.fromhex,('858d94','2466a1','d3e3ef'))
                callback=b'connected: popupChanged received Read from startup popup\n'
                # Menu starts below the control at (24,87). Any and the separator
                # take 36 and 10 pixels before the Read and Write rows.
                def rows():
                    frame=shot('menu')
                    return pixel(frame,40,151),pixel(frame,40,187)
                for method in ('keyboard','pointer'):
                    if method=='pointer':
                        cmd(launch)
                        img=wait(opened,'popup relaunch')
                    assert pixel(img,24,65)==edge and pixel(img,163,76)==ink
                    data=logfile.read_bytes()[mark:]
                    assert b'connected: awake verified empty popup and Write selection\n' in data
                    assert b'connected: waiting for startup popup input\n' in data and callback not in data
                    if method=='keyboard': move(left+135-960,top+76-540)
                    else: move(1,0)  # Re-enter the control at the retained pointer position.
                    hmp('mouse_button 1')
                    wait(lambda: pixel(shot('pressed'),32,76)==pressed,'pressed popup')
                    hmp('mouse_button 0')
                    wait(lambda: rows()==(paper,focus),'menu initially focused on Write')
                    if method=='keyboard':
                        hmp('sendkey esc')
                        wait(lambda: (f:=opened('cancelled')) and pixel(f,24,65)==focus,'Escape restores popup focus')
                        assert callback not in logfile.read_bytes()[mark:]
                        hmp('sendkey spc')
                        wait(lambda: rows()==(paper,focus),'Space reopens on Write')
                        hmp('sendkey up')
                        wait(lambda: rows()==(focus,paper),'Up focuses Read')
                        hmp('sendkey ret')
                    else:
                        move(0,75)
                        wait(lambda: rows()==(focus,paper),'pointer highlights Read')
                        hmp('mouse_button 1')
                        wait(lambda: rows()==(pressed,paper),'pressed Read')
                        hmp('mouse_button 0')
                    assert status(0).count(callback)==1
                    assert pixel(shot('closed'),0,0)==bytes.fromhex('0b0909')
                print('popup-startup: Escape, Space reopen, keyboard Read and pointer Read on relaunch passed.')
                return
            if mode=='initial-first-responder' or startup:
                edge,focus=map(bytes.fromhex,('858d94','2466a1'))
                def borders(frame):
                    return pixel(frame,24,65),pixel(frame,213,77),pixel(frame,425,77)
                def caret(frame):
                    # Exclude the search border and clear button from the text run.
                    return next((x for x in range(32,147) if pixel(frame,x,76)==focus),0)
                for name in ('open','relaunch'):
                    if name=='relaunch':
                        cmd(launch)
                        img=wait(lambda: opened(name),'search relaunch')
                    assert borders(img)==(focus,edge,edge) and pixel(img,174,86)==focus
                    if startup:
                        def spinner(frame):
                            return tuple(pixel(frame,x,y) for x,y in ((616,46),(630,60),(616,74),(602,60)))
                        first=spinner(img)
                        assert len(set(first))==4 and paper not in first
                        wait(lambda: (f:=opened(name+'-tick')) and spinner(f)!=first and
                             len(set(spinner(f)))==4 and paper not in spinner(f),'spinner advances without input')
                    start=caret(img)
                    assert start>32,'missing caret after archived text'
                    callback=b'connected: search delegate received needlea\n'
                    assert callback not in logfile.read_bytes()[mark:]
                    hmp('sendkey a')
                    wait(lambda: callback in logfile.read_bytes()[mark:],'search delegate before focus change')
                    if startup:
                        visits=(('esc',b'cancelled panel'),('ret',b'selected LaunchProbe.app')) if name=='open' else \
                               (('ret',b'selected LaunchProbe.app'),('esc',b'cancelled panel'))
                        for i,(key,result) in enumerate(visits):
                            wait(lambda: (frame:=opened(f'{name}-panel-{i}')) and pixel(frame,36,148)==focus,'nested Open panel')
                            hmp('sendkey '+key)
                            wait(lambda: result in logfile.read_bytes()[mark:],'panel response')
                    wait(lambda: caret(shot(name+'-edit'))>start,'search edit before focus change')
                    if startup:
                        assert spinner(shot(name+'-stopped'))==(paper,)*4
                        # Tab belongs to the Space launcher on work surfaces.
                        if name=='open': move(left+500-960,top+81-540)
                        else: move(1,0)  # The compositor retains pointer position across launches.
                        hmp('mouse_button 1')
                        wait(lambda: pixel(shot(name+'-pressed'),430,81)==bytes.fromhex('d3e3ef'),'pressed Quit')
                        if name=='relaunch':
                            move(0,-120)  # Cancel in the top margin, keeping keyboard focus.
                            wait(lambda: pixel(shot('dragged'),430,81)==bytes.fromhex('fbfbfa'),'cancel press')
                        hmp('mouse_button 0')
                        if name=='relaunch':
                            assert borders(shot('focused'))==(edge,edge,focus)
                            hmp('sendkey spc')
                    else:
                        for target,expected in [('prefs',(edge,focus,edge)),('quit',(edge,edge,focus))]:
                            hmp('sendkey tab')
                            wait(lambda: borders(shot(name+'-'+target))==expected,target+' focus')
                        hmp('sendkey spc')
                    data=status(0)
                    assert data.count(callback)==1
                    if startup:
                        assert b'connected: returning from launch without a modal window\n' in data[:data.index(callback)]
                    assert b'connected: initial search edited to needlea\nconnected: Quit reached termination\n' in data
                    assert pixel(shot(name+'-closed'),0,0)==bytes.fromhex('0b0909')
                quit_method='pointer and keyboard' if startup else 'keyboard'
                print(f'{mode}: initial search focus and edit, {quit_method} Quit and relaunch passed.')
                return
            if mode=='disclosure':
                focus=bytes.fromhex('2466a1')
                def triangle(frame,color,expanded):
                    return (pixel(frame,316,65),pixel(frame,324,67))==((paper,color) if expanded else (color,paper))
                assert triangle(img,ink,False)
                hmp('sendkey tab')
                wait(lambda: triangle(shot('focused'),focus,False),'focused disclosure')
                hmp('sendkey spc')
                wait(lambda: triangle(shot('expanded'),focus,True),'expanded disclosure')
                move(101+319-960,128+70-540)
                hmp('mouse_button 1')
                wait(lambda: triangle(shot('pressed'),ink,True),'pressed disclosure')
                hmp('mouse_button 0')
                wait(lambda: triangle(shot('collapsed'),focus,False),'collapsed disclosure')
                hmp('sendkey tab')
                wait(lambda: pixel(shot('quit'),425,77)==focus,'Quit focus')
                hmp('sendkey ret')
                assert b'connected: Quit reached termination' in status(0)
                assert pixel(shot('closed'),0,0)==bytes.fromhex('0b0909')
                cmd('darwinrun --modal '+arg)
                assert triangle(wait(lambda: opened('relaunch'),'disclosure relaunch'),ink,False)
                hmp('sendkey tab'); hmp('sendkey spc')
                wait(lambda: triangle(shot('expanded'),focus,True),'relaunch expansion')
                hmp('sendkey spc'); hmp('sendkey tab'); hmp('sendkey ret')
                assert b'connected: Quit reached termination' in status(0)
                print('disclosure: focused keyboard and pointer toggles, defaults, Quit and relaunch passed.')
                return
            if mode=='lock':
                edge,focus,face=map(bytes.fromhex,('858d94','2466a1','fbfbfa'))
                assert pixel(img,309,83)==edge and pixel(img,319,87)==ink
                assert pixel(img,319,90)==face and pixel(img,315,95)==ink
                hmp('sendkey tab')
                wait(lambda: pixel(shot('focused'),309,83)==focus,'lock focus')
                hmp('sendkey spc'); hmp('sendkey tab')
                wait(lambda: pixel(shot('quit'),425,77)==focus,'Quit focus')
                hmp('sendkey ret')
                assert b'connected: Quit reached termination' in status(0)
                assert pixel(shot('closed'),0,0)==bytes.fromhex('0b0909')
                cmd('darwinrun --modal '+arg)
                frame=wait(lambda: opened('relaunch'),'lock relaunch')
                assert pixel(frame,309,83)==pixel(frame,425,77)==edge
                # The frontmost image view starts at y=90, above its first opaque row.
                move(101+319-960,128+86-540)
                hmp('mouse_button 1')
                wait(lambda: pixel(shot('pressed'),312,86)==bytes.fromhex('d3e3ef'),'pressed lock')
                hmp('mouse_button 0')
                wait(lambda: pixel(shot('released'),312,86)==face,'released lock')
                hmp('sendkey tab')
                wait(lambda: pixel(shot('quit'),425,77)==focus,'Quit after pointer action')
                hmp('sendkey ret')
                assert b'connected: Quit reached termination' in status(0)
                assert pixel(shot('closed'),0,0)==bytes.fromhex('0b0909')
                print('lock: glyph, keyboard and pointer actions, Quit and focus reset on relaunch passed.')
                return
            if mode=='panel':
                edge,focus=bytes.fromhex('858d94'),bytes.fromhex('2466a1')
                assert pixel(img,36,148)==edge
                hmp('sendkey ret'); hmp('sendkey tab')
                wait(lambda: pixel(shot('focused'),36,148)==focus,'application focus')
                hmp('sendkey ret')
                assert b'NSOpenPanel: selected /Applications/Panel.app\n' in status(0)
                assert pixel(shot('closed'),0,0)==bytes.fromhex('0b0909')
                cmd('darwinrun --modal '+arg)
                assert pixel(wait(opened,'panel relaunch'),36,148)==edge
                hmp('sendkey tab')
                wait(lambda: pixel(shot('focused'),36,148)==focus,'focus before Escape')
                hmp('sendkey esc')
                assert b'NSOpenPanel: cancelled without selection\n' in status(0)
                assert pixel(shot('closed'),0,0)==bytes.fromhex('0b0909')
                cmd('darwinrun --modal '+arg)
                assert pixel(wait(opened,'panel after Escape'),36,148)==edge
                for dx,dy in [(-90,-45),(-90,-64)]:
                    hmp(f'mouse_move {dx} {dy}'); time.sleep(.08)
                hmp('mouse_button 1')
                wait(lambda: pixel(shot('pressed'),620,300)==bytes.fromhex('d3e3ef'),'pressed Cancel')
                hmp('mouse_button 0')
                assert b'NSOpenPanel: cancelled without selection\n' in status(0)
                assert pixel(shot('closed'),0,0)==bytes.fromhex('0b0909')
                for mode_arg in ('extension','unfiltered','excluded','reuse'):
                    cmd('darwinrun --modal panel '+mode_arg)
                    img=wait(lambda: opened(mode_arg),mode_arg)
                    excluded=mode_arg=='excluded'
                    assert pixel(img,36,148)==(paper if excluded else edge)
                    hmp('sendkey tab')
                    x,y=(612,284) if excluded else (36,148)
                    wait(lambda: pixel(shot(mode_arg+'-focus'),x,y)==focus,mode_arg+' focus')
                    hmp('sendkey ret')
                    expected=b'cancelled without selection' if excluded else b'selected /Applications/Panel.app'
                    if mode_arg=='reuse':
                        wait(lambda: b'NSOpenPanel: '+expected+b'\n' in logfile.read_bytes()[mark:], 'first selection')
                        wait(lambda: (img:=opened('reused')) and pixel(img,36,148)==paper and
                             pixel(img,612,284)==edge, 'reopened with only Cancel')
                        hmp('sendkey tab')
                        wait(lambda: pixel(shot('reused-focus'),612,284)==focus,'fresh Cancel focus')
                        hmp('sendkey ret')
                        expected=b'reuse cleared selection and preserved snapshot'
                    assert b'NSOpenPanel: '+expected+b'\n' in status(0)
                    assert pixel(shot('closed'),0,0)==bytes.fromhex('0b0909')
                # Sloth requests a focused work surface. Tab opens the Space
                # launcher there, so focus the only available choice directly.
                left,top=570,360
                for denied in ('--display-info --work-surface ','--focused-work-surface '):
                    cmd('darwinrun '+denied+arg); status(127)
                work='darwinrun --display-info --focused-work-surface panel '
                cmd(work+'reuse')
                assert pixel(wait(lambda: opened('work'), 'work panel'),36,148)==focus
                hmp('sendkey ret')
                wait(lambda: b'NSOpenPanel: selected /Applications/Panel.app\n' in logfile.read_bytes()[mark:], 'work selection')
                wait(lambda: (frame:=opened('work-reuse')) and pixel(frame,36,148)==paper and
                     pixel(frame,612,284)==focus, 'work panel Cancel focus')
                hmp('sendkey ret')
                assert b'reuse cleared selection and preserved snapshot' in status(0)
                # Sloth sends openFile:withApplication: after OK. Picking a
                # bundle must not create a launch service or a grant for it.
                request=b'NSOpenPanel: requesting Open With for Marker using Panel.app\n'
                for key in ('esc','ret'):
                    cmd(work+'launch')
                    assert pixel(wait(lambda: opened('open-with'),'Open With'),36,148)==focus
                    hmp('sendkey '+key)
                    if key=='esc':
                        reply=status(0)
                        assert request not in reply and b'cancelled without selection' in reply
                    else:
                        reply=status(0)
                        assert request in reply and b'NSOpenPanel: workspace declined Open With\n' in reply
                        assert b'NSOpenPanel: delegate read Marker\n' in reply
                        assert b'NSOpenPanel: selected /Applications/Panel.app\n' in reply
                    assert pixel(shot('open-with-closed'),0,0)==bytes.fromhex('0b0909')
                cmd(work+'choose')
                assert pixel(wait(lambda: opened('work-relaunch'),'work relaunch'),36,148)==focus
                # The last modal click left the pointer at screen (780,431).
                move(95,101)
                hmp('mouse_button 1')
                wait(lambda: pixel(shot('work-pressed'),45,155)==bytes.fromhex('d3e3ef'),'work choice pressed')
                hmp('mouse_button 0')
                assert b'NSOpenPanel: selected /Applications/Panel.app\n' in status(0)
                assert pixel(shot('work-closed'),0,0)==bytes.fromhex('0b0909')
                for grant in ('--display-info --work-surface ', '--focused-work-surface '):
                    cmd('darwinrun '+grant+'panel popup'); status(127)
                    cmd('darwinrun '+grant+'panel submenu'); status(127)
                def direct_icon(frame,background):
                    # First.icns (darwin-image/resources.py, k=0), straight alpha.
                    # Screen (778,522) is work (208,162); the pointer stays at x=875.
                    for y in range(16):
                        for x in range(16):
                            rgb=(31+9*y,7*x+3*y,189-3*x-5*y)
                            a=(17*x+37*y)%256
                            expected=bytes((v*a+b*(255-a)+127)//255 for v,b in zip(rgb,background))
                            if pixel(frame,208+x,162+y)!=expected: return False
                    return True
                def menu_open():
                    if b'process exit' in (s:=logfile.read_bytes()[mark:]): raise AssertionError(s)
                    frame=shot('menu')
                    return (pixel(frame,198,108)==focus and pixel(frame,190,70)==paper and
                            pixel(frame,210,147)==bytes.fromhex('858d94') and direct_icon(frame,paper))
                pressed=bytes.fromhex('d3e3ef')
                # AppKit screen (760,650) is (760,430) from the top left.
                for action in ('escape','disabled','keyboard','pointer','separator','direct','hover-return','arrows'):
                    cmd(work+'popup')
                    wait(menu_open,'Select focus below disabled item and First.icns on paper')
                    if action=='escape': hmp('sendkey esc')
                    elif action=='keyboard': hmp('sendkey ret')
                    elif action=='arrows':
                        for key, direct in [('down',True),('up',False),('up',True),('down',False),('down',True)]:
                            hmp('sendkey '+key)
                            wait(lambda: pixel(frame:=shot('menu-'+key),198,108)==(paper if direct else focus)
                                 and direct_icon(frame,focus if direct else paper), 'menu focus after '+key)
                        hmp('sendkey ret')
                    else:
                        move(0,{'disabled':-84,'pointer':36,'separator':23,'direct':23,'hover-return':1}[action])
                        if action in ('disabled','separator'):
                            wait(lambda: pixel(shot('menu-inactive'),198,108)==paper,'inactive row clears focus')
                        if action in ('direct','hover-return'):
                            wait(lambda: pixel(frame:=shot('menu-hover'),198,108)==paper and direct_icon(frame,focus),
                                 'Panel highlighted before activation')
                        if action=='hover-return': hmp('sendkey ret')
                        else: hmp('mouse_button 1')
                        if action in ('pointer','direct'):
                            y=115 if action=='pointer' else 161
                            # The row face can reach scanout before the last icon line.
                            wait(lambda: pixel(frame:=shot('menu-down-'+action),210,y)==pressed and
                                 (action!='direct' or direct_icon(frame,pressed)), action+' item pressed with expected pixels')
                        if action!='hover-return': hmp('mouse_button 0')
                    if action in ('escape','disabled','separator'):
                        reply=status(0)
                        assert b'NSMenu: cancelled\n' in reply and request not in reply
                    elif action in ('direct','hover-return','arrows'):
                        reply=status(0)
                        assert b'NSMenu: delegate read Marker without picker\n' in reply and request not in reply
                    else:
                        wait(lambda: (frame:=opened('from-menu')) and pixel(frame,36,148)==focus,'picker after menu')
                        hmp('sendkey ret')
                        reply=status(0)
                        assert b'NSMenu: selected\n' in reply and b'NSOpenPanel: delegate read Marker\n' in reply
                    assert pixel(shot('menu-closed'),198,108)==bytes.fromhex('0b0909')
                update=b'NSMenu: updated child\n'
                for action in ('cancel-parent','cancel-child','choose'):
                    cmd(work+'submenu')
                    def parent_open():
                        if b'process exit' in (s:=logfile.read_bytes()[mark:]): raise AssertionError(s)
                        frame=shot('parent')
                        return pixel(frame,198,88)==focus and pixel(frame,407,88)==bytes.fromhex('fbfbfa')
                    wait(parent_open,'Open With parent and disclosure arrow')
                    assert update not in logfile.read_bytes()[mark:]
                    if action=='cancel-parent':
                        hmp('sendkey esc')
                    else:
                        if action=='choose':
                            move(0,-83)
                            hmp('mouse_button 1')
                            wait(lambda: pixel(shot('parent-pressed'),210,88)==pressed,'pressed Open With')
                            hmp('mouse_button 0')
                        else: hmp('sendkey ret')
                        wait(menu_open,'guest enabled Select in child')
                        assert logfile.read_bytes()[mark:].count(update)==1
                        if action=='cancel-child': hmp('sendkey esc')
                        else:
                            hmp('sendkey ret')
                            wait(lambda: (frame:=opened('from-child')) and pixel(frame,36,148)==focus,'picker after submenu')
                            hmp('sendkey ret')
                    reply=status(0)
                    assert reply.count(update)==int(action!='cancel-parent')
                    if action=='choose':
                        assert request in reply and reply.count(b'NSOpenPanel: delegate read Marker\n')==1
                    else:
                        assert b'NSMenu: cancelled\n' in reply and request not in reply
                    assert pixel(shot('submenu-closed'),198,88)==bytes.fromhex('0b0909')
                print('panel: modal and focused work loans, filters, reuse, submenu, relaunch and cancellation passed.')
                return
            raw=None
            if car:
                # Independent release oracle: locate the gzip member by the known
                # decoded SHA, not by the provider's BOM traversal or draw routine.
                blob=car.read_bytes()
                for match in re.finditer(b'\x1f\x8b\x08',blob):
                    try: b=zlib.decompress(blob[match.start():],31)
                    except zlib.error: continue
                    if hashlib.sha256(b).hexdigest()=='0ecbddee598341ae60a5d37d624346a4b55ac00c5e782fa01df7b3e7e58c1c9f': raw=b; break
                assert raw and len(raw)==780*654*4
                for y in range(110,360):
                    for x in range(780):
                        assert pixel(img,x,y)==composite_catalog(raw,x,y,paper),(x,y,'catalog pixel')
            for x,y,w,h,title,button,mask in references(mode=='sdk'):
                bg=bytes.fromhex('fbfbfa') if button else paper
                foreground=bytes.fromhex('336699') if mode=='sdk' and y==76 else ink
                palette=[bytes((b*(3-a)+f*a+1)//3 for b,f in zip(bg,foreground)) for a in range(4)]
                assert set(mask)=={0,1,2,3},title
                for dy in range(h):
                    for dx in range(w):
                        rgb=palette[mask[dy*w+dx]]
                        if button and (dx in (0,w-1) or dy in (0,h-1)): rgb=bytes.fromhex('858d94')
                        assert pixel(img,x+dx,y+dy)==composite_catalog(raw,x+dx,y+dy,rgb),(title,dx,dy)
            if mode=='sdk':
                # The short, narrow field must not paint below or beyond its frame.
                for y in range(120,141):
                    for x in range(76,200):
                        if not (80<=x<113 and 125<=y<136): assert pixel(img,x,y)==paper,('clip',x,y)
            # No implicit default button. Tab places focus, not action.
            hmp('sendkey ret'); hmp('sendkey tab')
            bx,by=(390,213) if mode=='sdk' else (213,77)
            wait(lambda: pixel(shot('focused'),bx,by)==bytes.fromhex('2466a1'),'focused button')
            if mode=='sdk':
                hmp('sendkey spc')
                s=status(0)
                assert b'SDK finishReview: original sender and modal window\nSDK modal returned 23\n' in s,s
                assert pixel(shot('closed'),0,0)==bytes.fromhex('0b0909')
                cmd('darwinrun --modal sdk hide')
                wait(lambda: opened('before-hide'),'modal to hide')
                hmp('sendkey tab')
                wait(lambda: pixel(shot('hide-focus'),bx,by)==bytes.fromhex('2466a1'),'hide focus')
                hmp('sendkey spc')
                assert b'SDK finishReview: original sender and modal window\nSDK hidden modal aborted\n' in status(0)
                assert pixel(shot('hidden'),0,0)==bytes.fromhex('0b0909')
                cmd('darwinrun --modal sdk default')
                frame=wait(lambda: opened('default'),'Return button')
                edge,focus,face=map(bytes.fromhex,('858d94','2466a1','fbfbfa'))
                assert pixel(frame,bx,by)==pixel(frame,80,174)==edge and pixel(frame,83,177)==face
                hmp('sendkey tab')
                wait(lambda: pixel(shot('switch-focus'),80,174)==focus,'checkbox focus')
                hmp('sendkey spc')
                wait(lambda: b'SDK notification on\n' in logfile.read_bytes()[mark:],'modal hide and unhide')
                wait(lambda: (frame:=opened('checked')) and pixel(frame,83,177)==focus and
                     pixel(frame,80,174)==pixel(frame,bx,by)==edge,'checked without focus after unhide')
                disabled=shot('disabled-finish')
                assert any(pixel(disabled,x,y)==bytes.fromhex('676f76')
                           for y in range(by+2,by+30) for x in range(bx+2,bx+148))
                hmp('sendkey ret')
                move(101+460-960,128+228-540)
                hmp('mouse_button 1'); hmp('mouse_button 0')
                hmp('sendkey tab')
                wait(lambda: pixel(shot('switch-focus'),80,174)==focus,'Tab restores switch focus')
                hmp('sendkey tab')
                wait(lambda: pixel(shot('skip-disabled'),80,174)==focus,'Tab skips disabled Finish')
                move(148-460,182-228)
                hmp('mouse_button 1')
                wait(lambda: pixel(shot('pressed'),81,175)==bytes.fromhex('d3e3ef'),'pressed checkbox label')
                hmp('mouse_button 0')
                wait(lambda: pixel(shot('unchecked'),83,177)==face,'unchecked')
                hmp('sendkey ret')
                s=status(0)
                assert b'SDK Return assigned to Finish review\n' in s,s
                assert b'SDK notification on\nSDK notification off\nSDK finishReview:' in s,s
                assert b'SDK finishReview: original sender and modal window\nSDK modal returned 23\n' in s,s
                assert pixel(shot('closed'),0,0)==bytes.fromhex('0b0909')
                cmd('darwinrun --modal sdk search now')
                frame=wait(lambda: opened('search'),'search relaunch')
                assert pixel(frame,80,162)==pixel(frame,bx,by)==edge,'stale focus on relaunch'
                # Check each separator's full frame plus one pixel beyond every edge.
                for y in range(119,195):
                    for x in range(382,389):
                        expected=edge if x==385 and 120<=y<194 else paper
                        assert pixel(frame,x,y)==expected,('vertical separator',x,y)
                for y in range(200,207):
                    for x in range(79,381):
                        expected=edge if y==203 and 80<=x<380 else paper
                        assert pixel(frame,x,y)==expected,('horizontal separator',x,y)
                # The loan resets focus and button tracking, not the PS/2 position.
                move(364-148,178-182)
                def search_text():
                    frame=shot('search')
                    if pixel(frame,80,162)!=focus: return None
                    return b''.join(pixel(frame,x,y) for y in range(166,190) for x in range(88,300))
                hmp('sendkey tab')
                placeholder=wait(search_text,'search focus')
                for key in ('a','spc','b','c','backspace'):
                    hmp('sendkey '+key); time.sleep(.12)
                wait(lambda: (text:=search_text()) and text!=placeholder,'visible search edit')
                assert b'SDK filter:' not in logfile.read_bytes()[mark:],'action before Return'
                hmp('sendkey ret')
                wait(lambda: b'SDK filter: a b\n' in logfile.read_bytes()[mark:],'submitted search')
                hmp('mouse_button 1'); move(-52,0); hmp('mouse_button 0')
                hmp('mouse_button 1'); move(52,0); hmp('mouse_button 0')
                time.sleep(.12)
                assert b'SDK filter: empty' not in logfile.read_bytes()[mark:],'drag cleared search'
                hmp('mouse_button 1'); time.sleep(.1); hmp('mouse_button 0')
                wait(lambda: b'SDK filter: empty\n' in logfile.read_bytes()[mark:],'clear action')
                wait(lambda: search_text()==placeholder,'restored search placeholder')
                hmp('sendkey tab')
                wait(lambda: pixel(shot('search'),bx,by)==focus,'Finish focus after search')
                hmp('sendkey spc')
                s=status(0)
                assert re.findall(rb'^SDK .*$',s,re.M)==[
                    b'SDK window ready',b'SDK filter: a b',b'SDK filter: empty',
                    b'SDK finishReview: original sender and modal window',b'SDK modal returned 23'],s
            else:
                # Center starts at 960,540. Row y=81 is above the image view.
                move(601-960,209-540); hmp('mouse_button 1')
                wait(lambda: pixel(shot('pressed'),430,81)==bytes.fromhex('d3e3ef'),'pressed Quit')
                move(0,36); hmp('mouse_button 0'); time.sleep(.15)
                assert b'darwin: process exit' not in logfile.read_bytes()[mark:]
                move(0,-36); hmp('mouse_button 1'); time.sleep(.1); hmp('mouse_button 0'); status(0)
            assert pixel(shot('closed'),0,0)==bytes.fromhex('0b0909')
            if release:
                edge,focus=bytes.fromhex('858d94'),bytes.fromhex('2466a1')
                def borders(frame):
                    return pixel(frame,213,77),pixel(frame,425,77)
                cmd('darwinrun --modal '+arg)
                frame=wait(lambda: opened('preferences-relaunch'),'signed Preferences relaunch')
                assert borders(frame)==(edge,edge)
                hmp('sendkey tab')
                wait(lambda: borders(shot('preferences-focus'))==(focus,edge),'Preferences focus')
                hmp('sendkey ret')
                response=status(127)
                assert b'There was a problem obtaining the path for the specified preference pane: Security.prefPane\n' in response,response
                assert pixel(shot('preferences-closed'),0,0)==bytes.fromhex('0b0909')
                # A fresh loan must not inherit Quit focus from the pointer or keyboard.
                for key in ('spc','ret'):
                    cmd('darwinrun --modal '+arg)
                    frame=wait(lambda: opened(key+'-relaunch'),'signed relaunch')
                    assert borders(frame)==(edge,edge),'stale focus on relaunch'
                    for name,expected in (('prefs',(focus,edge)),('quit',(edge,focus))):
                        hmp('sendkey tab')
                        wait(lambda: borders(shot(key+'-'+name))==expected,name+' focus')
                    assert b'darwin: process exit' not in logfile.read_bytes()[mark:]
                    hmp('sendkey '+key); status(0)
                    assert pixel(shot(key+'-closed'),0,0)==bytes.fromhex('0b0909')
                print('release: signed relaunch, focus reset and keyboard Quit via Space and Return passed.')
            if mode=='catalog':
                # Same archive, fresh loan. A real confirmation on the unbound
                # Preferences target must not fall through to the app or Quit.
                cmd('darwinrun --modal '+arg); wait(lambda: opened('relaunch'),'relaunch')
                hmp('sendkey tab')
                wait(lambda: pixel(shot('prefs-focus'),bx,by)==bytes.fromhex('2466a1'),'Preferences focus')
                hmp('sendkey ret'); status(127)
            print(f'{mode}: glyphs, focus, original target/action, exit and cleared scanout passed.')
    finally:
        vm.kill(); vm.wait()


if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image',type=Path); parser.add_argument('out',type=Path)
    parser.add_argument('mode'); parser.add_argument('car',type=Path,nargs='?')
    parser.add_argument('--scale',type=float,choices=(1,1.5),default=1)
    parser.add_argument('--picker-visits',type=int,default=8)
    args=parser.parse_args()
    if not 1 <= args.picker_visits <= 100:
        parser.error('--picker-visits must be between 1 and 100')
    run(args.image.resolve(),args.out.resolve(),args.mode,args.car,args.scale,args.picker_visits)
