"""Exercise two unchanged controller IMPs and the selected flat-bundle namespace."""
import argparse
import hashlib
from pathlib import Path
import plistlib
import runpy
import struct
import subprocess
import sys

p=argparse.ArgumentParser(description=__doc__)
for key in ('kernel','libsystem','translator','iphone-sdk','sudoku','build-dir'):
    p.add_argument('--'+key,type=Path,required=True)
a=p.parse_args(); out=a.build_dir.resolve(); out.mkdir(parents=True,exist_ok=True)
here=Path(__file__).resolve().parent; scripts=here.parents[1]/'scripts'
boot=runpy.run_path(str(scripts/'check-arm1176-sudoku.py'))['boot']
def run(*cmd): subprocess.run(cmd,cwd=out,check=True)
release=a.sudoku.read_bytes(); assert hashlib.sha256(release).hexdigest()=='1e6599a692bf3882d40c321515d730ebca98e37cba80489ad44ffaffddf3624c'
pieces=[('methods',0x427c,0x43ac),('strings',0x4ae8,0x4d90),('stub',0x4dc4,0x4dd4),('refs',0x6030,0x6044),
        ('sels',0x6124,0x6178),('literals',0x51f0,0x5220)]
for name,start,end in pieces: (out/f'files-{name}.bin').write_bytes(release[start:end])
run('clang-19','-target','armv6-apple-ios2.0','-isysroot',a.iphone_sdk.resolve(),'-marm','-ffixed-r9','-Oz','-fno-stack-protector',
    '-ffreestanding','-fno-jump-tables','-fno-pic','-fobjc-runtime=macosx-fragile-10.5','-emit-llvm','-c',here/'files-sdk.m','-o','files.bc')
run('llc-19','-mtriple=armv6-apple-ios2.0-elf','-filetype=obj','files.bc','-o','files.arm')
sels='__OBJC,__message_refs,literal_pointers,no_dead_strip'; strings='__TEXT,__cstring,cstring_literals'
run('ld.lld-19','-m','armelf','-Ttext=0x1840','--gc-sections','--section-start=.rodata=0x5880',
    f'--section-start={strings}=0x5400',f'--section-start={sels}=0x8178','--defsym=objc_msgSend=0x5dc4',
    '--defsym=objc_msgSend_stret=0x1818','--defsym=NSStringFromSelector=0x1824','-e','observer','files.arm','-o','files.elf')
for sect,name in [('.text','text'),('.rodata','rodata'),(strings,'selectornames'),(sels,'selectors')]:
    run('llvm-objcopy-19','--dump-section',sect+'=files.'+name,'files.elf')
run('clang-19','-target','armv6-none-eabi','-c',here/'files-client.S','-o','files.o')
app=out/'Files.app'; (app/'puzzles').mkdir(parents=True,exist_ok=True)
exe=app/'files'; run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','files.o','-o',exe)
original=exe.read_bytes()
for _,start,end in pieces: assert original[start:end]==release[start:end]
(app/'Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable':'files'}))
one,two='puzzles/puzzle.txt','puzzles/puzzle1.txt'
for path in (one,two): (app/path).write_bytes((a.sudoku.parent/path).read_bytes())
(app/'board').write_bytes(b'\x01\x00\xff\x03\x04'); (app/'game.dat').write_bytes(b'not an archive')
(app/'board.board').write_bytes(b'extension control')
header='ARMv6 entry 1800 segments 5 dylibs 4 imports 20 indirect 1 relocations 22\n'
done='ARM interpreted _exit\ndarwin: process exit '; refuse='ARM keyed archive persistence unsupported\ndarwin: process exit 1'
def check(label,resources,cases,options=''):
    image=out/(label+'.bin'); run(sys.executable,scripts/'pack-sci-image.py',a.kernel.resolve(),image,f'20:{app}',
        f'21:{a.libsystem.resolve()}',f'45:{a.translator.resolve()}',*(arg for name in resources for arg in ('--bundle-resource',name)))
    boot(image,[('darwinrun '+options+'files '+mode,header+result) for mode,result in cases],out/(label+'.log'))
check('collections',[],[('c',done+'153'),('o',done+'132'),('x','ARM exception\ndarwin: process exit 1'),('i',done+'152')])
prefs=plistlib.dumps({'recents':['/tmp/a','/tmp/b'],'board':[]})
for label,payload,mode in [('recents',prefs,'p'),('empty',plistlib.dumps({}),'e'),
                           ('paired',plistlib.dumps({}).replace(b'<dict/>',b'<dict></dict>'),'e'),
                           ('duplicate',prefs.replace(b'board',b'recents'),'i'),('trailing',prefs+b'x','i'),
                           ('nested',plistlib.dumps({'recents':['a',[]]}),'i'),('scalar',plistlib.dumps({'recents':'a'}),'i'),
                           ('root',plistlib.dumps([]),'i'),('oversize',prefs.ljust(1025,b' '),'i'),
                           ('keys',plistlib.dumps({str(i):[] for i in range(9)}),'i'),
                           ('stores',plistlib.dumps({str(i):['a'] for i in range(7)}),'t')]:
    (app/'prefs.plist').write_bytes(payload)
    check('prefs-'+label,['prefs.plist'],[(mode,done+'152')])
(app/'prefs.plist').write_bytes(prefs)
check('prefs-scratch',['prefs.plist'],[('a',done+'0'),('b',done+'152')],'--keep-tmp /tmp/prefs.plist ')
check('process',[],[('Go alpha beta',done+'148'),('Jump',done+'149'),('Go alpha beta',done+'148')])
check('selected',[one,two,'board'],[('E',done+'133'),('F',done+'135'),('M',done+'131'),('B',done+'134'),('D',done+'132'),
                                  ('Y',done+'142'),('H',done+'144'),('A',refuse)])
check('reordered',[two,one,'game.dat'],[('R',done+'133'),('P',done+'130'),('N',done+'134'),('I',done+'143'),('U',refuse)])
check('empty',[],[('M',done+'131'),('N',done+'134'),('K',done+'136'),('S',done+'138'),('L',done+'139'),('C',done+'140'),
                  ('T',done+'141'),('V',done+'145')])
check('selector',[],[('Q',done+'147')]*2)
check('extension',['board.board'],[('X',done+'137'),('N',done+'134')])
(app/'board').write_bytes('café'.encode('utf-8'))
check('text-utf8',['board'],[('u',done+'150'),('w',done+'150'),('d',done+'150')])
check('text-unselected',[],[('n',done+'150')])
check('text-scratch',['board'],[('s',done+'151')]*2)
for label,payload,modes in [('roman',b'caf\x8e','mn'), ('nul',b'ab\x00cd','nr'),
                            ('oversize',b'a'*256,'n'), ('expanded',b'\x8e'*128,'r'),
                            ('invalid',b'\xc3\x28','n')]:
    (app/'board').write_bytes(payload)
    check('text-'+label,['board'],[(mode,done+'150') for mode in modes])
valid=plistlib.dumps(['e4','Nf6'])
for label,payload in [('moves',valid),('trailing',valid+b'x'),('nested',plistlib.dumps(['e4',[]])),
                      ('truncated',valid[:-10]),('oversize',valid.ljust(1025,b' '))]:
    (app/'moves.plist').write_bytes(payload)
    check(label,['moves.plist'],[('W' if label=='moves' else 'Z',done+'146')]*2)
check('unselected',[],[('Z',done+'146')])
# The predicate must actually call each original IMP, not an SDK replacement.
for label,offset in [('predicate',0x427c),('path',0x4318)]:
    blob=bytearray(original); struct.pack_into('<I',blob,offset,0xe7f000f0); exe.write_bytes(blob)
    check('trap-'+label,[],[('M','ARM exception\ndarwin: process exit 1')])
# The same receivers remain in __cls_refs; move only one absolute dependency to another owner.
for i,name in enumerate(('NSBundle','NSFileManager','NSKeyedUnarchiver','NSMutableDictionary','NSKeyedArchiver',
                         'NSString','NSMutableString','NSCharacterSet','NSData','NSFileHandle')):
    blob=bytearray(original); pos=0x7000+12*(2+i)+7
    owner,wrong=('Foundation', 'CoreFoundation') if i!=3 else ('CoreFoundation','Foundation')
    assert blob[pos]==(3 if owner=='Foundation' else 4); blob[pos]=7-blob[pos]; exe.write_bytes(blob)
    check('wrong-'+name,[],[('D',f'ARM resolved 22/23 references; first unsupported {0x6004+4*i:x} .objc_class_name_{name} from '
        f'/System/Library/Frameworks/{wrong}.framework/{wrong}\nARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')])
blob=bytearray(original); pos=0x7000+12*16+7
assert blob[pos]==3; blob[pos]=1; exe.write_bytes(blob)
check('wrong-selector',[],[('Q','ARM resolved 22/23 references; first unsupported 6038 _NSStringFromSelector from '
    '/usr/lib/libobjc.A.dylib\nARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')])
exe.write_bytes(original)
