"""Exercise read-only ARM streams and diagnostics on Space."""
import argparse
from pathlib import Path
import plistlib
import runpy
import struct
import subprocess
import sys


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ('kernel','libsystem','translator','iphone-sdk','build-dir'):
        parser.add_argument('--'+name,type=Path,required=True)
    parser.add_argument('--sudoku',type=Path)
    parser.add_argument('--no-serial-kernel',type=Path)
    args=parser.parse_args()
    here=Path(__file__).resolve().parent
    scripts=here.parents[1]/'scripts'
    out=args.build_dir.resolve(); app=out/'Stream.app'; app.mkdir(parents=True,exist_ok=True)
    def run(*cmd): subprocess.run(cmd,cwd=out,check=True)
    # The Mach-O headers and caller must fit in the single __TEXT page.
    run('clang-19','-target','armv6-apple-ios2.0','-marm','-Os','-ffreestanding','-fno-stack-protector',
        '-isysroot',args.iphone_sdk.resolve(),'-c',here/'stdio-client.c','-o','client.o')
    assert 'Relocation information' not in subprocess.check_output(['llvm-objdump-19','--macho','--reloc',out/'client.o'],text=True)
    run('llvm-objcopy-19','--dump-section','__TEXT,__text=stdio-client.text','client.o')
    run('clang-19','-target','armv6-none-eabi','-c',here/'stdio-client.S','-o','stdio.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','stdio.o','-o',app/'stream')
    (app/'Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable':'stream'}))
    first,second=bytes([0,42,254,1,2,92,97]),bytes([193,19])
    files={'first':first,'second':second,'empty':b''}
    if args.sudoku:
        for name in ('puzzles/puzzle.txt','puzzles/puzzle1.txt'):
            files[name]=(args.sudoku.parent/name).read_bytes()
    for name,data in files.items():
        path=app/name; path.parent.mkdir(exist_ok=True); path.write_bytes(data)
    (app/'unselected').write_bytes(b'present but not selected')
    link=app/'alias'; link.unlink(missing_ok=True); link.symlink_to('first')
    image=out/'streams.bin'
    pack=[sys.executable,scripts/'pack-sci-image.py',args.kernel.resolve(),image,f'20:{app}',
          f'21:{args.libsystem.resolve()}',f'45:{args.translator.resolve()}']
    for name in ('../first','alias','Info.plist','stream'):
        check=subprocess.run([*pack,'--bundle-resource',name],capture_output=True,text=True)
        assert check.returncode and ('invalid bundle resource' in check.stderr or 'flat resource must' in check.stderr),check.stderr
    boot=runpy.run_path(str(scripts/'check-arm1176-sudoku.py'))['boot']
    prefix='/Applications/Stream.app/'
    entry=0x1000+28+struct.unpack_from('<I',(app/'stream').read_bytes(),20)[0]
    header=f'ARMv6 entry {entry:x} segments 4 dylibs 1 imports 18 indirect 18 relocations 0\n'
    end='ARM interpreted _exit\ndarwin: process exit '
    original=(app/'stream').read_bytes()
    stamp=struct.pack('<I',1180124525)
    assert original.count(stamp)==1
    (app/'stream').write_bytes(original.replace(stamp,bytes(4)))
    run(*pack)
    boot(image,[('darwinrun stream',header+'ARM resolved 17/18 references; first unsupported 201c _stat from /usr/lib/libSystem.B.dylib\n'
                 'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')],out/'unknown-stat.log')
    (app/'stream').write_bytes(original.replace(stamp,struct.pack('<I',1191998025)))
    run(*pack,'--bundle-resource','first','--bundle-resource','second')
    boot(image,[(f'darwinrun stream S {prefix}first r {prefix}second',header+end+'0')],out/'early-stat.log')
    (app/'stream').write_bytes(original)
    run(*pack)  # Same app and paths with no kind 26: no access.
    boot(image,[('darwinrun stream '+op+' '+prefix+'first r',header+end+'2') for op in ('O','T')],out/'no-selection.log')
    run(*pack,*(arg for name in files for arg in ('--bundle-resource',name)))
    blob=image.read_bytes(); table=struct.unpack_from('<Q',blob,0xf00)[0]-0x100000
    rows={k:blob[p-0x100000:p-0x100000+n] for k,p,n,_ in struct.iter_unpack('<4Q',blob[table+16:])}
    assert rows[20]==(app/'stream').read_bytes() and rows[45]==args.translator.read_bytes()
    record=b''
    for name,data in files.items():
        path=(prefix+name).encode()+b'\0'
        record+=struct.pack('<8sII',b'SPBFILE1',len(path),len(data))+path+data
    assert rows[26]==record
    cases=[(f'S {prefix}first r {prefix}second',end+'0')]
    cases.extend([('E %s z','Undefined error: 0'+end+'0'),
                  ('E %s n','Unknown error: -17'+end+'0'),
                  ('E %s e','No such file or directory'+end+'0'),
                  ('A child x',end+'0'),
                  ('A parent x','ARM interpreted SIGABRT\ndarwin: process exit 134')])
    cases.append(('F %s:%d:%x%c word','word:-23:ab\nword'+end+'0'))
    cases.extend([('W out O','O\0BC'+end+'0'),('W err E','E\0BC'+end+'0')])
    cases.append(('W x E','ARM memory denied\ndarwin: process exit 1'))
    cases.append((f'C {prefix}first /bin/login /bin/sh','/bin/login\n/bin/sh: No such file or directory\n'+end+'0'))
    for path in (prefix+'unselected',prefix+'absent','/bin/login','/bin/sh','/tmp/test'):
        cases.append((f'T {path} r',end+'2'))
    cases.append(('T /Applications r',end+'2'))
    cases.append((f'T {prefix[:-1]} r',end+'45'))
    cases.append((f'T {prefix}first x','ARM memory denied\ndarwin: process exit 1'))
    cases.extend([(f'P {prefix}missing r puzzle%s','puzzle%s: No such file or directory\n'+end+'2'),
                  (f'P {prefix}first w', 'Read-only file system\n'+end+'30'),
                  ('D unused n','Resource temporarily unavailable\n'+end+'0'),
                  ('D unused e','Undefined error: 0\n'+end+'0'),
                  ('D unknown u','unknown: Unknown error: -17\n'+end+'0'),
                  ('D Z l','Z'*160+': Resource temporarily unavailable\n'+end+'0'),
                  ('D invalid x','ARM memory denied\ndarwin: process exit 1')])
    for path,mode,err in [(prefix+'unselected','r',2),(prefix+'absent','rb',2),('/tmp/test','r',13),
            ('/etc/passwd','r',13),(prefix+'first','w',30),(prefix+'first','r+b',30),(prefix+'first','rx',22)]:
        cases.append((f'O {path} {mode}',end+str(err)))
    for name,data in files.items():
        digest=2166136261
        for b in data: digest=((digest^b)*16777619)&0xffffffff
        cases.append((f'H {prefix}{name} rb',f'{digest:08x}\n'+end+'0'))
    cases.extend([(f'X {prefix}first r','ARM memory denied\ndarwin: process exit 1'),cases[0]])
    boot(image,[('darwinrun stream '+cmd,header+expected) for cmd,expected in cases],out/'streams.log')
    if args.no_serial_kernel:
        refused=out/'refused.bin'
        run(*pack[:2],args.no_serial_kernel.resolve(),refused,*pack[4:])
        boot(refused,[('darwinrun stream '+cmd,'darwin: process exit 73') for cmd in
                      ('D unknown u','D unused n','D unused e','F %s:%d:%x%c word','W out O','W err E')],out/'refused.log')


if __name__=='__main__': main()
