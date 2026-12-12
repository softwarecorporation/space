"""Verify the 1A543a owner and clients, then run a separate detached-buffer guest."""
import argparse
import hashlib
from pathlib import Path
import runpy
import struct
import subprocess
import sys

p=argparse.ArgumentParser(description=__doc__)
for key in ('sudoku','coresurface','uikit','layerkit','cf-owner','iphone-sdk','kernel','libsystem','translator','build-dir'):
    p.add_argument('--'+key,type=Path,required=True)
a=p.parse_args(); out=a.build_dir.resolve(); out.mkdir(parents=True,exist_ok=True)
here=Path(__file__).resolve().parent; scripts=here.parents[1]/'scripts'
owner='/System/Library/Frameworks/CoreSurface.framework/CoreSurface'
identity=(owner,1180212669,65536,65536)
gcc=('/usr/local/arm-apple-darwin/lib/libgcc_s.1.dylib',1195628330,65536,65536)

def inspect(path,sha):
    b=path.read_bytes(); assert hashlib.sha256(b).hexdigest()==sha
    def words(i,n): return struct.unpack_from(f'<{n}I',b,i)
    def string(i): return b[i:b.index(0,i)].decode('ascii')
    pos=28; libs=[]; ids=[]; seg=[]; stubs={}
    for _ in range(words(16,1)[0]):
        cmd,size=words(pos,2)
        if cmd in (12,13): (libs if cmd==12 else ids).append((string(pos+24),*words(pos+12,3)))
        if cmd==1:
            seg.append(words(pos+24,4))
            for i in range(words(pos+48,1)[0]):
                s=pos+56+68*i; va,n=words(s+32,2); flags,first,stride=words(s+56,3)
                if flags&255==8: stubs.update({va+k*stride:first+k for k in range(n//stride)})
        if cmd==2: sym,_,strings,_=words(pos+8,4)
        if cmd==11: firstdef,nd,firstundef,nu=words(pos+16,4); indirect=words(pos+56,1)[0]
        pos+=size
    def at(va): return next(o+va-v for v,_,o,n in seg if v<=va<v+n)
    def entry(i):
        k,t,s,d,v=struct.unpack_from('<IBBHI',b,sym+12*i)
        return string(strings+k),(t,s,d,v)
    undef=dict(map(entry,range(firstundef,firstundef+nu)))
    return (libs,ids,dict(map(entry,range(firstdef,firstdef+nd))),undef,
            lambda va: words(at(va),1)[0],lambda va:string(at(va)),
            {va:entry(words(indirect+4*i,1)[0])[0] for va,i in stubs.items()})

cs=inspect(a.coresurface,'b23814af7a67ce1c89d55bee9de8ea17a4f1e982feca09c8490e2876f8cbf452')
assert cs[1]==[identity]
keys=['AllocSize','Global','Height','MemoryRegion','Pitch','PixelFormat','Width']
for name in keys:
    symbol=cs[2]['_kCoreSurfaceBuffer'+name]; assert symbol[0]==15
    lit=cs[4](symbol[3]); value=cs[5](cs[4](lit+8))
    assert cs[4](lit+4)==1992 and cs[4](lit+12)==len(value) and value=='IOCSBuffer'+name
cf=inspect(a.cf_owner,'9db8612f16772e2593b5ac2dca7dedace149b8ec518c3b045bae0057dc01f46e')
assert all(cf[2][name][0]==15 for name in ('_CFRetain','_CFRelease'))
def imports(obj,lib): return {name:row for name,row in obj[3].items() if row[2]>>8==1+obj[0].index(lib)}
app=inspect(a.sudoku,'1e6599a692bf3882d40c321515d730ebca98e37cba80489ad44ffaffddf3624c')
assert app[0][8]==gcc and not imports(app,identity) and not imports(app,gcc)
ui=inspect(a.uikit,'83ef92748156d37ba344373b86c80b735d4473d4dc90cff38bf0b8beebb214a3')
lk=inspect(a.layerkit,'292ae9a89fd1f1c971f8633e9218fc9ff3372f9fc86543a45491f27e849d49b2')
used=imports(ui,identity); used_lk=imports(lk,identity)
calls=['Create','GetAllocSize','GetBaseAddress','GetBytesPerRow','GetHeight','GetWidth','Lock','Unlock']
assert set(used)=={'_CoreSurfaceBuffer'+s for s in calls}|{'_kCoreSurfaceBuffer'+s for s in keys}
for name,row in {**used,**used_lk}.items(): assert row[0]==13 and row[3]==cs[2][name][3]
assert '_CoreSurfaceBufferGetPixelFormatType' in used_lk
def branch(obj,pc):
    ins=obj[4](pc); assert ins>>24==0xeb
    return pc+8+4*((ins&0x7fffff)-(ins&0x800000))
for pc,op in [(0x323c161c,'Create'),(0x323c162c,'Lock'),(0x323c164c,'Unlock')]:
    assert ui[6][branch(ui,pc)]=='_CoreSurfaceBuffer'+op
assert all(ui[4](pc)==0xe3a01001 for pc in (0x323c1628,0x323c1648)) and ui[4](0x323c16ac)==0x42475241
print(f'CoreSurface: required ordinal {1+app[0].index(identity)}, zero direct references; UIKit {len(used)}, LayerKit {len(used_lk)} prebound. UIKit create/lock/unlock mode 1, BGRA. libgcc: mandatory ordinal 9, zero direct references.',flush=True)

def run(*args): subprocess.run(args,cwd=out,check=True)
run('clang-19','-target','armv6-apple-ios2.0','-isysroot',a.iphone_sdk.resolve(),'-marm','-ffixed-r9',
    '-Os','-ffreestanding','-fno-pic','-fno-jump-tables','-fno-stack-protector','-emit-llvm','-c',here/'coresurface-sdk.c','-o','observer.bc')
run('llc-19','-mtriple=armv6-apple-ios2.0-elf','-filetype=obj','observer.bc','-o','observer.o')
run('ld.lld-19','-m','armelf','-Ttext=0x2500','--section-start=.rodata=0x3800','-e','observer','observer.o','-o','observer.elf')
run('llvm-objcopy-19','-O','binary','--only-section=.text','--only-section=.rodata','observer.elf','observer.bin')
run('clang-19','-target','armv6-none-eabi','-c',here/'coresurface-client.S','-o','client.o')
exe=out/'buffer'; run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','client.o','-o',exe)
blob=exe.read_bytes(); header='ARMv6 entry 2400 segments 5 dylibs 5 imports 20 indirect 20 relocations 0\n'
boot=runpy.run_path(str(scripts/'check-arm1176-sudoku.py'))['boot']
def check(label,image,cases,header=header):
    exe.write_bytes(image); img=out/(label+'.bin')
    run(sys.executable,scripts/'pack-sci-image.py',a.kernel.resolve(),img,f'20:{exe}',f'21:{a.libsystem.resolve()}',f'45:{a.translator.resolve()}')
    boot(img,[(cmd,header+result) for cmd,result in cases],out/(label+'.log'))
done='ARM interpreted _exit\ndarwin: process exit '; denied='ARM memory denied\ndarwin: process exit 1'
plain='darwinrun buffer'; focused='darwinrun --display-info --focused-work-surface buffer'
check('storage',blob,[(plain,done+'140'),(focused,done+'140'),(focused+' p',denied),
    (plain+' c',done+'142'),(plain+' r',done+'143'),(plain+' a',done+'144'),(plain+' l',done+'145'),
    (plain+' v',done+'140'),*((plain+' '+m,done+'141') for m in 'zoiftgm'),*((plain+' '+m,denied) for m in 'pkbu'),
    (plain+' d','ARM exception\ndarwin: process exit 1')])
for label,off,expected in [('wrong-owner',0x6000+2*12+7,'19/20 references; first unsupported 6008 _CoreSurfaceBufferCreate from /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation'),
        ('wrong-stamp',blob.index(owner.encode())-12,'2/20 references; first unsupported 6008 _CoreSurfaceBufferCreate from '+owner),
        ('wrong-version',blob.index(owner.encode())-8,'2/20 references; first unsupported 6008 _CoreSurfaceBufferCreate from '+owner)]:
    b=bytearray(blob); b[off]^=1
    check(label,b,[(plain,'ARM resolved '+expected+'\nARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')])
exe.write_bytes(blob)
run('clang-19','-target','armv6-none-eabi','-DIMAGE_VIEW','-c',here/'coresurface-client.S','-o','image-view.o')
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','image-view.o','-o','image-view.macho')
fault='ARM exception\ndarwin: process exit 1'
check('image-view',(out/'image-view.macho').read_bytes(),[(plain+' I',done+'147'),
      *((plain+' '+mode,fault) for mode in 'FSN'),(plain+' I',done+'147')],header.replace('dylibs 5','dylibs 6'))
exe.write_bytes(blob)
