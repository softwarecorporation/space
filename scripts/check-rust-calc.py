#!/usr/bin/env python3
"""Run the lab's Rust calculator mode in QEMU.

The standard image carries a Rust calculator library and a guest that asks it to
evaluate the inputs of the lab's calculator scenario. The guest's lines must equal
the native calculator's lines for the same inputs and the lines of a host Cargo
build of the same Rust program. Without the library the guest must be refused
before a domain is mapped. The minimal image has neither the guest, its library
nor a shell command for it, and must load nothing.
"""
import argparse
from datetime import datetime, timezone
import hashlib
import json
from pathlib import Path
import socket
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
INPUTS = [b'2+3*4', b'(18-6)/4', b'7/0']
EXPECTED = [b'calc: 2+3*4 = 14 (0x000000000000000e)',
            b'calc: (18-6)/4 = 3 (0x0000000000000003)',
            b'calc: divide by zero']
ORACLE = ROOT / 'components/guests/calc-oracle/Cargo.toml'
LIBRARY_KIND = 79
GUEST_KIND = 80
IMAGE_BASE = 0x100000
BOOT_MAGIC = 0x5350414345424F4F
HANDOFF_OFFSET = 0xF00
TIMEOUT = 20


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def boot_kinds(image):
    """The boot record kinds of a packed image, read from its boot table."""
    data = image.read_bytes()
    table = int.from_bytes(data[HANDOFF_OFFSET:HANDOFF_OFFSET + 8], 'little') - IMAGE_BASE
    if table < 0 or table + 16 > len(data) or int.from_bytes(data[table:table + 8], 'little') != BOOT_MAGIC:
        raise RuntimeError(f'{image.name}: boot table not found')
    count = int.from_bytes(data[table + 8:table + 16], 'little')
    if table + 16 + count * 32 > len(data):
        raise RuntimeError(f'{image.name}: boot table runs past the end of the image')
    return [int.from_bytes(data[table + 16 + index * 32:table + 24 + index * 32], 'little')
            for index in range(count)]


class Boot:
    """One QEMU boot reached over a serial socket; its serial log is kept."""

    def __init__(self, image, out, name):
        self.log = bytearray()
        self.name = name
        self.serial = None
        self.guest = None
        self.process = None
        # A socket pair handed to QEMU needs no filesystem socket, whose path length is limited.
        self.serial, self.guest = socket.socketpair()
        command = ['qemu-system-x86_64', '-kernel', str(image), '-m', '512M', '-display', 'none',
                   '-no-reboot', '-chardev', f'socket,id=guest,fd={self.guest.fileno()}',
                   '-serial', 'chardev:guest']
        self.qlog = (out / (name + '.qemu.log')).open('w')
        try:
            self.process = subprocess.Popen(command, stdout=self.qlog, stderr=subprocess.STDOUT,
                                            pass_fds=(self.guest.fileno(),))
            self.guest.close()
            self.serial.settimeout(.1)
            self.wait(b'space interactive shell')
            # Consume the first prompt, so a later wait cannot mistake it for a command's end.
            self.wait(b'space> ')
        except BaseException:
            self.close()
            raise

    def wait(self, marker, start=0):
        """Return the offset of `marker` in the log, after reading until it appears."""
        deadline = time.monotonic() + TIMEOUT
        while time.monotonic() < deadline:
            if marker in self.log[start:]:
                return self.log.index(marker, start)
            if b'CPU EXCEPTION' in self.log[start:] or b'nanokernel fault' in self.log[start:]:
                raise RuntimeError(f'guest fault in {self.name}; see {self.name}.log')
            try:
                data = self.serial.recv(65536)
                if not data:
                    raise RuntimeError(f'serial connection closed in {self.name}')
                self.log.extend(data)
            except socket.timeout:
                if self.process.poll() is not None:
                    raise RuntimeError(f'QEMU exited early in {self.name}; see {self.name}.qemu.log')
        raise RuntimeError(f'timed out in {self.name} waiting for {marker!r}')

    def send(self, data):
        start = len(self.log)
        self.serial.sendall(data)
        return start

    def command(self, text, done):
        """Send one shell command and wait for the end of its last output line."""
        start = self.send(text.encode() + b'\n')
        self.wait(b'\n', self.wait(done, start))
        return start

    def lines(self, start):
        return [line.rstrip(b'\r') for line in bytes(self.log[start:]).split(b'\n')
                if line.startswith(b'calc: ')]

    def halt(self):
        self.command('halt', b'halting on request')

    def close(self):
        for handle in (self.serial, self.guest):
            if handle is not None:
                handle.close()
        if self.process is not None and self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
        self.qlog.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--in', dest='compiler', required=True, help='Source-built compiler that built the image')
    parser.add_argument('--build-dir', type=Path, required=True,
                        help='Image build directory holding standard.bin, minimal.bin and the SCI files')
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    build = args.build_dir.resolve()
    out = args.out.resolve()
    if out.exists() and any(out.iterdir()):
        parser.error('--out must be new or empty')
    needed = ('standard.bin', 'minimal.bin', 'kernel-standard.bin', 'libspace.sci', 'user-rustcalc.sci')
    missing = [name for name in needed if not (build / name).is_file()]
    if missing:
        parser.error('--build-dir lacks ' + ', '.join(missing) + '; build the images first')
    out.mkdir(parents=True, exist_ok=True)
    report = {
        'started_utc': datetime.now(timezone.utc).isoformat(),
        'compiler': str(Path(args.compiler).resolve()),
        'build_dir': str(build),
        'image_sha256': sha(build / 'standard.bin'),
        'inputs': [text.decode() for text in INPUTS],
        'scenarios': [],
    }

    def save():
        (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')

    def scenario(name, action):
        entry = {'name': name, 'status': 'running'}
        report['scenarios'].append(entry)
        save()
        try:
            action()
        except (RuntimeError, OSError, subprocess.SubprocessError) as error:
            entry.update(status='failed', error=str(error))
        else:
            entry['status'] = 'passed'
        print(entry['status'].upper() + ': ' + name, flush=True)
        save()
        return entry['status'] == 'passed'

    def host_rust():
        result = subprocess.run(
            ['cargo', 'run', '--quiet', '--locked', '--manifest-path', str(ORACLE),
             '--target-dir', str(out / 'oracle')],
            text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=900)
        (out / 'oracle.log').write_text(result.stdout)
        if result.returncode != 0:
            raise RuntimeError(f'host Cargo build of the calculator failed; see {out / "oracle.log"}')
        lines = [line.encode() for line in result.stdout.splitlines() if line.startswith('calc: ')]
        report['host_rust_lines'] = [line.decode() for line in lines]
        if lines != EXPECTED:
            raise RuntimeError(f'host Rust printed {lines}, expected {EXPECTED}')

    def guest_and_native_calculator():
        boot = Boot(build / 'standard.bin', out, 'standard')
        try:
            boot.wait(b'calc: integer REPL', boot.send(b'runapp calc\n'))
            native = []
            for text in INPUTS:
                at = boot.send(text + b'\n')
                boot.wait(b'\n', boot.wait(b'calc: ', at))
                native += boot.lines(at)
            boot.command('q', b'runapp: app-calc returned 0x0000000000000000')
            start = boot.command('rustcalc', b'SCI: component returned status 0x0000000000000000')
            guest = boot.lines(start)
            boot.halt()
        finally:
            (out / 'standard.log').write_bytes(boot.log)
            boot.close()
        report['native_calculator_lines'] = [line.decode() for line in native]
        report['rust_guest_lines'] = [line.decode() for line in guest]
        if native != EXPECTED:
            raise RuntimeError(f'the native calculator printed {native}, expected {EXPECTED}')
        if guest != native:
            raise RuntimeError(f'rustcalc printed {guest}; the native calculator printed {native}')

    def guest_matches_host():
        guest = [line.encode() for line in report.get('rust_guest_lines', [])]
        host = [line.encode() for line in report.get('host_rust_lines', [])]
        if not guest or guest != host:
            raise RuntimeError(f'rustcalc printed {guest}; host Rust printed {host}')

    scenario('host Rust prints the calculator lines', host_rust)
    scenario('Rust guest matches the native calculator in one boot', guest_and_native_calculator)
    scenario('Rust guest matches host Rust', guest_matches_host)

    def nothing_loaded(boot, start, name):
        """No domain may be mapped and no calculator line printed after `start`."""
        if b'SCI: domain ' in boot.log[start:]:
            raise RuntimeError(f'mapped the rustcalc domain before refusing it; see {name}.log')
        if boot.lines(start):
            raise RuntimeError(f'rustcalc printed output without its library; see {name}.log')

    def refused_without_library():
        boot = Boot(no_library, out, 'no-calculator')
        try:
            start = boot.command('rustcalc', b'SCI: DENIED unresolved import calc_evaluate')
            boot.wait(b'space> ', start)
            nothing_loaded(boot, start, 'no-calculator')
            boot.halt()
        finally:
            (out / 'no-calculator.log').write_bytes(boot.log)
            boot.close()

    def absent_from_minimal_image():
        # The minimal shell has no rustcalc command. It answers that the command is
        # unavailable and prompts again, and that whole interval must load nothing.
        boot = Boot(build / 'minimal.bin', out, 'minimal')
        try:
            start = boot.send(b'rustcalc\n')
            boot.wait(b'\n', boot.wait(b'unavailable in minimal image', start))
            boot.wait(b'space> ', start)
            answer = bytes(boot.log[start:])
            if b'SCI: ' in answer or b'calc: ' in answer:
                raise RuntimeError('the minimal image loaded or ran the Rust guest; see minimal.log')
            boot.halt()
        finally:
            (out / 'minimal.log').write_bytes(boot.log)
            boot.close()

    no_library = out / 'no-calculator.bin'
    subprocess.run([sys.executable, str(ROOT / 'scripts/pack-sci-image.py'),
                    str(build / 'kernel-standard.bin'), str(no_library), f'7:{build / "libspace.sci"}',
                    f'{GUEST_KIND}:{build / "user-rustcalc.sci"}'],
                   check=True, stdout=subprocess.DEVNULL)
    scenario('refused without the calculator library', refused_without_library)

    def boot_records():
        standard = boot_kinds(build / 'standard.bin')
        minimal = boot_kinds(build / 'minimal.bin')
        report['standard_boot_kinds'] = standard
        report['minimal_boot_kinds'] = minimal
        for kind in (LIBRARY_KIND, GUEST_KIND):
            if kind not in standard:
                raise RuntimeError(f'the standard image lacks boot record {kind}')
            if kind in minimal:
                raise RuntimeError(f'the minimal image lists boot record {kind}')
    scenario('boot records of the library and guest are in the standard image only', boot_records)
    scenario('absent from the minimal image, which has neither the guest nor its library',
             absent_from_minimal_image)

    report['finished_utc'] = datetime.now(timezone.utc).isoformat()
    report['status'] = 'passed' if all(entry['status'] == 'passed' for entry in report['scenarios']) else 'failed'
    save()
    print(f"{report['status']}: Rust calculator guest checked against the native calculator and host Rust; {out}")
    return 0 if report['status'] == 'passed' else 1


if __name__ == '__main__':
    raise SystemExit(main())
