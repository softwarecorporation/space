#!/usr/bin/env python3
"""Test distributable default protected GUI through serial and desktop command selection."""
import argparse
import importlib.util
import json
import os
import re
from pathlib import Path
import subprocess
import sys
import time

sys.dont_write_bytecode = True
from gui_driver import CLOSED, READY, sha, window_session

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--in', dest='compiler', required=True, type=Path)
p.add_argument('--out', required=True, type=Path)
p.add_argument('--image', type=Path, help='Already built ordinary standard image; otherwise build the default')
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
                             'scripts/pack-sci-image.py', 'scripts/gui-window-evidence.py')]
sources.append(Path(__file__).resolve())
sources.append(root / 'scripts/gui_driver.py')
snapshot = {str(path.relative_to(root)): sha(path) for path in sources}
(out / 'source-hashes.json').write_text(json.dumps(snapshot, indent=2) + '\n')
report = {'status': 'running', 'compiler': str(compiler), 'compiler_sha256': sha(compiler),
          'inputs': [], 'screenshots': [], 'matrix': []}
if a.image:
    image = a.image.resolve()
else:
    environment = dict(os.environ, IN=str(compiler), BUILD_DIR=str(out / 'images'))
    environment.pop('GUI_PROFILE', None)
    with (out / 'build.log').open('w') as log:
        subprocess.run(['bash', str(root / 'scripts/build-images.sh'), '--variant', 'standard'], cwd=root,
                       env=environment, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=240)
    image = out / 'images/standard.bin'
# Certify the shipped profile rather than inferring it from serial markers.
import struct
blob = image.read_bytes()
table = struct.unpack_from('<Q', blob, 0xf00)[0] - 0x100000
magic, count = struct.unpack_from('<QQ', blob, table)
assert magic == 0x5350414345424f4f
artifacts = {}
for index in range(count):
    kind, physical, size, reserved = struct.unpack_from('<QQQQ', blob, table + 16 + index * 32)
    artifacts[kind] = blob[physical - 0x100000:physical - 0x100000 + size]
assert 68 not in artifacts and 69 not in artifacts and all(k in artifacts for k in (70, 71, 72))
native_magic = int(re.search(r'NATIVE-PROTECTED-MAGIC = (0x[0-9a-fA-F]+)', (root / 'protocol/native-protected.in').read_text())[1], 0)
for kind, grants in ((71, 20), (72, 52)):
    app = artifacts[kind]
    assert struct.unpack_from('<Q', app, 8)[0] == grants
    assert struct.unpack_from('<QQQ', app, len(app) - 64) == (native_magic, 1, 3)
report['default_boot_kinds'] = [70, 71, 72]
report['trusted_gui_fallback_artifacts_absent'] = True
report['image_sha256'] = sha(image)

with window_session(out, image, report, oracle) as gui:
    gui.wait(b'space interactive shell')
    gui.serial.sendall(b'gui apps\n'); gui.wait(READY)
    gui.shot('initial', [('', ''), ('', 'edit')], 0)
    for value in ('6', 'shift-8', '7', 'ret'):
        gui.key(value)
    gui.shot('calculated-42', [('6*7', '42'), ('', 'edit')], 0)
    gui.focus(1)
    for value in 'notes':
        gui.key(value)
    gui.key('ctrl-s')
    texts = [('6*7', '42'), ('notes', 'no disk')]
    gui.shot('edited-save-no-disk', texts, 1)
    previous_generation = 0
    for index, action in enumerate((None, 'ctrl-g', 'ctrl-o', 'ctrl-g', 'ctrl-o', 'ctrl-g')):
        if action:
            gui.key(action)
        layout = gui.shot(f'matrix-{index}-preserved', texts, 1)
        assert layout['generation'] > previous_generation
        previous_generation = layout['generation']
        report['matrix'].append([layout['output_width'], layout['output_height'], layout['scale']])
        gui.focus(0); gui.key('ret')
        gui.shot(f'matrix-{index}-left-pointer', texts, 0)
        gui.focus(1)
        gui.shot(f'matrix-{index}-right-pointer', texts, 1)
    assert set(map(tuple, report['matrix'])) == {(w, h, s) for w, h in ((1024, 768), (1280, 720), (1920, 1080)) for s in (2, 3)}
    gui.key('esc')
    gui.shot('editor-closed-calc-survives', [('6*7', '42'), None], 0)
    for value in ('backspace', '8', 'ret'):
        gui.key(value)
    gui.shot('survivor-48', [('6*8', '48'), None], 0)
    gui.key('esc'); gui.wait(CLOSED)
    gui.shot('both-closed', [None, None], -1)
    start = len(gui.data)
    gui.serial.sendall(b'gui apps\n'); gui.wait(READY, start)
    gui.shot('reopened', [('', ''), ('', 'edit')], 0)
    gui.key('esc'); gui.key('esc'); gui.wait(CLOSED, start)
    gui.shot('reopened-closed', [None, None], -1)
    start = len(gui.data)
    gui.serial.sendall(b'runapp calc\n'); gui.wait(b'calc: integer REPL', start)
    gui.serial.sendall(b'2+3*4\n'); gui.wait(b'calc: 2+3*4 = 14', start)
    gui.serial.sendall(b'q\n'); gui.wait(b'runapp: app-calc returned', start)
    # Launch through the actual desktop command registry in the same shipped
    # image. Returning must restore the desktop, not terminate its input loop.
    start = len(gui.data)
    gui.serial.sendall(b'desktop\n'); gui.wait(b'space: compositor frame ready', start)
    for cycle in range(2):
        start = len(gui.data)
        gui.monitor.sendall(b'sendkey tab 30\n'); gui.wait(b'space: launcher opened', start)
        for character in 'open calculator':
            value = 'spc' if character == ' ' else character
            gui.monitor.sendall(f'sendkey {value} 30\n'.encode()); time.sleep(.06)
        start = len(gui.data)
        gui.monitor.sendall(b'sendkey ret 30\n'); gui.wait(READY, start)
        for value in ('6', 'shift-8', '7', 'ret'): gui.key(value)
        gui.shot(f'desktop-{cycle}-calculated', [('6*7', '42'), ('', 'edit')], 0)
        gui.focus(1)
        for value in ('u', 'i', 'ctrl-s'): gui.key(value)
        gui.shot(f'desktop-{cycle}-edited', [('6*7', '42'), ('ui', 'no disk')], 1)
        gui.key('ctrl-g'); gui.key('ctrl-o')
        gui.shot(f'desktop-{cycle}-resized', [('6*7', '42'), ('ui', 'no disk')], 1)
        gui.key('esc'); gui.key('esc')
        gui.wait(b'gui: desktop output/layout/input restored', start)
        # Actual key routing after return proves the caller desktop survived.
        marker = len(gui.data)
        gui.monitor.sendall(b'sendkey tab 30\n'); gui.wait(b'space: launcher opened', marker)
        gui.monitor.sendall(b'sendkey esc 30\n'); gui.wait(b'space: launcher dismissed', marker)
    marker = len(gui.data)
    gui.monitor.sendall(b'sendkey esc 30\n'); gui.wait(b'space: compositor exited', marker)
    report['actual_desktop_command_launches'] = 2
    report['actual_cpl3_profile'] = 3
    assert snapshot == {str(path.relative_to(root)): sha(path) for path in sources}, 'source changed during run'
    assert sha(compiler) == report['compiler_sha256']
    report['status'] = 'pass'
    print('PASS actual distributable default protected SCI windows: six output/text sizes, real keyboard/pointer, exact two-face labels/content/caret/status/hints, live resize preserves state, close/survivor/reopen and ordinary app afterward')
