"""QEMU input, serial output and screenshot evidence for the GUI checks."""

from contextlib import contextmanager
import hashlib
import json
import re
import socket
import struct
import subprocess
import time

READY = b'gui: calculator left, text editor right; click or Tab to focus, Escape closes focused app'
CLOSED = b'gui: both applications closed; stable session counters; returning to shell'


def connect(path):
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        channel = socket.socket(socket.AF_UNIX)
        try:
            channel.connect(str(path))
            channel.settimeout(0.1)
            return channel
        except OSError:
            channel.close()
            time.sleep(0.02)
    raise AssertionError(f'QEMU socket unavailable: {path}')


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


class WindowDriver:
    def __init__(self, out, report, oracle, data, serial, monitor):
        self.out = out
        self.report = report
        self.oracle = oracle
        self.data = data
        self.serial = serial
        self.monitor = monitor

    def wait(self, marker, start=0):
        deadline = time.monotonic() + 30
        while marker not in self.data[start:]:
            assert time.monotonic() < deadline, (marker, self.data[-3500:])
            try:
                chunk = self.serial.recv(65536)
                assert chunk, 'QEMU serial closed'
                self.data.extend(chunk)
            except socket.timeout:
                pass
            assert b'gui: native session unavailable or failed' not in self.data[start:], self.data[-3000:]
        (self.out / 'serial.log').write_bytes(self.data)

    def key(self, value):
        start = len(self.data)
        self.report['inputs'].append({'key': value, 'serial_offset': start})
        self.monitor.sendall(f'sendkey {value} 30\n'.encode())
        if value in ('ctrl-g', 'ctrl-o'):
            prefix = b'gui-window: mode '
            self.wait(prefix, start)
            self.wait(b'\n', self.data.index(prefix, start))
        elif value == 'esc':
            self.wait(b'gui: focused app closed, retired token refused', start)
        elif value == 'tab':
            self.wait(b'gui: focus ', start)
        else:
            code = {
                'ret': 10,
                'backspace': 8,
                'shift-8': 42,
                'ctrl-s': 19,
                'left': 129,
                'right': 130,
                'home': 132,
                'end': 133,
                'delete': 134,
            }.get(value)
            if code is None:
                code = ord(value)
            self.wait(f'gui: app rendered key {code}\n'.encode(), start)
        time.sleep(0.08)

    def move(self, x, y):
        layout = self.oracle.layout(self.data)
        count = max(layout['output_width'], layout['output_height']) // 100 + 3
        for _ in range(count):
            self.monitor.sendall(b'mouse_move -100 -100\n')
            time.sleep(0.02)
        while x or y:
            dx, dy = min(x, 100), min(y, 100)
            self.monitor.sendall(f'mouse_move {dx} {dy}\n'.encode())
            x -= dx
            y -= dy
            time.sleep(0.03)
        time.sleep(0.1)

    def focus(self, slot):
        layout = self.oracle.layout(self.data)
        left = layout['left' if slot == 0 else 'right']
        x, y = left + layout['width'] // 2, layout['top'] + 8 * layout['scale']
        self.move(x, y)
        start = len(self.data)
        self.monitor.sendall(b'mouse_button 1\n')
        self.wait(b'gui: pointer focused app ', start)
        self.monitor.sendall(b'mouse_button 0\n')
        self.report['inputs'].append({'pointer_focus': slot, 'x': x, 'y': y, 'layout': layout})
        # Park in unused background so the exact text oracle also detects any holes
        # left by incorrectly clearing the old cursor after client compositing.
        self.move(10, layout['output_height'] - 20)

    def shot(self, name, texts, focused):
        layout = self.oracle.layout(self.data)
        path = self.out / (name + '.ppm')
        self.oracle.capture_checked(self.monitor, path, layout, texts, focused)
        self.report['screenshots'].append(
            {
                'name': path.name,
                'sha256': sha(path),
                'layout': layout,
                'texts': texts,
                'focused': focused,
            }
        )
        return layout


def qemu_command(image, out):
    return [
        'qemu-system-x86_64', '-kernel', str(image), '-m', '512M', '-vga', 'std',
        '-display', 'none', '-no-reboot',
        '-serial', f'unix:{out}/serial.sock,server=on,wait=on',
        '-monitor', f'unix:{out}/monitor.sock,server=on,wait=off',
    ]


def stop_qemu(process, serial, monitor, qlog):
    for channel in (serial, monitor):
        if channel:
            channel.close()
    if process:
        process.terminate()
        try:
            process.wait(timeout=3)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
    qlog.close()


@contextmanager
def window_session(out, image, report, oracle):
    data = bytearray()
    serial = monitor = process = None
    qlog = (out / 'qemu.log').open('w')
    try:
        command = qemu_command(image, out)
        report['qemu'] = command
        process = subprocess.Popen(command, stdout=qlog, stderr=subprocess.STDOUT)
        serial = connect(out / 'serial.sock')
        monitor = connect(out / 'monitor.sock')
        yield WindowDriver(out, report, oracle, data, serial, monitor)
    except Exception as error:
        report['status'] = 'fail'
        report['error'] = repr(error)
        raise
    finally:
        (out / 'serial.log').write_bytes(data)
        (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
        stop_qemu(process, serial, monitor, qlog)


class Persistence:
    """One owned disk and evidence report shared across guest reboots."""

    def __init__(self, root, out, report, oracle, window_oracle, readable):
        self.out = out
        self.report = report
        self.oracle = oracle
        self.window = window_oracle
        self.readable = readable
        self.disk = out / 'owned-nvme.raw'
        with self.disk.open('xb') as file:
            file.truncate(64 * 1024 * 1024)
        report['disk_origin'] = 'New exclusively owned blank64MiB raw file; guest GUI writes all tested content'
        self.glyphs = {}
        for match in re.finditer(r'fb-font-set\(([^)]+)\)', (root / 'components/display/font.in').read_text()):
            try:
                values = [int(x.strip(), 0) for x in match.group(1).split(',')]
            except ValueError:
                continue
            if len(values) == 9:
                self.glyphs[values[0]] = values[1:]

    def disk_check(self, expected):
        metadata, actual = self.oracle.read_disk_file(self.disk, 'gui-note.txt')
        assert actual == expected, (actual, expected)
        self.report.setdefault('disk_files', []).append(metadata)
        data = self.disk.read_bytes()
        table = struct.unpack_from('<Q', data, 40)[0]
        start = table * 4096 + metadata['inode'] * 256
        return data[start : start + 256]


class Boot:
    def __init__(self, session, name, kernel):
        self.session = session
        self.path = session.out / name
        self.path.mkdir()
        self.log = bytearray()
        self.serial = None
        self.monitor = None
        self.focused = 0
        self.live = [True, True]
        self.receipt = {'name': name, 'kernel_sha256': sha(kernel), 'inputs': [], 'screenshots': []}
        session.report['boots'].append(self.receipt)
        self.qlog = (self.path / 'qemu.log').open('w')
        serial, monitor = self.path / 'serial.sock', self.path / 'monitor.sock'
        command = qemu_command(kernel, self.path) + [
            '-drive',
            f'file={session.disk},format=raw,if=none,id=owned,cache=writethrough',
            '-device',
            'nvme,drive=owned,serial=space-gui-persistence',
        ]
        self.receipt['command'] = command
        self.process = subprocess.Popen(command, stdout=self.qlog, stderr=subprocess.STDOUT)
        try:
            self.serial = connect(serial)
            self.monitor = connect(monitor)
            self.wait(b'space interactive shell')
            assert b'nvme: storage component ready' in self.log, 'refuse RAM fallback as persistence evidence'
        except Exception:
            self.close()
            raise

    def wait(self, marker, start=0):
        deadline = time.monotonic() + 30
        while marker not in self.log[start:]:
            if time.monotonic() > deadline:
                raise AssertionError((marker, self.log[-2500:]))
            try:
                data = self.serial.recv(65536)
                assert data, 'QEMU serial closed'
                self.log.extend(data)
            except socket.timeout:
                pass
        (self.path / 'serial.log').write_bytes(self.log)
        if marker != b'gui: native session unavailable or failed':
            assert b'gui: native session unavailable or failed' not in self.log, self.log[-2500:]

    def command(self, value, marker):
        if value == 'gui apps':
            self.focused = 0
            self.live = [True, True]
        start = len(self.log)
        self.receipt['inputs'].append({'serial': value, 'offset': start})
        self.serial.sendall(value.encode() + b'\n')
        self.wait(marker, start)

    def key(self, value):
        codes = {
            'ret': 10,
            'backspace': 8,
            'shift-8': 42,
            'shift-equal': 43,
            'ctrl-s': 19,
            'esc': 27,
            'tab': 9,
            'ctrl-g': 7,
            'ctrl-o': 15,
        }
        code = codes[value] if value in codes else ord(value)
        marker = f'gui: app rendered key {code}\n'.encode()
        if value == 'esc':
            marker = b'gui: focused app closed, retired token refused'
        if value == 'tab':
            marker = b'gui: focus '
        if value in ('ctrl-g', 'ctrl-o'):
            marker = b'gui-window: mode '
        start = len(self.log)
        self.receipt['inputs'].append({'qemu_key': value, 'offset': start})
        self.monitor.sendall(f'sendkey {value}\n'.encode())
        self.wait(marker, start)
        time.sleep(0.12)
        if value in ('ctrl-g', 'ctrl-o'):
            self.wait(b'\n', self.log.index(marker, start))
        if value == 'tab' and self.live[1 - self.focused]:
            self.focused = 1 - self.focused
        if value == 'esc':
            self.live[self.focused] = False
            self.focused = next((slot for slot in range(2) if self.live[slot]), -1)

    def editor_focus(self):
        self.focused = 1
        if self.session.readable:
            receipt = self.session.window.focus_pointer(self.monitor, self.wait, self.log, 1)
            self.receipt['inputs'].append({'pointer': receipt})
            return
        for _ in range(25):
            self.monitor.sendall(b'mouse_move -100 -100\n')
            time.sleep(0.02)
        for x, y in ((100, 80), (70, 8)):
            self.monitor.sendall(f'mouse_move {x} {y}\n'.encode())
            time.sleep(0.1)
        start = len(self.log)
        self.monitor.sendall(b'mouse_button 1\n')
        self.wait(b'gui: pointer focused app ', start)
        self.monitor.sendall(b'mouse_button 0\n')
        self.receipt['inputs'].append({'pointer': 'clamp0,0 then170,88 leftpress/release'})

    def pixels(self, name, texts):
        if self.session.readable:
            path = self.path / (name + '.ppm')
            layout = self.session.window.layout(self.log)
            self.session.window.capture_checked(self.monitor, path, layout, texts, self.focused)
            self.receipt['screenshots'].append(
                {'name': name, 'sha256': sha(path), 'expected': texts, 'layout': layout, 'focused': self.focused}
            )
            return
        path = self.path / (name + '.ppm')
        self.monitor.sendall(f'screendump {path}\n'.encode())
        deadline = time.monotonic() + 5
        while (not path.exists() or path.stat().st_size < 1920 * 1080 * 3 + 17) and time.monotonic() < deadline:
            time.sleep(0.02)
        header = path.read_bytes().split(b'\n', 3)
        assert header[:3] == [b'P6', b'1920 1080', b'255']
        rgb = header[3]
        for slot, text in enumerate(texts):
            left = 40 + slot * 120
            for y in range(79, 97):
                for x in range(left - 1, left + 65):
                    expected = bytes((0, 0, 128))
                    if text is not None and 80 <= y < 96 and left <= x < left + 64:
                        row, column = y - 80, x - left
                        line = text[row // 8].ljust(8)
                        bits = self.session.glyphs.get(ord(line[column // 8]), [0] * 8)[row % 8]
                        expected = b'\xff\xff\xff' if bits & (128 >> (column % 8)) else bytes((32, 32, 32))
                    actual = rgb[(y * 1920 + x) * 3 : (y * 1920 + x) * 3 + 3]
                    assert actual == expected, (name, slot, x, y, actual, expected)
        self.receipt['screenshots'].append({'name': name, 'sha256': sha(path), 'expected': texts})

    def close_both(self):
        start = len(self.log)
        self.key('esc')
        self.key('esc')
        self.wait(CLOSED, start)

    def close(self):
        (self.path / 'serial.log').write_bytes(self.log)
        stop_qemu(self.process, self.serial, self.monitor, self.qlog)
