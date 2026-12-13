"""Pause the unmodified CPL3 translator at its linked-call boundary; inspect QEMU scanout.

Usage: python3 check-work-scanout.py work-window.bin arm1176-v1.translator output-dir
For the drawRect: fixture use fill.bin and append --fill.
"""
import hashlib
from functools import cache
import json
import math
import re
import runpy
import select
import socket
import subprocess
import sys
import time
from pathlib import Path

@cache
def strike(family):
    here=Path(__file__).resolve().parent
    return [(8*adv/1000, left, ascent, w, rows, 8/64) for adv,left,ascent,w,h,rows in
            runpy.run_path(str(here/'export-faces.py'))['glyphs'](family)]

def text_run(image, width, top, scale, logical, family, string, origin, unit, reflect, ink, opacity, offset=(0,0)):
    """Project each set bit forward and count device sample centers inside its footprint."""
    x,y=origin
    for ch in string:
        advance,left,ascent,w,rows,pitch=(strike(family)[ch-32] if 32<=ch<=126 else
            (4.8 if family=='mono' else 6,0,7,8,[[r] for r in (252,132,132,180,132,132,252,0)],1))
        areas={}
        for r,bits in enumerate(rows):
            for c in range(w):
                if not bits[c//8] & (128>>(c%8)): continue
                l,h=[(x+(left+k)*unit*pitch*reflect)*scale*4-.5 for k in (c,c+1)]
                lo,hi=(math.ceil(l),math.ceil(h)) if reflect>0 else (math.floor(h)+1,math.floor(l)+1)
                t,b=[math.ceil((y+(k-ascent)*unit*pitch)*scale*4-.5) for k in (r,r+1)]
                for j in range(max(0,t),min(int(logical[1]*scale*4),b)):
                    for i in range(max(0,lo),min(int(logical[0]*scale*4),hi)):
                        pos=3*((j//4+top-offset[1])*width+i//4-offset[0]); areas[pos]=areas.get(pos,0)+1/16
        for pos,area in areas.items():
            alpha=area*opacity
            image[pos:pos+3]=bytes(int(ink*alpha+v*(1-alpha)+0.5) for v in image[pos:pos+3])
        x+=advance*unit*reflect

def label_matches(img,width,scale,x,y,box_width,label,bg,ink=255):
    """Compare the whole control label to the face projected onto its actual background."""
    import struct
    x0,y0=int(x*scale),int(y*scale)
    w,h=math.ceil((x+box_width)*scale)-x0,math.ceil((y+18)*scale)-y0
    ems=sum(strike('sans')[ord(c)-32][0] for c in label)/8
    size=struct.unpack('f',struct.pack('f',min(13,(box_width-2)/ems)))[0]
    buf=bytearray(bytes.fromhex(bg)*w*h)
    text_run(buf,w,0,scale,(x+box_width,y+18),'sans',label.encode(),
             (x+1,y+13),size/8,1,ink,1,(x0,y0))
    return all(buf[r*w*3:(r+1)*w*3]==img[3*((r+y0)*width+x0):3*((r+y0)*width+x0+w)] for r in range(h))

def check(image, breakpoint, out, width, height, top, work_height, setup, fixture):
    board=fixture in ('board','board-values')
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
        if (board or fixture=='text') and name!='painted': path.unlink()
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
                client={'window':'window F','fill':'fill P','grid':'grid P','line':'grid C',
                        'board':'text P','board-values':'text V','text':'text T'}[fixture]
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
    elif fixture=='text':
        spans=[]; scale=1 if width==1920 else 1.5
        logical=(int(width/scale),int(work_height/scale))
        for face,letters,origin,unit,reflect in [('mono',b'Wi',(32,20),2,1),('sans',b'Wi \0A',(-2,6),1,1),
                ('sans',b'A',(logical[0]+3,logical[1]+2),1,-2)]:
            text_run(expected,width,top,scale,logical,face,letters,origin,unit,reflect,255,1)
    else:
        spans=[]
        scale=1 if width==1920 else 1.5
        # The original starts with white at the origin. Only the first ten
        # lines per axis can darken it: the release loops to width, not nine.
        W,H=(81,192) if board else (90,138) if fixture=='grid' else (48,48)
        def overlap(pixel,lo,hi):
            return max(0,min(hi*scale,pixel+1)-max(lo*scale,pixel))
        if board:
            for j in range(int(H*scale)):
                pos=3*(top+j)*width; length=3*int(W*scale)
                expected[pos:pos+length]=b'\xff'*length
                if W*scale%1: expected[pos+length:pos+length+3]=bytes([128])*3
            cells=([(b'1',3,61,1),(b'7',21,93,0.5),(b'9',66,157,1)] if fixture=='board' else
                   [(b'8',3,61,1),(b'2',21,93,0.5),(b'4',48,125,1)])
            for ch,x,y,alpha in cells:
                text_run(expected,width,top,scale,(W,H),'sans',ch,(x,y),1,1,0,alpha)
        for row in range(math.ceil(H*scale)):
            for col in range(math.ceil(W*scale)):
                start=((row+top)*width+col)*3
                value=expected[start] if board else 255
                if board or fixture=='grid':
                    for i in range(10):
                        half=0.5 if i%3 else 1.5
                        vert=overlap(col,W/9*i-half,W/9*i+half)*overlap(row,48,H)
                        horiz=overlap(row,48+(H-48)/9*i-half,48+(H-48)/9*i+half)*overlap(col,0,W)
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
                    for edge in (row,col):
                        value=int(value*(1-overlap(edge,45,47))+0.5)
                    covered=sum(abs((col-row+(i-j)/4)/scale)<=2**.5
                                for i in range(4) for j in range(4))
                    value=(value*(16-covered)+8)//16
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
           'board':'original drawRect: → renderCell: with 1, 7, blank, 9', 'board-values':'same cells with 8, 2, 4, blank',
           'text':'counted proportional/mono runs and clipped reflected text',
           'grid':'original drawRect grid','line':'clipped diagonal, path reset and consumption'}[fixture]
    print(f'{width}x{height}: physical content (0,{top},{width},{work_height}); {label}, hide, restore, fresh receiver and exit verified')


if __name__=='__main__':
    fixture=sys.argv[4][2:] if len(sys.argv)==5 else 'window'
    assert len(sys.argv)==4 or sys.argv[4:] in (['--fill'],['--grid'],['--line'],['--board'],['--board-values'],['--text'])
    image,translator,out=map(lambda s:Path(s).resolve(),sys.argv[1:4])
    out.mkdir(parents=True,exist_ok=True)
    payload=translator.read_bytes(); assert payload[:8]==b'SPARMv1\0'
    macho=out/'translator.macho'; macho.write_bytes(payload[8:])
    symbols=subprocess.check_output(['llvm-nm-19',macho])
    bp=int(re.search(rb'^(\w+) T _linked_call$',symbols,re.M)[1],16)
    print(f'Packed ARM fixture: {image} sha256={hashlib.sha256(image.read_bytes()).hexdigest()}')
    check(image,bp,out/'100',1920,1080,28,1024,[],fixture)
    check(image,bp,out/'150',1280,720,42,636,[(b'fb mode 1280 720',b'1280x720 pitch=5120'),(b'fb scale 3',b'text scale 3')],fixture)
