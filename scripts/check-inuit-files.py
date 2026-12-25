#!/usr/bin/env python3
"""Compare Files toolbar pixels with Inuit and exercise Read, Edit and Open in both shells."""

import argparse
import json
from pathlib import Path
import runpy
import socket
import subprocess
import tempfile
import time

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
shells = runpy.run_path(str(ROOT / 'scripts/check-desktop-shells.py'))


def reference(inuit, out, title, width, selected):
    template = {'Read': 'files-open', 'Open': 'files-open', 'Edit': 'files-edit'}.get(title, 'keycap')
    height = 20 if template == 'keycap' else 26
    view = ROOT / f'components/desktop/{template}.generated.in'
    ir = out / f'{template}.json'
    ir.write_text(json.loads(view.read_bytes().split(b' = ', 1)[1]))
    state = f'{title}-{int(selected)}'
    context = out / f'{state}.json'
    bindings = dict(title=title, selected=selected) if template == 'keycap' else dict(label=title)
    context.write_text(json.dumps(bindings))
    snap = out / f'inuit-{state}.png'
    subprocess.run([inuit, 'render', ir, '--context', context, '--width', str(width), '--height', str(height),
                    '--scale', '1', '--font', ROOT / 'assets/fonts/SpaceGeist.ttf', '--snap', snap],
                   check=True)
    with Image.open(snap) as image:
        if image.size != (width, height):
            raise ValueError(f'{snap}: unexpected size {image.size}')
        return image.convert('RGB')


def exercise(serial, monitor, out, refs, ppm):
    def wait(marker):
        buf = ['']
        try:
            shells['wait_for'](serial, buf, marker, timeout=35)
            for line in buf[0].splitlines():
                if line.startswith('window: CPL3 activation '):
                    raise RuntimeError(f'{line} while waiting for {marker!r}')
        finally:
            with (out / 'serial.log').open('a') as log:
                log.write(buf[0])

    def mouse(command, marker='desktop-sci: frame done'):
        shells['mon_cmd'](monitor, command)
        wait(marker)

    def capture(name):
        return shells['capture'](monitor, ppm, out / f'{shell}-{name}.png')

    def compare(frame, state, key, left, top, selected=False):
        ref = refs[key, selected]
        actual = Image.frombytes('RGB', ref.size, frame.region(left, top, *ref.size))
        actual.save(out / f'{shell}-{state}-{key.lower()}.png')
        expected = ref.copy()
        background = frame.getpixel((left - 2, top))
        fill = ref.getpixel((5, 0))
        for i in (*range(4), *range(ref.width - 4, ref.width)):
            for j in (*range(4), *range(ref.height - 4, ref.height)):
                coverage = (255 - ref.getpixel((i, j))[0]) / (255 - fill[0])
                expected.putpixel((i, j), tuple(int(bg + coverage * (fg - bg) + .5)
                                                 for bg, fg in zip(background, fill)))
        diff = [(i, j) for i in range(ref.width) for j in range(ref.height)
                if actual.getpixel((i, j)) != expected.getpixel((i, j))]
        if diff:
            pt = diff[0]
            errors.append(f'{shell} {state} {key}: {len(diff)} mismatches; first at {pt}: '
                          f'{actual.getpixel(pt)} vs expected {expected.getpixel(pt)}')

    def move_to_label(target):
        nonlocal px, py
        while (px, py) != (target, y + 10):
            dx = max(-400, min(400, target - px))
            dy = max(-400, min(400, y + 10 - py))
            mouse(f'mouse_move {dx} {dy}')
            px, py = px + dx, py + dy

    wait('space> ')
    errors = []
    # Default 1920x1080 Files window right edge and top, before opening the editor.
    for shell, search, right, top in [('orbit', b'\x0fREADME.md\r', 1100, 440),
                                      ('alpenglowed', b'/README.md\r', 1906, 46)]:
        serial.sendall(f'desktop {shell}\n'.encode())
        wait('desktop-sci: frame ready')
        serial.sendall(search)
        wait('focus=Files ws=0 placement=0 selected=1')
        # One pixel border, 32px header, then window-files.in files-actions.
        x, y = right - 1 - 224 + 52, top + 33 + 16 + 3
        px, py = 960, 540
        positions = {'Enter': x, 'Ctrl': x - 118, 'R': x - 83}
        for state, lit in [('idle', ()), ('held', ('Ctrl',)), ('release', ()),
                           ('read', ('Ctrl', 'R')), ('hover', ('Enter',)),
                           ('leave', ()), ('return', ('Enter',))]:
            if state == 'held':
                shells['mon_cmd'](monitor, 'sendkey ctrl 2000')
            elif state in ('read', 'hover'):
                # Keep the pointer over the label and clear of every keycap.
                move_to_label(x - 140 if state == 'read' else x - 32)
            elif state == 'leave':
                mouse('mouse_move 0 48')
            elif state == 'return':
                mouse('mouse_move 0 -48')
            deadline = time.monotonic() + 10
            while True:
                frame = capture(state)
                if all(frame.getpixel((left + 5, y + 5)) == refs[key, key in lit].getpixel((5, 5))
                       for key, left in positions.items()):
                    break
                if time.monotonic() >= deadline:
                    raise AssertionError(f'{shell}: {state} shortcut highlights did not settle')
            for key, left in positions.items():
                compare(frame, state, key, left, y, key in lit)
            if state == 'idle':
                compare(frame, state, 'Edit', x - 52, y - 3)
                compare(frame, state, 'Read', x - 160, y - 3)
        mouse('mouse_button 1', 'focus=Text Editor ws=0 placement=0 modified=0 bytes=89 ')
        mouse('mouse_button 0')
        capture('editor')
        print(f'{shell}: clicked Edit on README.md, Text Editor focused with 89 unmodified bytes')
        # Alpenglowed retains the last command when Tab reopens the bar.
        serial.sendall(search if shell == 'orbit' else b'\t\r')
        wait('focus=Files ws=0 placement=0 selected=1')
        shells['mon_cmd'](monitor, 'sendkey ctrl-r')
        wait('focus=Reader ws=0 placement=0 read=89 ')
        capture('reader')
        serial.sendall(b'\x11')
        wait('space> ')
        # Start with the original window geometry and switch the same button
        # between binary and editable selections before clicking it.
        for action, marker in [('Read', 'read=89 scroll=0'), ('Open', 'hex=0 bytes=40')]:
            serial.sendall(f'desktop {shell}\n'.encode())
            wait('desktop-sci: frame ready')
            serial.sendall(search)
            wait('focus=Files ws=0 placement=0 selected=1')
            px, py = 960, 540
            shells['mon_cmd'](monitor, 'sendkey up')
            wait('focus=Files ws=0 placement=0 selected=0')
            deadline = time.monotonic() + 10
            while True:
                frame = capture('binary')
                if frame.getpixel((x + 5, y + 5)) == refs['Enter', False].getpixel((5, 5)):
                    break
                if time.monotonic() >= deadline:
                    raise AssertionError(f'{shell}: binary toolbar did not settle')
            compare(frame, 'binary', 'Open', x - 52, y - 3)
            if action == 'Read':
                shells['mon_cmd'](monitor, 'sendkey down')
                wait('focus=Files ws=0 placement=0 selected=1')
                frame = capture('restored')
                compare(frame, 'restored', 'Edit', x - 52, y - 3)
                compare(frame, 'restored', 'Read', x - 160, y - 3)
            move_to_label(x - 140 if action == 'Read' else x - 32)
            mouse('mouse_button 1', marker)
            mouse('mouse_button 0')
            serial.sendall(b'\x11')
            wait('space> ')
    if errors:
        raise AssertionError('\n'.join(errors))
    print('PASS: Files toolbar matches Inuit in both shells; Edit, Read, Ctrl+R and Open dispatched')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--image', required=True, type=Path)
    parser.add_argument('--inuit', required=True)
    parser.add_argument('--out-dir', required=True, type=Path)
    args = parser.parse_args()
    out = args.out_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    refs = {(key, selected): reference(args.inuit, out, key, width, selected)
            for key, width in [('Enter', 44), ('Ctrl', 32), ('R', 20)] for selected in (False, True)}
    for title, width in [('Read', 38), ('Edit', 48), ('Open', 48)]:
        refs[title, False] = reference(args.inuit, out, title, width, False)
    (out / 'serial.log').write_text('')
    with tempfile.TemporaryDirectory() as tmp, socket.socket(socket.AF_UNIX) as serial, \
            socket.socket(socket.AF_UNIX) as monitor:
        proc = subprocess.Popen(['qemu-system-x86_64', '-kernel', args.image.resolve(), '-m', '512M',
                                 '-display', 'none', '-vga', 'std', '-no-reboot',
                                 '-serial', 'unix:serial,server=on,wait=on',
                                 '-monitor', 'unix:monitor,server=on,wait=off'], cwd=tmp)
        try:
            for sock, name in [(serial, 'serial'), (monitor, 'monitor')]:
                path = Path(tmp) / name
                deadline = time.monotonic() + 10
                while not path.exists() and proc.poll() is None and time.monotonic() < deadline:
                    time.sleep(.05)
                sock.connect(str(path))
            exercise(serial, monitor, out, refs, Path(tmp) / 'frame.ppm')
        finally:
            proc.kill()
            proc.wait()


if __name__ == '__main__':
    main()
