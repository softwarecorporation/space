#!/usr/bin/env python3
"""Compare stock QEMU's GPU-only scanout with VGA on the same packed image."""
import argparse
from pathlib import Path
import runpy
import socket
import subprocess
import time

shells = runpy.run_path(str(Path(__file__).with_name('check-desktop-shells.py')))
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--image', required=True)
parser.add_argument('--out-dir', type=Path, required=True)
args = parser.parse_args()


def check_damage(before, after, x, y, width, height):
    assert before.rgb != after.rgb, 'no change on scanout'
    for row in range(before.h):
        start = row * before.w * 3
        end = start + before.w * 3
        if y <= row < y + height:
            assert before.rgb[start:start + x * 3] == after.rgb[start:start + x * 3], row
            start += (x + width) * 3
        assert before.rgb[start:end] == after.rgb[start:end], row


def exercise(backend):
    out = args.out_dir.resolve() / backend
    out.mkdir(parents=True, exist_ok=True)
    trace = out / 'gpu.trace'
    display = ['-vga', 'std'] if backend == 'vga' else [
        '-vga', 'none', '-device', 'virtio-gpu-pci', '-trace', f'enable=virtio_gpu_*,file={trace}']
    cmd = ['qemu-system-x86_64', '-kernel', args.image, '-m', '512M', '-no-reboot',
           '-display', 'none', '-rtc', 'base=2023-12-15T12:00:00', *display,
           '-serial', f'unix:{out}/serial,server=on,wait=on',
           '-monitor', f'unix:{out}/monitor,server=on,wait=off']
    log = []
    with socket.socket(socket.AF_UNIX) as serial, socket.socket(socket.AF_UNIX) as mon, \
            (out / 'qemu.log').open('w') as errors, subprocess.Popen(cmd, stderr=errors) as proc:
        try:
            for sock, name in [(serial, 'serial'), (mon, 'monitor')]:
                deadline = time.monotonic() + 10
                while True:
                    try:
                        sock.connect(str(out / name))
                        break
                    except (FileNotFoundError, ConnectionRefusedError):
                        if proc.poll() is not None or time.monotonic() > deadline:
                            raise RuntimeError((out / 'qemu.log').read_text())
                        time.sleep(.05)

            def send(data, marker):
                serial.sendall(data)
                buf = ['']
                try:
                    shells['wait_for'](serial, buf, marker)
                finally:
                    log.append(buf[0])

            def move(command):
                shells['mon_cmd'](mon, command)

            def shot(name):
                frame = shells['capture'](mon, out / 'frame.ppm', out / (name + '.png'))
                assert frame.size == (1920, 1080), frame.size
                return frame

            send(b'', 'space> ')
            send(b'desktop\n', 'space: compositor frame ready')
            first = shot('classic')
            move('mouse_move 72 35')
            moved = shot('cursor')
            # Old and new 24x24 cursor footprints plus their swept area.
            check_damage(first, moved, 958, 538, 96, 59)
            move('mouse_move -72 -35')
            assert shot('restored').rgb == first.rgb, 'cursor left stale pixels'
            move('mouse_move -400 -240')
            move('mouse_move -160 -240')
            before_drag = shot('before-drag')
            move('mouse_button 1')
            move('mouse_move 58 32')
            move('mouse_button 0')
            dragged = shot('dragged')
            assert dragged.getpixel((45, 60)) == first.getpixel((10, 60)) != first.getpixel((45, 60))
            check_damage(before_drag, dragged, 32, 48, 986, 1016)
            send(b'\x1b', 'space: compositor exited')
            send(b'desktop orbit\n', 'desktop-sci: frame ready')
            orbit = shot('orbit')
            shells['check_top_bar'](orbit)
            move('mouse_move 72 35')
            updated = shot('orbit-moved')
            assert updated.getpixel((1034, 580)) == (255, 255, 255)
            send(b'\x11', 'desktop-sci: exited')
            send(b'desktop orbit host-pointer\n', 'desktop-sci: frame ready')
            host = shot('host-pointer')
            assert host.region(960, 540, 16, 18) == updated.region(960, 540, 16, 18) != orbit.region(960, 540, 16, 18)
            send(b'\x11', 'desktop-sci: exited')
        finally:
            proc.terminate()
            (out / 'serial.log').write_text(''.join(log))
    if backend == 'gpu':
        assert 'virtio-gpu VERSION_1 controlq ready' in log[0]
        events = trace.read_text()
        for event in ['get_display_info', 'res_create_2d', 'res_back_attach',
                      'set_scanout id 0, res 0x1', 'res_xfer_toh_2d',
                      'res_flush res 0x1, w 1920, h 1080, x 0, y 0']:
            assert 'virtio_gpu_cmd_' + event in events, events[:1200]
        assert 'res_create_3d' not in events
        assert 'res_flush res 0x1, w 96, h 59, x 958, y 538' in events, events[:1600]
        assert 'res_flush res 0x1, w 986, h 1016, x 32, y 48' in events, events[:1600]
        assert 'res_flush res 0x1, w 86, h 52, x 960, y 540' in events, events[-800:]
    return first.rgb, dragged.rgb, orbit.region(0, 40, 1920, 1040)


gpu = exercise('gpu')
vga = exercise('vga')
assert gpu == vga, 'GPU and VGA disagree outside the SCI clock bar'
print('PASS: VirtIO GPU 2D commands, bounded cursor damage, drag, SCI pointer modes and VGA parity')
