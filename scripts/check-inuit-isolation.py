#!/usr/bin/env python3
"""Run after INUIT_PAYLOAD=... bash scripts/build-images.sh, with the same IN and BUILD_DIR."""
import os
from pathlib import Path
import runpy
import shutil
import socket
import subprocess
import sys
import tempfile

wait_for = runpy.run_path(str(Path(__file__).with_name('check-desktop-shells.py')))['wait_for']

# Check before the first DRAW can use scratch. Dirty it immediately before
# each fault, not on DRAW: the renderer is free to overwrite its own arena.
FILES = '''
  if op == WINDOW-OPEN {
    for word in 0..(INUIT-BYTES / 8) {
      if load64(INUIT-SCRATCH + word * 8) != 0 { return -1 }
    }
  }
  if op == WINDOW-DRAW {
    if load64(INUIT-READY) != 1 { return -1 }
    store64(INUIT-READY - 8, 731)
  }
  if op == WINDOW-KEY {
    if load64(INUIT-READY - 8) != 731 { return -1 }
    mem-fill64(INUIT-SCRATCH, 731, INUIT-BYTES / 8)
    if load64(INUIT-SCRATCH) != 731 || load64(INUIT-SCRATCH + INUIT-BYTES - 8) != 731 { return -1 }
    let key = load64(mail + 8)
    if key == 33 { store8(INUIT-FONT, 0) }
    if key == 64 { store8(INUIT-CODE, 0) }
    if key == 36 { store64(WINDOW-STATE, load64(INUIT-SCRATCH + INUIT-BYTES)) }
    if key == 35 { store64(mail + WINDOW-STATUS, -1); return 0 }
  }
'''
CALC = '''
  if op == WINDOW-KEY && load64(mail + 8) == 33 {
    store64(RESULT, load64(INUIT-SCRATCH))
    return 0
  }
'''


def pack(build, out):
    for directory in ('protocol', 'components/desktop', 'components/text', 'components'):
        (out / directory).mkdir(parents=True, exist_ok=True)
        for source in Path(directory).glob('*.in'):
            shutil.copyfile(source, out / source)
    for name, profile, base, probe in (('files', 'files', '0x64000000', FILES),
                                       ('calc', 'calculator', '0x6D000000', CALC)):
        source = out / f'components/desktop/window-{name}.in'
        text = source.read_text()
        anchor = '  let op = load64(mail)\n'
        if text.count(anchor) != 1:
            raise RuntimeError(f'cannot locate {name} entry')
        source.write_text(text.replace(anchor, anchor + probe))
        sci = out / f'window-{name}.sci'
        subprocess.run([os.environ['IN'], 'compile', '--path', source, '--entry', f'{profile}-entry',
                        '--target', 'native', '--target-triple', 'x86_64-unknown-none',
                        '--emit', 'sci', '--base', base, '--out', sci], check=True)
        subprocess.run([sys.executable, 'scripts/pack-spdp-sci.py', '--profile', profile,
                        sci, sci.with_suffix('.component-metadata.json'), sci], check=True)

    records = [f'7:{build}/libspace.sci', f'14:{build}/appapi.sci', f'49:{build}/app-desktop.sci']
    windows = 'calc radix clocks calendar reader graph hex monitor tasks settings terminal files editor'
    for kind, name in enumerate(windows.split(), 54):
        directory = out if name in ('files', 'calc') else build
        records.append(f'{kind}:{directory}/window-{name}.sci')
    subprocess.run([sys.executable, '-B', 'scripts/pack-sci-image.py', build / 'kernel-standard.bin',
                    out / 'image.bin', *records, f'67:{build}/inuit.bin'], check=True)


def exercise(serial, shell):
    pending = ['']

    def expect(marker):
        wait_for(serial, pending, marker, timeout=35)
        before, pending[0] = pending[0].split(marker, 1)
        if 'window: CPL3 activation' in before:
            raise AssertionError(f'{shell}: unexpected activation failure: {before[-800:]}')

    expect('space> ')
    for key in (b'!', b'@', b'$', b'#'):
        # Re-enter the same kernel's desktop to reopen the revoked Files slot.
        serial.sendall(f'desktop {shell}\n'.encode())
        expect('desktop-sci: frame ready')
        serial.sendall(b'\x0fREADME.md\r' if shell == 'orbit' else b'/README.md\r')
        expect('focus=Files')
        serial.sendall(key)
        if key == b'#':
            # A deliberate invalid reply proves the final reopen reached KEY.
            expect('desktop-sci: refused Files request')
            expect('focus=Files')
            serial.sendall(b'\x0fcalc\r' if shell == 'orbit' else b'\t' + b'\x08' * 10 + b'calc\r')
            expect('focus=Calculator')
            serial.sendall(b'!')
        expect('window: CPL3 activation aborted')
        expect('focus=Calculator' if key == b'#' else 'focus=Files')
        serial.sendall(b'\x11')
        expect('desktop-sci: exited')
        expect('space> ')


def check(out, shell):
    trace = out / 'interrupts.log'
    serial, guest = socket.socketpair()
    with serial, guest:
        fd = guest.fileno()
        proc = subprocess.Popen(['qemu-system-x86_64', '-kernel', out / 'image.bin', '-m', '512M',
                                 '-vga', 'std', '-display', 'none', '-no-reboot', '-monitor', 'none',
                                 '-chardev', f'socket,id=console,fd={fd}', '-serial', 'chardev:console',
                                 '-d', 'int', '-D', trace], pass_fds=(fd,))
        try:
            guest.close()
            exercise(serial, shell)
        finally:
            proc.kill()
            proc.wait()
    with trace.open() as log:
        faults = [line for line in log if 'v=0e' in line and 'cpl=3' in line]
    expected = [('64', '0007', '74300000'), ('64', '0007', '74000000'),
                ('64', '0004', '75800000'), ('6d', '0004', '75000000')]
    if len(faults) != len(expected) or any(
            f'v=0e e={error} i=0 cpl=3 IP=001b:00000000{ip}' not in line or f'CR2=00000000{addr}' not in line
            for line, (ip, error, addr) in zip(faults, expected)):
        raise AssertionError(f'{shell}: expected {expected}, got {faults}')
    print(f'PASS {shell}: read-only font/code, guard, zeroed scratch on reopen and Calculator denial')


if __name__ == '__main__':
    build = Path(os.environ['BUILD_DIR']).resolve()
    if not (build / 'inuit.bin').is_file():
        sys.exit('BUILD_DIR must contain an opt-in build with inuit.bin')
    with tempfile.TemporaryDirectory(dir=build, prefix='inuit-probe-') as tmp:
        pack(build, Path(tmp))
        for shell in ('orbit', 'alpenglowed'):
            check(Path(tmp), shell)
