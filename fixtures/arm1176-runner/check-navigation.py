"""Check scanout, capture, and delegate routing in the navigation-client guest."""
import asyncio
import json
import re
import sys
from pathlib import Path


async def check(image,out,small):
    width,height,top,s=(1280,720,42,1.5) if small else (1920,1080,28,1)
    out.mkdir(exist_ok=True)
    vm=await asyncio.create_subprocess_exec('qemu-system-x86_64','-kernel',str(image),'-cpu','Nehalem','-m','512M',
        '-display','none','-vga','std','-serial','stdio','-no-reboot','-qmp','unix:qmp,server=on,wait=off',
        cwd=out,stdin=-1,stdout=-1)
    try:
        with (out/'serial.log').open('wb') as log:
            async def read(marker):
                data=await asyncio.wait_for(vm.stdout.readuntil(marker),15); log.write(data); log.flush(); return data
            async def command(cmd): vm.stdin.write(cmd.encode()+b'\n'); await vm.stdin.drain()
            await read(b'space> ')
            r,w=await asyncio.open_unix_connection(out/'qmp'); await r.readline()
            async def qmp(operation,**args):
                w.write(json.dumps(dict(execute=operation,arguments=args)).encode()+b'\n')
                while True:
                    resp=json.loads(await asyncio.wait_for(r.readline(),10))
                    if 'return' in resp: return resp['return']
                    assert 'event' in resp,resp
            async def hmp(cmd):
                assert not await qmp('human-monitor-command',**{'command-line':cmd}); await asyncio.sleep(.06)
            async def capture(name):
                path=out/(name+'.ppm'); await qmp('screendump',filename=str(path))
                head,sz,maxval,data=path.read_bytes().split(b'\n',3)
                assert head==b'P6' and sz==f'{width} {height}'.encode() and len(data)==3*width*height
                return data
            def pixel(img,x,y):
                i=3*((y+top)*width+x); return img[i:i+3].hex()
            async def move(dx,dy):
                while dx or dy:
                    x=max(-90,min(dx,90)); y=max(-90,min(dy,90)); await hmp(f'mouse_move {x} {y}'); dx-=x; dy-=y
            await qmp('qmp_capabilities')
            if small:
                for cmd,marker in [('fb mode 1280 720',b'1280x720'),('fb scale 3',b'text scale 3')]:
                    await command(cmd); assert marker in await read(b'space> ')
            await command('darwinrun --display-info navigation')
            assert b'ARM window presentation denied' in await read(b'space> ')
            await command('darwinrun --display-info --work-surface navigation')
            denied=await read(b'space> ')
            assert b'\nV\nARM focused application event source unavailable' in denied,denied
            await command('darwinrun --display-info --focused-work-surface navigation')
            await read(b'\nV\n')
            shown=await capture('shown');
            assert pixel(shown,10,100)=='ef7835' and pixel(shown,int(160*s),int(20*s))=='283744'
            assert pixel(shown,10,20)!='ef7835' and pixel(shown,int(320*s),1)=='000000'
            # Validate the title glyphs in order, not just rectangles. Use
            # the independent hand-transcribed center rows of N/e/w and C/h/e/c/k.
            for start,text,rows in [(14,'New',[0x7e,0x66,0x6b]),(266,'Check',[0x60,0x66,0x66,0x60,0x6c])]:
                for i,(ch,mask) in enumerate(zip(text,rows)):
                    actual=0
                    for bit in range(8):
                        x=int((start+8*i+bit)*s+.99); y=int(23*s+.99)
                        actual=2*actual+(pixel(shown,x,y)=='ffffff')
                    assert actual==mask,(ch,hex(actual),hex(mask))
            # Saturate at the top-left independent of the prior output mode.
            await hmp('sendkey i'); assert await read(b'\n')==b'i\n'
            assert await capture('configured')==shown
            strike=Path(__file__).resolve().parents[2].joinpath('components/font.in').read_text().split('var fb-mono-strike: [Int] = [')[1].split(']')[0]
            masks=[int(word,16) for word in re.findall(r'0x[0-9a-fA-F]{8}',strike)]
            def glyphs(img,x,y,label):
                for i,c in enumerate(label):
                    for row in range(8):
                        mask=masks[2*(ord(c)-32)+row//4]>>(8*(row%4))
                        for col in range(8):
                            assert (pixel(img,int((x+i*8+col)*s+.99),int((y+row)*s+.99))=='ffffff')==bool(mask&(128>>col)),(label,c,row,col)
            # The panel is centered in the granted logical work area, not the display.
            x=(int(width/s)-224)//2; y=(int((height-2*top)/s)-96)//2
            await move(-width,-height); pos=(0,0)
            async def pointer(px,py):
                nonlocal pos
                dst=(int(px*s),top+int(py*s)); await move(dst[0]-pos[0],dst[1]-pos[1]); pos=dst
            async def click():
                await hmp('mouse_button 1'); await hmp('mouse_button 0')
            async def color(name,px,py,expected):
                for _ in range(40):
                    img=await capture(name)
                    if pixel(img,int(px*s),int(py*s))==expected: return
                    await asyncio.sleep(.05)
                raise AssertionError((name,px,py,expected))
            for key,body,two,tag in [('n','New Game?',True,2),('n','New Game?',True,1),('o','Solved!',False,1),('u','Not Solved',False,1)]:
                await pointer(25,22) # Keep the compositor cursor off the glyphs under test.
                await hmp('sendkey '+key); assert await read(b'\n')==key.encode()+b'\n'
                modal=await capture('alert-'+key)
                glyphs(modal,x+8,y+8,'Sudoku'); glyphs(modal,x+8,y+32,body)
                glyphs(modal,x+16,y+68,'Yes' if two else 'OK')
                if two:
                    glyphs(modal,x+124,y+68,'No'); assert pixel(modal,int((x+118)*s),int((y+62)*s))=='426981'
                assert pixel(modal,int((x+10)*s),int((y+62)*s))=='415869'
                await hmp('sendkey q'); await pointer(25,22); await click() # neither key nor navbar receives it
                await pointer(x+20,y+70); await hmp('mouse_button 1'); await color('alert-down',x+10,y+62,'236878')
                await pointer(x+20,y+30); await color('alert-cancel',x+10,y+62,'415869'); await hmp('mouse_button 0')
                await pointer(x+(120 if tag==2 else 20),y+70); await hmp('mouse_button 1')
                await color('alert-pressed',x+(118 if tag==2 else 10),y+62,'236878')
                await hmp('mouse_button 0')
                if two and tag==1: assert await read(b'\n')==b'N\n'  # original IMP sent newGame
                await color('dismissed',x+2,y+2,'000000')
                await hmp('sendkey a'); assert await read(b'\n')==b'a\n'
            await move(-width,-height); await move(int(25*s),top+int(22*s))
            await hmp('mouse_button 1')
            for _ in range(30):
                down=await capture('pressed')
                if pixel(down,int(8*s),int(15*s))=='236878': break
                await asyncio.sleep(.05)
            else: raise AssertionError('no pressed-button scanout')
            await hmp('mouse_button 0'); assert await read(b'\n')==b'L\n'
            # Crossing from left to right while held cancels the original hit.
            await hmp('mouse_button 1'); await move(int(280*s)-int(25*s),0); await hmp('mouse_button 0')
            await hmp('sendkey a'); assert await read(b'\n')==b'a\n'
            await hmp('mouse_button 1'); await hmp('mouse_button 0'); assert await read(b'\n')==b'R\n'
            await hmp('sendkey t'); assert await read(b'\n')==b't\n'
            swapped=await capture('swapped')
            assert pixel(swapped,int(54*s),int(15*s))=='415869' and pixel(shown,int(54*s),int(15*s))=='283744'
            await move(int(54*s)-int(280*s),0); await hmp('mouse_button 1'); await hmp('mouse_button 0')
            assert await read(b'\n')==b'L\n'  # follows the new button bounds, not a fixed zone
            # Down on the bar, up in the board: neither a click nor a stray
            # content event. Reverse the trip: exactly one content sequence.
            dy=int(70*s)-int(22*s)
            await hmp('mouse_button 1'); await move(0,dy); await hmp('mouse_button 0')
            await hmp('sendkey b'); assert await read(b'\n')==b'b\n'
            await hmp('mouse_button 1'); assert await read(b'\n')==b'D\n'
            await move(0,-dy); assert await read(b'\n')==b'G\n'
            await hmp('mouse_button 0'); assert await read(b'\n')==b'U\n'
            # Leave the work area in one packet while held. The compositor
            # does not lend the release outside; re-entry is not a new down.
            await move(int(340*s)-int(54*s),0)
            await hmp('mouse_button 1'); assert await read(b'\n')==b'D\n'
            await move(0,-int(23*s)); await hmp('mouse_button 0'); await move(0,int(23*s))
            await hmp('sendkey c'); assert await read(b'\n')==b'c\n'
            cleared=await capture('cleared'); assert pixel(cleared,10,100)==pixel(cleared,8,15)=='000000'
            await hmp('sendkey q'); assert b'darwin: process exit 0' in await read(b'space> ')
            await command('darwinrun --display-info --focused-work-surface navigation'); await read(b'\nV\n')
            await hmp('sendkey n'); assert await read(b'\n')==b'n\n'
            await hmp('sendkey tab'); lost=await read(b'space> ')
            assert b'launcher opened' in lost and b'event source unavailable' in lost and b'\nL\n' not in lost and b'\nN\n' not in lost
            w.close(); await w.wait_closed()
            print(f'PASS {width}x{height} {s}x: literal titles, drawing order, retained content, down/drag/up, both delegates, clear, quit and focus loss')
    finally:
        if vm.returncode is None: vm.kill()
        await vm.wait(); (out/'qmp').unlink(missing_ok=True)


if __name__=='__main__':
    for small in (False,True):
        asyncio.run(check(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve()/('nav-150' if small else 'nav-100'),small))
