"""Pause the unmodified CPL3 translator at its linked-call boundary; inspect QEMU scanout.

Usage: python3 check-work-scanout.py work-window.bin arm1176-v1.translator output-dir
For the drawRect: fixture use fill.bin and append --fill.
"""
import hashlib
import json
import re
import select
import socket
import subprocess
import sys
import time
from pathlib import Path

def check(image, breakpoint, out, width, height, top, work_height, setup, fixture):
    out.mkdir(parents=True, exist_ok=True)
    vm = subprocess.Popen(['qemu-system-x86_64', '-kernel', image, '-cpu', 'Nehalem', '-m', '512M',
                           '-display', 'none', '-vga', 'std', '-no-reboot', '-serial', 'stdio',
                           '-qmp', 'unix:qmp,server=on,wait=off', '-gdb', 'unix:debug,server=on,wait=off'],
                          cwd=out, stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0)

    def prompt():
        buf = bytearray()
        deadline = time.monotonic()+40
        while not buf.endswith(b'space> '):
            assert select.select([vm.stdout], [], [], max(0, deadline-time.monotonic()))[0], buf
            part = vm.stdout.read(4096)
            assert part, buf
            buf += part
        return bytes(buf)

    def capture(name):
        path=out/(name+'.ppm'); qmp('screendump', filename=str(path))
        fmt,size,maximum,pixels=path.read_bytes().split(b'\n',3)
        assert (fmt,size,maximum)==(b'P6',f'{width} {height}'.encode(),b'255') and len(pixels)==width*height*3
        return pixels

    try:
        prompt()
        for line, marker in setup:
            vm.stdin.write(line+b'\n'); assert marker in prompt()
        with socket.socket(socket.AF_UNIX) as monitor, socket.socket(socket.AF_UNIX) as debug:
            monitor.settimeout(30); debug.settimeout(30)
            monitor.connect(str(out/'qmp'))
            with monitor.makefile('rb') as events, debug.makefile('rb', buffering=0) as replies:
                assert 'QMP' in json.loads(events.readline())

                def qmp(op, **args):
                    monitor.sendall(json.dumps(dict(execute=op, arguments=args)).encode()+b'\n')
                    while True:
                        response = json.loads(events.readline())
                        if 'return' in response: return
                        assert 'event' in response, response

                def rsp(command):
                    data = command.encode()
                    debug.sendall(b'$'+data+b'#'+f'{sum(data)%256:02x}'.encode())
                    assert replies.read(1)==b'+' and replies.read(1)==b'$'
                    response = bytearray()
                    while (byte:=replies.read(1))!=b'#':
                        assert byte; response.extend(byte)
                    assert int(replies.read(2), 16)==sum(response)%256
                    debug.sendall(b'+'); return bytes(response)

                qmp('qmp_capabilities'); qmp('stop'); debug.connect(str(out/'debug'))
                bp = f'1,{breakpoint:x},1'
                assert rsp('Z'+bp)==b'OK'
                client={'window':'window P','fill':'fill P','grid':'grid P','line':'grid C'}[fixture]
                vm.stdin.write(f'darwinrun --display-info --work-surface {client}\n'.encode())
                # Stop *before* these calls: first key, explicit hide, re-show,
                # release of painted window, release of its fresh successor.
                phases = iter([(1,'blank'),(2,'painted'),(0,'hidden'),(2,'reshown'),(2,'fresh')])
                want, name = next(phases)
                frames = {}
                for _ in range(48):
                    assert rsp('c').startswith(b'T')
                    regs = bytes.fromhex(rsp('g').decode())
                    word = lambda n: int.from_bytes(regs[n*8:n*8+8], 'little')
                    assert word(16)==breakpoint
                    if word(5)==0x3000115 and word(4)==want:
                        frames[name]=capture(name)
                        if name=='fresh': break
                        want,name=next(phases)
                    assert rsp('z'+bp)==b'OK' and rsp('s').startswith(b'T') and rsp('Z'+bp)==b'OK'
                assert 'fresh' in frames
                assert rsp('z'+bp)==b'OK' and rsp('D')==b'OK'
                status=b'110' if fixture=='window' else b'112'
                assert b'ARM interpreted _exit\ndarwin: process exit '+status+b'\n' in prompt()
                released=capture('released')
    finally:
        vm.terminate(); vm.wait(timeout=10)

    blank=frames['blank']; expected=bytearray(blank)
    # Validate effective bounds independently of the ring descriptor, against
    # the two requested output modes. Shell cursor can cover unmarked pixels.
    if fixture=='fill':
        # Hand-calculated physical spans, independent of the implementation's
        # point transform and source-over calculation. x,y,w,h in local pixels.
        blue='0080ff'; half='004080'
        if width==1920:
            spans=[(20,12,96,44,'ffffff'),(40,20,32,16,'ff9f80'),(0,0,12,10,blue),
                   (0,80,1,6,half),(1,80,8,6,blue),(9,80,1,6,half),(1915,1020,5,4,blue)]
        else:
            spans=[(30,18,144,66,'ffffff'),(60,30,48,24,'ff9f80'),(0,0,18,15,blue),
                   (0,120,1,9,'002040'),(1,120,13,9,blue),(14,120,1,9,'002040'),
                   (1272,630,7,6,blue),(1279,630,1,6,half)]
    elif fixture=='window':
        spans=[(x,y,32,12,c) for x,y,c in [(0,0,'ff385a'),(width-32,0,'ffb838'),(0,work_height-12,'48d892'),
               (width-32,work_height-12,'348cff'),(width//2-16,work_height//3-6,'d078ff')]]
    else:
        spans=[]
        scale=1 if width==1920 else 1.5
        # The original starts with white at the origin. Only the first ten
        # lines per axis can darken it: the release loops to width, not nine.
        W,H=(90,138) if fixture=='grid' else (48,48)
        def overlap(pixel,lo,hi):
            return max(0,min(hi*scale,pixel+1)-max(lo*scale,pixel))
        for row in range(int(H*scale)):
            for col in range(int(W*scale)):
                value=255
                if fixture=='grid':
                    for i in range(10):
                        half=0.5 if i%3 else 1.5
                        vert=overlap(col,10*i-half,10*i+half)*overlap(row,48,138)
                        horiz=overlap(row,48+10*i-half,48+10*i+half)
                        value=int(int(value*(1-vert)+0.5)*(1-horiz)+0.5)
                else:
                    # Independent oracle for the reverse diagonal of width two:
                    # y=x+8, perpendicular end cap x+y=72 in logical points.
                    covered=0
                    for i in range(4):
                        for j in range(4):
                            x=(col+(i+.5)/4)/scale; y=(row+(j+.5)/4)/scale
                            covered+=abs(y-x-8)<=2**.5 and -8<x+y<=72
                    value=(255*(16-covered)+8)//16
                start=((row+top)*width+col)*3
                assert blank[start:start+3]==b'\0'*3
                expected[start:start+3]=bytes([value])*3
    for x,y,w,h,color in spans:
        for row in range(y+top,y+top+h):
            start=(row*width+x)*3; span=slice(start,start+w*3)
            assert blank[span]==bytes(3*w) and frames['hidden'][span]==bytes((11,9,9))*w
            expected[span]=bytes.fromhex(color)*w
    assert expected==frames['painted']==frames['reshown']
    assert blank==frames['fresh'] and frames['hidden']==released
    label={'fill':'drawRect white, RGBA overlay and clipped fills','window':'five client marks',
           'grid':'original drawRect grid','line':'clipped diagonal, path reset and consumption'}[fixture]
    print(f'{width}x{height}: physical content (0,{top},{width},{work_height}); {label}, hide, restore, fresh receiver and exit verified')


if __name__=='__main__':
    fixture=sys.argv[4][2:] if len(sys.argv)==5 else 'window'
    assert len(sys.argv)==4 or sys.argv[4:] in (['--fill'],['--grid'],['--line'])
    image,translator,out=map(lambda s:Path(s).resolve(),sys.argv[1:4])
    out.mkdir(parents=True,exist_ok=True)
    payload=translator.read_bytes(); assert payload[:8]==b'SPARMv1\0'
    macho=out/'translator.macho'; macho.write_bytes(payload[8:])
    symbols=subprocess.check_output(['llvm-nm-19',macho])
    bp=int(re.search(rb'^(\w+) T _linked_call$',symbols,re.M)[1],16)
    print(f'Packed ARM fixture: {image} sha256={hashlib.sha256(image.read_bytes()).hexdigest()}')
    check(image,bp,out/'100',1920,1080,28,1024,[],fixture)
    check(image,bp,out/'150',1280,720,42,636,[(b'fb mode 1280 720',b'1280x720 pitch=5120'),(b'fb scale 3',b'text scale 3')],fixture)
