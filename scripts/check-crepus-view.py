#!/usr/bin/env python3
"""Check the producer, packager and Space View IR reader, without rendering."""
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
    reader = driver[driver.index('fn view-is('):driver.index('fn view-paint(')]
    heap = bytearray([0])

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
    source = f"""var heap:[Int]=[{','.join(map(str, heap))}];
fn load8(p:Int)->Int{{return heap[p];}}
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
        result = report.get('eval_result', {}).get('Int')
        if not report.get('execution_started') or result != 42:
            if result in range(1, len(versions) + 1):
                sys.exit(f'view-root returned the wrong cursor for version {versions[result - 1]!r}')
            sys.exit(f'View IR reader did not complete: {result}')


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--in', dest='compiler', required=True)
args = parser.parse_args()
template = crepus_view.ROOT / 'ui/launcher-row.crepus'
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
print('PASS: native View IR v7; packager and Space reader reject v5, v8, v70 and string versions')
