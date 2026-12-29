#!/usr/bin/env python3
"""Run after build-images.sh with the same INUIT_PAYLOAD, IN and BUILD_DIR."""
import os
from pathlib import Path
import runpy
import shutil
import socket
import struct
import subprocess
import sys
import tempfile

from inuit_payload import boot_record

DesktopConsole = runpy.run_path(str(Path(__file__).with_name('check-desktop-shells.py')))['DesktopConsole']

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


def verified_renderer(build):
    manifest = os.environ.get('INUIT_PAYLOAD')
    if not manifest:
        raise ValueError('INUIT_PAYLOAD must name the manifest used to build standard.bin')
    expected = boot_record(Path(manifest))
    if (build / 'inuit.bin').read_bytes() != expected:
        raise ValueError('inuit.bin does not match INUIT_PAYLOAD')

    # Follow the handoff and validate the complete table as boot-image-record
    # does. A previous opt-in build can leave inuit.bin beside a native image.
    image = (build / 'standard.bin').read_bytes()
    base = 0x100000
    if len(image) < 4096:
        raise ValueError('standard.bin: incomplete trampoline')
    table = struct.unpack_from('<Q', image, 0xf00)[0] - base
    if table % 4096 or not 4096 <= table <= len(image) - 16:
        raise ValueError('standard.bin: invalid boot table offset')
    magic, count = struct.unpack_from('<2Q', image, table)
    if magic != 0x5350414345424f4f or count > 64 or table + 16 + count * 32 != len(image):
        raise ValueError('standard.bin: invalid boot table header or length')
    floor = 4096
    if image[0xf08:0xf10] == b'SPBOOTX1':
        if table < 0x1050:
            raise ValueError('standard.bin: missing kernel data boundary')
        end, = struct.unpack_from('<I', image, 20)
        data, size = struct.unpack_from('<2Q', image, 0x1040)
        if end != base + len(image) or data < 0x200000 or data % 4096 or not size:
            raise ValueError('standard.bin: invalid kernel extent')
        floor = data + size - base
    found = False
    for kind, physical, size, flags in struct.iter_unpack('<4Q', image[table + 16:]):
        offset = physical - base
        if offset < floor or offset % 4096 or not 32 <= size <= 0x200000 or offset + size > table:
            raise ValueError(f'standard.bin: invalid boot record bounds for kind {kind}')
        floor = offset + size
        if kind == 67:
            if found:
                raise ValueError('standard.bin: duplicate Inuit boot record 67')
            if flags or image[offset:floor] != expected:
                raise ValueError('standard.bin: boot record 67 does not match INUIT_PAYLOAD')
            found = True
    if not found:
        raise ValueError('standard.bin: missing Inuit boot record 67')
    return expected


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
                    out / 'image.bin', *records, f'67:{out}/inuit.bin'], check=True)


def exercise(serial, shell):
    console = DesktopConsole(serial)
    expect = console.expect
    expect('space> ')
    for key in (b'!', b'@', b'$', b'#'):
        # Re-enter the same kernel's desktop to reopen the revoked Files slot.
        console.launch(shell, timeout=35)
        serial.sendall(b'\x0fREADME.md\r' if shell == 'orbit' else b'/README.md\r')
        expect('focus=Files ws=0 placement=0 selected=1 ')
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
    try:
        renderer = verified_renderer(build)
    except (OSError, ValueError) as error:
        sys.exit(str(error))
    with tempfile.TemporaryDirectory(dir=build, prefix='inuit-probe-') as tmp:
        (Path(tmp) / 'inuit.bin').write_bytes(renderer)
        pack(build, Path(tmp))
        for shell in ('orbit', 'alpenglowed'):
            check(Path(tmp), shell)
