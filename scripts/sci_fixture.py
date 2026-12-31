"""Check SCI v2 call-site names on disk and the loader evidence they imply."""
import struct


def fixture_events(path, entry, imports='', *, user=False):
    # The UART reports only the number of bindings. Check every name, including
    # repeated calls, in the compiler output that goes into the boot table.
    image = path.read_bytes()
    magic, caps, address, _, _, _, count, table = struct.unpack_from('<8Q', image)
    names = imports.split()
    if (magic, caps, address, count) != (0x5343490000000002, 1, entry, len(names)):
        raise SystemExit(f'{path}: unexpected SCI header: {magic:#x}, caps {caps}, entry {address:#x}, imports {count}')
    for index, name in enumerate(names):
        offset, = struct.unpack_from('<Q', image, table + 16 * index)
        if not image.startswith(name.encode() + b'\0', offset):
            raise SystemExit(f'{path}: expected import {index} to be {name}')
    prefix = 'SCI: manifest ok, caps 0x0000000000000001' if user else 'SCI: manifest ok'
    events = [f'{prefix} entry 0x{entry:016x}']
    if count:
        events.append(f'SCI: bound {count} imports')
    return events


def check_binding(reply, expected):
    actual = [line.strip() for line in reply.decode().splitlines()
              if line.strip().startswith(('SCI: manifest', 'SCI: bound', 'SCI: DENIED'))]
    if actual != expected:
        raise SystemExit(f'expected {expected}, got {actual}: {reply!r}')
