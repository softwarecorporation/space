"""Check relocation and rejection paths using a freestanding Inuit manifest."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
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


def check(manifest, tmp):
    relocated, entries = load_payload(manifest)
    spec = json.loads(manifest.read_bytes())
    fixups = spec['fixups']
    image = (manifest.parent / spec['file']).read_bytes()
    table = (manifest.parent / fixups['file']).read_bytes()
    names = ('inuit_render', 'inuit_export_scene', 'inuit_paint', 'inuit_render_cached',
             'inuit_controls', 'inuit_focus_next')
    assert entries == {name: spec['entry'][name] for name in names}, entries
    expected = bytearray(image)
    for offset, addend in struct.iter_unpack('<Qq', table):
        expected[offset:offset + 8] = (0x200000 + addend).to_bytes(8, 'little')
    assert relocated == expected != image, 'expected real fixups at guest base 0x200000'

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
