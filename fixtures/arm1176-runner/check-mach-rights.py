"""Compile against iPhone SDK declarations and execute via ordinary record 20/45."""
import argparse
import hashlib
from pathlib import Path
import runpy
import struct
import subprocess
import sys

here = Path(__file__).resolve().parent
root = here.parents[1]
p = argparse.ArgumentParser(description=__doc__)
for name in ('iphone-sdk', 'kernel', 'libsystem', 'translator', 'build-dir'):
    p.add_argument('--'+name, type=Path, required=True)
p.add_argument('--legacy-crt', type=Path, help='exercise the Mach and cthread hook callers in the pinned public CRT')
a = p.parse_args()
out = a.build_dir.resolve()
out.mkdir(parents=True, exist_ok=True)


def run(*cmd):
    subprocess.run(cmd, cwd=out, check=True)


run('clang-19','-target','armv6-apple-ios2.0','-isysroot',a.iphone_sdk.resolve(),'-marm','-O1',
    '-ffreestanding','-fno-stack-protector','-Wall','-Wextra','-Werror','-c',here/'mach-rights-client.c','-o','check.o')
objdump = subprocess.check_output(['llvm-objdump-19','--macho','--reloc',out/'check.o'], text=True)
assert 'Relocation information' not in objdump, objdump
run('llvm-objcopy-19','--dump-section','__TEXT,__text=mach-page-client.text','check.o')
run('clang-19','-target','armv6-none-eabi','-DPORT_CLIENT','-c',here/'mach-page-client.S','-o','wrapper.o')
exe = out/'ports.macho'
run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','wrapper.o','-o',exe)
run(sys.executable,root/'scripts/pack-sci-image.py',a.kernel.resolve(),out/'ports.bin',f'20:{exe}',
    f'21:{a.libsystem.resolve()}',f'45:{a.translator.resolve()}')
entry = 0x101c + struct.unpack_from('<I',exe.read_bytes(),20)[0]
header = f'ARMv6 entry {entry:x} segments 4 dylibs 1 imports 19 indirect 19 relocations 0\n'
good = header + 'ARM interpreted _exit\ndarwin: process exit '
bad = header + 'ARM memory denied\ndarwin: process exit 1'
boot = runpy.run_path(str(root/'scripts/check-arm1176-sudoku.py'))['boot']
boot(out/'ports.bin', [('darwinrun ports', good+'81'), ('darwinrun ports', good+'82'),
                       ('darwinrun ports pid-rx',bad), ('darwinrun ports rpc-rx',bad),
                       ('darwinrun ports type-rx',bad), ('darwinrun ports',good+'86'),
                       ('darwinrun ports no-task-right',good+'93'), ('darwinrun ports special-rx',bad),
                       ('darwinrun ports',good+'89')],out/'ports.log')

if a.legacy_crt:
    assert hashlib.sha256(a.legacy_crt.read_bytes()).hexdigest() == '12875045f6878ff0f3998f87d990f3fe25d82b677ee2dfacedb621b3c5b8a7ba'
    run('llvm-objcopy-19','--dump-section','__TEXT,__text=crt1.text',a.legacy_crt.resolve(),'crt-copy.o')
    run('clang-19','-target','armv6-apple-ios2.0','-marm','-O1','-ffreestanding','-fno-stack-protector',
        '-c',here/'crt-common.c','-o','observer.o')
    run('llvm-objcopy-19','--dump-section','__TEXT,__text=crt-common.text','observer.o')
    run('clang-19','-target','armv6-none-eabi','-DHISTORICAL_CRT','-DHISTORICAL_MACH_HOOK','-c',here/'crt-common.S','-o','hook.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','hook.o','-o','hook.macho')
    image = (out/'hook.macho').read_bytes()
    off = 28 + struct.unpack_from('<I',image,20)[0]
    assert image[off+0x44:off+0xfc] == (out/'crt1.text').read_bytes()[0x44:0xfc]
    run(sys.executable,root/'scripts/pack-sci-image.py',a.kernel.resolve(),out/'hook.bin',f'20:{out}/hook.macho',
        f'21:{a.libsystem.resolve()}',f'45:{a.translator.resolve()}')
    denial = (f'ARMv6 entry {off+0x1000:x} segments 5 dylibs 1 imports 2 indirect 2 relocations 0\n'
              'ARM resolved 1/2 references; first unsupported 2004 _mach_init_routine from /usr/lib/libSystem.B.dylib\n'
              'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2')
    boot(out/'hook.bin',[('darwinrun crt',denial)],out/'hook.log')

    run('clang-19','-target','armv6-apple-ios2.0','-isysroot',a.iphone_sdk.resolve(),'-marm','-ffixed-r9','-Os',
        '-ffreestanding','-fno-stack-protector','-Wall','-Wextra','-Werror','-c',here/'pthread-client.c','-o','pthread.o')
    relocs = subprocess.check_output(['llvm-objdump-19','--macho','--reloc',out/'pthread.o'],text=True)
    assert 'Relocation information' not in relocs, relocs
    run('llvm-objcopy-19','--dump-section','__TEXT,__text=pthread-client.text','pthread.o')
    for case, value, result in [
            ('null', '0', 'ARM interpreted _exit\ndarwin: process exit 80'),
            ('callback', '0x1000+count_callback-image', 'ARM interpreted _exit\ndarwin: process exit 81'),
            ('nx', '0x7000', 'ARM memory denied\ndarwin: process exit 1'),
            ('import', '0', 'ARM interpreted _exit\ndarwin: process exit 91')]:
        imported = case == 'import'
        run('clang-19','-target','armv6-none-eabi','-DHISTORICAL_CRT',f'-DCTHREAD_PROBE={value}',
            *(['-DCTHREAD_IMPORT'] if imported else []),'-c',here/'crt-common.S','-o','cthread.o')
        run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','cthread.o','-o','cthread.macho')
        image = (out/'cthread.macho').read_bytes()
        off = 28 + struct.unpack_from('<I',image,20)[0]
        assert image[off+0x44:off+0x120] == (out/'crt1.text').read_bytes()[0x44:0x120]
        run(sys.executable,root/'scripts/pack-sci-image.py',a.kernel.resolve(),out/'cthread.bin',
            f'20:{out}/cthread.macho',f'21:{a.libsystem.resolve()}',f'45:{a.translator.resolve()}')
        count = 13 if imported else 1
        header = f'ARMv6 entry {off+0x1000:x} segments 5 dylibs 1 imports {count} indirect {count} relocations 0\n'
        commands = [('darwinrun cthread',header+result)]
        if imported:
            commands += [('darwinrun cthread exhaust',header+'ARM interpreted _exit\ndarwin: process exit 92'),
                         ('darwinrun cthread forged',header+'ARM exception\ndarwin: process exit 1'),
                         ('darwinrun cthread nx',header+'ARM memory denied\ndarwin: process exit 1'),commands[0]]
        boot(out/'cthread.bin',commands,out/f'cthread-{case}.log')
        if imported:
            # All names resolve, but this image no longer imports the CRT initializer.
            old = b'__cthread_init_routine\0'
            assert image.count(old) == 1
            (out/'nohook.macho').write_bytes(image.replace(old,b'_errno\0'.ljust(len(old),b'\0')))
            run(sys.executable,root/'scripts/pack-sci-image.py',a.kernel.resolve(),out/'nohook.bin',
                f'20:{out}/nohook.macho',f'21:{a.libsystem.resolve()}',f'45:{a.translator.resolve()}')
            boot(out/'nohook.bin',[('darwinrun nohook',header+'ARM pthread accessors require early CRT initialization; no entry\n'
                                   'darwin: process exit 2')],out/'nohook.log')
