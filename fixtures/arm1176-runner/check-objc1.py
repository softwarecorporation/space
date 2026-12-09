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
                        ('launch-call-return',0x15a4,0x24), ('launch-stub',0x4db4,16),
                        ('work-area-send',0x15dc,0x1630-0x15dc), ('work-area-literals',0x1890,8),
                        ('work-area-stub',0x4dd4,16),
                        ('window-prefix',0x15dc,0x16a4-0x15dc), ('window-literals',0x1890,32),
                        ('window-receiver',0x16a4,4),
                        ('window-sends',0x16a8,0x16f8-0x16a8),
                        ('navigation-method',0x15dc,0x196c-0x15dc),('navigation-sels',0x6044,0x3c),
                        ('navigation-pool',0x6000,4),('navigation-classes',0x6008,12),
                        ('navigation-left',0x5104,12),('navigation-right',0x5114,12),
                        ('window-selectors',0x6044,32),
                        ('draw-prefix',0x1ec4,0x1fc4-0x1ec4), ('draw-literals',0x2194,20),
                        ('draw-colors',0x4fa4,32), ('grid-method',0x1ec4,0x21bc-0x1ec4),
                        ('render-method',0x237c,0x26a0-0x237c), ('render-font',0x4780,6), ('render-colors',0x4fc4,48),
                        ('save-call',0x24c0,8), ('matrix-call',0x2518,44), ('restore-call',0x2574,8),
                        ('board-bounds',0x275c,0x90), ('board-super-stub',0x4ee4,16),
                        ('board-strings',0x43ac,0x4974-0x43ac), ('board-ivars',0x6278,28),
                        ('board-method',0x6364,12), ('board-meta',0x6538,48), ('board-class',0x65f8,48),
                        ('cell-rect',0x28ec,0x2954-0x28ec), ('cell-fields',0x2a0c,0x2aec-0x2a0c),
                        ('cell-strings',0x43ac,0x4ae8-0x43ac), ('cell-ivars',0x6298,40),
                        ('cell-methods',0x63e8,72), ('cell-meta',0x6568,48), ('cell-class',0x6628,48),
                        ('cell-adoption',0x6688,0x66c0-0x6688),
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
        ('short-local-child', [('cls',20,8),('child',20,4)], header+refusal),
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
                 'ARM ObjC1 unresolved class reference UIAlertSheet\n'+refusal))
run(*bundle_pack)
boot(out/'controls.bin', commands, out/'controls.log')

# The identical release prefix targets these slots and stub. Only the observer
# after mov r2,r0 is fixture code; stop there instead of calling UIApplicationMain.
def observer(source, base, *flags, link=()):
    run('clang-19', '-target', 'armv6-none-eabi', '-marm', '-Os', '-ffreestanding', '-fno-jump-tables',
        *flags, '-c', here/source, '-o', 'observer.o')
    run('ld.lld-19', '-m', 'armelf', f'-Ttext={base:#x}', f'--section-start=.rodata={base+2048:#x}',
        '--defsym=send=0x5dc4',*link,'-e','observer','observer.o','-o','observer.elf')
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

observer('seat-client.c',0x3200,'-mfpu=vfp','-mfloat-abi=softfp',link=('-T',a.translator.resolve().with_name('uikit-seat.ld')))
imp=symbols('observer.elf')['seat_callback']
run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DUIKIT_CLIENT','-DSEAT_CLIENT',
    f'-DSEAT_IMP={imp}', '-c',here/'objc1-class.S','-o','seat.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','seat.o','-o','seat.macho')
assert (out/'seat.macho').read_bytes()[0x1534:0x15a4]==release[0x1534:0x15a4]
run(*pack,'seat.bin',f'20:{out/"seat.macho"}',lib,f'45:{a.translator.resolve()}')
run(sys.executable,here/'check-focused-input.py',out/'seat.bin',out)

observer('launch-client.c',0x3200,'-mfpu=vfp','-mfloat-abi=softfp')
launch=symbols('observer.elf')
run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DUIKIT_CLIENT','-DSEAT_CLIENT','-DLAUNCH_CLIENT',
    f'-DSEAT_IMP={launch["event"]}',f'-DTERM_IMP={launch["terminating"]}',f'-DLAUNCH_IMP={launch["launched"]}',
    f'-DARGS_IMP={launch["observer"]}','-c',here/'objc1-class.S','-o','launch.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','launch.o','-o','launch.macho')
fixture=(out/'launch.macho').read_bytes()
for lo,hi in [(0x1534,0x15dc),(0x4db4,0x4dd4)]: assert fixture[lo:hi]==release[lo:hi]
run(*pack,'launch.bin',f'20:{out/"launch.macho"}',lib,f'45:{a.translator.resolve()}')
run(sys.executable,here/'check-focused-input.py',out/'launch.bin',out,'--launch')

observer('event-client.c',0x3200,'-mfpu=vfp','-mfloat-abi=softfp')
hooks=symbols('observer.elf')
run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DUIKIT_CLIENT','-DSEAT_CLIENT','-DLAUNCH_CLIENT',
    '-DEVENT_CLIENT',f'-DSEAT_IMP={hooks["event"]}',f'-DTERM_IMP={hooks["terminating"]}',
    f'-DLAUNCH_IMP={hooks["launched"]}',f'-DARGS_IMP={hooks["observer"]}','-c',here/'objc1-class.S','-o','pointer.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','pointer.o','-o','pointer.macho')
run(*pack,'pointer.bin',f'20:{out/"pointer.macho"}',lib,f'45:{a.translator.resolve()}')
run(sys.executable,here/'check-focused-input.py',out/'pointer.bin',out,'--pointer')

observer('navigation-client.c',0x3200,'-mfpu=vfp','-mfloat-abi=softfp',link=('--defsym=init_application=0x25dc',))
nav=symbols('observer.elf')
run('clang-19','-target','armv6-none-eabi',*(f'-D{k}={nav[v]}' for k,v in
    [('LAUNCHED','observer'),('CLICK','clicked'),('KEY','key'),('DRAW','draw'),('UTF8','utf8')]),
    '-c',here/'navigation-client.S','-o','navigation.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','navigation.o','-o','navigation.macho')
assert (out/'navigation.macho').read_bytes()[0x15dc:0x196c]==release[0x15dc:0x196c]
run(*pack,'navigation.bin',f'20:{out/"navigation.macho"}',lib,f'45:{a.translator.resolve()}')
run(sys.executable,here/'check-navigation.py',out/'navigation.bin',out)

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
    why='ARM ObjC1 unsupported ivar CheckChild._window type v8@0:4\n' if name=='unsupported-type' else ''
    commands.append(('darwinrun check '+guest_dir+name,uheader+why+refusal))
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

run('clang-19','-target','armv6-none-eabi','-c',here/'work-area-client.S','-o','area.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','area.o','-o','area.macho')
run(*pack,'area.bin',f'20:{out/"area.macho"}',lib,f'45:{a.translator.resolve()}')
denied=uheader+'ARM display metadata denied\ndarwin: process exit 1'
boot(out/'area.bin', [('darwinrun area',denied), ('darwinrun --display-info area',uresult+'105'),
                      ('fb scale 3','space: text scale 3'), ('darwinrun --display-info area',uresult+'106'),
                      ('darwinrun area',denied), ('darwinrun area --display-info',denied)],out/'area.log')
bad=bytearray((out/'area.macho').read_bytes())
assert struct.unpack_from('<I',bad,0x1628)==(0xe2470090,)  # sub r0,r7,#144
struct.pack_into('<I',bad,0x1628,0xe1a0000a)  # mov r0,r10: last eight bytes of the ARM stack page
(out/'area-short.macho').write_bytes(bad)
run(*pack,'area-short.bin',f'20:{out/"area-short.macho"}',lib,f'45:{a.translator.resolve()}')
boot(out/'area-short.bin',[('darwinrun --display-info area',uheader+'ARM memory denied\ndarwin: process exit 1')],out/'area-short.log')

observer('window-client.c',0x2c00,'-mfpu=vfp','-mfloat-abi=softfp',link=('--defsym=order_sequence=0x2780',))
for name,flags in [('window',[]),('work-window',['-DDIRECT_WINDOW'])]:
    run('clang-19','-target','armv6-none-eabi',*flags,'-c',here/'window-client.S','-o',name+'.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary',name+'.o','-o',name+'.macho')
    exe=out/(name+'.macho')
    if flags: assert exe.read_bytes()[0x15dc:0x16f8]==release[0x15dc:0x16f8]
    run(*pack,name+'.bin',f'20:{exe}',lib,f'45:{a.translator.resolve()}')
wheader='ARMv6 entry 2400 segments 5 dylibs 4 imports 3 indirect 5 relocations 0\n'
wresult=wheader+'ARM interpreted _exit\ndarwin: process exit '
window_denied=wheader+'ARM window presentation denied\ndarwin: process exit 1'
geometry=wheader+'ARM window geometry unsupported\ndarwin: process exit 1'
boot(out/'window.bin',[
    ('darwinrun --display-info window geometry',wresult+'107'),
    ('darwinrun --display-info window full',window_denied),
    ('darwinrun --display-info --surface window full',geometry),
    ('darwinrun --work-surface window bounded',geometry),
    ('darwinrun --display-info --work-surface window full',wresult+'107'),
    ('darwinrun --surface window key',window_denied), ('darwinrun --surface window xowner',window_denied),
    ('darwinrun --surface window hidden',window_denied),
    ('darwinrun --surface window bounded',wresult+'109'),
    ('darwinrun window bounded',window_denied), ('darwinrun --modal window bounded',window_denied),
    ('fb scale 3','space: text scale 3'),
    ('darwinrun --display-info window geometry',wresult+'108'),
    ('darwinrun --display-info --work-surface window full',wresult+'108'),
    ('darwinrun --surface window bounded',geometry),
    ('comp','  comp: rendered OK'), ('darwinrun --surface window bounded',window_denied)],out/'window.log')

boot(out/'work-window.bin',[
    ('darwinrun --display-info window P',window_denied),
    ('darwinrun --display-info --surface window P',geometry),
    ('darwinrun --display-info --work-surface window P',wresult+'110'),
    ('darwinrun --display-info --work-surface window O',window_denied),
    *[('darwinrun --display-info --work-surface window '+mode,wheader+'ARM memory denied\ndarwin: process exit 1') for mode in ('T','H','R')]],out/'work-window.log')

observer('fill-client.c',0x3800,'-mfpu=vfp','-mfloat-abi=softfp',
         link=('--defsym=current=0x5ec4','--defsym=color=0x5e74','--defsym=fill=0x5e24','--defsym=release_draw=0x2ec4'))
run('clang-19','-target','armv6-none-eabi','-c',here/'fill-client.S','-o','fill.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','fill.o','-o','fill.macho')
assert (out/'fill.macho').read_bytes()[0x1ec4:0x1fc4]==release[0x1ec4:0x1fc4]
run(*pack,'fill.bin',f'20:{out/"fill.macho"}',lib,f'45:{a.translator.resolve()}')
fh='ARMv6 entry 2400 segments 5 dylibs 5 imports 6 indirect 6 relocations 0\n'
fd=fh+'ARM drawing context denied\ndarwin: process exit 1'
launch='darwinrun --display-info --work-surface fill '
boot(out/'fill.bin',[
    ('darwinrun fill N',fh+'ARM interpreted _exit\ndarwin: process exit 111'),
    ('darwinrun --display-info fill D',fd),
    ('darwinrun --surface fill L',fd),
    ('darwinrun --display-info fill P',fh+'ARM window presentation denied\ndarwin: process exit 1'),
    (launch+'P',fh+'ARM interpreted _exit\ndarwin: process exit 112'),
    *[(launch+mode,fd) for mode in ('W','H','S','R')],
    (launch+'B',fh+'ARM memory denied\ndarwin: process exit 1'),
    (launch+'I',fh+'ARM nonfinite drawing operand\ndarwin: process exit 1')],out/'fill.log')

observer('fill-client.c',0x3800,'-DGRID','-mfpu=vfp','-mfloat-abi=softfp',link=tuple('--defsym='+s for s in
         ('current=0x5ec4','color=0x5e74','fill=0x5e24','release_draw=0x2ec4','line=0x5de4','begin=0x5df4',
          'closepath=0x5e04','draw=0x5e14','move=0x5e34','width=0x5e84')))
run('clang-19','-target','armv6-none-eabi','-DGRID','-c',here/'fill-client.S','-o','grid.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','grid.o','-o','grid.macho')
assert (out/'grid.macho').read_bytes()[0x1ec4:0x21bc]==release[0x1ec4:0x21bc]
run(*pack,'grid.bin',f'20:{out/"grid.macho"}',lib,f'45:{a.translator.resolve()}')
gh=fh.replace('6 indirect 6','12 indirect 12')
launch='darwinrun --display-info --work-surface grid '
boot(out/'grid.bin',[
    ('darwinrun --surface grid L',gh+'ARM drawing context denied\ndarwin: process exit 1'),
    ('darwinrun --display-info grid P',gh+'ARM window presentation denied\ndarwin: process exit 1'),
    *[(launch+m,gh+'ARM interpreted _exit\ndarwin: process exit 112') for m in ('P','C')],
    *[(launch+m,gh+'ARM drawing context denied\ndarwin: process exit 1') for m in ('W','H','S','R')],
    *[(launch+m,gh+'ARM unsupported drawing path\ndarwin: process exit 1') for m in ('Z','X','M','A','T')],
    (launch+'I',gh+'ARM nonfinite drawing operand\ndarwin: process exit 1')],out/'grid.log')

observer('gstate-client.c',0x3800,'-mfpu=vfp','-mfloat-abi=softfp',link=tuple('--defsym='+s for s in
         ('current=0x5ec4','color=0x5e74','fill=0x5e24','line=0x5de4','begin=0x5df4','draw=0x5e14',
          'move=0x5e34','width=0x5e84','save=0x34b8','set_matrix=0x350c','restore=0x356c',
          'get_matrix=0x5f00','get_into=0x5f00')))
run('clang-19','-target','armv6-none-eabi','-DGRID','-DGSTATE','-c',here/'fill-client.S','-o','state.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','state.o','-o','state.macho')
state_image=(out/'state.macho').read_bytes()
for off,size in [(0x24c0,8),(0x2518,44),(0x2574,8)]:
    assert state_image[off:off+size]==release[off:off+size]
run(*pack,'state.bin',f'20:{out/"state.macho"}',lib,f'45:{a.translator.resolve()}')
sh=fh.replace('6 indirect 6','16 indirect 16')
launch='darwinrun --display-info --work-surface state '
success=sh+'ARM interpreted _exit\ndarwin: process exit '
boot(out/'state.bin',[(launch+'P',success+'113'),(launch+'E',success+'114'),
    *[(launch+m,sh+'ARM '+why+'\ndarwin: process exit 1') for m,why in (
      ('U','graphics state stack empty'),('F','graphics state stack full'),('R','graphics state stack empty'),
      ('H','drawing context denied'),('W','drawing context denied'),('N','nonfinite drawing operand'),('B','memory denied'))],
    ('fb scale 3','space: text scale 3'),(launch+'P',success+'113')],out/'state.log')

observer('text-client.c',0x4000,'-mfpu=vfp','-mfloat-abi=softfp',link=tuple('--defsym='+s for s in
         ('current=0x5ec4','color=0x5e74','release_draw=0x2ec4','save=0x5e54','restore=0x5e44',
          'font=0x5e64','show=0x5ea4','set_matrix=0x5e94','get_matrix=0x5f00')))
run('clang-19','-target','armv6-none-eabi','-DGRID','-DGSTATE','-DCELL_TEXT','-c',here/'fill-client.S','-o','text.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','text.o','-o','text.macho')
text_image=(out/'text.macho').read_bytes()
for lo,hi in [(0x1ec4,0x21bc),(0x237c,0x26a0),(0x28ec,0x2954),(0x2a0c,0x2aec),(0x4780,0x4786),(0x4fa4,0x4ff4)]:
    assert text_image[lo:hi]==release[lo:hi]
run(*pack,'text.bin',f'20:{out/"text.macho"}',lib,f'45:{a.translator.resolve()}')
th=fh.replace('6 indirect 6','18 indirect 18')
launch='darwinrun --display-info --work-surface text '
ok=th+'ARM interpreted _exit\ndarwin: process exit 112'
boot(out/'text.bin',[(launch+'P',ok),(launch+'V',ok),(launch+'T',ok),
    ('darwinrun --display-info text P',th+'ARM window presentation denied\ndarwin: process exit 1'),
    ('darwinrun --surface text L',th+'ARM drawing context denied\ndarwin: process exit 1'),
    *[(launch+m,th+'ARM '+why+'\ndarwin: process exit 1') for modes,why in (
      ('HS','drawing context denied'),('FEZUXR','unsupported text operand'),('N','nonfinite drawing operand'),
      ('AB','memory denied')) for m in modes],
    ('fb scale 3','space: text scale 3'),(launch+'P',ok),(launch+'V',ok),(launch+'T',ok)],out/'text.log')

run('clang-19','-target','armv6-apple-ios2.0','-marm','-Os','-ffreestanding','-fno-stack-protector',
    '-isysroot',a.iphone_sdk.resolve(),'-c',here/'cell-client.c','-o','cell-client.o')
run('llvm-objcopy-19','--dump-section','__TEXT,__text=cell-client.text','cell-client.o')
cheader='ARMv6 entry 2400 segments 5 dylibs 3 imports 3 indirect 3 relocations 0\n'
unregistered='ARM ObjC1 protocol NSCoding is not registered; no entry\ndarwin: process exit 2'
for name,flags,expected in [('cell',[],'ARM interpreted _exit\ndarwin: process exit 104'),
                            ('adopter',['-DADOPTS_PROTOCOL'],unregistered)]:
    run('clang-19','-target','armv6-none-eabi',*flags,'-c',here/'cell-client.S','-o',name+'.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary',name+'.o','-o',name+'.macho')
    run(*pack,name+'.bin',f'20:{out/(name+".macho")}',lib,f'45:{a.translator.resolve()}')
    boot(out/(name+'.bin'),[('darwinrun cell',cheader+expected)],out/(name+'.log'))

# Exercise both directions of the ownership edges, separately from executing the cell.
adopter=(out/'adopter.macho').read_bytes()
inspected='ARM ObjC1 class graph validated; inspection only\ndarwin: process exit 0'
for group,tests in [('protocol',[
        ('valid',[],inspected), ('real-category',[(0x6660,0x10001)],refusal),
        ('renamed-protocol',[(0x4998,int.from_bytes(b'Wire','little'))],inspected),
        ('orphan',[(0x658c,0),(0x664c,0)],refusal), ('unpaired',[(0x658c,0)],refusal),
        ('foreign-list',[(0x658c,0x8698),(0x664c,0x8698)],refusal), ('method-alias',[(0x6584,0x8688)],refusal),
        ('next-list',[(0x6688,0x8688)],refusal), ('bad-protocol',[(0x6690,0x86b0)],refusal),
        ('inherited',[(0x66b4,0x8688)],refusal), ('class-desc',[(0x66bc,0x8698)],refusal)]),
        ('descs',[
        ('ext',[(0x66ac,0x83c8)],refusal), ('bad-name',[(0x66b0,0x86ac)],refusal),
        ('off-desc',[(0x66b8,0x869c)],refusal), ('long-desc',[(0x6698,0xffffffff)],refusal),
        ('short-desc',[(0x6698,1)],refusal), ('dup-sel',[(0x66a4,0x5a44)],refusal),
        ('bad-type',[(0x66a0,0x8698)],refusal), ('bad-selector',[(0x669c,0x57e8)],refusal)]),
        ('cell-layout',[
        ('prefix',[(0x62a4,0)],refusal), ('rect-unaligned',[(0x62a4,5)],refusal),
        ('rect-past',[(0x663c,19)],refusal), ('int-overlap',[(0x62b0,16)],refusal),
        ('int-unaligned',[(0x62b0,21)],refusal), ('byte-overlap',[(0x62bc,23)],refusal),
        ('byte-past',[(0x62bc,28)],refusal), ('byte-unaligned',[(0x62bc,25)],inspected)]),
        ('pointer-layout',[
        ('char-pointer',[(0x4aa0,int.from_bytes(b'^^c\0','little'))],inspected),
        ('short-pointer',[(0x4aa0,int.from_bytes(b'^^c\0','little')),(0x62bc,22)],refusal),
        ('missing-pointee',[(0x4aa0,int.from_bytes(b'^^\0\0','little'))],
         'ARM ObjC1 unsupported ivar ZBCell._number type ^^\n'+refusal)])]:
    bundle_pack=[*pack,group+'.bin',f'20:{bundle}',lib]
    commands=[]
    for name,writes,expected in tests:
        changed=bytearray(adopter)
        for offset,value in writes:
            struct.pack_into('<I',changed,offset,value)
        (resources/name).write_bytes(changed)
        bundle_pack.extend(['--bundle-resource',name])
        commands.append(('darwinrun check --inspect-objc1 '+guest_dir+name,expected))
    run(*bundle_pack)
    boot(out/(group+'.bin'),commands,out/(group+'.log'))

run(*pack,'release.bin',f'20:{a.sudoku.resolve()}',lib,f'45:{a.translator.resolve()}')
boot(out/'release.bin',[('darwinrun Sudoku',
    'ARMv6 entry 2310 segments 6 dylibs 10 imports 56 indirect 72 relocations 36\n'
    'ARM resolved 70/108 references; first unsupported 60ec __cthread_init_routine from /usr/lib/libSystem.B.dylib\n'
    'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')],out/'release.log')
