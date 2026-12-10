"""Offline 1A543a evidence and QEMU tests of the detached ARM LayerKit provider."""
import argparse
import hashlib
from pathlib import Path
import runpy
import struct
import subprocess
import sys

here=Path(__file__).resolve().parent
scripts=here.parents[1]/'scripts'
p=argparse.ArgumentParser(description=__doc__)
for key in ('sudoku','uikit','layerkit','iphone-sdk','translator','kernel','libsystem','build-dir'):
    p.add_argument('--'+key,type=Path,required=True)
a=p.parse_args(); out=a.build_dir.resolve(); out.mkdir(parents=True,exist_ok=True)
owner='/System/Library/Frameworks/LayerKit.framework/LayerKit'
identity=(owner,1180212737,0x100,0x100)
def inspect(path,sha):
    b=path.read_bytes(); assert hashlib.sha256(b).hexdigest()==sha
    def words(i,n): return struct.unpack_from(f'<{n}I',b,i)
    def name(i): return b[i:b.index(0,i)].decode('ascii')
    pos=28; libs=[]; ids=[]; seg=[]
    for _ in range(words(16,1)[0]):
        cmd,size=words(pos,2)
        if cmd in (12,13):
            off,stamp,cur,compat=words(pos+8,4)
            (libs if cmd==12 else ids).append((name(pos+off),stamp,cur,compat))
        if cmd==1: seg.append(words(pos+24,4))
        if cmd==2: sym,nsyms,strings,_=words(pos+8,4)
        if cmd==11: first,n,undef,nu=words(pos+16,4)
        pos+=size
    def at(va): return next(off+va-v for v,_,off,n in seg if v<=va<v+n)
    def entry(i):
        k,t,s,d,v=struct.unpack_from('<IBBHI',b,sym+12*i)
        return name(strings+k),(t,s,d,v)
    imports=[(name,row) for i in range(undef,undef+nu) for name,row in [entry(i)] if row[2]>>8 and libs[(row[2]>>8)-1]==identity]
    return b,libs,ids,dict(map(entry,range(first,first+n))),imports,at

release,libs,_,_,imports,_=inspect(a.sudoku,'1e6599a692bf3882d40c321515d730ebca98e37cba80489ad44ffaffddf3624c')
assert libs[3]==identity and not imports
ui,libs,_,_,imports,at=inspect(a.uikit,'83ef92748156d37ba344373b86c80b735d4473d4dc90cff38bf0b8beebb214a3')
assert identity in libs and len(imports)==44 and all(row[0]==13 for _,row in imports) and '.objc_class_name_LKLayer' in dict(imports)
_,_,ids,ext,_,_=inspect(a.layerkit,'292ae9a89fd1f1c971f8633e9218fc9ff3372f9fc86543a45491f27e849d49b2')
assert ids==[identity] and ext['.objc_class_name_LKLayer']==(3,0,0,0)
record=runpy.run_path(str(here/'check-class-owners.py'))['class_record']
_,size,fields,methods=record(a.uikit,'UIView'); assert size==28 and fields['_layer']==(4,'@"LKLayer"')
assert methods['+layerClass']==('#8@0:4',0x323c3874) and methods['-_createLayerWithFrame:'][1]==0x323c389c
def word(va): return struct.unpack_from('<I',ui,at(va))[0]
# Decode the two PC-relative LDRs used to fetch each class or selector reference.
def operand(first,second):
    i=word(first); j=word(second); reg=(i>>12)&15
    assert i&0xffff0000==0xe59f0000 and j&0xffff0ff0==0xe79f0000 and (j&15)==reg
    offset=word(first+8+(i&4095)); ptr=word((second+8+offset)&0xffffffff)
    raw=at(ptr); return ui[raw:ui.index(0,raw)].decode()
assert operand(0x323c3874,0x323c3888)=='LKLayer' and operand(0x323c3878,0x323c3884)=='class'
assert operand(0x323bef40,0x323bef44)=='initWithFrame:' and operand(0x323c3b1c,0x323c3b38)=='_createLayerWithFrame:'
assert [operand(lo,hi) for lo,hi in [(0x323c38d0,0x323c38d8),(0x323c38e0,0x323c38e8),
        (0x323c38f0,0x323c38f4),(0x323c3938,0x323c3944),(0x323c395c,0x323c396c)]]==['layerClass','alloc','init','setDelegate:','setBounds:']
parent,size,fields,methods=record(a.layerkit,'LKLayer'); assert (parent,size)==('NSObject',44)
assert [fields[k][0] for k in ['_position','_size','_delegate']]==[8,16,32]
assert methods['-bounds'][0]=='{CGRect={CGPoint=ff}{CGSize=ff}}8@0:4' and methods['-setDelegate:'][0]=='v12@0:4@8'
print('Sudoku: required ordinal 4, 0 LayerKit imports. UIKit: 44 prebound imports, including LKLayer. LayerKit: N_ABS|N_EXT zero; LKLayer:NSObject 44. UIView:+layerClass and -_createLayerWithFrame: verified.',flush=True)

for key,pos,n in [('bounds',0x275c,0x90),('super-stub',0x4ee4,16),('strings',0x43ac,0x5c8),('ivars',0x6278,28),
                  ('method',0x6364,12),('meta',0x6538,48),('class',0x65f8,48)]:
    (out/f'board-{key}.bin').write_bytes(release[pos:pos+n])
def run(*cmd): subprocess.run(cmd,cwd=out,check=True)
run('clang-19','-target','armv6-apple-ios2.0','-marm','-ffixed-r9','-Os','-ffreestanding','-fno-pic','-fno-jump-tables',
    '-isysroot',a.iphone_sdk.resolve(),'-emit-llvm','-c',here/'layer-sdk.c','-o','observer.bc')
run('llc-19','-mtriple=armv6-apple-ios2.0-elf','-filetype=obj','observer.bc','-o','observer.o')
run('ld.lld-19','-m','armelf','-Ttext=0x2800','--section-start=.rodata=0x3000','-e','observer','observer.o','-o','observer.elf')
run('llvm-objcopy-19','-O','binary','--only-section=.text','--only-section=.rodata','observer.elf','observer.bin')
run('clang-19','-target','armv6-none-eabi','-DLAYER_CLIENT','-c',here/'view-client.S','-o','layer.o')
exe=out/'layer'; run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','layer.o','-o',exe)
blob=exe.read_bytes(); assert blob[0x275c:0x27ec]==release[0x275c:0x27ec]
boot=runpy.run_path(str(scripts/'check-arm1176-sudoku.py'))['boot']
header='ARMv6 entry 2400 segments 5 dylibs 5 imports 5 indirect 5 relocations 1\n'
def check(label,image,cases):
    exe.write_bytes(image); img=out/(label+'.bin')
    run(sys.executable,scripts/'pack-sci-image.py',a.kernel.resolve(),img,f'20:{exe}',f'21:{a.libsystem.resolve()}',f'45:{a.translator.resolve()}')
    boot(img,[('darwinrun layer'+mode,header+expected) for mode,expected in cases],out/(label+'.log'))
denied='ARM memory denied\ndarwin: process exit 1'
fault='ARM exception\ndarwin: process exit 1'
check('detached',blob,[('','ARM interpreted _exit\ndarwin: process exit 138'),(' w',denied),(' p',denied),(' s',fault),(' o',fault)])
for label,offset,old,new,lib in [('wrong-owner',0x7037,5,3,owner.replace('LayerKit','UIKit')),
        ('wrong-compat',blob.index(owner.encode())-4,0,1,owner)]:
    b=bytearray(blob); assert b[offset]==old; b[offset]=new
    check(label,b,[('',f'ARM resolved 5/6 references; first unsupported 6000 .objc_class_name_LKLayer from {lib}\nARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')])
b=bytearray(blob); b[b.index(b'/Foundation.framework')+1]=ord('X')
check('missing-parent',b,[('','ARM LayerKit requires an ObjC1 client with Foundation and libobjc; no entry\ndarwin: process exit 2')])
exe.write_bytes(blob)
