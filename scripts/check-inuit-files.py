#!/usr/bin/env python3
"""Compare the live Files Enter keycap with Inuit and click Edit in both shells."""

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


def reference(inuit, out, state):
    view = ROOT / 'components/desktop/keycap.generated.in'
    ir = out / 'keycap.json'
    ir.write_text(json.loads(view.read_bytes().split(b' = ', 1)[1]))
    context = out / f'{state}.json'
    context.write_text(json.dumps(dict(title='Enter', selected=state == 'hover')))
    snap = out / f'inuit-{state}.png'
    subprocess.run([inuit, 'render', ir, '--context', context, '--width', '44', '--height', '20',
                    '--scale', '1', '--font', ROOT / 'assets/fonts/SpaceGeist.ttf', '--snap', snap],
                   check=True)
    with Image.open(snap) as image:
        if image.size != (44, 20):
            raise ValueError(f'{snap}: unexpected size {image.size}')
        return image.convert('RGB')


def exercise(serial, monitor, out, refs, ppm):
    def wait(marker):
        buf = ['']
        try:
            shells['wait_for'](serial, buf, marker, timeout=35)
        finally:
            with (out / 'serial.log').open('a') as log:
                log.write(buf[0])

    def mouse(command, marker='desktop-sci: frame done'):
        shells['mon_cmd'](monitor, command)
        wait(marker)

    def capture(name):
        return shells['capture'](monitor, ppm, out / f'{shell}-{name}.png')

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
        for state in ('idle', 'hover', 'leave', 'return'):
            ref = refs['hover' if state in ('hover', 'return') else 'idle']
            if state == 'hover':
                # Hover the label, leaving the entire keycap clear of the cursor.
                while (px, py) != (x - 32, y + 10):
                    dx = max(-400, min(400, x - 32 - px))
                    dy = max(-400, min(400, y + 10 - py))
                    mouse(f'mouse_move {dx} {dy}')
                    px, py = px + dx, py + dy
            elif state == 'leave':
                mouse('mouse_move 0 48')
            elif state == 'return':
                mouse('mouse_move 0 -48')
            deadline = time.monotonic() + 10
            while True:
                frame = capture(state)
                if frame.getpixel((x + 5, y + 5)) == ref.getpixel((5, 5)) or time.monotonic() >= deadline:
                    break
            actual = Image.frombytes('RGB', ref.size, frame.region(x, y, *ref.size))
            actual.save(out / f'{shell}-{state}-enter.png')
            expected = ref.copy()
            background = frame.getpixel((x - 2, y))
            fill = ref.getpixel((5, 0))
            for i in (*range(4), *range(40, 44)):
                for j in (*range(4), *range(16, 20)):
                    coverage = (255 - ref.getpixel((i, j))[0]) / (255 - fill[0])
                    expected.putpixel((i, j), tuple(int(bg + coverage * (fg - bg) + .5)
                                                     for bg, fg in zip(background, fill)))
            diff = [(i, j) for i in range(44) for j in range(20)
                    if actual.getpixel((i, j)) != expected.getpixel((i, j))]
            if diff:
                pt = diff[0]
                errors.append(f'{shell} {state}: {len(diff)} mismatches; first at {pt}: '
                              f'{actual.getpixel(pt)} vs expected {expected.getpixel(pt)}')
        mouse('mouse_button 1', 'focus=Text Editor ws=0 placement=0 modified=0 bytes=89 ')
        mouse('mouse_button 0')
        capture('editor')
        print(f'{shell}: clicked Edit on README.md, Text Editor focused with 89 unmodified bytes')
        serial.sendall(b'\x11')
        wait('space> ')
    if errors:
        raise AssertionError('\n'.join(errors))
    print('PASS: Orbit and Alpenglowed Files Enter pixels match Inuit through hover, leave and return')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--image', required=True, type=Path)
    parser.add_argument('--inuit', required=True)
    parser.add_argument('--out-dir', required=True, type=Path)
    args = parser.parse_args()
    out = args.out_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    refs = {state: reference(args.inuit, out, state) for state in ('idle', 'hover')}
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
