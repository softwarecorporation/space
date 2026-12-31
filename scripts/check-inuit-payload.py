"""Check relocation and rejection paths using a freestanding Inuit manifest."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from inuit_payload import load_payload


def reject(path, spec, reason):
    path.write_text(json.dumps(spec))
    try:
        load_payload(path)
    except ValueError as error:
        if reason not in str(error):
            raise
    else:
        raise AssertionError(f'expected rejection: {reason}')


def check_boot(manifest, tmp, image, table, entry):
    scripts = Path(__file__).resolve().parent
    path = tmp / 'inuit.record'
    subprocess.run([sys.executable, scripts / 'inuit_payload.py', manifest, path], check=True)
    record = path.read_bytes()
    code = bytearray(image)
    for offset, addend in struct.iter_unpack('<Qq', table):
        struct.pack_into('<Q', code, offset, 0x74000000 + addend)
    font = (scripts.parent / 'assets/fonts/SpaceGeist.ttf').read_bytes()
    if len(font) != 55040:
        raise AssertionError('expected a 55040-byte SpaceGeist font')
    font_offset = (4096 + len(code) + 4095) & -4096
    header = struct.pack('<8Q', 0x494e554954303031, 1, 4096, len(code), entry,
                         font_offset, len(font), 0x74000000)
    expected = (header.ljust(4096, b'\0') + code).ljust(font_offset, b'\0') + font
    if record != expected.ljust((len(expected) + 4095) & -4096, b'\0'):
        raise AssertionError('unexpected padded Inuit boot record')

    kernel = tmp / 'kernel'
    kernel.write_bytes(bytes(4096))
    output = tmp / 'packed'
    pack = [sys.executable, scripts / 'pack-sci-image.py', kernel, output]
    kind = f'67:{path}'
    subprocess.run(pack + [kind], check=True)
    packed = output.read_bytes()
    if packed[4096:4096 + len(record)] != record:
        raise AssertionError('packing changed Inuit record bytes')
    if struct.unpack_from('<6Q', packed, 4096 + len(record)) != (
        0x5350414345424f4f, 1, 67, 0x101000, len(record), 0):
        raise AssertionError('incorrect Inuit boot table entry')
    output.unlink()

    def reject_record(data, reason, specs=(kind,)):
        path.write_bytes(data)
        result = subprocess.run([*pack, *specs], capture_output=True, text=True)
        if not (result.returncode and reason in result.stderr and not output.exists()):
            raise AssertionError('expected packer rejection without output', result)

    reject_record(record, 'duplicate Inuit', (kind, kind))
    reject_record(record, 'invalid SCI', (f'66:{path}',))
    reject_record(record[:-1], 'descriptor or length')
    reject_record(record + bytes(4096), 'descriptor or length')
    reject_record(record.ljust(2 * 1024 * 1024 + 1, b'\0'), 'record size')
    for offset, reason in [(0, 'descriptor'), (8, 'descriptor'), (16, 'descriptor'),
                           (40, 'descriptor'), (48, 'descriptor'), (56, 'descriptor'),
                           (64, 'padding'), (font_offset, 'font'), (-1, 'padding')]:
        bad = bytearray(record)
        bad[offset] ^= 1
        reject_record(bad, reason)
    if len(code) % 4096:
        bad = bytearray(record)
        bad[4096 + len(code)] = 1
        reject_record(bad, 'padding')
    for offset, value, reason in [(24, 0, 'entry outside'), (24, 2**21, 'exceeds 2 MiB'),
                                  (32, len(code), 'entry outside')]:
        bad = bytearray(record)
        struct.pack_into('<Q', bad, offset, value)
        reject_record(bad, reason)
    print(f'PASS: {len(record)}-byte Inuit boot record, relocation, font, packing and rejection paths')


def check(manifest, tmp):
    relocated, entries = load_payload(manifest)
    spec = json.loads(manifest.read_bytes())
    fixups = spec['fixups']
    image = (manifest.parent / spec['file']).read_bytes()
    table = (manifest.parent / fixups['file']).read_bytes()
    names = ('inuit_render', 'inuit_export_scene', 'inuit_paint', 'inuit_render_cached',
             'inuit_controls', 'inuit_focus_next')
    if entries != {name: spec['entry'][name] for name in names}:
        raise AssertionError('unexpected Inuit entry offsets', entries)
    expected = bytearray(image)
    for offset, addend in struct.iter_unpack('<Qq', table):
        expected[offset:offset + 8] = (0x200000 + addend).to_bytes(8, 'little')
    if not relocated == expected != image:
        raise AssertionError('expected real fixups at guest base 0x200000')
    check_boot(manifest, tmp, image, table, entries['inuit_render'])

    path = tmp / manifest.name
    binary = tmp / spec['file']
    records = tmp / fixups['file']
    records.write_bytes(table)
    binary.write_bytes(bytes([image[0] ^ 1]) + image[1:])
    reject(path, spec, 'SHA-256 mismatch')
    binary.write_bytes(image)
    reject(path, dict(spec, sha256='0' * 64), 'SHA-256 mismatch')
    reject(path, dict(spec, fixups=dict(fixups, sha256='0' * 64)), 'SHA-256 mismatch')
    reject(path, dict(spec, symbols_from_outside=1), 'expected zero symbols_from_outside')
    reject(path, dict(spec, target='aarch64-unknown-none'), 'expected x86_64-unknown-none')
    bad_entry = dict(spec['entry'], inuit_render=len(image))
    reject(path, dict(spec, entry=bad_entry), 'entry outside Inuit payload: inuit_render')

    # Keep the digest valid so each malformed record reaches relocation validation.
    bad_offset = 'invalid or duplicate Inuit fixup offset'
    bad_addend = 'Inuit fixup addend outside payload'
    for pairs, reason in [
        ([(0, 0), (0, 1)], bad_offset),
        ([((len(image) + 7) & ~7, 0)], bad_offset),
        ([(0, len(image))], bad_addend),
        ([(0, -1)], bad_addend),
    ]:
        data = b''.join(struct.pack('<Qq', *pair) for pair in pairs)
        records.write_bytes(data)
        bad = dict(fixups, count=len(pairs), sha256=hashlib.sha256(data).hexdigest())
        reject(path, dict(spec, fixups=bad), reason)
    print(f"PASS: {fixups['count']} Inuit relocations, guest entries and malformed payload rejections")


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('manifest', type=Path)
    with tempfile.TemporaryDirectory() as directory:
        check(parser.parse_args().manifest, Path(directory))
