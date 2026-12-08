"""Execute the release's class-send instructions with local classes; inspect Sudoku separately."""
import argparse
import hashlib
from pathlib import Path
import plistlib
import runpy
import shutil
import struct
import subprocess
import sys

here = Path(__file__).resolve().parent
root = here.parents[1]
p = argparse.ArgumentParser(description=__doc__)
for name in ('iphone-sdk', 'kernel', 'libsystem', 'runner', 'translator', 'sudoku', 'build-dir'):
    p.add_argument('--'+name, type=Path, required=True)
a = p.parse_args()
out = a.build_dir.resolve()
out.mkdir(parents=True, exist_ok=True)
release = a.sudoku.read_bytes()
assert hashlib.sha256(release).hexdigest() == '1e6599a692bf3882d40c321515d730ebca98e37cba80489ad44ffaffddf3624c'
for name, off, size in [('send', 0x1580, 28), ('literals', 0x15d4, 8), ('stub', 0x4dc4, 16)]:
    (out/(name+'.bin')).write_bytes(release[off:off+size])


def run(*cmd):
    subprocess.run(cmd, check=True, cwd=out)


for name, flags in [('identity', []), ('other-result', ['-DRETURN_METACLASS'])]:
    run('clang-19', '-target', 'armv6-apple-ios2.0', '-marm', '-Os', '-isysroot', a.iphone_sdk.resolve(),
        '-fobjc-runtime=macosx-fragile-10.5', *flags, '-c', here/'objc1-class.m', '-o', 'class.o')
    disasm = subprocess.check_output(['llvm-objdump-19','--macho','-d',out/'class.o'], text=True)
    assert '+[CheckRoot class]:' in disasm and 'bx\tlr' in disasm, disasm
    run('llvm-objcopy-19', '--dump-section', '__TEXT,__text=class-imp.text', 'class.o')
    run('clang-19', '-target', 'armv6-none-eabi', '-c', here/'objc1-class.S', '-o', name+'.o')
    run('ld.lld-19', '-m', 'armelf', '-Ttext=0', '--oformat=binary', name+'.o', '-o', name+'.macho')

header = 'ARMv6 entry 2400 segments 5 dylibs 2 imports 2 indirect 3 relocations 0\n'
result = header + 'ARM interpreted _exit\ndarwin: process exit '
refusal = 'ARM unsupported ObjC1 class graph; no entry\ndarwin: process exit 2'
boot = runpy.run_path(str(root/'scripts/check-arm1176-sudoku.py'))['boot']
pack = [sys.executable, root/'scripts/pack-sci-image.py', a.kernel.resolve()]
lib = f'21:{a.libsystem.resolve()}'
exe = out/'identity.macho'
run(*pack, 'identity.bin', f'20:{exe}', lib, f'45:{a.translator.resolve()}')
boot(out/'identity.bin', [('darwinrun class', result+'93')]*2, out/'identity.log')

# Linker symbols locate the fields in this fixture; the release has a different layout.
listing = subprocess.check_output(['llvm-nm-19',out/'identity.o'], text=True)
syms = {name: int(addr,16) for addr, _, name in (line.split() for line in listing.splitlines())}
original = exe.read_bytes()
cases = [('other-result', (out/'other-result.macho').read_bytes(), result+'1')]
hook = bytearray(original)
selector = syms['selector']
assert hook[selector:selector+6] == b'class\0'
hook[selector:selector+6] = b'load\0\0'
cases.append(('unsupported-load',hook,header+refusal))
for name, writes, expected in [
        ('absent-parent', [('child',4,0x1000+syms['external']), ('meta',52,0x1000+syms['external'])],
         header+'ARM ObjC1 class CheckChild requires superclass UnavailableParent\n'+refusal),
        ('cycle', [('child',4,0x1000+syms['childname']), ('meta',52,0x1000+syms['childname'])], header+refusal),
        ('bad-imp', [('methods',16,0x8004)], header+refusal),
        ('bad-name', [('refs',4,0x6074)], header+refusal),
        ('selector-miss', [('sels',0,0x1000+syms['external'])], header+'ARM exception\ndarwin: process exit 1'),
        # After a successful send, r2 is the class. A guest store there must fault.
        ('sealed', [('observe',0,0xe5820000)], header+'ARM memory denied\ndarwin: process exit 1')]:
    changed = bytearray(original)
    for sym, offset, value in writes:
        struct.pack_into('<I',changed,syms[sym]+offset,value)
    cases.append((name,changed,expected))

bundle = out/'Check.app'
contents = bundle/'Contents'
resources = contents/'Resources'
resources.mkdir(parents=True, exist_ok=True)
(contents/'MacOS').mkdir(exist_ok=True)
(contents/'Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable':'check'}))
shutil.copyfile(a.runner, contents/'MacOS/check')
bundle_pack = [*pack,'controls.bin', f'20:{bundle}', lib]
commands = []
guest_dir = '/Applications/Check.app/Contents/Resources/'
for name, payload, expected in cases:
    (resources/name).write_bytes(payload)
    bundle_pack.extend(['--bundle-resource', name])
    commands.append(('darwinrun check '+guest_dir+name,expected))
(resources/'Sudoku').write_bytes(release)
bundle_pack.extend(['--bundle-resource','Sudoku'])
commands.append(('darwinrun check --inspect-objc1 '+guest_dir+'Sudoku',
                 'ARM ObjC1 class Sudoku requires superclass UIApplication\n'+refusal))
run(*bundle_pack)
boot(out/'controls.bin', commands, out/'controls.log')
