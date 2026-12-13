"""Check scanout, capture, and delegate routing in the navigation-client guest."""
import asyncio
import json
import runpy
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
            matches=runpy.run_path(str(Path(__file__).with_name('check-work-scanout.py')))['label_matches']
            def glyphs(img,x,y,w,label,bg):
                assert matches(img,width,s,x,y+top/s,w,label,bg),label
            glyphs(shown,12,15,28,'New','415869'); glyphs(shown,264,15,44,'Check','415869')
            for key,title in [('j','New'),('k','Check'),('j','New'),('l','Check'),('l','')]:
                await hmp('sendkey '+key); assert await read(b'\n')==key.encode()+b'\n'
                frame=await capture('title-'+title)
                if title:
                    glyphs(frame,160-4*len(title),15,8*len(title),title,'283744')
                    glyphs(frame,12,15,28,'New','415869'); glyphs(frame,264,15,44,'Check','415869')
                else: assert frame==shown
            # Saturate at the top-left independent of the prior output mode.
            await hmp('sendkey i'); assert await read(b'\n')==b'i\n'
            assert await capture('configured')==shown
            await hmp('sendkey p'); assert await read(b'\n')==b'p\n'
            first=await capture('progress')
            def ring(img):
                return [pixel(img,int(x*s),int(y*s)) for x,y in [(140,83),(158,101),(140,119),(122,101)]]
            assert len(set(ring(first)))==4,ring(first)
            for _ in range(12):
                await asyncio.sleep(.1)
                if ring(await capture('advanced'))!=ring(first): break
            else: raise AssertionError('stationary progress indicator')
            await hmp('sendkey s'); assert await read(b'\n')==b's\n'
            assert await capture('stopped')==shown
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
            for tag in (3,1,2):
                await pointer(25,22)
                await hmp('sendkey m'); assert await read(b'\n')==b'm\n'
                modal=await capture('three')
                glyphs(modal,x+8,y+3,208,'Check','263644'); glyphs(modal,x+8,y+27,208,'Not Solved','263644')
                for i,label in enumerate(('New','Check','OK')):
                    glyphs(modal,x+16+72*i,y+63,48,label,'415869' if i else '426981')
                await pointer(x+20+72*(tag-1),y+70); await click()
                assert await read(b'\n')==f'{tag}\n'.encode()
                await color('dismissed',x+2,y+2,'000000')
            for key,body,two,tag in [('n','New Game?',True,2),('n','New Game?',True,1),('o','Solved!',False,1),('u','Not Solved',False,1)]:
                await pointer(25,22) # Keep the compositor cursor off the glyphs under test.
                await hmp('sendkey '+key); assert await read(b'\n')==key.encode()+b'\n'
                modal=await capture('alert-'+key)
                glyphs(modal,x+8,y+3,208,'Sudoku','263644'); glyphs(modal,x+8,y+27,208,body,'263644')
                glyphs(modal,x+16,y+63,84 if two else 192,'Yes' if two else 'OK','415869')
                if two:
                    glyphs(modal,x+124,y+63,84,'No','426981'); assert pixel(modal,int((x+118)*s),int((y+62)*s))=='426981'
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
            assert pixel(swapped,int(160*s),int(20*s))=='202428'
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
            await hmp('sendkey r'); assert await read(b'\n')==b'r\n'
            row=await capture('cell')
            glyphs(row,24,69,136,'Check','283744')
            assert pixel(row,int(168*s),int(70*s))=='000000'
            await hmp('sendkey v'); assert await read(b'\n')==b'v\n'
            table=await capture('table')
            glyphs(table,24,121,136,'New','283744'); glyphs(table,24,157,136,'Check','283744')
            await move(-width,-height); pos=(0,0)
            await pointer(90,164); await click()
            await color('selected',18,150,'426981')
            await pointer(90,128); await hmp('mouse_button 1')
            await color('row-down',18,114,'236878')
            await pointer(90,164); await hmp('mouse_button 0'); await pointer(25,22)
            await color('row-cancel',18,114,'283744')
            await hmp('sendkey w'); assert await read(b'\n')==b'w\n'
            reloaded=await capture('reloaded')
            glyphs(reloaded,24,121,136,'New','283744')
            assert pixel(reloaded,int(18*s),int(150*s))=='000000'
            await hmp('sendkey f'); assert await read(b'\n')==b'f\n'
            field=await capture('field')
            assert pixel(field,int(16*s),int(160*s))=='415869'
            assert matches(field,width,s,20,167+top/s,144,'New','ffffff',ink=0)
            await hmp('sendkey c'); assert await read(b'\n')==b'c\n'
            cleared=await capture('cleared'); assert pixel(cleared,10,100)==pixel(cleared,8,15)=='000000'
            assert pixel(cleared,int(24*s),int(70*s))=='000000'
            await hmp('sendkey q'); assert b'darwin: process exit 0' in await read(b'space> ')
            await command('darwinrun --display-info --focused-work-surface navigation'); await read(b'\nV\n')
            await hmp('sendkey p'); assert await read(b'\n')==b'p\n'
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
