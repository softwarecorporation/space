#!/usr/bin/env python3
"""Build without Cargo, then exercise the real compositor through QEMU PS/2 input."""
import argparse
import json
from collections import Counter
import os
import pathlib
import socket
import subprocess
import time

p = argparse.ArgumentParser()
p.add_argument('--in', dest='compiler', required=True, help='Explicit source-built Inauguration binary')
p.add_argument('--build-dir', default='/tmp/space-desktop-launcher')
p.add_argument('--check-scenes', action='store_true', help='Expect the check-crepus-launcher.sh work probe')
p.add_argument('--selected-fill', type=bytes.fromhex, default='e4e4e7', help='Expected RGB hex for the selected launcher row')
a = p.parse_args()
root = pathlib.Path(__file__).resolve().parents[1]
out = pathlib.Path(a.build_dir).resolve()
out.mkdir(parents=True, exist_ok=True)

def model_verdict(report, label):
    # A wrong model result names that model. A frame header is a different refusal.
    if not (report.get('success') and report.get('eval_result') == {'Int': 42}):
        raise AssertionError(f'unexpected {label} result', report)

def screen_pixels(data):
    header = data.split(b'\n',3)
    if len(header)!=4 or header[:3]!=[b'P6', b'1920 1080', b'255']:
        raise AssertionError('unexpected PPM header', header[:3])
    if len(header[3])!=1920*1080*3:
        raise AssertionError('wrong RGB byte count for the 1920x1080 screen')
    return header[3]

def refusal_names(cause, action):
    # Exercise each refusal before any build: a swapped message hides the real failure.
    try:
        action()
    except AssertionError as error:
        if cause not in error.args[0]:
            raise SystemExit(f'refusal names the wrong cause: {error.args[0]!r}')
    else:
        raise SystemExit(f'missing refusal: {cause}')

refusal_names('sample model', lambda: model_verdict({'success': True, 'eval_result': {'Int': 41}}, 'sample model'))
refusal_names('PPM header', lambda: screen_pixels(b'P5\n1920 1080\n255\n\x00'))
refusal_names('PPM header', lambda: screen_pixels(b'P6\n1920 1080\n255'))
# Exercise actual close logic independently of rendering, including focused-close policy.
text = (root/'components/display/display.in').read_text()
start = text.index('fn comp-win-close(')
close_function = text[start:text.index('\n}', start)+2]
for focus, closed, expected in [(1,0,42), (1,1,7), (2,2,42), (0,2,9)]:
    source = 'var heap:[Int]=[' + ','.join(['0']*256) + '];\n' + f"""
const COMP-WIN-SIZE=64;
const COMP-TASKBAR-H=28;
const COMP-TITLE-BAR-H=28;
var comp-windows:Int=8;
var comp-count:Int=3;
var comp-focused:Int={focus};
var comp-dragging:Int=0;
var comp-drag-mode:Int=1;
var fb-width:Int=1920;
fn comp-win-base(i:Int)->Int{{return comp-windows+i*64;}}
fn load32(p:Int)->Int{{return heap[p];}}
fn load8(p:Int)->Int{{return heap[p];}}
fn store8(p:Int,v:Int)->Void{{heap[p]=v;}}
fn mem-copy8(dst:Int,src:Int,n:Int)->Void{{let i=0;while i<n{{heap[dst+i]=heap[src+i];i=i+1;}}}}
fn comp-win-clear(i:Int)->Void{{return;}}
fn comp-dmg-add(a:Int,b:Int,c:Int,d:Int)->Void{{return;}}
fn comp-win-damage(i:Int)->Void{{return;}}
{close_function}
fn main()->Int{{heap[8+24]=9;heap[8+64+24]=42;heap[8+128+24]=7;comp-win-close({closed});if heap[comp-win-base(comp-focused)+24]!={expected}{{return 0;}}return 42;}}
"""
    path = out/f'close-{focus}-{closed}.in'
    path.write_text(source)
    for profile in ('default','lean','harden'):
        run = subprocess.run([a.compiler,'compile','--path',str(path),'--target','jit','--profile',profile,'--out',str(out/'close-proof'),'--json'],capture_output=True,text=True,check=True,timeout=30)
        report = json.loads(run.stdout)
        (out/f'close-{focus}-{closed}-{profile}.json').write_text(run.stdout)
        model_verdict(report, f'window-close {focus}-{closed} {profile} model')
# Exercise both actual PS/2 decoders: Ctrl make/break, letters, and nonletters.
for decoder, path in [('ps2-keyboard', 'ps2-keyboard.in'), ('input', 'devices/input.in')]:
    decoder_text = (root/'components'/path).read_text()
    functions = [(root/'protocol/keyboard.in').read_text()]
    for name in ('ps2-scancode-ascii', 'ps2-kbd-getchar'):
        begin = decoder_text.index('fn '+name+'(')
        functions.append(decoder_text[begin:decoder_text.index('\n}', begin)+2])
    source = """const PS2-DATA=96;
var ps2-kbd-ctrl:Int=0;
var ps2-kbd-extended:Int=0;
var ps2-kbd-pause:Int=0;
var ps2-kbd-shift:Int=0;
var ps2-kbd-caps:Int=0;
var ps2-kbd-caps-held:Int=0;
var code:Int=0;
fn ps2-kbd-has-data()->Int{return 1;}
fn inb(port:Int)->Int{return code;}
""" + '\n'.join(functions) + """
fn main()->Int{
code=0x1D;if ps2-kbd-getchar()!=-1{return 1;}
code=0x31;if ps2-kbd-getchar()!=14{return 2;}
code=0x19;if ps2-kbd-getchar()!=16{return 3;}
code=0x02;if ps2-kbd-getchar()!=49{return 4;}
code=0x9D;if ps2-kbd-getchar()!=-1{return 5;}
code=0x31;if ps2-kbd-getchar()!=110{return 6;}
code=0x19;if ps2-kbd-getchar()!=112{return 7;}
code=0x2A;if ps2-kbd-getchar()!=-1{return 8;}
code=0x09;if ps2-kbd-getchar()!=42{return 9;}
code=0x1E;if ps2-kbd-getchar()!=65{return 10;}
code=0x36;if ps2-kbd-getchar()!=-1{return 11;}
code=0xAA;if ps2-kbd-getchar()!=-1{return 12;}
code=0x09;if ps2-kbd-getchar()!=42{return 13;}
code=0xB6;if ps2-kbd-getchar()!=-1{return 14;}
code=0x09;if ps2-kbd-getchar()!=56{return 15;}
code=0x3A;if ps2-kbd-getchar()!=-1{return 16;}
code=0x3A;if ps2-kbd-getchar()!=-1{return 17;}
code=0x1E;if ps2-kbd-getchar()!=65{return 18;}
code=0x09;if ps2-kbd-getchar()!=56{return 19;}
code=0xBA;if ps2-kbd-getchar()!=-1{return 20;}
code=0x2A;if ps2-kbd-getchar()!=-1{return 21;}
code=0x1E;if ps2-kbd-getchar()!=97{return 22;}
code=0xAA;if ps2-kbd-getchar()!=-1{return 23;}
code=0x1D;if ps2-kbd-getchar()!=-1{return 24;}
code=0x1E;if ps2-kbd-getchar()!=1{return 25;}
code=0x9D;if ps2-kbd-getchar()!=-1{return 26;}
code=0x3A;if ps2-kbd-getchar()!=-1{return 27;}
code=0xBA;if ps2-kbd-getchar()!=-1{return 28;}
code=0x1E;if ps2-kbd-getchar()!=97{return 29;}
return 42;}
"""
    path = out/f'keyboard-{decoder}.in'
    path.write_text(source)
    for profile in ('default', 'lean', 'harden'):
        run = subprocess.run([a.compiler, 'compile', '--path', str(path), '--target', 'jit', '--profile', profile, '--out', str(out/'keyboard-proof'), '--json'], capture_output=True, text=True, check=True, timeout=30)
        report = json.loads(run.stdout)
        (out/f'keyboard-{decoder}-{profile}.json').write_text(run.stdout)
        model_verdict(report, f'{decoder} {profile} keyboard model')
serial_path, monitor_path = out/'serial.sock', out/'monitor.sock'
for path in [serial_path, monitor_path]:
    if path.exists(): path.unlink()
with (out/'compile.log').open('w') as log:
    kernel = subprocess.check_output(['bash', root/'scripts/select-kernel.sh', out],
                                     env={**os.environ, 'IN': a.compiler},
                                     stderr=log, text=True, timeout=180).strip()

def connect(path):
    deadline = time.monotonic()+30
    while time.monotonic()<deadline:
        sock = socket.socket(socket.AF_UNIX)
        try:
            sock.connect(str(path)); sock.settimeout(.2); return sock
        except OSError:
            sock.close(); time.sleep(.05)
    raise AssertionError(f'QEMU socket unavailable: {path}')

log = bytearray()
with (out/'qemu.log').open('w') as qlog:
    qemu = subprocess.Popen(['qemu-system-x86_64', '-kernel', kernel, '-m', '256M', '-no-reboot', '-vga', 'std', '-display', 'none', '-serial', f'unix:{serial_path},server=on,wait=on', '-monitor', f'unix:{monitor_path},server=on,wait=off'], stdout=qlog, stderr=subprocess.STDOUT)
    serial = monitor = None
    try:
        serial = connect(serial_path); monitor = connect(monitor_path)
        def wait(marker, start=0):
            deadline = time.monotonic()+35
            while marker.encode() not in log[start:] and time.monotonic()<deadline:
                try:
                    chunk = serial.recv(65536)
                    if not chunk: raise AssertionError('QEMU serial closed')
                    log.extend(chunk)
                except socket.timeout: pass
            (out/'serial.log').write_bytes(log)
            if marker.encode() not in log[start:]:
                raise AssertionError(f'missing {marker}: {log[-2000:]!r}')
        def command(text):
            if text.startswith('sendkey '): text += ' 30'
            monitor.sendall((text+'\n').encode()); time.sleep(.15)
            try: monitor.recv(65536)
            except socket.timeout: pass
        def key(text):
            for char in text:
                command('sendkey '+('spc' if char==' ' else char))
                time.sleep(.08)
        def capture(name):
            path = out/(name+'.ppm')
            if path.exists(): path.unlink()
            command('screendump '+str(path))
            deadline=time.monotonic()+5
            while (not path.exists() or path.stat().st_size < 1920*1080*3+17) and time.monotonic()<deadline: time.sleep(.05)
            return screen_pixels(path.read_bytes())
        def frame_until(name, predicate):
            deadline = time.monotonic()+15
            while True:
                pixels = capture(name)
                if predicate(pixels): return pixels
                if time.monotonic()>=deadline:
                    raise AssertionError('frame condition timed out: '+name)
                time.sleep(.1)
        def panel_visible(pixels):
            return sum(pixels[(y*1920+x)*3:(y*1920+x)*3+3] == bytes((20,20,23)) for y in range(44,316) for x in range(600,1320)) > 30000
        def selected_rows(pixels):
            return [i for i in range(4) if sum(
                pixels[(y*1920+x)*3:(y*1920+x)*3+3] == a.selected_fill
                for y in range(116+i*38,146+i*38) for x in range(620,1300,4)) > 4000]
        wait('space interactive shell')
        serial.sendall(b'desktop\n'); wait('space: compositor frame ready')
        baseline = capture('desktop')
        if a.check_scenes:
            def scene(key_name, name, counts, row):
                start = len(log)
                command('sendkey ' + key_name)
                wait('scene work: ' + counts, start)
                frame = frame_until(name, lambda pixels: selected_rows(pixels) == [row])
                print(f'{name}: layouts, measurements, reuses = {counts}')
                return b''.join(frame[(y*1920+620)*3:(y*1920+1300)*3] for y in range(112, 264))

            cold = scene('tab', 'cold', '6 10 0', 0)
            command('sendkey esc')
            frame_until('cleared', lambda pixels: not panel_visible(pixels))
            warm = scene('tab', 'warm', '0 0 6', 0)
            if cold != warm:
                raise AssertionError('unchanged scene did not restore the same pixels')
            changed = scene('ctrl-n', 'changed', '2 4 4', 1)
            middle = len(cold) // 2
            if not (changed[:middle] != cold[:middle] and changed[middle:] == cold[middle:]):
                raise AssertionError('wrong rows changed')
            command('sendkey esc')
            frame_until('scene-dismissed', lambda pixels: not panel_visible(pixels))
        # Launcher selection wraps over visible matches and query edits reset it.
        def choose(keys, title, name, row):
            start = len(log)
            command('sendkey tab'); wait('space: launcher opened', start)
            for item in keys:
                if item.startswith('ctrl-'): command('sendkey '+item)
                else: key(item)
            time.sleep(.8)
            frame_until(name+'-selected', lambda pixels: selected_rows(pixels) == [row])
            start = len(log)
            command('sendkey ret'); wait('space: launcher focused '+title, start)
            time.sleep(.8)
            return frame_until(name+'-focused', lambda pixels:not panel_visible(pixels))
        next_focus = choose(['ctrl-n'], 'Utilities', 'selection-next', 1)
        previous_focus = choose(['terminal', 'ctrl-p'], 'Terminal 2', 'selection-previous-wrap', 1)
        choose(['terminal', 'ctrl-n'], 'Terminal 2', 'selection-filtered-next', 1)
        reset_focus = choose(['ctrl-n', 'terminal 1'], 'Terminal 1', 'selection-query-reset', 0)
        def focused_title(pixels):
            return b''.join(pixels[(y*1920+840)*3:(y*1920+1200)*3] for y in range(28))
        if focused_title(next_focus) == focused_title(previous_focus):
            raise AssertionError('selection did not change focused window')
        if focused_title(reset_focus) != focused_title(baseline):
            raise AssertionError('query edit did not reset selection')
        start = len(log)
        command('sendkey tab'); wait('space: launcher opened', start)
        key('util'); time.sleep(.5)
        opened = frame_until('launcher-util', panel_visible)
        def region(pixels,x0,y0,x1,y1):
            return Counter(tuple(pixels[(y*1920+x)*3:(y*1920+x)*3+3]) for y in range(y0,y1) for x in range(x0,x1))
        colors=region(opened,600,44,1320,316)
        if colors[(20,20,23)]<=30000:
            raise AssertionError('launcher panel absent')
        if selected_rows(opened) != [0]:
            raise AssertionError('filtered result must select only the first row')
        # Count dark antialiased strokes inside the label, excluding panel edges and the detail column.
        title = region(opened,620,116,800,146)
        if sum(n for rgb,n in title.items() if max(rgb) < 100) <= 40:
            raise AssertionError('selected title missing or low contrast')
        if baseline == opened:
            raise AssertionError('launcher did not change framebuffer')
        start = len(log)
        command('sendkey ret'); wait('space: launcher focused Utilities', start)
        time.sleep(.8)
        focused = frame_until('focused-utilities',lambda pixels:not panel_visible(pixels))
        if focused == opened:
            raise AssertionError('launcher did not disappear after focus')
        # A failed search stays open; Backspace edits it without leaking into terminal.
        start=len(log); command('sendkey tab'); wait('space: launcher opened', start)
        key('zzzz'); command('sendkey ctrl-n'); command('sendkey ctrl-p')
        command('sendkey ret'); unmatched=capture('launcher-no-match')
        if b'space: launcher focused' in log[start:]:
            raise AssertionError('no-match keyboard selection focused a window')
        if unmatched == opened:
            raise AssertionError('query/result state did not render')
        if not (panel_visible(unmatched) and not selected_rows(unmatched)):
            raise AssertionError('empty search retained selection')
        ink = [(x, y) for y in range(104, 272) for x in range(610, 1310)
               if unmatched[(y*1920+x)*3] > 140]
        if len(ink) <= 60:
            raise AssertionError('missing empty search message')
        xs, ys = zip(*ink)
        if abs((min(xs)+max(xs))/2 - 960) > 3:
            raise AssertionError('empty message off center horizontally')
        if abs((min(ys)+max(ys))/2 - 188) > 4:
            raise AssertionError('empty message off center vertically')
        def footer_action(frame):
            colors = region(frame, 1080, 276, 1300, 312)
            if sum(n for rgb, n in colors.items() if min(rgb) > 140) <= 35:
                raise AssertionError('missing launcher action')
            return colors
        if footer_action(unmatched) == footer_action(opened):
            raise AssertionError('empty search retained the window action')
        for _ in range(4): command('sendkey backspace')
        def hint_visible(frame):
            hint = region(frame, 710, 60, 920, 88)
            return sum(n for rgb, n in hint.items() if min(rgb) > 100) > 150
        if hint_visible(unmatched):
            raise AssertionError('placeholder overlapped the query')
        cleared = frame_until('launcher-cleared', hint_visible)
        if region(cleared, 653, 66, 654, 82)[(244,244,245)] != 16:
            raise AssertionError('caret did not return to start')
        key('terminal 2'); start = len(log)
        command('sendkey ret'); wait('space: launcher focused Terminal 2', start)
        before_fetch=capture('focused-terminal-2'); key('fetch'); command('sendkey ret'); time.sleep(.8)
        after_fetch=capture('terminal-2-fetch')
        if before_fetch == after_fetch:
            raise AssertionError('focused terminal did not accept input')
        # Relative PS/2 pointer starts at screen center; move in bounded packets.
        def move(dx,dy):
            while dx or dy:
                sx=max(-100,min(100,dx)); sy=max(-100,min(100,dy))
                command(f'mouse_move {sx} {sy}'); dx-=sx; dy-=sy
        def click():
            command('mouse_button 1'); time.sleep(.2); command('mouse_button 0'); time.sleep(.8)
        move(0,525); click()  # First taskbar button: TERMINAL 1.
        pointer_focused=frame_until('pointer-taskbar-terminal-1',lambda pixels:focused_title(pixels)==focused_title(baseline))
        if focused_title(pointer_focused) != focused_title(baseline):
            raise AssertionError('taskbar did not focus TERMINAL 1')
        if focused_title(pointer_focused) == focused_title(after_fetch):
            raise AssertionError('taskbar focus remained TERMINAL 2')
        move(-660,-1050); start=len(log); click()
        wait('space: launcher opened',start)
        capture('pointer-opened-launcher')
        # Filtered first row must select UTILITIES, not window index zero.
        key('util'); move(400,102); start=len(log); click()
        wait('space: launcher focused Utilities',start)
        utility_pointer=frame_until('pointer-filtered-utilities',lambda pixels:focused_title(pixels)==focused_title(focused) and not panel_visible(pixels))
        if focused_title(utility_pointer) != focused_title(focused):
            raise AssertionError('filtered pointer row selected wrong window')
        # Reopen at topbar, then outside-click must dismiss without focus.
        move(-400,-102); start=len(log); click(); wait('space: launcher opened',start)
        move(200,350); start=len(log); click(); wait('space: launcher dismissed',start)
        if b'space: launcher focused' in log[start:]:
            raise AssertionError('outside click focused a window')
        outside=frame_until('pointer-outside-dismissed',lambda pixels:not panel_visible(pixels))
        if focused_title(outside) != focused_title(utility_pointer):
            raise AssertionError('outside click changed focus')
        # No-match row cannot accidentally select window zero.
        move(-200,-350); start=len(log); click(); wait('space: launcher opened',start)
        key('zzzz'); move(400,130); start=len(log); click(); wait('space: launcher dismissed',start)
        if b'space: launcher focused' in log[start:]:
            raise AssertionError('no-match click focused a window')
        no_match=frame_until('pointer-no-match-dismissed',lambda pixels:not panel_visible(pixels))
        if focused_title(no_match) != focused_title(utility_pointer):
            raise AssertionError('no-match click changed focus')
        # Close lower-index TERMINAL 1 while UTILITIES remains focused.
        move(242,-78); click()
        after_close=capture('closed-terminal-1-focus-utilities')
        def window_count(pixels):
            return b''.join(pixels[(y*1920+1830)*3:(y*1920+1900)*3] for y in range(28))
        if window_count(after_close) == window_count(no_match):
            raise AssertionError('close click did not remove a window')
        if focused_title(after_close) != focused_title(utility_pointer):
            raise AssertionError('closing earlier window changed focus identity')
        key('a'); after_key=capture('utilities-key-routing-after-close')
        def terminal_two(pixels):
            return b''.join(pixels[(y*1920+1000)*3:(y*1920+1900)*3] for y in range(600,900))
        if terminal_two(after_key) != terminal_two(after_close):
            raise AssertionError('key leaked to TERMINAL 2 after close')
        def query_key(text):
            def query_pixels(pixels):
                return b''.join(pixels[(y*1920+650)*3:(y*1920+1220)*3] for y in range(60,88))
            for index,char in enumerate(text):
                before=query_pixels(capture('query-before'))
                key(char)
                frame_until('query-step-'+str(index),lambda pixels:query_pixels(pixels)!=before)
        def action(query, title, pointer=False):
            start=len(log); command('sendkey tab'); wait('space: launcher opened',start)
            query_key(query)
            command_frame = frame_until('command-'+query.replace(' ','-'),
                                        lambda pixels: panel_visible(pixels) and selected_rows(pixels) == [0])
            # The same selected row now binds a command instead of a window.
            if query == 'tile':
                if footer_action(command_frame) == footer_action(opened):
                    raise AssertionError('command retained the window action')
                for left, right, binding in [(620, 800, 'title'), (1180, 1295, 'detail')]:
                    strokes = region(command_frame, left, 116, right, 146)
                    if strokes == region(opened, left, 116, right, 146):
                        raise AssertionError(f'stale {binding} after search')
                    if sum(n for rgb, n in strokes.items() if max(rgb) < 130) <= 30:
                        raise AssertionError(f'missing command {binding}')
            start=len(log)
            if pointer:
                # Prior pointer is at original TERMINAL 1 close button (942,77).
                move(700-942,138-77); click()
            else: command('sendkey ret')
            wait('space: command '+title,start)
            wait('space: launcher dismissed',start)
            return frame_until('after-'+query.replace(' ','-'), lambda pixels:not panel_visible(pixels))
        def tiled(pixels):
            # Two surviving columns: x16..951 and968..1903, y44..1035.
            desktop=bytes((11,9,9))
            def pixel(x,y): return pixels[(y*1920+x)*3:(y*1920+x)*3+3]
            return all(pixel(x,500)==desktop for x in (0,15,955,960,967,1904,1919)) and all(pixel(x,44)!=desktop for x in (16,951,968,1903)) and pixel(500,1036)==desktop
        tile_enter=action('tile','Tile windows')
        frame_until('tile-enter-geometry', tiled)
        tile_click=action('tile','Tile windows',True)
        frame_until('tile-click-geometry', tiled)
        # Bottom-right resizing must be reachable outside the title bar and
        # preserve the pointer's grip offset when geometry changes.
        # Reset at the screen edge: preceding clicks intentionally use generous
        # hit boxes, but an 8x8 grip needs an exact pointer coordinate.
        move(-1920,-1080)
        move(948,1032)
        command('mouse_button 1')
        move(-64,-48)
        def resized_utility(pixels):
            def pixel(x,y): return pixels[(y*1920+x)*3:(y*1920+x)*3+3]
            desktop=bytes((11,9,9))
            return pixel(900,900)==desktop and pixel(800,900)!=desktop and pixel(800,1000)==desktop
        frame_until('pointer-resize-utility', resized_utility)
        move(64,48)
        command('mouse_button 0')
        frame_until('pointer-resize-restored', tiled)
        move(700-948,138-1032)
        # Terminal 2 identity survives the earlier index-zero close.
        restored=action('focus','Focus Terminal 2')
        minimized=action('minimize','Minimize focused window')
        if minimized == restored:
            raise AssertionError('minimize did not remove focused surface')
        restored=action('focus','Focus Terminal 2')
        frame_until('restored-terminal-2',lambda pixels: pixels != minimized)
        before=capture('restored-before-input'); key('fetch'); command('sendkey ret')
        frame_until('restored-after-input',lambda pixels:pixels != before)
        action('close','Close focused window')
        start=len(log); command('sendkey tab'); wait('space: launcher opened',start)
        query_key('focus'); frame_until('closed-target-query',panel_visible)
        start=len(log); command('sendkey ret')
        # Synchronize input processing with a following dismissal, not a fixed sleep.
        command('sendkey esc'); wait('space: launcher dismissed',start)
        if b'space: command Focus Terminal 2' in log[start:]:
            raise AssertionError('closed terminal action remained available')
        if b'space: launcher focused' in log[start:]:
            raise AssertionError('closed target selected another window')
        # First Escape dismisses only the switcher; a second retains desktop exit.
        start=len(log); command('sendkey tab'); wait('space: launcher opened',start)
        start=len(log)
        command('sendkey esc'); wait('space: launcher dismissed',start)
        if b'space: compositor exited' in log[start:]:
            raise AssertionError('compositor exited unexpectedly')
        capture('dismissed')
        command('sendkey esc'); wait('space: compositor exited')
        serial.sendall(b'halt\n')
        print(f'PASS: PS/2 launcher selection/focus, search/edit, terminal input, pointer taskbar/topbar/resize, Escape and rendered pixels ({out})')
    finally:
        (out/'serial.log').write_bytes(log)
        if monitor:
            try: monitor.sendall(b'quit\n')
            except OSError: pass
            monitor.close()
        if serial: serial.close()
        try: qemu.wait(timeout=5)
        except subprocess.TimeoutExpired: qemu.kill(); qemu.wait()
        for path in [serial_path,monitor_path]:
            if path.exists(): path.unlink()
