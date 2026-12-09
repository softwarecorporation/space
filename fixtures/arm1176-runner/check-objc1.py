"""Execute the release's pool/class sends with fixture classes; preflight Sudoku separately."""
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
for name, off, size in [('send', 0x1580, 28), ('literals', 0x15d4, 8), ('stub', 0x4dc4, 16),
                        ('pool-prefix', 0x1534, 0x1580-0x1534), ('pool-literals', 0x15c8, 12),
                        ('argv-restore',0x159c,8), ('will-terminate',0x1d44,0x1d90-0x1d44),
                        ('board-bounds',0x275c,0x90), ('board-super-stub',0x4ee4,16),
                        ('board-strings',0x43ac,0x4974-0x43ac), ('board-ivars',0x6278,28),
                        ('board-method',0x6364,12), ('board-meta',0x6538,48), ('board-class',0x65f8,48),
                        ('app-ivars',0x6240,4+4*12), ('ivar-strings',0x46f8,0x4780-0x46f8)]:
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
def symbols(obj):
    listing = subprocess.check_output(['llvm-nm-19',out/obj], text=True)
    return {name: int(addr,16) for addr, _, name in (line.split() for line in listing.splitlines())}


syms = symbols('identity.o')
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
                 'ARM ObjC1 unsupported metadata section at 8698\n'+refusal))
run(*bundle_pack)
boot(out/'controls.bin', commands, out/'controls.log')

# The identical release prefix targets these slots and stub. Only the observer
# after mov r2,r0 is fixture code; stop there instead of calling UIApplicationMain.
def observer(source, base, *flags):
    run('clang-19', '-target', 'armv6-none-eabi', '-marm', '-Os', '-ffreestanding', '-fno-jump-tables',
        *flags, '-c', here/source, '-o', 'observer.o')
    run('ld.lld-19', '-m', 'armelf', f'-Ttext={base:#x}', f'--section-start=.rodata={base+2048:#x}',
        '--defsym=send=0x5dc4','-e','observer','observer.o','-o','observer.elf')
    assert symbols('observer.elf')['observer']==base
    run('llvm-objcopy-19', '-O', 'binary', '--only-section=.text', '--only-section=.rodata', 'observer.elf','observer.bin')


observer('foundation-client.c',0x2800)

fheader = header.replace('dylibs 2','dylibs 3')
fresult = result.replace(header,fheader)
for name, flags, expected in [('foundation', [], fresult+'95'), ('moved-class',['-DSHIFT_CLASS'],fresult+'95'),
                              ('absent-foundation',['-DABSENT_FOUNDATION'],
                               header+'ARM ObjC1 class CheckChild requires superclass NSObject\n'+refusal)]:
    run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT',*flags,'-c',here/'objc1-class.S','-o',name+'.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary',name+'.o','-o',name+'.macho')
    run(*pack, name+'.bin', f'20:{out/(name+".macho")}', lib, f'45:{a.translator.resolve()}')
    boot(out/(name+'.bin'), [('darwinrun class',expected)]*(2 if name=='foundation' else 1), out/(name+'.log'))
assert symbols('foundation.o')['child'] != symbols('moved-class.o')['child']

fexe = (out/'foundation.macho').read_bytes()
fsym = symbols('foundation.o')
bundle_pack = [*pack,'pool-controls.bin', f'20:{bundle}', lib]
commands = []
pool_exception = 'ARM exception\ndarwin: process exit 1'
for mode, name, expected in [(1,'no-pool',fheader+pool_exception),(2,'pool-full',fheader+pool_exception),
                             (3,'arena-full',fresult+'96'),(4,'sealed-root',fheader+'ARM memory denied\ndarwin: process exit 1'),
                             (5,'wrong-pool',fheader+pool_exception),(6,'queue-limit',fresult+'97'),
                             (7,'nested-limit',fresult+'98'),(8,'nested-full',fheader+pool_exception)]:
    changed = bytearray(fexe)
    struct.pack_into('<I',changed,fsym['mode'],mode)
    (resources/name).write_bytes(changed)
    bundle_pack.extend(['--bundle-resource',name])
    commands.append(('darwinrun check '+guest_dir+name,expected))
path = fexe.index(b'/System/Library/Frameworks/Foundation.framework/Foundation\0')
assert struct.unpack_from('<I',fexe,path-4)==(300<<16,)
for name, offset, value, expected in [
        ('incompatible-foundation',path-4,301<<16,'ARM unsupported image profile; no entry\ndarwin: process exit 2'),
        ('short-subclass',fsym['child']+20,0,refusal)]:
    changed = bytearray(fexe)
    struct.pack_into('<I',changed,offset,value)
    (resources/name).write_bytes(changed)
    bundle_pack.extend(['--bundle-resource',name])
    commands.append(('darwinrun check '+guest_dir+name,fheader+expected))
run(*bundle_pack)
boot(out/'pool-controls.bin',commands,out/'pool-controls.log')

observer('principal-client.c',0x3200)
uheader=header.replace('dylibs 2','dylibs 4')
uresult=result.replace(header,uheader)
for name, flags, launches in [
        ('principal',[],[('',uresult+'101'),(' save',uresult+'102'),(' run',uheader+pool_exception),('',uresult+'101')]),
        ('no-uikit',['-DABSENT_UIKIT'],[('',fheader+'ARM ObjC1 class CheckChild requires superclass UIApplication\n'+refusal)]),
        ('no-app-foundation',['-DABSENT_FOUNDATION'],[('',fheader+'ARM UIKit requires Foundation; no entry\ndarwin: process exit 2')])]:
    run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DUIKIT_CLIENT',*flags,'-c',here/'objc1-class.S','-o',name+'.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary',name+'.o','-o',name+'.macho')
    run(*pack,name+'.bin',f'20:{out/(name+".macho")}',lib,f'45:{a.translator.resolve()}')
    boot(out/(name+'.bin'), [('darwinrun class'+arg,answer) for arg,answer in launches], out/(name+'.log'))

psym=symbols('principal.o')
principal=(out/'principal.macho').read_bytes()
bundle_pack=[*pack,'ivar-controls.bin',f'20:{bundle}',lib]
commands=[]
for name,symbol,field,value in [('parent-overlap','ivars',12,8),('field-overlap','ivars',24,12),('past-instance','ivars',48,28),
                                ('unsupported-type','ivars',8,0x1000+psym['voidtype']),('bad-ivar-count','ivars',0,17),
                                ('orphan-list','child',24,0),('aliased-list','probe',24,0x8000+psym['ivars']-psym['refs'])]:
    changed=bytearray(principal)
    struct.pack_into('<I',changed,psym[symbol]+field,value)
    (resources/name).write_bytes(changed)
    bundle_pack.extend(['--bundle-resource',name])
    commands.append(('darwinrun check '+guest_dir+name,uheader+refusal))
run(*bundle_pack)
boot(out/'ivar-controls.bin',commands,out/'ivar-controls.log')

observer('view-client.c',0x2800,'-mfpu=vfp','-mfloat-abi=softfp')
run('clang-19','-target','armv6-none-eabi','-c',here/'view-client.S','-o','view.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','view.o','-o','view.macho')
view=(out/'view.macho').read_bytes()
vheader='ARMv6 entry 2400 segments 5 dylibs 4 imports 4 indirect 5 relocations 0\n'
bundle_pack=[*pack,'view-controls.bin',f'20:{bundle}',lib]
commands=[]
for name,offset,value,expected in [('view',None,0,'ARM interpreted _exit\ndarwin: process exit 103'),
        ('view-short-prefix',0x6278+12,24,refusal), ('view-bounds-trap',0x27a8,0xe7f000f0,pool_exception)]:
    changed=bytearray(view)
    if offset is not None:
        struct.pack_into('<I',changed,offset,value)
    (resources/name).write_bytes(changed)
    bundle_pack.extend(['--bundle-resource',name])
    commands.append(('darwinrun check '+guest_dir+name,vheader+expected))
run(*bundle_pack)
boot(out/'view-controls.bin',commands,out/'view-controls.log')

run(*pack,'release.bin',f'20:{a.sudoku.resolve()}',lib,f'45:{a.translator.resolve()}')
boot(out/'release.bin',[('darwinrun Sudoku',
    'ARMv6 entry 2310 segments 6 dylibs 10 imports 56 indirect 72 relocations 36\n'
    'ARM resolved 21/108 references; first unsupported 5db4 _UIApplicationMain from /System/Library/Frameworks/UIKit.framework/UIKit\n'
    'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')],out/'release.log')
