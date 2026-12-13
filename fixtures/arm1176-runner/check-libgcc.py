"""Exercise the cross-toolchain compiler runtime and classic dyld lookup ABI."""
import argparse
from pathlib import Path
import runpy
import struct
import subprocess
import sys

p=argparse.ArgumentParser(description=__doc__)
for key in ('iphone-sdk','kernel','libsystem','translator','build-dir'):
    p.add_argument('--'+key,type=Path,required=True)
p.add_argument('--v6-owner',type=Path,help='offline 1A543a libgcc_s_v6.1.dylib reference')
a=p.parse_args(); out=a.build_dir.resolve(); out.mkdir(parents=True,exist_ok=True)
here=Path(__file__).resolve().parent; scripts=here.parents[1]/'scripts'
owner='/usr/local/arm-apple-darwin/lib/libgcc_s.1.dylib'
def run(*cmd): subprocess.run(cmd,cwd=out,check=True)
def build(source,*flags,cflags=()):
    run('clang-19','-target','armv6-apple-ios2.0','-marm',*cflags,'-ffixed-r9','-Os','-ffreestanding','-fno-pic',
        '-fno-stack-protector','-fno-jump-tables','-isysroot',a.iphone_sdk.resolve(),'-emit-llvm','-c',here/source,'-o','observer.bc')
    run('llc-19','-mtriple=armv6-apple-ios2.0-elf','-filetype=obj','observer.bc','-o','observer.o')
    run('ld.lld-19','-m','armelf','-Ttext=0x1900','--section-start=.rodata=0x2800','-e','observer','observer.o','-o','observer.elf')
    run('llvm-objcopy-19','--dump-section','.text=observer.text','--dump-section','.rodata=observer.ro','observer.elf')
    run('clang-19','-target','armv6-none-eabi',*flags,'-c',here/'libgcc-client.S','-o','client.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','client.o','-o',exe)
    return exe.read_bytes()
exe=out/'runtime'; boot=runpy.run_path(str(scripts/'check-arm1176-sudoku.py'))['boot']
blob=build('libgcc-sdk.c')
def check(label,data,cases,imports=5):
    header=f'ARMv6 entry 1800 segments 4 dylibs 2 imports {imports} indirect {imports} relocations 0\n'
    exe.write_bytes(data); img=out/(label+'.bin')
    run(sys.executable,scripts/'pack-sci-image.py',a.kernel.resolve(),img,f'20:{exe}',f'21:{a.libsystem.resolve()}',f'45:{a.translator.resolve()}')
    boot(img,[('darwinrun runtime'+arg,header+rc) for arg,rc in cases],out/(label+'.log'))
done='ARM interpreted _exit\ndarwin: process exit 149'; exc='ARM exception\ndarwin: process exit 1'
deny='ARM memory denied\ndarwin: process exit 1'
check('runtime',blob,[('',done),(' z',exc),(' l',exc),(' s',deny),(' w',deny)])
path=blob.index(owner.encode()); lib='/usr/lib/libSystem.B.dylib'
v6='/usr/lib/libgcc_s_v6.1.dylib'
if a.v6_owner:
    tables=runpy.run_path(str(here/'check-class-owners.py'))['tables']
    ids,ext,_=tables(a.v6_owner,'fedbfa52ce9d8ecbb673d0c3fe05364b9a8a225980a77bdfbab12e1f3efc4d69',6)
    assert ids==[(v6,1180212261,65536,65536)]
    for index,name in enumerate(('___udivsi3','___divsi3','___umodsi3','___modsi3'),126):
        assert ext[name][0]==index and ext[name][1][:3]==(15,1,0)
    for index,name in [(152,'___addsf3'),(155,'___subsf3'),(156,'___divsf3')]:
        assert ext[name][0]==index and ext[name][1][:3]==(15,1,0)
def v6_image(client):
    data=bytearray(client)
    pos=data.index(owner.encode())
    data[pos:pos+len(owner)]=v6.encode().ljust(len(owner),b'\0')
    struct.pack_into('<I',data,pos-12,1180212261)
    return data
data=v6_image(blob)
check('v6-runtime',data,[('',done),(' z',exc),(' w',deny)])
data[path-12]^=1
check('v6-wrong-build',data,[('',f'ARM resolved 1/5 references; first unsupported 3004 ___divsi3 from {v6}\n'
                            'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')])
single=v6_image(build('float-sdk.c',cflags=('-mfloat-abi=soft',)))
# Keep the fourth helper and all nlist string offsets, padding the longer udivsi3 slot.
for old,new in [(b'___divsi3',b'___addsf3'),(b'___modsi3',b'___subsf3'),(b'___udivsi3',b'___divsf3')]:
    pos=single.index(old+b'\0',0x3000)
    single[pos:pos+len(old)]=new.ljust(len(old),b'\0')
check('v6-float',single,[('','ARM interpreted _exit\ndarwin: process exit 151')])
single[path:path+len(owner)]=owner.encode()
check('cross-float',single,[('',f'ARM resolved 2/5 references; first unsupported 3004 ___addsf3 from {owner}\n'
                          'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')])
for label,off,value,remaining,sym,ident in [
    ('timestamp',path-12,42,None,None,None),('current',path-8,0x20100,None,None,None),
    ('too-new',path-4,0x20000,1,'___divsi3',owner),('invalid-version-order',path-8,42,1,'___divsi3',owner),
    ('wrong-owner',0x3000+12+4,0x01000001,4,'___divsi3',lib),
    ('wrong-path',path+1,int.from_bytes(b'opt/','little'),1,'___divsi3',owner.replace('/usr/','/opt/')),
    ('unknown-helper',blob.index(b'___divsi3')+3,int.from_bytes(b'xivs','little'),4,'___xivsi3',owner)]:
    data=bytearray(blob); struct.pack_into('<I',data,off,value)
    if label=='too-new': struct.pack_into('<I',data,path-8,0x20000)
    rc=done if remaining is None else (f'ARM resolved {remaining}/5 references; first unsupported 3004 {sym} from {ident}\n'
        'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')
    check(label,data,[('',rc)])
fp=build('armfp-sdk.c','-DARMFP')
check('armfp',fp,[('','ARM interpreted _exit\ndarwin: process exit 150'),(' w',deny)],3)
ident='libarmfp.dylib'; path=fp.index(ident.encode()); sym=fp.index(b'___floatunsidf')
dependency=bytearray(fp)
for stamp in (1185904369,1185821113,1187437395):
    struct.pack_into('<I',dependency,path-12,stamp)
    check(f'armfp-dependency-{stamp}',dependency,[('','ARM resolved 1/3 references; first unsupported 3004 ___floatunsidf from libarmfp.dylib\n'
        'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')],3)
for label,off,remaining,name,library in [
    ('stamp',path-12,1,'___floatunsidf',ident),('current',path-8,1,'___floatunsidf',ident),
    ('compatibility',path-4,1,'___floatunsidf',ident),('path',path,1,'___floatunsidf','mibarmfp.dylib'),
    ('owner',0x3000+12+7,2,'___floatunsidf',lib),('helper',sym+3,2,'___gloatunsidf',ident)]:
    data=bytearray(fp); data[off]^=3 if label=='owner' else 1
    rc=(f'ARM resolved {remaining}/3 references; first unsupported 3004 {name} from {library}\n'
        'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')
    check('armfp-'+label,data,[('',rc)],3)
exe.write_bytes(blob)
