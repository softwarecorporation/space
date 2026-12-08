"""Controls for the bounded projection. Mutate in-memory copies, never the release nib."""
import ctypes as c
import plistlib
import sys
from pathlib import Path


class Command(c.Structure):
    _fields_ = [(k, c.c_uint) for k in ('owner', 'delegate', 'menu', 'item', 'target', 'index', 'count')]
    _fields_ += [(k, c.c_char * n) for k, n in [('title', 256), ('item_title', 256), ('key', 32), ('action', 256)]]


read = c.CDLL(sys.argv[1]).darwin_nib_menu_command
read.argtypes = [c.c_char_p, c.c_uint, c.c_char_p, c.c_char_p, c.POINTER(Command)]
data = Path(sys.argv[2]).read_bytes()


def decode(raw):
    cmd = Command()
    return cmd if read(raw, len(raw), b'statusItemMenu', b'terminate:', c.byref(cmd)) else None


original = decode(data)
assert original and original.item_title == b'Quit Spectacle' and original.target == original.owner
archive = plistlib.loads(data)
objects = archive['$objects']
uid = plistlib.UID


def remap(v):
    if isinstance(v, uid):
        return uid(len(objects) - v.data) if v.data else v
    if isinstance(v, list):
        return [remap(x) for x in v]
    if isinstance(v, dict):
        return {k: remap(x) for k, x in v.items()}
    return v


item = objects[original.item]
objects[item['NSTitle'].data]['NS.string'] = 'Leave Notebook'
objects[item['NSKeyEquiv'].data] = 'q'
archive['$top'] = remap(archive['$top'])
archive['$objects'] = [objects[0], *[remap(o) for o in reversed(objects[1:])]]
changed = decode(plistlib.dumps(archive, fmt=plistlib.FMT_BINARY))
assert changed and changed.item != original.item and changed.item_title == b'Leave Notebook'
assert changed.key == b'q' and changed.target == changed.owner and changed.index == original.index

for invalid in ('wrong-menu', 'disabled', 'two-actions'):
    archive = plistlib.loads(data)
    objects = archive['$objects']
    item = objects[original.item]
    if invalid == 'wrong-menu':
        item['NSMenu'] = uid(original.owner)
    elif invalid == 'disabled':
        item['NSIsDisabled'] = True
    else:
        data_obj = objects[archive['$top']['IB.objectdata'].data]
        links = objects[data_obj['NSConnections'].data]['NS.objects']
        old = next(objects[i.data] for i in links if objects[i.data].get('NSSource') == uid(original.item))
        links.append(uid(len(objects)))
        objects.extend([{**old, 'NSLabel': uid(len(objects) + 1)}, 'anotherAction:'])
    assert decode(plistlib.dumps(archive, fmt=plistlib.FMT_BINARY)) is None, invalid
print('PASS: renumbered command and modified title/key; invalid menu backlink, disabled item and conflicting action refused')
