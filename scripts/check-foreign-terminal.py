#!/usr/bin/env python3
"""Check Linux rev, wc or Windows Distinct Numbers through Space's PS/2 seat and framebuffer."""

import argparse
from pathlib import Path
import struct
import subprocess
import sys
import time

CELL_WIDTH = 10  # Mono advance at the 1920x1080 terminal profile's scale.


def cells(frame, row, count):
    y = 116 + row * 21
    result = []
    for col in range(count):
        x = 76 + col * CELL_WIDTH
        starts = [(line * 1920 + x) * 3 for line in range(y, y + 21)]
        result.append(b''.join(frame[i:i + CELL_WIDTH * 3] for i in starts))
    return result


def check(vm, out, args):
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

    if args.distinct:
        initial = ('3', 'spc', '2', 'spc', '2', 'spc', '4', 'backspace', '5', 'ret')
        restart = ('3', 'spc', '2', 'spc', '3', 'spc', '5', 'ret')
    elif args.wc:
        initial = ('1', 'spc', '2', '4', 'backspace', '5', 'ret', 'ctrl-d')
        restart = ('2', 'spc', '3', 'ret', '6', 'ret', 'ctrl-d')
    else:
        initial = ('a', 'b', 'd', 'backspace', 'c', 'ret', 'ctrl-d')
        restart = (*'fetch', 'ret', 'ctrl-d')
    wait(b'tty: ready')
    baseline = capture('ready')
    keys(initial[0], 'tab')
    wait(b'launcher opened')
    keys('x', 'esc')
    wait(b'launcher dismissed')
    # tty-session sizes the window for 80 columns plus seven prompt cells.
    right = 60 + (80 + 7) * CELL_WIDTH + 32
    minimize_dx = right - 41 - 960
    click(minimize_dx, -478)
    hidden = capture('minimized')
    assert len(set(cells(baseline, 0, 10))) > 1
    assert len(set(cells(hidden, 0, 10))) == 1, 'terminal did not minimize'
    keys('z', 'ctrl-d')
    click(-minimize_dx, 1003)  # Restore from the taskbar.
    keys(*initial[1:])
    wait(b'tty: exit 0')
    first = capture('exited')
    keys('ret')
    wait(b'tty: ready', 2)
    keys(*restart)
    wait(b'tty: exit 0', 2)
    second = capture('restarted')
    assert cells(first, 2, 35) == cells(second, 6 if args.wc else 5, 35)
    blank = cells(baseline, 4, 1)[0]
    if args.wc:
        # Use echoed digits as glyph references for the three right-aligned counts.
        one, space, two, five, end = cells(first, 0, 5)
        again, gap, three, tail = cells(second, 3, 4)
        six, last = cells(second, 4, 2)
        assert len({one, two, three, five, six, blank}) == 6 and again == two
        assert space == end == gap == tail == last == blank
        for frame, row, counts in [(first, 1, (one, two, five)), (second, 5, (two, three, six))]:
            lines, words, size = counts
            assert cells(frame, row, 24) == [blank]*6 + [lines] + [blank]*7 + [words] + [blank]*7 + [size, blank]
        print('PASS: Linux wc focus, line/word/byte counts, EOF and fresh totals after relaunch')
        return
    if args.distinct:
        # Echoes provide glyphs for 2 and 3. Reusing 2 and 5 requires fresh BSS.
        three, space, two, _, repeated, _, five, last = cells(first, 0, 8)
        assert len({three, two, five, blank}) == 4 and repeated == two and space == last == blank
        assert cells(first, 1, 2) == [two, blank]
        assert cells(second, 3, 8) == [three, blank, two, blank, three, blank, five, blank]
        assert cells(second, 4, 2) == [three, blank]
        print('PASS: Windows terminal focus, distinct counts 2 and 3, clean exit and relaunch')
        return
    for frame, row, n in [(first, 0, 3), (second, 3, 5)]:
        echo = cells(frame, row, n + 1)
        assert len(set(echo)) == n + 1 and echo[-1] == blank
        assert cells(frame, row + 1, n) == echo[:-1][::-1], 'missing reversed guest output'
    print('PASS: Linux terminal focus, line editing, reversed framebuffer output and relaunch')


def check_refusals(image, out):
    packed = image.read_bytes()
    table, = struct.unpack_from('<Q', packed, 0xF00)
    record = table - 0x100000 + 16
    kind, address, size, flags = struct.unpack_from('<4Q', packed, record)
    base = address - 0x100000
    assert (kind, flags) == (47, 0) and packed[base:base+size] == args.distinct.read_bytes()
    opt = base + struct.unpack_from('<I', packed, base + 60)[0] + 24
    sec = opt + 240
    for name, pos, value in [('grant', record + 24, 1), ('truncated', record + 16, size - 1),
                             ('entry-in-data', opt + 16, 0x2000), ('wx', sec + 36, 0xe0000020),
                             ('overlap', sec + 52, 0x1000), ('iat', opt + 208, 0x1000),
                             ('unknown', packed.index(b'GetStdHandle', base, base + size), 0)]:
        bad = bytearray(packed)
        struct.pack_into('<I', bad, pos, value)
        path = out / (name + '.bin')
        path.write_bytes(bad)
        log = out / (name + '.log')
        log.unlink(missing_ok=True)
        with subprocess.Popen(['qemu-system-x86_64', '-kernel', path, '-m', '512M', '-no-reboot',
                               '-display', 'none', '-monitor', 'none', '-serial', f'file:{log}']) as vm:
            try:
                for _ in range(100):
                    if log.exists() and b'windows: invalid PE or adapter' in log.read_bytes():
                        break
                    time.sleep(.05)
                else:
                    raise AssertionError(name)
                assert b'tty: ready' not in log.read_bytes()
            finally:
                vm.terminate()
    print('PASS: PE authority, bounds, section, entry and import refusals')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--kernel', type=Path, required=True)
    program = parser.add_mutually_exclusive_group(required=True)
    program.add_argument('--rev', type=Path)
    program.add_argument('--wc', type=Path)
    program.add_argument('--distinct', type=Path)
    parser.add_argument('--build-dir', type=Path, required=True)
    args = parser.parse_args()
    out = args.build_dir.resolve()
    out.mkdir(parents=True, exist_ok=True)
    image = out / 'terminal.bin'
    records = [f'46:{args.rev or args.wc}']
    if args.distinct:
        adapter = out / 'stdio.bin'
        subprocess.run(['nasm', '-DSTD_HANDLES', '-f', 'bin',
                        Path(__file__).resolve().parents[1] / 'services/windows-console.asm',
                        '-o', adapter], check=True)
        records = [f'47:{args.distinct}', f'48:{adapter}']
    subprocess.run([sys.executable, Path(__file__).with_name('pack-sci-image.py'),
                    args.kernel, image, *records], check=True)
    if args.distinct:
        check_refusals(image, out)
    (out / 'serial.log').unlink(missing_ok=True)
    with subprocess.Popen(['qemu-system-x86_64', '-kernel', image, '-m', '512M', '-no-reboot',
                           '-display', 'none', '-monitor', 'stdio', '-serial', f'file:{out}/serial.log'],
                          stdin=subprocess.PIPE, stdout=subprocess.DEVNULL) as vm:
        try:
            check(vm, out, args)
        finally:
            vm.terminate()
