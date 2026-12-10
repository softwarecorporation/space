"""Drive the guest's public modal loop with actual QEMU PS/2 input."""
import hashlib
import json
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import time
import zlib


def wait(check, description):
    end = time.monotonic() + 20
    while time.monotonic() < end:
        result = check()
        if result:
            return result
        time.sleep(.06)
    raise AssertionError('Timed out: ' + description)


def render_text(s):
    # Compare the scanout against the canonical Space strike, not provider data.
    src = (Path(__file__).resolve().parents[2] / 'components/font.in').read_text()
    table = src.split('var fb-mono-strike: [Int] = [', 1)[1].split(']', 1)[0]
    strike = b''.join(int(v, 16).to_bytes(4, 'little') for v in re.findall(r'0x[\da-fA-F]+', table))
    columns = []
    for ch in s.encode():
        glyph = strike[8*(ch-32):8*(ch-31)]
        cols = [bytes(bool(row & (128 >> x)) for row in glyph) for x in range(8)]
        if any(glyph):
            while not any(cols[0]): cols.pop(0)
            while not any(cols[-1]): cols.pop()
            columns.extend(cols + [bytes(8)])
        else:
            columns.extend([bytes(8)]*4)
    return columns


def run(image, out, mode, car=None):
    release = mode == 'release'
    if release:
        # A probe using Spectacle's nib can produce the same pixels. Pin the
        # executable and nested framework independently before driving Quit.
        blob = image.read_bytes()
        table = struct.unpack_from('<Q', blob, 0xf00)[0] - 0x100000
        magic, count = struct.unpack_from('<QQ', blob, table)
        assert magic == 0x5350414345424f4f and len(blob) == table + 16 + count * 32
        expected = {20: (0, '5ba38f59dd1eabb539ec1cfd04be82286382e896eae9f0f43be7ad7861b061a2'),
                    34: (1, 'b84c5f88ee99c78191dc08d3a72e29896f4f60c61cabbab94004c9865dcc6b80')}
        for kind, addr, size, flags in struct.iter_unpack('<4Q', blob[table+16:]):
            if kind in (20, 34):
                start = addr - 0x100000
                assert 0 <= start < start + size <= table
                assert expected.pop(kind) == (flags, hashlib.sha256(blob[start:start+size]).hexdigest()), 'wrong release image or provenance'
        assert not expected and car and hashlib.sha256(car.read_bytes()).hexdigest() == '9d31655d6fdc663f27af0945c815d47a46b86b78635d9c7cac80d204fb68eec5'
    out.mkdir(parents=True, exist_ok=True)
    path = out/'qmp.sock'
    path.unlink(missing_ok=True)
    logfile = out/'serial.log'
    with logfile.open('wb') as log:
        vm = subprocess.Popen(['qemu-system-x86_64', '-kernel', str(image), '-cpu','Nehalem,+rdrand' if release else 'Nehalem', '-m','512M',
            '-display','none','-vga','std','-no-reboot','-serial','stdio',
            '-qmp',f'unix:{path},server=on,wait=off'], stdin=subprocess.PIPE, stdout=log, stderr=subprocess.STDOUT)
    try:
        wait(lambda: b'space> ' in logfile.read_bytes(), 'boot')
        with socket.socket(socket.AF_UNIX) as sock:
            sock.settimeout(10); sock.connect(str(path)); io=sock.makefile('rwb',buffering=0); io.readline()
            def qmp(command, **args):
                io.write(json.dumps({'execute':command,'arguments':args}).encode()+b'\n')
                while True:
                    row=json.loads(io.readline())
                    if 'return' in row: return row['return']
                    assert 'event' in row,row
            qmp('qmp_capabilities')
            def hmp(cmd): qmp('human-monitor-command', **{'command-line':cmd})
            def shot(name):
                p=out/(name+'.ppm'); qmp('screendump', filename=str(p)); hdr,size,vmax,img=p.read_bytes().split(b'\n',3)
                assert (hdr,size,vmax)==(b'P6',b'1920 1080',b'255'); return img
            def pixel(img,x,y):
                i=(1920*(128+y)+101+x)*3; return img[i:i+3]
            def cmd(line):
                nonlocal mark
                mark=logfile.stat().st_size
                vm.stdin.write((line+'\n').encode()); vm.stdin.flush()
            def status(n):
                data=wait(lambda: (s if b'\nspace> ' in (s:=logfile.read_bytes()[mark:]) else None), 'guest return')
                assert f'darwin: process exit {n}\n'.encode() in data,data
                return data
            mark=0
            arg='Spectacle' if release else 'sdk' if mode=='sdk' else 'dialog modal'
            if not release:
                for grant in ('','--surface '):
                    cmd('darwinrun '+grant+arg); status(127)
            cmd('darwinrun --modal '+arg)
            if mode in ('missing','no-codec'):
                status(127)
                assert pixel(shot('missing'),0,0)==bytes.fromhex('0b0909')
                print(f'{mode}: refused modal and closed loan.'); return
            def opened(name='open'):
                if b'darwin: process exit' in (s:=logfile.read_bytes()[mark:]): raise AssertionError(s)
                img=shot(name)
                paper=bytes.fromhex('f4f1eb')
                # QMP can capture the top of the catalog before its final scanlines.
                if car and pixel(img,779,359)!=paper: return None
                return img if pixel(img,0,0)==paper else None
            img=wait(opened,'committed modal')
            paper,ink=bytes.fromhex('f4f1eb'),bytes.fromhex('252b31')
            texts=([(80,84,'Review the draft before closing.')] if mode=='sdk' else [
                (129,26,'Spectacle would like to control your windows using accessibility features.'),
                (129,52,'Grant access to this application in System Preferences.')])
            for x,y,s in texts:
                for dx,col in enumerate(render_text(s)):
                    for dy,c in enumerate(col): assert pixel(img,x+dx,y+dy)==(ink if c else paper),(s,dx,dy)
            if car:
                # Independent release oracle: locate the gzip member by the known
                # decoded SHA, not by the provider's BOM traversal or draw routine.
                blob=car.read_bytes(); raw=None
                for match in re.finditer(b'\x1f\x8b\x08',blob):
                    try: b=zlib.decompress(blob[match.start():],31)
                    except zlib.error: continue
                    if hashlib.sha256(b).hexdigest()=='0ecbddee598341ae60a5d37d624346a4b55ac00c5e782fa01df7b3e7e58c1c9f': raw=b; break
                assert raw and len(raw)==780*654*4
                for y in range(110,360):
                    for x in range(780):
                        i=((y-90)*780+x)*4; b,g,r,a=raw[i:i+4]
                        rgb=bytes(min(255,v+(p*(255-a)+127)//255) for v,p in zip((r,g,b),paper))
                        assert pixel(img,x,y)==rgb,(x,y,'catalog pixel')
            # No implicit default button. Tab places focus, not action.
            hmp('sendkey ret'); hmp('sendkey tab')
            bx,by=(390,213) if mode=='sdk' else (213,77)
            wait(lambda: pixel(shot('focused'),bx,by)==bytes.fromhex('2466a1'),'focused button')
            if mode=='sdk':
                hmp('sendkey spc')
                s=status(0)
                assert b'SDK finishReview: original sender and modal window\nSDK modal returned 23\n' in s,s
            else:
                # Center starts at 960,540. Row y=81 is above the image view.
                def move(dx,dy):
                    while dx or dy:
                        x=max(-95,min(95,dx)); y=max(-95,min(95,dy)); hmp(f'mouse_move {x} {y}'); dx-=x; dy-=y
                        time.sleep(.035)
                move(601-960,209-540); hmp('mouse_button 1')
                wait(lambda: pixel(shot('pressed'),430,81)==bytes.fromhex('d3e3ef'),'pressed Quit')
                move(0,36); hmp('mouse_button 0'); time.sleep(.15)
                assert b'darwin: process exit' not in logfile.read_bytes()[mark:]
                move(0,-36); hmp('mouse_button 1'); time.sleep(.1); hmp('mouse_button 0'); status(0)
            assert pixel(shot('closed'),0,0)==bytes.fromhex('0b0909')
            if mode=='catalog':
                # Same archive, fresh loan. A real confirmation on the unbound
                # Preferences target must not fall through to the app or Quit.
                cmd('darwinrun --modal '+arg); wait(lambda: opened('relaunch'),'relaunch')
                hmp('sendkey tab')
                wait(lambda: pixel(shot('prefs-focus'),bx,by)==bytes.fromhex('2466a1'),'Preferences focus')
                hmp('sendkey ret'); status(127)
            print(f'{mode}: glyphs, focus, original target/action, exit and cleared scanout passed.')
    finally:
        vm.kill(); vm.wait(); path.unlink(missing_ok=True)


if __name__=='__main__':
    run(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve(),sys.argv[3],Path(sys.argv[4]) if len(sys.argv)>4 else None)
