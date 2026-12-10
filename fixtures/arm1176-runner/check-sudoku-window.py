"""Exercise the unchanged Sudoku release through Space scanout and PS/2 input."""
import asyncio
import json
import re
import sys
from pathlib import Path


async def check(image, out):
    out.mkdir(parents=True, exist_ok=True)
    vm = await asyncio.create_subprocess_exec('qemu-system-x86_64', '-kernel', str(image), '-cpu', 'Nehalem',
        '-m', '512M', '-display', 'none', '-vga', 'std', '-serial', 'stdio', '-no-reboot',
        '-qmp', 'unix:qmp,server=on,wait=off', cwd=out, stdin=-1, stdout=-1)
    async def command(s):
        vm.stdin.write(s.encode()+b'\n'); await vm.stdin.drain()
    async def prompt():
        return await asyncio.wait_for(vm.stdout.readuntil(b'space> '), 20)
    try:
        await prompt(); await command('fb mode 640 480'); assert b'640x480' in await prompt()
        r,w = await asyncio.open_unix_connection(out/'qmp'); await r.readline()
        async def qmp(op, **args):
            w.write(json.dumps(dict(execute=op, arguments=args)).encode()+b'\n')
            while True:
                res=json.loads(await asyncio.wait_for(r.readline(),10))
                if 'return' in res: return res['return']
                assert 'event' in res,res
        await qmp('qmp_capabilities')
        async def hmp(s):
            assert not await qmp('human-monitor-command', **{'command-line':s}); await asyncio.sleep(.08)
        async def move(dx,dy):
            while dx or dy:
                x=max(-80,min(80,dx)); y=max(-80,min(80,dy)); await hmp(f'mouse_move {x} {y}'); dx-=x; dy-=y
        def pixel(img,x,y):
            i=3*(640*y+x); return img[i:i+3]
        async def until(label, predicate):
            path=out/(label+'.ppm')
            for _ in range(100):
                await qmp('screendump',filename=str(path))
                header,size,maximum,img=path.read_bytes().split(b'\n',3)
                assert (header,size,maximum)==(b'P6',b'640 480',b'255')
                if predicate(img): return img
                await asyncio.sleep(.1)
            raise AssertionError('Missing scanout: '+label)
        await command('darwinrun --display-info --focused-work-surface Sudoku')
        shown=await until('board',lambda img: pixel(img,160,50)==bytes.fromhex('283744') and pixel(img,50,100)==b'\xff'*3)
        # Sample cell interiors away from lines, from the first bundled puzzle.
        def ink(img,col,row,color):
            x=int(col*640/9); y=76+int(row*376/9)
            return sum(pixel(img,i,j)==bytes([color])*3 for j in range(y+3,y+39) for i in range(x+3,x+48))
        assert ink(shown,0,0,128)==0 and ink(shown,2,0,128)>10 and ink(shown,0,1,128)>10
        await move(-1920,-1080); await move(52,104)
        await hmp('mouse_button 1'); edited=await until('edit',lambda img: ink(img,0,0,0)>10); await hmp('mouse_button 0')
        await move(280-52,50-104); await hmp('mouse_button 1')
        await until('pressed',lambda img: pixel(img,260,43)==bytes.fromhex('236878')); await hmp('mouse_button 0')
        # Check the actual sheet body, not just a generic rectangle appearing.
        strike=(Path(__file__).resolve().parents[2]/'components/font.in').read_text().split('var fb-mono-strike: [Int] = [')[1].split(']')[0]
        masks=[int(word,16) for word in re.findall(r'0x[0-9a-fA-F]{8}',strike)]
        def glyphs(img,x,y,label):
            for i,c in enumerate(label):
                for row in range(8):
                    mask=masks[2*(ord(c)-32)+row//4]>>(8*(row%4))
                    for col in range(8):
                        if (pixel(img,x+i*8+col,y+row)==b'\xff'*3)!=bool(mask&(128>>col)): return False
            return True
        await until('check',lambda img: glyphs(img,216,224,'Not Solved') and glyphs(img,216,200,'Sudoku'))
        await move(230-280,262-50); await hmp('mouse_button 1'); await asyncio.sleep(.2); await hmp('mouse_button 0')
        await until('dismissed',lambda img: pixel(img,210,194)==pixel(edited,210,194) and ink(img,0,0,0)>10)
        await hmp('sendkey tab'); assert b'event source unavailable' in await prompt()
        print('PASS: populated release board, edited blank cell, Check → Not Solved, dismiss, focus revocation')
    finally:
        if vm.returncode is None: vm.kill()
        await vm.wait(); (out/'qmp').unlink(missing_ok=True)


if __name__=='__main__':
    asyncio.run(check(*(Path(arg).resolve() for arg in sys.argv[1:])))
