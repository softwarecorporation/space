#!/usr/bin/env python3
"""Actual default standard-image dispatch and peer recovery with controlled hostile GUI app."""
import argparse
import importlib.util
import json
import os
import re
from pathlib import Path
import subprocess
import sys

sys.dont_write_bytecode = True
from gui_driver import CLOSED, READY, sha, window_session

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--in', dest='compiler', required=True, type=Path)
p.add_argument('--out', required=True, type=Path)
a = p.parse_args()
root = Path(__file__).resolve().parents[1]
out = a.out.resolve()
if out.exists() and any(out.iterdir()):
    p.error('--out must be new or empty')
out.mkdir(parents=True, exist_ok=True)
compiler = a.compiler.resolve()
spec = importlib.util.spec_from_file_location('window_evidence', root / 'scripts/gui-window-evidence.py')
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
oracle = module.WindowEvidence(root,protected=True)

sources = [p for directory in ('components', 'kernel', 'protocol') for p in (root / directory).rglob('*.in')]
sources += [root / s for s in ('boot/multiboot.asm', 'scripts/build-images.sh', 'scripts/pack-gui-sci.py',
                             'scripts/pack-sci-image.py', 'scripts/gui-window-evidence.py',
                             'fixtures/gui-protected-readable/session.in',
                             'fixtures/gui-protected-readable/input-nonzero.in',
                             'fixtures/gui-protected-readable/input-malformed.in')]
sources.append(Path(__file__).resolve())
sources.append(root / 'scripts/gui_driver.py')
snapshot = {str(path.relative_to(root)): sha(path) for path in sources}
(out / 'source-hashes.json').write_text(json.dumps(snapshot, indent=2) + '\n')
report = {'status': 'running', 'compiler': str(compiler), 'compiler_sha256': sha(compiler),
          'inputs': [], 'screenshots': [], 'matrix': []}
images = out / 'images'
environment = dict(os.environ, IN=str(compiler), BUILD_DIR=str(images))
environment.pop('GUI_PROFILE', None)
with (out / 'build.log').open('w') as log:
    subprocess.run(['bash', str(root / 'scripts/build-images.sh'), '--variant', 'standard'],
                   env=environment, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=240)
# Keep the actual default kernel, editor, seat and installed CLI artifacts.
# Only the calculator becomes an explicitly controlled hostile test artifact.
app = (root / 'components/app-protected-window-calc.in').read_text()
app = re.sub(r'import "([^"]+)"', lambda m: 'import ' + json.dumps(str((root / 'components' / m[1]).resolve())), app)
app += '\ninterrupt fn abort() -> void {}\n'
app = app.replace('    if code == -1', """    if code == 1 { store64(NATIVE-PROTECTED-IMAGE, 0) }
    if code == 2 { store64(0x70000000, 0) }
    if code == 3 { store8(0x70001000, 0xc3); return invoke-native1(0x70001000, 0) }
    if code == 4 { abort(); return -4 }
    if code == 5 { while true {} }
    if code == 6 { chan-page-send-frame(0x70000000, SPDP-OBJ-SURFACE, SPDP-SURFACE-COMMIT, 0, 0) }
    if code == -1""")
(out / 'hostile-readable-calc.in').write_text(app)
with (out / 'hostile-build.log').open('w') as log:
    subprocess.run([str(compiler), 'compile', '--path', str(out / 'hostile-readable-calc.in'),
                    '--entry', 'client-entry', '--emit', 'sci', '--base', '0x60000000', '--target', 'native',
                    '--target-triple', 'x86_64-unknown-none', '--out', str(out / 'hostile.raw.sci')],
                   stdout=log, stderr=subprocess.STDOUT, check=True, timeout=180)
    subprocess.run(['python3', str(root / 'scripts/pack-gui-sci.py'), str(out / 'hostile.raw.sci'),
                    str(out / 'hostile.raw.component-metadata.json'), str(out / 'hostile.sci'), '--protected'],
                   stdout=log, stderr=subprocess.STDOUT, check=True, timeout=30)
import struct
blob = (images / 'standard.bin').read_bytes()
table = struct.unpack_from('<Q', blob, 0xf00)[0] - 0x100000
magic, count = struct.unpack_from('<QQ', blob, table)
assert magic == 0x5350414345424f4f
specs = []
for index in range(count):
    kind, physical, size, reserved = struct.unpack_from('<QQQQ', blob, table + 16 + index * 32)
    assert reserved == 0
    artifact = out / f'kind-{kind}.sci'
    artifact.write_bytes(blob[physical - 0x100000:physical - 0x100000 + size])
    if kind == 71: artifact = out / 'hostile.sci'
    specs.append(f'{kind}:{artifact}')
image = out / 'controlled-hostile-standard.bin'
with (out / 'pack.log').open('w') as log:
    subprocess.run(['python3', str(root / 'scripts/pack-sci-image.py'), str(images / 'kernel-standard.bin'), str(image), *specs],
                   stdout=log, stderr=subprocess.STDOUT, check=True, timeout=30)
report['original_default_image_sha256'] = sha(images / 'standard.bin')
report['scope'] = 'unchanged default kernel/dispatcher/seat/editor/CLI; only calculator is controlled hostile fixture'
report['image_sha256'] = sha(image)

with window_session(out, image, report, oracle) as gui:
    gui.wait(b'space interactive shell')
    for index in range(6):
        cursor = len(gui.data)
        gui.serial.sendall(b'gui apps\n'); gui.wait(READY, cursor)
        gui.shot(f'fault-{index}-initial', [('', ''), ('', 'edit')], 0)
        start = len(gui.data)
        trigger = ('ctrl-a', 'ctrl-b', 'ctrl-c', 'ctrl-d', 'ctrl-e', 'ctrl-f')[index]
        report['inputs'].append({'fault_key': trigger, 'serial_offset': start})
        gui.monitor.sendall(f'sendkey {trigger} 30\n'.encode())
        gui.wait(b'gui-protected: failed app retired; survivor interactive', start)
        for value in ('o', 'k', 'ctrl-s'): gui.key(value)
        gui.shot(f'fault-{index}-peer-interactive', [None, ('ok', 'no disk')], 1)
        gui.key('esc'); gui.wait(CLOSED, start)
    marker = len(gui.data)
    gui.serial.sendall(b'runapp calc\n'); gui.wait(b'calc: integer REPL', marker)
    gui.serial.sendall(b'2+3*4\n'); gui.wait(b'calc: 2+3*4 = 14', marker)
    gui.serial.sendall(b'q\n'); gui.wait(b'runapp: app-calc returned', marker)
    assert snapshot == {str(path.relative_to(root)): sha(path) for path in sources}, 'source changed during run'
    assert sha(compiler) == report['compiler_sha256']
    report['status'] = 'pass'
    report['actual_cpl3_profile'] = 3
    report['trusted_input_driver'] = True
    report['session_failures'] = ['text-write', 'ring-write', 'canvas-execute', 'abort', 'deadline', 'malformed-reply']
    report['actual_default_dispatcher'] = True
    print('PASS actual default-image protected GUI session: fault/abort/deadline/malformed peer recovery, real keyboard and exact peer pixels, ordinary CLI survives')
