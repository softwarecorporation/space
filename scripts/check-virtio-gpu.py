#!/usr/bin/env python3
"""Compare QEMU VirtIO transfers, SVGA II device fills and VGA on one image."""
import argparse
from pathlib import Path
import re
import runpy
import socket
import subprocess
import sys
import time

shells = runpy.run_path(str(Path(__file__).with_name('check-desktop-shells.py')))
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--image', required=True)
parser.add_argument('--in', dest='compiler', help='Also pack and run the SCI fill boundary probe')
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


def probe_image(out):
    root = Path(__file__).resolve().parents[1]
    build = Path(args.image).parent
    sci = out / 'probe.sci'
    image = out / 'probe.bin'
    subprocess.run([args.compiler, 'compile', '--path', root / 'fixtures/svga-fill.in', '--entry',
                    'app-desktop-entry', '--target', 'native', '--target-triple', 'x86_64-unknown-none',
                    '--emit', 'sci', '--base', '0x6C000000', '--out', sci], check=True)
    subprocess.run([sys.executable, root / 'scripts/pack-sci-image.py', build / 'kernel-standard.bin',
                    image, f'7:{build}/libspace.sci', f'14:{build}/appapi.sci', f'49:{sci}'], check=True)
    return image


def exercise(backend):
    out = args.out_dir.resolve() / backend
    out.mkdir(parents=True, exist_ok=True)
    trace = out / 'gpu.trace'
    if backend == 'gpu':
        display = ['-vga', 'none', '-device', 'virtio-gpu-pci', '-trace', f'enable=virtio_gpu_*,file={trace}']
    else:
        display = ['-vga', 'std' if backend == 'vga' else 'vmware']
    image = probe_image(out) if backend == 'probe' else args.image
    cmd = ['qemu-system-x86_64', '-kernel', image, '-m', '512M', '-no-reboot',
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

            def monitor(command=None):
                if command:
                    mon.sendall((command + '\n').encode())
                mon.settimeout(3)
                reply = b''
                while not reply.endswith(b'(qemu) '):
                    chunk = mon.recv(8192)
                    assert chunk, command
                    reply += chunk
                return reply.decode().partition('\n')[2]  # discard command echo

            monitor()  # initial prompt

            def move(command):
                monitor(command)
                time.sleep(.35)

            def fills():
                send(b'fb\n', 'space> ')
                return int(re.search(r'completed fills=(\d+)', log[-1])[1])

            def shot(name):
                ppm = out / 'frame.ppm'
                ppm.unlink(missing_ok=True)
                monitor(f'screendump {ppm}')
                frame = shells['Frame'](*shells['load_ppm'](ppm))
                assert frame.size == (1920, 1080), frame.size
                shells['save_png'](out / (name + '.png'), frame.w, frame.h, frame.rgb)
                return frame

            send(b'', 'space> ')
            if backend in ('svga', 'probe'):
                assert 'SVGA II FIFO ready' in log[0], log[0][-600:]
                shot('mode')  # headless QEMU applies the mode on refresh
                if backend == 'probe':
                    send(b'desktop orbit\n', 'space> ')
                    assert 'PASS: bounds, target, mixed writes, wrap' in log[-1], log[-1]
                    assert fills() == 2801
                    mixed = shot('mixed')
                    assert mixed.getpixel((1919, 1079)) == (171, 205, 239)
                    assert mixed.getpixel((1918, 1079)) == (69, 103, 137)
                    print('PASS: SCI target and bounds denial, CPU/device ordering and FIFO wrap')
                    return
                pci = monitor('info pci').split('15ad:0405', 1)[1]
                io = int(re.search(r'BAR0: .*?at (0x\w+)', pci)[1], 16)
                fifo = int(re.search(r'BAR2: .*?at (0x\w+)', pci)[1], 16)
                send(b'fb test\n', 'space> ')
                assert fills() == 8
                bars = shot('bars')
                # Read the actual consumed FIFO: header, stride probe, eight
                # RECT_FILL packets, then a distinct UPDATE (no drawing).
                dump = monitor(f'xp /63wx {fifo:#x}')
                words = [int(n, 16) for n in re.findall(r'0x([0-9a-f]{8})\b', dump)]
                assert words[:4] == [16, 65536, 252, 252], dump
                assert words[4] == 2 and words[6:10] == [0, 1, 1, 1]
                colors = [0xff0000, 0xff00, 0xff, 0xffff, 0xff00ff, 0xffff00, 0x808080, 0xffffff]
                for i, color in enumerate(colors):
                    start = 10 + i * 6
                    assert words[start:start + 6] == [2, color, i * 240, 0, 240, 1080], dump
                    assert bars.region(i * 240, 0, 240, 1080) == color.to_bytes(3, 'big') * (240 * 1080)
                assert words[58:] == [1, 0, 0, 1920, 1080], dump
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
            send(b'\x1b', 'space> ')
            assert 'space: compositor exited' in log[-1]
            if backend == 'svga':
                before = fills()
            send(b'desktop orbit\n', 'desktop-sci: frame ready')
            orbit = shot('orbit')
            shells['check_top_bar'](orbit)
            move('mouse_move 72 35')
            updated = shot('orbit-moved')
            assert updated.getpixel((1034, 580)) == (255, 255, 255)
            send(b'\x11', 'space> ')
            assert 'desktop-sci: exited' in log[-1]
            if backend == 'svga':
                completed = fills()
                assert completed > before, 'Orbit did not use device drawing'
                # Stop QEMU FIFO consumption. The next fill cannot complete;
                # the guest must reset the FIFO and redraw in software.
                monitor(f'o /w {io:#x} 20')
                monitor(f'o /w {io+1:#x} 0')
                send(b'fb test\n', 'space> ')
                assert 'FIFO failure, software drawing' in log[-1], log[-1]
                assert fills() == completed and shot('fallback').rgb == bars.rgb
            send(b'desktop orbit host-pointer\n', 'desktop-sci: frame ready')
            host = shot('host-pointer')
            assert host.region(960, 540, 16, 18) == updated.region(960, 540, 16, 18) != orbit.region(960, 540, 16, 18)
            send(b'\x11', 'space> ')
            assert 'desktop-sci: exited' in log[-1]
            if backend == 'svga':
                assert fills() == completed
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
    return first.rgb, dragged.rgb, orbit.region(0, 40, 1920, 1040), host.region(0, 40, 1920, 1040)


if args.compiler:
    exercise('probe')
svga = exercise('svga')
gpu = exercise('gpu')
vga = exercise('vga')
assert svga == vga, 'SVGA II and VGA disagree outside the SCI clock bar'
print('PASS: SVGA II consumed RECT_FILL, exact bars, mixed SCI drawing and stopped FIFO fallback')
assert gpu == vga, 'GPU and VGA disagree outside the SCI clock bar'
print('PASS: VirtIO GPU 2D commands, bounded cursor damage, drag, SCI pointer modes and VGA parity')
