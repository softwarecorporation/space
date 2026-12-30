#!/usr/bin/env python3
"""Actual GUI Ctrl-S save/reopen/reboot on one exclusively owned NVMe disk."""
import argparse
from datetime import datetime, timezone
import importlib.util
import json
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

sys.dont_write_bytecode = True
from gui_driver import Boot, CLOSED, READY, Persistence, sha

ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--in', dest='compiler', required=True)
p.add_argument('--out', type=Path, required=True, help='New/empty evidence directory; creates its own disk')
a = p.parse_args()
out = a.out.resolve()
if out.exists() and any(out.iterdir()):
    p.error('--out must be new or empty')
out.mkdir(parents=True, exist_ok=True)
compiler = Path(a.compiler).resolve()

sources = [x for folder in ('components','kernel','protocol') for x in (ROOT/folder).rglob('*.in')]
sources += [ROOT/'boot/multiboot.asm', ROOT/'scripts/build-images.sh', ROOT/'scripts/pack-gui-sci.py', ROOT/'scripts/gui-window-evidence.py', Path(__file__).resolve()]
sources.append(ROOT / 'scripts/gui_driver.py')
snapshot = {str(x.relative_to(ROOT)): sha(x) for x in sources}
report = {'started_utc': datetime.now(timezone.utc).isoformat(), 'compiler': str(compiler), 'compiler_sha256':sha(compiler), 'boots': [], 'status':'running'}
images = out / 'images'
images.mkdir()
image = images / 'standard.bin'
# Temporary shell dispatch changes only this proof image; repository defaults
# and trusted/minimal shell sources stay untouched.
def absolute_imports(path):
    return re.sub(r'import "([^"]+)"', lambda m: 'import ' + json.dumps(str((path.parent / m[1]).resolve())), path.read_text())
shell_path = ROOT / 'components/shell/shell.in'
shell = absolute_imports(shell_path)
assert shell.count('gui-desktop-run(port)') == 1
shell = shell.replace('gui-desktop-run(port)', 'gui-protected-session-run(port)')
(images / 'shell.in').write_text(shell)
hub = absolute_imports(ROOT / 'components/diagnostics-hub.in')
hub = hub.replace(json.dumps(str(shell_path)), json.dumps(str(images / 'shell.in')))
(images / 'diagnostics-hub.in').write_text(hub)
source = (ROOT / 'kernel/kernel-root.in').read_text()
source = re.sub(r'import "\.\./([^"]+)"', lambda m: 'import ' + json.dumps(str(ROOT / m[1])), source)
source = source.replace(json.dumps(str(ROOT / 'components/diagnostics-hub.in')), json.dumps(str(images / 'diagnostics-hub.in')))
source = 'import ' + json.dumps(str(ROOT / 'components/gui-protected-session-run.in')) + '\n' + source
source = source.replace('  shell(port)', '  if gui-protected-launch-valid() != 1 && gui-protected-bootstrap() != 1 { panic("protected GUI boot launch") }\n  if out-set-bga-mode(port, 1024, 768, 100, 100) <= 0 { panic("protected GUI boot output") }\n  shell(port)')
(images / 'kernel.in').write_text(source)
commands = [['nasm', '-f', 'bin', str(ROOT / 'boot/multiboot.asm'), '-o', str(images / 'trampoline.bin')]]
for name in ('calc', 'editor'):
    commands += [[str(compiler), 'compile', '--path', str(ROOT / f'components/app-protected-window-{name}.in'),
                  '--entry', 'client-entry', '--emit', 'sci', '--base', '0x60000000', '--target', 'native',
                  '--target-triple', 'x86_64-unknown-none', '--out', str(images / f'{name}.raw.sci')],
                 ['python3', str(ROOT / 'scripts/pack-gui-sci.py'), str(images / f'{name}.raw.sci'),
                  str(images / f'{name}.raw.component-metadata.json'), str(images / f'{name}.sci'), '--protected']]
commands += [[str(compiler), 'compile', '--path', str(ROOT / 'components/devices/input.in'), '--entry', 'input-poll-entry',
              '--emit', 'sci', '--base', '0x50000000', '--target', 'native', '--target-triple', 'x86_64-unknown-none',
              '--out', str(images / 'input.sci')],
             [str(compiler), 'compile', '--path', str(images / 'kernel.in'), '--entry', 'kernel-entry', '--emit', 'boot',
              '--trampoline', str(images / 'trampoline.bin'), '--target', 'native', '--target-triple', 'x86_64-unknown-none',
              '--linkage', 'static-lib', '--out', str(images / 'kernel.bin')],
             ['python3', str(ROOT / 'scripts/pack-sci-image.py'), str(images / 'kernel.bin'), str(image),
              f'70:{images}/input.sci', f'71:{images}/calc.sci', f'72:{images}/editor.sci']]
with (out / 'build.log').open('w') as log:
    for command in commands:
        subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, check=True, timeout=240)
report['image_sha256'] = sha(image)
spec = importlib.util.spec_from_file_location('native_disk_oracle', ROOT/'scripts/check-native-persistence.py')
oracle = importlib.util.module_from_spec(spec); spec.loader.exec_module(oracle)
spec = importlib.util.spec_from_file_location('window_evidence', ROOT/'scripts/gui-window-evidence.py')
window_module = importlib.util.module_from_spec(spec); spec.loader.exec_module(window_module)
window_oracle = window_module.WindowEvidence(ROOT,protected=True)
readable = True
report['gui_profile'] = 'protected-window-cpl3'
session = Persistence(ROOT, out, report, oracle, window_oracle, readable)

try:
    boot=Boot(session, 'boot-a-save',image)
    try:
        boot.command('format',b'disk formatted')
        boot.command('gui apps',READY)
        for key in ('6','shift-8','7','ret'):boot.key(key)
        boot.editor_focus()
        for key in 'persist':boot.key(key)
        boot.key('8');boot.key('x')  # Full8byte field; ninth printable key is refused.
        boot.key('ctrl-s');boot.pixels('saved-persist', [('6*7','42'),('persist8','saved')])
        if readable:
            boot.key('ctrl-g');boot.key('ctrl-o')
            boot.pixels('saved-persist-after-scale-resize',[('6*7','42'),('persist8','saved')])
        boot.key('esc');boot.pixels('editor-closed-calc-alive',[('6*7','42'),None])
        for key in ('backspace','8','ret'):boot.key(key)
        boot.pixels('surviving-calc48',[('6*8','48'),None]);boot.key('esc');boot.wait(CLOSED)
        boot.command('gui apps',READY);boot.pixels('same-boot-reopen',[('',''),('persist8','loaded')]);boot.close_both()
    finally:boot.close()
    session.disk_check(b'persist8')
    boot=Boot(session, 'boot-b-reboot-shrink',image)
    try:
        boot.command('gui apps',READY);boot.pixels('reboot-persist',[('',''),('persist8','loaded')]);boot.editor_focus()
        for _ in range(5):boot.key('backspace')
        boot.key('ctrl-s');boot.pixels('saved-shorter-per',[('',''),('per','saved')]);boot.close_both()
    finally:boot.close()
    before_denied=session.disk_check(b'per')
    # Deliberate negative artifact: strip storage from only the editor manifest
    # after production packaging. This image cannot pass the named app policy.
    denied=bytearray(image.read_bytes());table=struct.unpack_from('<Q',denied,0xF00)[0]-0x100000;count=struct.unpack_from('<Q',denied,table+8)[0]
    for index in range(count):
        kind,physical,size,_=struct.unpack_from('<QQQQ',denied,table+16+index*32)
        if kind==72:
            offset=physical-0x100000;assert struct.unpack_from('<Q',denied,offset+8)[0]==52;struct.pack_into('<Q',denied,offset+8,20);break
    else:raise AssertionError('editor missing from ordinary standard image')
    denied_image=out/'denied-storage.bin';denied_image.write_bytes(denied)
    report['negative_artifact']={'sha256':sha(denied_image),'mutation':'editor required mask52→20, intentionally outside production packaging policy'}
    boot=Boot(session, 'boot-c-storage-denied',denied_image)
    try:
        boot.command('gui apps', b'gui: native session unavailable or failed')
        # Profile3 refuses mismatched declaration/grants before editor entry;
        # the pending calculator is also fenced by the session cleanup wrapper.
    finally:boot.close()
    assert session.disk_check(b'per')==before_denied,'missing storage grant mutated target inode'
    boot=Boot(session, 'boot-d-reboot-empty',image)
    try:
        boot.command('gui apps',READY);boot.pixels('reboot-per-after-denial',[('',''),('per','loaded')]);boot.editor_focus()
        for _ in range(3):boot.key('backspace')
        boot.key('ctrl-s');boot.pixels('saved-empty',[('',''),('','saved')]);boot.close_both()
    finally:boot.close()
    session.disk_check(b'')
    boot=Boot(session, 'boot-e-reboot-empty',image)
    try:
        boot.command('gui apps',READY);boot.pixels('reboot-empty',[('',''),('','loaded')]);boot.close_both()
    finally:boot.close()
    session.disk_check(b'')
    changed = [str(x.relative_to(ROOT)) for x in sources if snapshot[str(x.relative_to(ROOT))] != sha(x)]
    assert not changed, 'source changed during run; rerun for consistent evidence: '+', '.join(changed)
    assert report['compiler_sha256']==sha(compiler)
    report.update(status='pass',finished_utc=datetime.now(timezone.utc).isoformat(),disk_final_sha256=sha(session.disk))
    (out/'source-hashes.json').write_text(json.dumps(snapshot,indent=2)+'\n')
except Exception as error:
    report.update(status='failed',error=str(error));raise
finally:
    (out/'report.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS actual protected CPL3 GUI Ctrl-S: owned NVMe fiveboots, exact saved/shortened/empty text reopen, calculator survival, denied storage leaves target inode/bytes unchanged')
