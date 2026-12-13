#!/usr/bin/env python3
"""Check upstream rev through Space's PS/2 seat and 1920x1080 framebuffer."""

import argparse
from pathlib import Path
import subprocess
import sys
import time


def cells(frame, row, count):
    # Each 18x21 cell includes the gap after the glyph.
    y = 116 + row * 21
    result = []
    for col in range(count):
        x = 76 + col * 18
        starts = [(line * 1920 + x) * 3 for line in range(y, y + 21)]
        result.append(b''.join(frame[i:i + 54] for i in starts))
    return result


def check(vm, out):
    log = out / 'serial.log'

    def wait(marker, count=1):
        for _ in range(200):
            if log.exists() and log.read_bytes().count(marker) >= count:
                return
            time.sleep(.05)
        raise AssertionError((marker, log.read_text()))

    def command(cmd, delay=.12):
        vm.stdin.write((cmd + '\n').encode())
        vm.stdin.flush()
        time.sleep(delay)

    def capture(name):
        path = out / (name + '.ppm')
        path.unlink(missing_ok=True)
        command(f'screendump {path}', .3)
        magic, size, depth, data = path.read_bytes().split(b'\n', 3)
        assert (magic, size, depth, len(data)) == (b'P6', b'1920 1080', b'255', 1920*1080*3)
        return data

    def click(dx, dy):
        while dx or dy:
            x, y = (max(-100, min(100, value)) for value in (dx, dy))
            command(f'mouse_move {x} {y}', .04)
            dx -= x
            dy -= y
        command('mouse_button 1')
        command('mouse_button 0', .4)

    def keys(*names):
        for key in names:
            command(f'sendkey {key} 40')

    wait(b'linux: ready')
    baseline = capture('ready')
    keys('a', 'tab')
    wait(b'launcher opened')
    keys('x', 'esc')
    wait(b'launcher dismissed')
    click(657, -478)  # Minimize from the center of the screen.
    hidden = capture('minimized')
    assert len(set(cells(baseline, 0, 10))) > 1
    assert len(set(cells(hidden, 0, 10))) == 1, 'terminal did not minimize'
    keys('z', 'ctrl-d')
    click(-657, 1003)  # Restore from the taskbar.
    keys('b', 'd', 'backspace', 'c', 'ret', 'ctrl-d')
    wait(b'linux: exit 0')
    first = capture('exited')
    keys('ret')
    wait(b'linux: ready', 2)
    keys(*'fetch', 'ret', 'ctrl-d')
    wait(b'linux: exit 0', 2)
    second = capture('restarted')
    for frame, row, n in [(first, 0, 3), (second, 3, 5)]:
        echo = cells(frame, row, n + 1)
        assert len(set(echo)) == n + 1 and echo[-1] == cells(baseline, 4, 1)[0]
        assert cells(frame, row + 1, n) == echo[:-1][::-1], 'missing reversed guest output'
    assert cells(first, 2, 35) == cells(second, 5, 35)
    print('PASS: Linux terminal focus, line editing, reversed framebuffer output and relaunch')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kernel', type=Path, required=True)
    parser.add_argument('--rev', type=Path, required=True)
    parser.add_argument('--build-dir', type=Path, required=True)
    args = parser.parse_args()
    out = args.build_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    image = out / 'rev.bin'
    subprocess.run([sys.executable, Path(__file__).with_name('pack-sci-image.py'),
                    args.kernel, image, f'46:{args.rev}'], check=True)
    (out / 'serial.log').unlink(missing_ok=True)
    with subprocess.Popen(['qemu-system-x86_64', '-kernel', image, '-m', '512M', '-no-reboot',
                           '-display', 'none', '-monitor', 'stdio', '-serial', f'file:{out}/serial.log'],
                          stdin=subprocess.PIPE, stdout=subprocess.DEVNULL) as vm:
        try:
            check(vm, out)
        finally:
            vm.terminate()
