"""Exercise the unchanged Sudoku release through Space scanout and PS/2 input."""
import asyncio
import json
import runpy
from pathlib import Path


async def check(image, out, scale=1, solve=False):
    out.mkdir(parents=True, exist_ok=True)
    width,height=int(640*scale),int(480*scale)
    vm = await asyncio.create_subprocess_exec('qemu-system-x86_64', '-kernel', str(image), '-cpu', 'Nehalem',
        '-m', '512M', '-display', 'none', '-vga', 'std', '-serial', 'stdio', '-no-reboot',
        '-qmp', 'unix:qmp,server=on,wait=off', cwd=out, stdin=-1, stdout=-1)
    async def command(s):
        vm.stdin.write(s.encode()+b'\n'); await vm.stdin.drain()
    async def prompt():
        return await asyncio.wait_for(vm.stdout.readuntil(b'space> '), 20)
    try:
        await prompt(); await command(f'fb mode {width} {height}'); assert f'{width}x{height}'.encode() in await prompt()
        if scale==1.5:
            await command('fb scale 3'); assert b'text scale 3' in await prompt()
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
            dx,dy=round(dx*scale),round(dy*scale)
            while dx or dy:
                x=max(-80,min(80,dx)); y=max(-80,min(80,dy)); await hmp(f'mouse_move {x} {y}'); dx-=x; dy-=y
        def pixel(img,x,y):
            i=3*(width*int((y+.5)*scale)+int((x+.5)*scale)); return img[i:i+3]
        async def until(label, predicate):
            path=out/(label+'.ppm')
            for _ in range(100):
                await qmp('screendump',filename=str(path))
                header,size,maximum,img=path.read_bytes().split(b'\n',3)
                assert (header,size,maximum)==(b'P6',f'{width} {height}'.encode(),b'255')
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
        matches=runpy.run_path(str(Path(__file__).with_name('check-work-scanout.py')))['label_matches']
        await until('check',lambda img: matches(img,width,scale,216,219,208,'Not Solved','263644') and
                    matches(img,width,scale,216,195,208,'Sudoku','263644'))
        await move(230-280,262-50); await hmp('mouse_button 1'); await asyncio.sleep(.2); await hmp('mouse_button 0')
        board=await until('dismissed',lambda img: pixel(img,210,194)==pixel(edited,210,194) and ink(img,0,0,0)>10)
        if solve:
            # A solution to the first original puzzle. Enter it as a player would:
            # each tap advances one editable cell; given digits cannot change.
            solution=('691374285','738652491','425981736','984735612','567218943',
                      '213469578','179523864','356847129','842196357')
            px,py=230,262
            for row,digits in enumerate(solution):
                for col,digit in enumerate(digits):
                    if ink(shown,col,row,128)>10: continue
                    x,y=int(col*640/9),76+int(row*376/9)
                    await move(x+52-px,y+24-py); px,py=x+52,y+24
                    def glyph(img):
                        return bytes(pixel(img,i,j)[0] for j in range(y+4,y+39) for i in range(x+4,x+40))
                    for _ in range(int(digit)-int((col,row)==(0,0))):
                        before=glyph(board)
                        await hmp('mouse_button 1')
                        board=await until('digit',lambda img: glyph(img)!=before)
                        await hmp('mouse_button 0')
            await move(280-px,50-py); await hmp('mouse_button 1'); await hmp('mouse_button 0')
            await until('solved',lambda img: matches(img,width,scale,216,219,208,'Solved!','263644'))
            await move(230-280,262-50); await hmp('mouse_button 1'); await hmp('mouse_button 0')
            await until('completed',lambda img: pixel(img,210,194)==pixel(edited,210,194))
            print('PASS: the original game accepted the tap-entered solution',flush=True)
        x=230
        for label,choice in [('cancel',340),('confirm',230)]:
            await move(25-x,50-262); await hmp('mouse_button 1'); await hmp('mouse_button 0')
            await until('new-'+label,lambda img: matches(img,width,scale,216,219,208,'New Game?','263644'))
            await move(choice-25,262-50); await hmp('mouse_button 1'); await hmp('mouse_button 0'); x=choice
            if label=='cancel':
                await until('kept-edit',lambda img: pixel(img,210,194)==pixel(edited,210,194) and ink(img,0,0,0)>10)
            else:
                # puzzle1.txt starts ". 5 ."; puzzle.txt starts ". . 1".
                await until('next-board',lambda img: pixel(img,210,194)==pixel(edited,210,194) and
                            ink(img,0,0,0)==0 and ink(img,1,0,128)>10 and ink(img,2,0,128)==0)
        await hmp('sendkey tab'); assert b'event source unavailable' in await prompt()
        print('PASS: edited release board, Check → Not Solved, cancel preserved edit, New Game loaded next puzzle, focus revocation')
    finally:
        if vm.returncode is None: vm.kill()
        await vm.wait(); (out/'qmp').unlink(missing_ok=True)


if __name__=='__main__':
    import argparse
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image',type=Path); parser.add_argument('out',type=Path)
    parser.add_argument('--scale',type=float,choices=(1,1.5),default=1)
    parser.add_argument('--solve',action='store_true',help='enter the first puzzle solution through pointer taps')
    args=parser.parse_args()
    asyncio.run(check(args.image.resolve(),args.out.resolve(),args.scale,args.solve))
