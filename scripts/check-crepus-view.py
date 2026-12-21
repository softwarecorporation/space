#!/usr/bin/env python3
"""Run the native View IR reader and layout against a recording text surface."""
import argparse
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
from unittest.mock import patch

sys.dont_write_bytecode = True
import crepus_view

INCOMPATIBLE = (5, 8, 70, '7')


def check_reader(compiler, ir):
    # As in check-commandbar.py, model freestanding string pointers as JIT heap offsets.
    driver = (crepus_view.ROOT / 'components/crepus-view.in').read_text()
    reader = driver[driver.index('fn view-is('):] + crepus_view.storage().decode().split('\n', 1)[1]
    heap = bytearray(128)
    for width in (18, 30, 90, 120):
        heap[width] = width

    def store(text):
        offset = len(heap)
        heap.extend(text.encode() + b'\0')
        return offset

    reader = re.sub(r'"[^"\n]*"', lambda m: str(store(json.loads(m.group()))), reader)
    checks = []
    versions = (7, *INCOMPATIBLE)
    for version in versions:
        doc = json.dumps(dict(ir, version=version), separators=(',', ':'))
        ptr = store(doc)
        expected = ptr + doc.index('"root":[') + len('"root":[') if version == 7 else 0
        checks.append(f'if view-root({ptr}) != {expected} {{ return {len(checks) + 1} }}')

    def view(template):
        doc = json.loads(subprocess.check_output(['crepus', 'native', 'ir', '--stdin'], input=template.encode()))
        crepus_view.validate(doc['root'][0])
        return store(json.dumps(doc, separators=(',', ':')))

    message = view('span text-center text-[14px] text-[#98989c]\n  "{title}"\n')
    lines = '''  span text-[14px] text-[#112233]
    "{title}"
  span text-[10px] text-[#abcdef]
    "{detail}"
'''
    column = view('div flex flex-col items-end justify-center gap-2 px-3 py-1\n' + lines)
    spread = view('div flex flex-col items-center justify-between gap-1 p-1\n' + lines +
                  '  span text-right text-[12px] text-[#334455]\n    "{title}"\n')
    row = view('div flex flex-row items-center justify-between gap-2 p-1\n' + lines)
    # The recording surface uses the first byte as the measured width.
    # Tuple order: x, center y, exclusive right, binding, pixel size, color.
    def paint(ptr, w, h, title, expected, b=18, c=0):
        checks.append(f'calls = 0; view-paint({ptr}, 11, 23, {w}, {h}, {title}, {b}, {c});')
        checks.append(f'if calls != {len(expected)} {{ return {len(checks) + 100} }}')
        for i, values in enumerate(expected):
            for j, value in enumerate(values):
                checks.append(f'if draws[{6*i+j}] != {value} {{ return {len(checks) + 100} }}')

    paint(message, 101, 41, 30, [(46, 43, 112, 30, 14, 0x98989c)])
    paint(message, 101, 41, 120, [(11, 43, 112, 120, 14, 0x98989c)])
    paint(column, 100, 60, 30, [(69, 44, 99, 30, 14, 0x112233), (81, 64, 99, 18, 10, 0xabcdef)])

    def expect(condition):
        checks.append(f'if {condition} {{ return {100+len(checks)} }}')

    checks.append('let cache=view-cache(); let slot=load64(cache+VIEW-LAST); let generation=load64(slot+VIEW-GENERATION); '
                  'let measured=load64(cache+VIEW-MEASURES); let layouts=load64(cache+VIEW-LAYOUTS); let reused=load64(cache+VIEW-REUSES);')
    copy = store(chr(30))
    paint(column, 100, 60, copy, [(69, 44, 99, copy, 14, 0x112233), (81, 64, 99, 18, 10, 0xabcdef)])
    expect('load64(slot+VIEW-GENERATION) != generation || load64(cache+VIEW-MEASURES) != measured')
    expect('load64(cache+VIEW-LAYOUTS) != layouts || load64(cache+VIEW-REUSES) != reused+1')
    checks.append(f'store8({copy},40);')
    paint(column, 100, 60, copy, [(59, 44, 99, copy, 14, 0x112233), (81, 64, 99, 18, 10, 0xabcdef)])
    expect('load64(slot+VIEW-ELEMENT+VIEW-GENERATION) <= generation || load64(cache+VIEW-MEASURES) != measured+1')
    expect('load64(slot+2*VIEW-ELEMENT+VIEW-GENERATION) != generation')
    paint(column, 100, 32, 30, [(69, 34, 99, 30, 14, 0x112233)])
    expect('load64(slot+2*VIEW-ELEMENT+VIEW-W) != 0')
    checks.append('theme=1;')
    paint(column, 100, 32, 30, [(69, 34, 99, 30, 14, 0x112233)])
    expect('load64(cache+VIEW-MEASURES) != measured+4')
    checks.append('scale=3;')
    paint(column, 100, 32, 30, [(69, 37, 99, 30, 21, 0x112233)])
    checks.append('scale=2;')

    conditional = json.loads(json.dumps(ir))
    yes, no = (conditional['root'][0][branch][0] for branch in ('thenChildren', 'elseChildren'))
    for stack in (yes, no):
        stack['children'][0]['style']['id'] = 'caption'
    no['children'].reverse()
    crepus_view.validate(conditional['root'][0])
    keyed = store(json.dumps(conditional, separators=(',', ':')))
    no['style']['id'] = 'caption'
    try:
        crepus_view.validate(conditional['root'][0])
    except ValueError as error:
        if 'duplicate style.id' not in str(error):
            raise
    else:
        sys.exit('packager accepted conflicting active IDs')
    checks.append(f'calls=0; view-paint-at({keyed},5,0,0,200,38,30,18,1); '
                  'let first=load64(cache+VIEW-LAST)+VIEW-ELEMENT; let id=load64(first+VIEW-ID); let gen=load64(first+VIEW-GENERATION);')
    checks.append(f'calls=0; view-paint-at({keyed},5,0,0,200,38,30,18,0);')
    expect('load64(first+VIEW-ELEMENT+VIEW-ID) != id || load64(first+VIEW-ELEMENT+VIEW-GENERATION) <= gen')
    checks.append(f'calls=0; view-paint-at({keyed},6,0,0,200,38,30,18,0);')
    expect('load64(load64(cache+VIEW-LAST)+2*VIEW-ELEMENT+VIEW-ID) == id')
    paint(spread, 100, 65, 30, [(46, 34, 107, 30, 14, 0x112233), (52, 56, 107, 18, 10, 0xabcdef),
                               (77, 78, 107, 30, 12, 0x334455)])
    paint(row, 64, 32, 90, [(15, 39, 45, 90, 14, 0x112233), (53, 39, 71, 18, 10, 0xabcdef)])
    paint(row, 30, 32, 90, [(19, 39, 37, 18, 10, 0xabcdef)])

    screen = crepus_view.ROOT / 'ui/apps/radix/base-converter.crepus'
    packed = crepus_view.embed(screen, 'space.app').decode()
    data = json.loads(packed.split(' = ', 1)[1])
    converter = store(data)
    # Short tile: 100 - 16 padding - 16 gaps leaves three 22px rows.
    # Row two starts at (27, 61); neither gap nor the footer takes clicks.
    for index, x, y, expected in [(1, 27, 61, 1), (1, 94, 82, 1), (1, 95, 82, 0),
                                   (1, 27, 60, 0), (1, 27, 83, 0), (3, 27, 121, 0)]:
        checks.append(f'if view-list-item({converter},11,23,100,100,3,{index},0,0,0,true,{x},{y}) != {expected} '
                      f'{{ return {100+len(checks)} }}')
    for height, expected in [(209, 0), (210, 2)]:
        checks.append(f'calls = 0; view-list-item({converter},11,23,200,{height},3,3,30,18,0,false,0,0);')
        checks.append(f'if calls != {expected} {{ return {100+len(checks)} }}')
    malformed = json.loads(data)['root'][0]
    malformed['children'][0]['itemBody'][0]['thenChildren'][0]['style']['height'] += 1
    try:
        crepus_view.validate_list(malformed)
    except ValueError as error:
        if 'hit targets' not in str(error):
            raise
    else:
        sys.exit('packager accepted rows that move on selection')

    # Exercise the actual packed UTF-8 literal, including the two JSON quoting layers.
    search_path = crepus_view.ROOT / 'ui/shell/launcher/launcher-search.crepus'
    packed = crepus_view.embed(search_path, 'space.display').decode()
    data = json.loads(packed.split(' = ', 1)[1])
    search = store(data)
    node = json.loads(data)['root'][0]
    hint = node['placeholder'].encode()
    query = store('util')
    scratch = store('!' * 99) + 1
    store_query = store('query')
    checks.append('scale = 3;')
    checks.append(f'if view-input-size({search}) != 24 || view-input-size({message}) != 0 {{ return {100+len(checks)} }}')
    paint(search, 91, 32, query, [(11, 39, 102, query, 24, 0xf4f4f5)], scratch, 0xa1a1aa)
    checks.append(f'if load8({scratch}) != 33 {{ return {100+len(checks)} }}')
    checks.append(f'store8({query}, 0);')
    paint(search, 91, 32, query, [(11, 39, 102, scratch, 24, 0xa1a1aa)], scratch, 0xa1a1aa)
    for i, byte in enumerate(hint + b'\0'):
        checks.append(f'if load8({scratch+i}) != {byte} {{ return {100+len(checks)} }}')
    # A multibyte code point can end exactly at the limit, never beyond it.
    full = 'x' * 93 + '…'
    for value in (full, full + 'x', 'a"b', 'a\\b', 'a\nb'):
        doc = {'version': 7, 'root': [dict(node, placeholder=value)]}
        with patch('subprocess.check_output', return_value=json.dumps(doc)):
            try:
                literal = crepus_view.embed(search_path, 'space.display').decode()
            except ValueError:
                if value == full:
                    raise
            else:
                if value != full:
                    sys.exit(f'packager accepted unsafe placeholder {value!r}')
                limit = store(json.loads(literal.split(' = ', 1)[1]))
    paint(limit, 91, 32, query, [(11, 39, 102, scratch, 24, 0xa1a1aa)], scratch, 0xa1a1aa)
    for index, byte in [(-1, 33), (95, 166), (96, 0), (97, 33)]:
        checks.append(f'if load8({scratch+index}) != {byte} {{ return {100+len(checks)} }}')
    paint(search, 91, 32, query, [], 0, 0xa1a1aa)
    # Recycle the entire arena. The same path in a replacement scene must
    # never satisfy an old inspection handle, even with identical text.
    checks.append(f'calls=0; view-paint-at({message},100,11,23,100,40,30,0,0); '
                  'let prior=load64(cache+VIEW-LAST); let oldId=load64(prior+VIEW-ID); '
                  'let oldGen=load64(prior+VIEW-GENERATION);')
    checks.append('for n in 0..VIEW-SCENES { calls=0; '
                  f'view-paint-at({message},101+n,11,23,100,40,30,0,0); }}')
    expect('load64(prior+VIEW-ID) == oldId || load64(prior+VIEW-GENERATION) <= oldGen')
    checks.append(f'calls=0; view-paint-at({message},100,11,23,100,40,30,0,0);')
    expect('calls != 1 || load64(load64(cache+VIEW-LAST)+VIEW-GENERATION) <= oldGen')
    store_title, store_detail = store('title'), store('detail')
    selected = store('selected')
    source = f"""var heap:[Int]=[{','.join(map(str, heap))}];
fn load8(p:Int)->Int{{return heap[p];}}
fn store8(p:Int,v:Int)->Void{{heap[p]=v;}}
const VIEW-TEXT-LIMIT=128;
var words:[Int]=[{','.join(['0'] * 8192)}];
fn view-cache()->Int{{return 65536;}}
fn load64(p:Int)->Int{{return words[(p - 65536)/8];}}
fn store64(p:Int,v:Int)->Void{{words[(p - 65536)/8]=v;}}
var scale:Int=2;
var calls:Int=0;
var draws:[Int]=[{','.join(['0'] * 24)}];
fn view-bind(key:Int,a:Int,b:Int,c:Int)->Int{{
    if view-is(key,{store_query})!=0 {{return a;}}
    if view-is(key,{store_title})!=0 {{return a;}}
    if view-is(key,{store_detail})!=0 {{return b;}}
    if view-is(key,{selected})!=0 {{return c;}}
    return 0;
}}
var theme:Int=0;
fn view-theme()->Int{{return theme;}}
fn view-size(px:Int)->Int{{return px*scale/2;}}
fn view-measure(s:Int,px:Int)->Int{{return load8(s);}}
fn view-fill(x:Int,y:Int,w:Int,h:Int,r:Int,color:Int)->Void{{return;}}
fn view-text(x:Int,cy:Int,right:Int,s:Int,px:Int,color:Int,width:Int)->Void{{
    let i=calls*6;
    draws[i]=x; draws[i+1]=cy; draws[i+2]=right;
    draws[i+3]=s; draws[i+4]=px; draws[i+5]=color;
    calls+=1;
    return;
}}
{reader}
fn main()->Int{{
    {' '.join(checks)}
    return 42
}}
"""
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / 'reader.in'
        path.write_text(source)
        report = json.loads(subprocess.check_output([
            compiler, 'compile', '--path', path, '--target', 'jit', '--out', path.with_suffix('.out'), '--json',
        ], timeout=60))
        if not report.get('success'):
            sys.exit(str(report)[:1500])
        result = (report.get('eval_result') or {}).get('Int')
        if not report.get('execution_started') or result != 42:
            if result in range(1, len(versions) + 1):
                sys.exit(f'view-root returned the wrong cursor for version {versions[result - 1]!r}')
            if isinstance(result, int) and 100 <= result < 100 + len(checks):
                sys.exit(f'View IR layout failed: {checks[result - 100]}')
            sys.exit(f'View IR reader did not complete: {result}')


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--in', dest='compiler', required=True)
args = parser.parse_args()
template = crepus_view.ROOT / 'ui/shell/launcher/launcher-row.crepus'
ir = json.loads(subprocess.check_output(['crepus', 'native', 'ir', template]))
if ir.get('version') != 7:
    sys.exit(f"expected native View IR v7, got {ir.get('version')!r}")
crepus_view.embed(template, 'space.display')
for version in INCOMPATIBLE:
    with patch('subprocess.check_output', return_value=json.dumps(dict(ir, version=version))):
        try:
            crepus_view.embed(template, 'space.display')
        except ValueError as error:
            if 'unsupported View IR version' not in str(error):
                raise
        else:
            sys.exit(f'packager accepted version {version!r}')
check_reader(args.compiler, ir)
print('PASS: v7 scoped identity, eviction, layout, binding and theme invalidation; incompatible versions rejected')
