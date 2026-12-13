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
p.add_argument('--mobileterminal',type=Path,help='also execute isolated loupe, ShellView and ShellKeyboard methods from v85 Terminal.app')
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
                        ('navigation-titles',0x5100,144),('alert-classes',0x6018,8),('alert-sels',0x6080,40),
                        ('alert-methods',0x1a48,0x1cf8-0x1a48),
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
                 'ARM ObjC1 class graph validated; inspection only\ndarwin: process exit 0'))
run(*bundle_pack)
boot(out/'controls.bin', commands, out/'controls.log')

# The identical release prefix targets these slots and stub. Only the observer
# after mov r2,r0 is fixture code; stop there instead of calling UIApplicationMain.
def observer(source, base, *flags, link=(), text_size=2048):
    run('clang-19', '-target', 'armv6-none-eabi', '-marm', '-Os', '-ffreestanding', '-fno-jump-tables',
        *flags, '-c', here/source, '-o', 'observer.o')
    run('ld.lld-19', '-m', 'armelf', f'-Ttext={base:#x}', f'--section-start=.rodata={base+text_size:#x}',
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

# Compile manual-reference-counted Objective-C with the SDK's actual method declarations.
# ELF is only the intermediate for LLD: keep the Darwin frontend's fragile selector
# records and link the compiler's objc_msgSend calls to the original Mach-O stub.
strings='__TEXT,__cstring,cstring_literals'
sels='__OBJC,__message_refs,literal_pointers,no_dead_strip'
def sdk_observer(name,*link_flags):
    run('clang-19','-target','armv6-apple-ios2.0','-isysroot',a.iphone_sdk.resolve(),'-marm','-ffixed-r9',
        '-Os','-ffreestanding','-fno-pic','-fobjc-runtime=macosx-fragile-10.5','-emit-llvm','-c',here/(name+'.m'),'-o',name+'.bc')
    # Keep Darwin's four-byte alignment (double at r3 + [sp], not [sp] + [sp+4]).
    run('llc-19','-mtriple=armv6-apple-ios2.0-elf','-target-abi=apcs-gnu','-filetype=obj',name+'.bc','-o',name+'.arm')
    run('ld.lld-19','-m','armelf','-Ttext=0x2800','--gc-sections',f'--section-start={strings}=0x5600','--section-start=.rodata=0x5a00',
        f'--section-start={sels}=0x8050','--defsym=objc_msgSend=0x5dc4',*link_flags,'-e','observer',name+'.arm','-o',name+'.elf')
    run('llvm-objcopy-19','--dump-section','.text=observer.bin','--dump-section',strings+'=sdk-strings.bin',
        '--dump-section',sels+'=sdk-selectors.bin',name+'.elf')

sdk_observer('pool-sdk')
run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK','-c',here/'objc1-class.S','-o','pool-image.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','pool-image.o','-o','pool-sdk.macho')
run(*pack,'pool-sdk.bin',f'20:{out/"pool-sdk.macho"}',lib,f'45:{a.translator.resolve()}')
sdk_header=fheader.replace('imports 2','imports 3').replace('relocations 0','relocations 1')
boot(out/'pool-sdk.bin',[('darwinrun class',fresult.replace(fheader,sdk_header)+'117')]*2,out/'pool-sdk.log')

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
        ('incompatible-foundation',path-4,301<<16,'ARM resolved 3/3 references; required library unavailable: /System/Library/Frameworks/Foundation.framework/Foundation; no entry\ndarwin: process exit 2'),
        ('short-subclass',fsym['child']+20,0,refusal)]:
    changed = bytearray(fexe)
    struct.pack_into('<I',changed,offset,value)
    (resources/name).write_bytes(changed)
    bundle_pack.extend(['--bundle-resource',name])
    commands.append(('darwinrun check '+guest_dir+name,fheader+expected))
run(*bundle_pack)
boot(out/'pool-controls.bin',commands,out/'pool-controls.log')

sdk_image=(out/'pool-sdk.macho').read_bytes()
sdk_sym=symbols('pool-image.o')
dep='.objc_class_name_NSAutoreleasePool'
framework='/System/Library/Frameworks/Foundation.framework/Foundation'
commands=[]
bundle_pack=[*pack,'pool-binding.bin',f'20:{bundle}',lib]
for name,offset,value,expected in [
        ('wrong-token',sdk_sym['mode'],1,pool_exception),
        ('pool-addend',0x5004,1,f'6004 {dep} from {framework}'),
        ('pool-ordinal',sdk_sym['pool_symbol']+4,0x01000001,f'6004 {dep} from /usr/lib/libobjc.A.dylib'),
        ('pool-call',sdk_sym['indirect'],2,f'5dc4 {dep} from {framework}')]:
    image=bytearray(sdk_image)
    struct.pack_into('<I',image,offset,value)
    (resources/name).write_bytes(image)
    bundle_pack.extend(['--bundle-resource',name])
    if expected!=pool_exception:
        expected='ARM resolved 3/4 references; first unsupported '+expected+'\nARM unsupported dynamic bindings; no entry\ndarwin: process exit 2'
    commands.append(('darwinrun check '+guest_dir+name,sdk_header+expected))
run(*bundle_pack)
boot(out/'pool-binding.bin',commands,out/'pool-binding.log')

# Same SDK sends, different absolute dependency and independent class-ref slot.
# No UIKit code or class record comes from the SDK or the owner dylibs.
commands=[]
bundle_pack=[*pack,'class-deps.bin',f'20:{bundle}',lib]
def dep_case(label, image, expected, hdr):
    (resources/label).write_bytes(image)
    bundle_pack.extend(['--bundle-resource',label])
    commands.append(('darwinrun check '+guest_dir+label,hdr+expected))

for label,cls,cf,absent,implemented in [
        ('root','NSObject',True,False,True), ('application','UIApplication',False,False,True),
        ('view','UIView',False,False,True), ('window','UIWindow',False,False,True),
        ('navbar','UINavigationBar',False,False,True), ('hardware','UIHardware',False,False,True),
        ('no-foundation','NSObject',True,True,False), ('array','NSArray',True,False,True),
        ('mutable-array','NSMutableArray',True,False,True), ('no-array-provider','NSArray',True,True,False),
        ('dictionary','NSMutableDictionary',True,False,True),
        ('wrong-loupe-owner','UITextLoupe',True,False,False),
        ('wrong-keyboard-owner','UIKeyboard',True,False,False),
        ('wrong-progress-owner','UIProgressIndicator',True,False,False),
        ('wrong-thread-owner','NSThread',False,False,False),
        ('control','UIControl',False,False,True),('image-view','UIImageView',False,False,True),
        ('wrong-image-view-owner','UIImageView',True,False,False),
        ('image','UIImage',False,False,True),('wrong-image-owner','UIImage',True,False,False),
        ('animator','UIAnimator',False,False,True),('wrong-animator-owner','UIAnimator',True,False,False),
        ('scroller','UIScroller',False,False,True),('wrong-text-owner','UITextView',True,False,False),
        ('alert','UIAlertSheet',False,False,True),('wrong-alert-owner','UIAlertSheet',True,False,False)]:
    flags=(['-DDEP_CF'] if cf else [])+(['-DABSENT_FOUNDATION'] if absent else [])
    run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK',f'-DDEP_CLASS="{cls}"',
        *flags,'-c',here/'objc1-class.S','-o','dep.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','dep.o','-o','dep.macho')
    blob=(out/'dep.macho').read_bytes()
    hdr=sdk_header if absent else sdk_header.replace('dylibs 3','dylibs 4')
    sym='.objc_class_name_'+cls
    owner='CoreFoundation' if cf else 'UIKit'
    path=f'/System/Library/Frameworks/{owner}.framework/{owner}'
    def unsupported(addr,lib):
        return (f'ARM resolved 3/4 references; first unsupported {addr:x} {sym} from {lib}\n'
                'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')
    dep_case('dep-'+label,blob,'ARM interpreted _exit\ndarwin: process exit 117' if implemented else unsupported(0x6004,path),hdr)
    if label=='application':
        # The dependency still binds. Change only the receiver to NSObject.
        offsets=symbols('dep.o')
        changed=bytearray(blob)
        struct.pack_into('<I',changed,offsets['refs']+8,0x5500+offsets['rootname']-offsets['names'])
        dep_case('dep-other-receiver',changed,'ARM interpreted _exit\ndarwin: process exit 11',hdr)
    if label=='root':
        offsets=symbols('dep.o')
        for kind,offset,val,expected in [
                ('alias',offsets['pool_symbol']+4,0x03000001,unsupported(0x6004,framework)),
                ('addend',0x5004,4,unsupported(0x6004,path)),
                ('call',offsets['indirect'],2,unsupported(0x5dc4,path)),
                ('nonlazy',offsets['indirect']+8,2,unsupported(0x6078,path))]:
            changed=bytearray(blob)
            struct.pack_into('<I',changed,offset,val)
            dep_case('dep-'+kind,changed,expected,hdr)
run(*bundle_pack)
boot(out/'class-deps.bin',commands,out/'class-deps.log')

sdk_observer('queue-sdk')
run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK','-DQUEUE_SDK','-DDEP_CLASS="AVQueue"',
    '-c',here/'objc1-class.S','-o','queue.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','queue.o','-o','queue.macho')
blob=bytearray((out/'queue.macho').read_bytes())
ordinal=symbols('queue.o')['pool_symbol']+7
assert blob[ordinal]==8
commands=[]; bundle_pack=[*pack,'queue.bin',f'20:{bundle}',lib]
hdr=sdk_header.replace('dylibs 3','dylibs 8')
dep_case('queue',blob,'ARM interpreted _exit\ndarwin: process exit 151',hdr)
blob[ordinal]=3  # Foundation instead of Celestial, same class ref and load commands
dep_case('wrong-queue-owner',blob,f'ARM resolved 3/4 references; first unsupported 6004 .objc_class_name_AVQueue from {framework}\n'
         'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2',hdr)
run(*bundle_pack)
boot(out/'queue.bin',commands+commands[:1],out/'queue.log')

sdk_observer('item-sdk')
run('llvm-objcopy-19','--dump-section','.rodata=item-names.bin','item-sdk.elf')
run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK','-DQUEUE_SDK','-DITEM_SDK',
    '-DDEP_CLASS="AVItem"','-c',here/'objc1-class.S','-o','item.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','item.o','-o','item.macho')
app=out/'Item.app'; app.mkdir(exist_ok=True)
(app/'Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable':'item'}))
for name in ('move.wav','select.wav'):
    (app/name).write_bytes(b'path metadata only')
offsets=symbols('item.o')
# Separate the bundle/queue and path-replacement probes within the non-UI turn budget.
for label,mode,owner,expected in [
        ('item',0,8,'ARM interpreted _exit\ndarwin: process exit 152'),
        ('item-uikit',0,8,'ARM interpreted _exit\ndarwin: process exit 152'),
        ('item-replace',2,8,'ARM interpreted _exit\ndarwin: process exit 153'),
        ('item-volume',1,8,pool_exception),
        ('wrong-item-owner',0,3,f'ARM resolved 3/4 references; first unsupported 6004 .objc_class_name_AVItem from {framework}\n'
         'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')]:
    blob=bytearray((out/'item.macho').read_bytes())
    if label=='item-uikit':
        # Select all five class providers, keeping Celestial at ordinal 8.
        old=b'/System/Library/Frameworks/GraphicsServices.framework/GraphicsServices\0'
        start=blob.index(old)
        blob[start:start+len(old)]=b'/System/Library/Frameworks/UIKit.framework/UIKit'.ljust(len(old),b'\0')
    assert blob[offsets['pool_symbol']+7]==8
    blob[offsets['pool_symbol']+7]=owner
    struct.pack_into('<I',blob,offsets['mode'],mode)
    (app/'item').write_bytes(blob)
    run(*pack,label+'.bin',f'20:{app}',lib,f'45:{a.translator.resolve()}',
        '--bundle-resource','move.wav','--bundle-resource','select.wav')
    boot(out/(label+'.bin'),[('darwinrun item',hdr+expected)]*2,out/(label+'.log'))

sdk_observer('controller-sdk')
run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK','-DQUEUE_SDK','-DCONTROLLER_SDK',
    '-DDEP_CLASS="AVController"','-c',here/'objc1-class.S','-o','controller.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','controller.o','-o','controller.macho')
offsets=symbols('controller.o')
commands=[]; bundle_pack=[*pack,'controller.bin',f'20:{bundle}',lib]
for label,mode,owner,expected in [
        ('controller',0,8,'ARM interpreted _exit\ndarwin: process exit 154'),
        ('controller-negative-time',1,8,pool_exception),
        ('controller-error',2,8,pool_exception),
        ('wrong-controller-owner',0,3,f'ARM resolved 3/4 references; first unsupported 6004 .objc_class_name_AVController from {framework}\n'
         'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')]:
    blob=bytearray((out/'controller.macho').read_bytes())
    assert blob[offsets['pool_symbol']+7]==8
    blob[offsets['pool_symbol']+7]=owner
    struct.pack_into('<I',blob,offsets['mode'],mode)
    dep_case(label,blob,expected,hdr)
run(*bundle_pack)
boot(out/'controller.bin',commands+commands[:1],out/'controller.log')

sdk_observer('transform-sdk')
run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK','-DANIMATOR','-DDEP_CLASS="UITransformAnimation"',
    '-c',here/'objc1-class.S','-o','transform.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','transform.o','-o','transform.macho')
run(*pack,'transform.bin',f'20:{out/"transform.macho"}',lib,f'45:{a.translator.resolve()}')
transform_header=sdk_header.replace('dylibs 3','dylibs 4')
boot(out/'transform.bin',[('darwinrun transform',transform_header+'ARM interpreted _exit\ndarwin: process exit 139')]*2,
     out/'transform.log')

if a.mobileterminal:
    sdk_observer('image-sdk')
    run('llvm-objcopy-19','--dump-section','.rodata=image-names.bin','image-sdk.elf')
    run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK','-DFILE_IMAGE','-DDEP_CLASS="UIImage"',
        '-c',here/'objc1-class.S','-o','image.o')
    app=out/'Image.app'; app.mkdir(exist_ok=True)
    (app/'Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable':'image'}))
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','image.o','-o',app/'image')
    for name,digest in [('Default.png','194502416499152a3c2396fea172ab057b27321902373ac689c1bab1fb5388dd'),
                        ('vanish.png','be36ed81abdb7d53083e1c197d56d95dba99b8d8e06b7b569ec95a4774dc0aea')]:
        png=(a.mobileterminal/name).read_bytes()
        assert hashlib.sha256(png).hexdigest()==digest
        (app/name).write_bytes(png)
    (app/'hidden.png').write_bytes(png)
    (app/'short.png').write_bytes(png[:-1])
    bad=bytearray(png); bad[29]^=1
    (app/'bad.png').write_bytes(bad)
    blob=bytearray((app/'image').read_bytes())
    for mode,label in enumerate(('image','image-write','image-replaced','image-dropped')):
        struct.pack_into('<I',blob,symbols('image.o')['mode'],mode)
        (app/'image').write_bytes(blob)
        run(*pack,label+'.bin',f'20:{app}',lib,f'45:{a.translator.resolve()}',
            *(arg for name in ('bad.png','short.png','Default.png','vanish.png') for arg in ('--bundle-resource',name)))
        expected='ARM memory denied\ndarwin: process exit 1' if mode else 'ARM interpreted _exit\ndarwin: process exit 148'
        boot(out/(label+'.bin'),[('darwinrun image',transform_header+expected)]*(1 if mode else 2),out/(label+'.log'))

for name,cls,status in [('keyboard','UIKeyboardImpl',140),('transition','UITransitionView',156)]:
    sdk_observer(name+'-sdk')
    run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK',f'-DDEP_CLASS="{cls}"',
        '-c',here/'objc1-class.S','-o',name+'.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary',name+'.o','-o',name+'.macho')
    run(*pack,name+'.bin',f'20:{out/name}.macho',lib,f'45:{a.translator.resolve()}')
    boot(out/(name+'.bin'),[('darwinrun '+name,transform_header+f'ARM interpreted _exit\ndarwin: process exit {status}')]*2,
         out/(name+'.log'))

sdk_observer('progress-sdk','--defsym=objc_msgSend_stret=0x27f0')
run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK','-DPROGRESS_SDK',
    '-DDEP_CLASS="UIProgressIndicator"','-c',here/'objc1-class.S','-o','progress.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','progress.o','-o','progress.macho')
run(*pack,'progress.bin',f'20:{out/"progress.macho"}',lib,f'45:{a.translator.resolve()}')
progress_header=transform_header.replace('imports 3 indirect 3','imports 4 indirect 4')
boot(out/'progress.bin',[('darwinrun progress',progress_header+'ARM interpreted _exit\ndarwin: process exit 149')]*2,
     out/'progress.log')

sdk_observer('thread-sdk','--defsym=state=0x6008','-T',a.translator.resolve().with_name('uikit-seat.ld'))
work=symbols('thread-sdk.elf')['work']
run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK',f'-DTHREAD_IMP={work}',
    '-DDEP_CLASS="NSThread"','-c',here/'objc1-class.S','-o','thread.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','thread.o','-o','thread.macho')
run(*pack,'thread.bin',f'20:{out/"thread.macho"}',lib,f'45:{a.translator.resolve()}')
boot(out/'thread.bin',[('darwinrun thread',sdk_header+'ARM interpreted _exit\ndarwin: process exit 150')]*2,
     out/'thread.log')

sdk_observer('pipe-reader-sdk','--defsym=state=0x6008')
run('llvm-objcopy-19','--dump-section','.rodata=reader-args.bin','pipe-reader-sdk.elf')
work=symbols('pipe-reader-sdk.elf')['work']
app=out/'Reader.app'; app.mkdir(exist_ok=True)
(app/'Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable':'reader'}))
run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK',f'-DTHREAD_IMP={work}',
    '-DPIPE_READER','-DDEP_CLASS="NSThread"','-c',here/'objc1-class.S','-o','reader.o')
run('clang-19','-target','armv6-none-eabi','-c',here/'exec-child.S','-o','child.o')
for name in ('reader','child'):
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary',name+'.o','-o',app/name)
reader_header=sdk_header.replace('imports 3 indirect 3','imports 11 indirect 11')
reader=bytearray((app/'reader').read_bytes())
for mode,label in enumerate(('reader','reader-cancel')):
    struct.pack_into('<I',reader,symbols('reader.o')['mode'],mode)
    (app/'reader').write_bytes(reader)
    run(*pack,label+'.bin',f'20:{app}',lib,f'45:{a.translator.resolve()}','--bundle-resource','child')
    boot(out/(label+'.bin'),[('darwinrun reader',reader_header+'ARM interpreted _exit\ndarwin: process exit 151')]*2,
         out/(label+'.log'))

sdk_observer('loupe-sdk')
for name,flags,status in [('loupe',[],141),('loupe-override',['-DLOUPE_OVERRIDE'],142)]:
    if flags:
        if not a.mobileterminal: continue
        terminal=(a.mobileterminal/'Terminal').read_bytes()
        assert hashlib.sha256(terminal).hexdigest()=='34e91d5e4412cb96cd6bf5eafd149315ffeb8ed8f31808a3a73dd46ca8cb14ba'
        # A32 leaf, no PC-relative loads or calls. Stop at the next IMP.
        (out/'loupe-draw.bin').write_bytes(terminal[0xe74:0xe9c])
    run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK','-DDEP_CLASS="UITextLoupe"',
        *flags,'-c',here/'objc1-class.S','-o',name+'.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary',name+'.o','-o',name+'.macho')
    run(*pack,name+'.bin',f'20:{out/(name+".macho")}',lib,f'45:{a.translator.resolve()}')
    boot(out/(name+'.bin'),[('darwinrun '+name,transform_header+f'ARM interpreted _exit\ndarwin: process exit {status}')]*2,
         out/(name+'.log'))
    if flags:
        # The original draws nothing. A trap at its entry must still be observed.
        probe=bytearray((out/(name+'.macho')).read_bytes())
        entry=symbols(name+'.o')['draw']
        assert probe[entry:entry+40]==terminal[0xe74:0xe9c]
        struct.pack_into('<I',probe,entry,0xe7f000f0)
        (out/'loupe-trap.macho').write_bytes(probe)
        run(*pack,'loupe-trap.bin',f'20:{out/"loupe-trap.macho"}',lib,f'45:{a.translator.resolve()}')
        boot(out/'loupe-trap.bin',[('darwinrun loupe-trap',transform_header+pool_exception)],out/'loupe-trap.log')

def shell_records(start,entries):
    # Relocate only strings and leaf IMP addresses from the digest-checked v85.
    names=bytearray(); leaves=bytearray()
    def shell_name(va):
        start=0x5a00+len(names)
        names.extend(terminal[va-0x1000:terminal.index(0,va-0x1000)+1])
        return start
    count,=struct.unpack_from('<I',terminal,start)
    ivars=bytearray(terminal[start:start+4+12*count])
    for pos in range(4,len(ivars),12):
        key,encoding=struct.unpack_from('<2I',ivars,pos)
        struct.pack_into('<2I',ivars,pos,shell_name(key),shell_name(encoding))
    methods=bytearray(struct.pack('<2I',0,len(entries)))
    for pos,expected,length in entries:
        key,encoding,imp=struct.unpack_from('<3I',terminal,pos)
        assert imp==expected
        methods.extend(struct.pack('<3I',shell_name(key),shell_name(encoding),0x2700+len(leaves)))
        leaves.extend(terminal[imp-0x1000:imp-0x1000+length])
    for suffix,data in [('strings',names),('leaves',leaves),('methods',methods),('ivars',ivars)]:
        (out/f'shell-{suffix}.bin').write_bytes(data)
for name,cls,mode,size,status in [('keyboard-view','UIKeyboard','KEYBOARD_VIEW',0,145),
                                  ('shellkeyboard','UIKeyboard','KEYBOARD_VIEW',40,146),
                                  ('textview','UITextView','TEXT_VIEW',0,143),
                                  ('shellview','UITextView','TEXT_VIEW',420,144)]:
    if size and not a.mobileterminal: continue
    if not size:
        sdk_observer(name+'-sdk')
    elif name=='shellkeyboard':
        shell_records(0x4440,[(0x41d4,0x2b00,40)])
    else:
        shell_records(0x4460,[(0x4264,0x2088,32),(0x4270,0x2068,32),(0x42a0,0x1ebc,32),(0x42ac,0x1e9c,32)])
    flags=[f'-DSHELL_SIZE={size}'] if size else []
    run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK',f'-D{mode}',f'-DDEP_CLASS="{cls}"',
        *flags,'-c',here/'objc1-class.S','-o',name+'.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary',name+'.o','-o',name+'.macho')
    run(*pack,name+'.bin',f'20:{out/(name+".macho")}',lib,f'45:{a.translator.resolve()}')
    boot(out/(name+'.bin'),[('darwinrun '+name,transform_header+f'ARM interpreted _exit\ndarwin: process exit {status}')]*2,
         out/(name+'.log'))
    if name=='textview':
        changed=bytearray((out/'textview.macho').read_bytes())
        for mode,label in enumerate(('replaced-text','released-background','released-text'),2):
            struct.pack_into('<I',changed,symbols('textview.o')['mode'],mode)
            exe=out/(label+'.macho'); exe.write_bytes(changed)
            run(*pack,label+'.bin',f'20:{exe}',lib,f'45:{a.translator.resolve()}')
            boot(out/(label+'.bin'),[('darwinrun textview',transform_header+'ARM memory denied\ndarwin: process exit 1')],
                 out/(label+'.log'))
    if name=='shellview':
        # The two one-byte bools may share a word but not a byte.
        changed=bytearray((out/'shellview.macho').read_bytes())
        offset=symbols('shellview.o')['ivars']+36
        assert struct.unpack_from('<I',changed,offset)==(409,)
        struct.pack_into('<I',changed,offset,408)
        (out/'shell-overlap.macho').write_bytes(changed)
        run(*pack,'shell-overlap.bin',f'20:{out/"shell-overlap.macho"}',lib,f'45:{a.translator.resolve()}')
        boot(out/'shell-overlap.bin',[('darwinrun overlap',transform_header+refusal)],out/'shell-overlap.log')

# Preserve both nil-terminated sends from -[Sudoku alertEvent:] and the four
# consecutive CFSTR descriptors at their original addresses. No alert class.
for name,offset,size in [('pair',0x1ab0,28),('one',0x1b5c,20),('pair-lit',0x1c0c,8),('one-lit',0x1c34,4),
                         ('descriptors',0x5150,64),('strings',0x444c,0x4463-0x444c)]:
    (out/('array-'+name+'.bin')).write_bytes(release[offset:offset+size])
run('clang-19','-target','armv6-apple-ios2.0','-isysroot',a.iphone_sdk.resolve(),'-marm','-ffixed-r9',
    '-Os','-ffreestanding','-fno-jump-tables','-fno-pic','-fobjc-runtime=macosx-fragile-10.5',
    '-emit-llvm','-c',here/'array-sdk.m','-o','array.bc')
run('llc-19','-mtriple=armv6-apple-ios2.0-elf','-filetype=obj','array.bc','-o','array.arm')
run('ld.lld-19','-m','armelf','-Ttext=0x3200','--gc-sections',f'--section-start={strings}=0x5600',
    f'--section-start={sels}=0x8050','--defsym=objc_msgSend=0x5dc4','--defsym=original_pair=0x2aa8',
    '--defsym=original_one=0x2b58','-e','observer','array.arm','-o','array.elf')
run('llvm-objcopy-19','--dump-section','.text=observer.bin','--dump-section',strings+'=sdk-strings.bin',
    '--dump-section',sels+'=sdk-selectors.bin','array.elf')
run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK','-DDEP_CLASS="NSArray"','-DDEP_CF',
    '-DARRAY_SDK','-c',here/'objc1-class.S','-o','array.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','array.o','-o','array.macho')
blob=(out/'array.macho').read_bytes(); offsets=symbols('array.o')
commands=[]; bundle_pack=[*pack,'arrays.bin',f'20:{bundle}',lib]
hdr='ARMv6 entry 2400 segments 5 dylibs 4 imports 5 indirect 3 relocations 6\n'
for mode,(label,code) in enumerate([('alert-buttons',121),('array-ownership',122),('nil-item',1),('array-range',1),
                                    ('immutable-add',1),('backing-full',1),('board-count',123),('board-loop',124)]):
    changed=bytearray(blob); struct.pack_into('<I',changed,offsets['mode'],mode)
    dep_case(label,changed,pool_exception if code==1 else f'ARM interpreted _exit\ndarwin: process exit {code}',hdr)
changed=bytearray(blob); struct.pack_into('<I',changed,offsets['mode'],8)
dep_case('nonreturning-turn',changed,'ARM budget exhausted\ndarwin: process exit 1',hdr)
for i,cls in enumerate(('NSArray','NSMutableArray')):
    changed=bytearray(blob); struct.pack_into('<I',changed,offsets['pool_symbol']+12*i+4,0x03000001)
    dep_case('wrong-owner-'+cls,changed,f'ARM resolved 8/9 references; first unsupported {0x6004+4*i:x} '
             f'.objc_class_name_{cls} from {framework}\nARM unsupported dynamic bindings; no entry\ndarwin: process exit 2',hdr)
run(*bundle_pack)
boot(out/'arrays.bin',commands+commands[:2],out/'arrays.log')

sdk_observer('plist-sdk')
run('llvm-objcopy-19','--dump-section','.rodata=plist-names.bin','plist-sdk.elf')
run('clang-19','-target','armv6-none-eabi','-DFOUNDATION_CLIENT','-DPOOL_SDK','-DDEP_CLASS="NSDictionary"','-DDEP_CF',
    '-DPLIST_SDK','-c',here/'objc1-class.S','-o','plist.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','plist.o','-o','plist.macho')
blob=(out/'plist.macho').read_bytes(); offsets=symbols('plist.o')
commands=[]; bundle_pack=[*pack,'plist.bin',f'20:{bundle}',lib]
hdr='ARMv6 entry 2400 segments 5 dylibs 4 imports 4 indirect 3 relocations 2\n'
dep_case('plist',blob,'ARM interpreted _exit\ndarwin: process exit 155',hdr)
for i,(cls,wrong,owner) in enumerate([('NSDictionary',3,framework),
        ('NSPropertyListSerialization',4,'/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation')]):
    changed=bytearray(blob); changed[offsets['pool_symbol']+12*i+7]=wrong
    dep_case('wrong-owner-'+cls,changed,f'ARM resolved 4/5 references; first unsupported {0x6004+4*i:x} '
             f'.objc_class_name_{cls} from {owner}\nARM unsupported dynamic bindings; no entry\ndarwin: process exit 2',hdr)
run(*bundle_pack)
boot(out/'plist.bin',commands+commands[:1],out/'plist.log')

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

observer('navigation-client.c',0x3200,'-mfpu=vfp','-mfloat-abi=softfp',link=('--defsym=init_application=0x25dc',),text_size=5120)
nav=symbols('observer.elf')
run('clang-19','-target','armv6-none-eabi',*(f'-D{k}={nav[v]}' for k,v in
    [('LAUNCHED','observer'),('CLICK','clicked'),('KEY','key'),('DRAW','draw'),('NEW_GAME','new_game'),('CHOSEN','chosen'),
     ('ROWS','rows'),('PROVIDE','provide')]),
    '-c',here/'navigation-client.S','-o','navigation.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','navigation.o','-o','navigation.macho')
assert (out/'navigation.macho').read_bytes()[0x15dc:0x196c]==release[0x15dc:0x196c]
assert (out/'navigation.macho').read_bytes()[0x1a48:0x1cf8]==release[0x1a48:0x1cf8]
run(*pack,'navigation.bin',f'20:{out/"navigation.macho"}',lib,f'45:{a.translator.resolve()}')
run(sys.executable,here/'check-navigation.py',out/'navigation.bin',out)
denied=bytearray((out/'navigation.macho').read_bytes()); launch_imp=symbols('navigation.o')['methods']+16
assert struct.unpack_from('<I',denied,launch_imp)==(nav['observer'],)
struct.pack_into('<I',denied,launch_imp,nav['without_seat']); (out/'no-seat.macho').write_bytes(denied)
run(*pack,'no-seat.bin',f'20:{out/"no-seat.macho"}',lib,f'45:{a.translator.resolve()}')
boot(out/'no-seat.bin',[('darwinrun --display-info --work-surface no-seat',
    'ARMv6 entry 2400 segments 5 dylibs 5 imports 5 indirect 7 relocations 9\nV\nARM exception\ndarwin: process exit 1')],out/'no-seat.log')
# Remove only the popup send. The configured alert then returns to the caller;
# it is the normal run loop, not the sheet, that subsequently refuses the seat.
assert struct.unpack_from('<I',denied,0x1bd8)==(0xeb000c79,)
struct.pack_into('<I',denied,0x1bd8,0xe1a00000); (out/'config-only.macho').write_bytes(denied)
run(*pack,'config-only.bin',f'20:{out/"config-only.macho"}',lib,f'45:{a.translator.resolve()}')
boot(out/'config-only.bin',[('darwinrun --display-info --work-surface config-only',
    'ARMv6 entry 2400 segments 5 dylibs 5 imports 5 indirect 7 relocations 9\nV\n!\nARM focused application event source unavailable\ndarwin: process exit 1')],out/'config-only.log')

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

observer('window-client.c',0x2c00,'-mfpu=vfp','-mfloat-abi=softfp',link=('--defsym=order_sequence=0x2780',),text_size=2560)
for name,flags in [('window',[]),('work-window',['-DDIRECT_WINDOW'])]:
    run('clang-19','-target','armv6-none-eabi',*flags,'-c',here/'window-client.S','-o',name+'.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary',name+'.o','-o',name+'.macho')
    exe=out/(name+'.macho')
    if flags: assert exe.read_bytes()[0x15dc:0x16f8]==release[0x15dc:0x16f8]
    run(*pack,name+'.bin',f'20:{exe}',lib,f'45:{a.translator.resolve()}')
wheader='ARMv6 entry 2400 segments 5 dylibs 4 imports 5 indirect 7 relocations 0\n'
wresult=wheader+'ARM interpreted _exit\ndarwin: process exit '
window_denied=wheader+'ARM window presentation denied\ndarwin: process exit 1'
geometry=wheader+'ARM window geometry unsupported\ndarwin: process exit 1'
boot(out/'window.bin',[
    ('darwinrun --display-info window geometry',wresult+'107'),
    ('darwinrun --display-info window full',window_denied),
    ('darwinrun --display-info --surface window full',geometry),
    ('darwinrun --work-surface window bounded',geometry),
    ('darwinrun --display-info --work-surface window full',wresult+'107'),
    ('darwinrun --display-info --work-surface window zero',wresult+'111'),
    ('darwinrun --display-info --work-surface window near',geometry),
    ('darwinrun --work-surface window zero',geometry),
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
    *[('darwinrun --display-info --work-surface window '+mode,wheader+'ARM memory denied\ndarwin: process exit 1') for mode in ('T','H','R','W','E')],
    ('darwinrun --display-info --focused-work-surface window F',wresult+'110')],out/'work-window.log')

observer('fill-client.c',0x3800,'-mfpu=vfp','-mfloat-abi=softfp',
         link=tuple('--defsym='+s for s in ('current=0x5ec4','color=0x5e74','fill=0x5e24','release_draw=0x2ec4',
             'rgb=0x5f00','create=0x5f10','setobject=0x5f20','dropcolor=0x5f30','dropspace=0x5f40')))
run('clang-19','-target','armv6-none-eabi','-c',here/'fill-client.S','-o','fill.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','fill.o','-o','fill.macho')
assert (out/'fill.macho').read_bytes()[0x1ec4:0x1fc4]==release[0x1ec4:0x1fc4]
run(*pack,'fill.bin',f'20:{out/"fill.macho"}',lib,f'45:{a.translator.resolve()}')
def draw_header(imports):
    return f'ARMv6 entry 2400 segments 5 dylibs 5 imports {imports} indirect {imports} relocations 0\n'

fh=draw_header(11)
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
    (launch+'U',fh+'ARM memory denied\ndarwin: process exit 1'),
    (launch+'I',fh+'ARM nonfinite drawing operand\ndarwin: process exit 1')],out/'fill.log')

observer('fill-client.c',0x3800,'-DGRID','-mfpu=vfp','-mfloat-abi=softfp',link=tuple('--defsym='+s for s in
         ('current=0x5ec4','color=0x5e74','fill=0x5e24','release_draw=0x2ec4','line=0x5de4','begin=0x5df4',
          'closepath=0x5e04','draw=0x5e14','move=0x5e34','width=0x5e84','stroke=0x5f00','fillpath=0x5f10','eofill=0x5f20')))
run('clang-19','-target','armv6-none-eabi','-DGRID','-c',here/'fill-client.S','-o','grid.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','grid.o','-o','grid.macho')
assert (out/'grid.macho').read_bytes()[0x1ec4:0x21bc]==release[0x1ec4:0x21bc]
run(*pack,'grid.bin',f'20:{out/"grid.macho"}',lib,f'45:{a.translator.resolve()}')
gh=draw_header(15)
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
sh=draw_header(16)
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
th=draw_header(18)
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
for name,flags,expected in [('cell',[],'ARM interpreted _exit\ndarwin: process exit 104'),
                            ('adopter',['-DADOPTS_PROTOCOL'],'ARM interpreted _exit\ndarwin: process exit 104')]:
    run('clang-19','-target','armv6-none-eabi',*flags,'-c',here/'cell-client.S','-o',name+'.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary',name+'.o','-o',name+'.macho')
    run(*pack,name+'.bin',f'20:{out/(name+".macho")}',lib,f'45:{a.translator.resolve()}')
    boot(out/(name+'.bin'),[('darwinrun cell',cheader+expected)],out/(name+'.log'))

# SDK sends and functions against the release's actual adoption/list/descriptions.
run('clang-19','-target','armv6-apple-ios2.0','-isysroot',a.iphone_sdk.resolve(),'-marm','-ffixed-r9',
    '-Os','-ffreestanding','-fno-jump-tables','-fno-pic','-fobjc-runtime=macosx-fragile-10.5',
    '-emit-llvm','-c',here/'protocol-sdk.m','-o','protocol-sdk.bc')
run('llc-19','-mtriple=armv6-apple-ios2.0-elf','-filetype=obj','protocol-sdk.bc','-o','protocol-sdk.arm')
run('ld.lld-19','-m','armelf','-Ttext=0x2500','--gc-sections','--section-start=.rodata=0x5d00',
    f'--section-start={strings}=0x5b00',f'--section-start={sels}=0x8700','--defsym=objc_msgSend=0x2480',
    '--defsym=class_conformsToProtocol=0x2488','--defsym=NSProtocolFromString=0x2490','-e','observer','protocol-sdk.arm','-o','protocol-sdk.elf')
for section,label in [('.text','text'),('.rodata','rodata'),(strings,'strings'),(sels,'selectors')]:
    run('llvm-objcopy-19','--dump-section',section+'=protocol-sdk.'+label,'protocol-sdk.elf')
run('clang-19','-target','armv6-none-eabi','-DPROTOCOL_SDK','-DADOPTS_PROTOCOL','-c',here/'cell-client.S','-o','protocol-sdk.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','protocol-sdk.o','-o','protocol-sdk.macho')
proto=(out/'protocol-sdk.macho').read_bytes(); assert proto[0x6688:0x66c0]==release[0x6688:0x66c0]
off=symbols('protocol-sdk.o'); commands=[]; bundle_pack=[*pack,'registration.bin',f'20:{bundle}',lib]
ph='ARMv6 entry 2400 segments 5 dylibs 4 imports 7 indirect 0 relocations 8\n'
fault='ARM memory denied\ndarwin: process exit 1'; returned='ARM interpreted _exit\ndarwin: process exit '
for name,pos,value,expect in [('sdk',0,0,returned+'125'),('sealed-object',off['probe_mode'],1,fault),
    ('sealed-description',off['probe_mode'],2,fault),('other-name',0x4998,int.from_bytes(b'Wire','little'),returned+'2'),
    ('forged-isa',0x66ac,0x8628,refusal),('dangling-description',0x66b8,0x869c,refusal)]:
    changed=bytearray(proto)
    if pos: struct.pack_into('<I',changed,pos,value)
    dep_case('protocol-'+name,changed,expect,ph)
    if name=='other-name':
        struct.pack_into('<I',changed,off['query_name'],value)
        dep_case('protocol-renamed-lookup',changed,returned+'125',ph)
for index,symbol,ordinal,owner in [(2,'_class_conformsToProtocol',3,framework),(3,'_NSProtocolFromString',1,'/usr/lib/libobjc.A.dylib'),
        (4,'.objc_class_name_Protocol',3,framework),(5,'.objc_class_name_NSNumber',1,'/usr/lib/libobjc.A.dylib')]:
    changed=bytearray(proto); changed[off['symbols']+12*index+7]=ordinal
    dep_case('protocol-owner-'+str(index),changed,f'ARM resolved 7/8 references; first unsupported {0x6000+4*index:x} {symbol} from {owner}\n'
             'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2',ph)
run(*bundle_pack)
boot(out/'registration.bin',commands+commands[:1],out/'registration.log')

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
        ('object-pointer',[(0x4aa0,int.from_bytes(b'^@\0\0','little'))],inspected),
        ('short-object-pointer',[(0x4aa0,int.from_bytes(b'^@\0\0','little')),(0x62bc,22)],refusal),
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
        if expected!=inspected: commands.append(('darwinrun check '+guest_dir+name,cheader+expected))
    run(*bundle_pack)
    boot(out/(group+'.bin'),commands,out/(group+'.log'))

run(*pack,'release.bin',f'20:{a.sudoku.resolve().parent}',lib,f'45:{a.translator.resolve()}',
    '--bundle-resource','puzzles/puzzle.txt','--bundle-resource','puzzles/puzzle1.txt')
release_header='ARMv6 entry 2310 segments 6 dylibs 10 imports 56 indirect 72 relocations 36\n'
boot(out/'release.bin',[(cmd,release_header+reason+'\ndarwin: process exit 1') for cmd,reason in (
    ('darwinrun Sudoku','ARM display metadata denied'),
    ('darwinrun --display-info --work-surface Sudoku','ARM focused application event source unavailable'))],out/'release.log')
run(sys.executable,here/'check-sudoku-window.py',out/'release.bin',out/'release-window')
