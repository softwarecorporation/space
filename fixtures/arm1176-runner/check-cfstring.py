"""Boot an SDK CFSTR and, optionally, all 18 unmodified Sudoku literals in a separate client."""
import hashlib
from pathlib import Path
import re
import struct
import subprocess
import sys


def check_owner(path,owner,symbol):
    # LLVM 19 refuses this dylib's obsolete LC_PREBIND_CKSUM. Read only the
    # three needed tables, and only from the identified 1A543a restore image.
    raw=path.read_bytes()
    assert hashlib.sha256(raw).hexdigest()=='9db8612f16772e2593b5ac2dca7dedace149b8ec518c3b045bae0057dc01f46e'
    magic,cpu,subtype,kind,count=struct.unpack_from('<5I',raw)
    assert (magic,cpu,subtype,kind)==(0xfeedface,12,6,6)
    pos=28; sections=[]; identity=None
    for _ in range(count):
        cmd,size=struct.unpack_from('<II',raw,pos)
        if cmd==13:  # LC_ID_DYLIB
            pathoff,stamp,version,compat=struct.unpack_from('<4I',raw,pos+8)
            identity=(raw[pos+pathoff:pos+size].rstrip(b'\0').decode(),stamp,version,compat)
        elif cmd==1:
            for j in range(struct.unpack_from('<I',raw,pos+48)[0]):
                sections.append(struct.unpack_from('<16s16sIII',raw,pos+56+68*j))
        elif cmd==2:
            sym,_,strings,_=struct.unpack_from('<4I',raw,pos+8)
        elif cmd==11:
            first,number=struct.unpack_from('<II',raw,pos+16)
        pos+=size
    assert identity==(owner,1182292708,410<<16,150<<16)
    matches=[]
    for i in range(first,first+number):
        off,flags,sect,desc,address=struct.unpack_from('<IBBHI',raw,sym+12*i)
        if raw.startswith(symbol.encode()+b'\0',strings+off):
            name,segment,base,length,_=sections[sect-1]
            assert base<=address<base+length
            matches.append((flags,desc,segment.rstrip(b'\0'),name.rstrip(b'\0'),address))
    assert matches==[(0x0f,0,b'__DATA',b'__data',0x383e73b8)]


def check(args,out,boot):
    here=Path(__file__).resolve().parent
    out.mkdir(parents=True,exist_ok=True)
    def run(*cmd): subprocess.run(cmd,cwd=out,check=True)
    def reloc(obj):
        return subprocess.check_output(['llvm-objdump-19','--macho','--reloc',out/obj],text=True)
    owner='/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation'
    symbol='___CFConstantStringClassReference'
    if args.cf_owner:
        check_owner(args.cf_owner,owner,symbol)
    clang=['clang-19','-target','armv6-apple-ios2.0','-marm','-ffixed-r9','-isysroot',args.iphone_sdk.resolve(),
           '-O1','-ffreestanding','-fno-jump-tables','-fno-stack-protector','-c',here/'cfstring-client.c']
    run(*clang,'-o','client.o')
    assert 'Relocation information' not in reloc('client.o')
    run('llvm-objcopy-19','--dump-section','__TEXT,__text=cfstring-client.text','client.o')
    run(*clang,'-DMAKE_LITERAL','-o','sample.o')
    listing=reloc('sample.o')
    assert 'Relocation information (__DATA,__cfstring) 2 entries' in listing
    assert re.search(r'00000000 False long +True +VANILLA False +___CFConstantStringClassReference',listing)
    assert re.search(r'00000008 False long +False +VANILLA False +\d+ \(__TEXT,__cstring\)',listing)
    run('llvm-objcopy-19','--dump-section','__DATA,__cfstring=sample.bin','--dump-section','__TEXT,__cstring=sample.txt','sample.o')
    sdk=bytearray((out/'sample.bin').read_bytes()); payload=(out/'sample.txt').read_bytes()
    assert struct.unpack('<4I',sdk)==(0,0x7c8,0,len(payload)-1)
    struct.pack_into('<I',sdk,8,0x53ac)  # apply the object's local backing-pointer relocation
    clients=[('sdk','__cfstring',sdk,payload)]
    if args.sudoku:
        raw=args.sudoku.read_bytes()
        assert hashlib.sha256(raw).hexdigest()=='1e6599a692bf3882d40c321515d730ebca98e37cba80489ad44ffaffddf3624c'
        names=subprocess.check_output(['llvm-nm-19','-m',args.sudoku],text=True)
        assert f'(undefined) external {symbol} (from CoreFoundation)' in (line.strip() for line in names.splitlines())
        addresses=re.findall(r'^([0-9a-f]+) False long +True +VANILLA False +'+symbol+'$',reloc(args.sudoku.resolve()),re.M)
        assert sorted(int(addr,16) for addr in addresses)==list(range(0x6100,0x6220,16))
        clients.append(('originals','__const',raw[0x5100:0x5220],raw[0x43ac:0x4d90]))

    image=out/'selected.bin'
    exe=out/'literal.macho'
    def launch(name,commands):
        run(sys.executable,here.parents[1]/'scripts/pack-sci-image.py',args.kernel.resolve(),image,
            f'20:{exe}',f'21:{args.libsystem.resolve()}',f'45:{args.translator.resolve()}')
        boot(image,commands,out/(name+'.log'))

    if args.sudoku:
        wrong_cf=bytearray(raw)
        assert wrong_cf[0x77e7]==1  # CoreFoundation ordinal of nlist 168, shared by all 18 descriptors
        wrong_cf[0x77e7]=2          # Foundation owns the pool dependency, not these literals
        exe.write_bytes(wrong_cf)
        launch('release-owner',[('darwinrun literal','ARMv6 entry 2310 segments 6 dylibs 10 imports 56 indirect 72 relocations 36\n'
            'ARM resolved 90/108 references; first unsupported 6180 ___CFConstantStringClassReference from /System/Library/Frameworks/Foundation.framework/Foundation\n'
            'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')])

    for name,section,objects,text in clients:
        (out/'literals.bin').write_bytes(objects); (out/'payload.bin').write_bytes(text)
        n=len(objects)//16
        run('clang-19','-target','armv6-none-eabi',f'-DN={n}',f'-DLIT_SECTION={section}','-c',here/'cfstring-client.S','-o','fixture.o')
        run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','fixture.o','-o',exe)
        blob=exe.read_bytes(); pc=0x1000+28+struct.unpack_from('<I',blob,20)[0]
        header=f'ARMv6 entry {pc:x} segments 4 dylibs 3 imports 3 indirect 2 relocations {n}\n'
        commands=[]
        for i,(_,_,ptr,size) in enumerate(struct.iter_unpack('<4I',objects)):
            pos=ptr-0x53ac
            assert 0<=pos and pos+size<len(text) and text[pos+size]==0
            h=size
            for c in text[pos:pos+size]: h=(33*h+c)&127
            commands.append(('darwinrun literal '+chr(65+i),header+f'ARM interpreted _exit\ndarwin: process exit {h}'))
        launch(name,commands+commands[:1])
        if name!='sdk': continue
        fault='ARM memory denied\ndarwin: process exit 1'
        unsupported='\nARM unsupported dynamic bindings; no entry\ndarwin: process exit 2'
        launch('permissions',[('darwinrun literal '+m,header+(fault if m in 'wpcx' else 'ARM exception\ndarwin: process exit 1')) for m in 'wpcxbeu'])
        invalid='ARM invalid dynamic image\ndarwin: process exit 2'
        empty=bytearray(blob); struct.pack_into('<2I',empty,0x5108,0x6303,0); exe.write_bytes(empty)
        launch('empty-zerofill',[('darwinrun literal A',header+'ARM interpreted _exit\ndarwin: process exit 0'),
                                 ('darwinrun literal p',header+fault)])
        struct.pack_into('<I',empty,0x5108,0x6304); exe.write_bytes(empty)
        launch('empty-past-zerofill',[('darwinrun literal A',invalid)])
        for label,off,value,expected in [
            ('owner',0x6000+2*12+4,0x02000001,header+'ARM resolved 2/3 references; first unsupported 6100 ___CFConstantStringClassReference from /usr/lib/libobjc.A.dylib'+unsupported),
            ('compatibility',blob.index(owner.encode())-4,149<<16,header+f'ARM resolved 2/3 references; first unsupported 6100 {symbol} from {owner}'+unsupported),
            ('nonliteral',0x6000+36,0x6008,header+'ARM resolved 2/3 references; first unsupported 6008 ___CFConstantStringClassReference from /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation'+unsupported),
            ('isa-addend',0x5100,4,invalid),('utf16',0x5104,0x7d0,invalid),('writable',0x5108,0x6000,invalid),
            ('rx',0x5108,pc,invalid),('padding',0x5108,0x5ffe,invalid),('overflow',0x510c,0xffffffff,invalid),
            ('short',0x510c,1,invalid),('embedded-nul',0x43ac,0x420041,invalid),('high-byte',0x43ac,0x44434280,invalid),
            ('field-reloc',0x6000+36,0x6108,invalid),
            ('missing-isa',blob.index(b'__cfstring')+36,32,header+'ARM unsupported image profile; no entry\ndarwin: process exit 2')]:
            changed=bytearray(blob); struct.pack_into('<I',changed,off,value); exe.write_bytes(changed)
            launch(label,[('darwinrun literal',expected)])
