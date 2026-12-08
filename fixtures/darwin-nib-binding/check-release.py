"""Compare release *binary metadata*, not a reimplementation of the classes, to the nib."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
import plistlib, re, subprocess, sys

contents = Path(sys.argv[1]) / 'Contents'
main = contents / 'MacOS/Spectacle'
sparkle = contents / 'Frameworks/Sparkle.framework/Versions/A/Sparkle'
nib = contents / 'Resources/Base.lproj/Spectacle.nib'
assert [sha256(f.read_bytes()).hexdigest() for f in (main, sparkle, nib)] == [
    '5ba38f59dd1eabb539ec1cfd04be82286382e896eae9f0f43be7ad7861b061a2',
    'b84c5f88ee99c78191dc08d3a72e29896f4f60c61cabbab94004c9865dcc6b80',
    '05db1252c7787601fbeed032835166ca0a97731317f760587c3509e57efb1e5e']
archive = plistlib.loads(nib.read_bytes()); rows = archive['$objects']
def field(o, key): return rows[o[key].data]
def cls(o): return field(o, '$class')['$classname']
def live(o):
    if cls(o) == 'NSCustomObject': return field(o, 'NSClassName')
    if cls(o) == 'NSWindowTemplate': return field(o, 'NSWindowClass')
    return cls(o)
def metadata(file, name):
    dump = subprocess.check_output(['llvm-objdump-19', '--macho', '--objc-meta-data', file], text=True)
    block = re.search(r'^ +name 0x[0-9a-f]+ ' + re.escape(name) + r'\n( +baseMethods .*?)^Meta Class$', dump, re.M | re.S)
    assert block, name
    return block[1]
def methods(block):
    # Stop before protocol descriptions; protocol declarations are not implementations.
    methods = block.split('baseProtocols')[0]
    return dict(re.findall(r'\bname 0x\w+ (\S+)\n\s*types 0x\w+ (\S+)\n\s*imp ', methods))

data = rows[archive['$top']['IB.objectdata'].data]
links = [rows[u.data] for u in field(data, 'NSConnections')['NS.objects']]
outlets = [o for o in links if cls(o) == 'NSNibOutletConnector']
delegates = [o for o in outlets if field(o, 'NSLabel') == 'delegate']
assert len(rows) == 434 and len(outlets) == 24 and len(delegates) == 2
assert {live(field(o, 'NSSource')) for o in delegates} == {'NSApplication', 'NSMenu'}
assert delegates[0]['NSDestination'] == delegates[1]['NSDestination']
delegate = delegates[0]['NSDestination']; block = metadata(main, live(rows[delegate.data]))
protocols = block.split('baseProtocols', 1)[1].split('ivars', 1)[0]
assert set(re.findall(r'\bname 0x\w+ (\w+)', protocols)) == {'NSApplicationDelegate', 'NSMenuDelegate'}
setters = methods(block)
properties = dict(re.findall(r'\bname 0x\w+ (\w+)\n\s*attributes 0x\w+ (\S+)', block.split('baseProperties')[-1]))
ivars = {name: (int(offset), typ, int(size)) for offset, name, typ, size in re.findall(
    r'offset 0x\w+ (\d+)\n\s*name 0x\w+ (\w+)\n\s*type 0x\w+ (\S+)\n\s*alignment 3\n\s*size (\d+)', block)}
types = Counter(); offsets = set()
for o in outlets:
    if o in delegates: continue
    assert o['NSSource'] == delegate
    key = field(o, 'NSLabel'); typ = live(field(o, 'NSDestination')); types[typ] += 1
    assert setters['set' + key[0].upper() + key[1:] + ':'] == 'v24@0:8@16'
    assert properties[key] == f'T@"{typ}",&,N,V_{key}'
    offset, encoding, size = ivars['_' + key]
    assert encoding == f'@"{typ}"' and size == 8 and offset % 8 == 0
    offsets.add(offset)
assert types == {'NSMenu': 1, 'NSWindow': 1, 'NSMenuItem': 20} and len(offsets) == 22
updater, = [o for o in links if live(field(o, 'NSDestination')) == 'SUUpdater']
assert cls(updater) == 'NSNibControlConnector' and field(updater, 'NSLabel') == 'checkForUpdates:'
assert methods(metadata(sparkle, 'SUUpdater'))[field(updater, 'NSLabel')] == 'v24@0:8@16'
print(f'Release: 22 typed object setters and matching ivars ({min(offsets)}..{max(offsets)}); '
      'two framework delegate outlets; Sparkle checkForUpdates: is an action.')
