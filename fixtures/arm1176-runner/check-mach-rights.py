"""Compile against iPhone SDK declarations and execute via ordinary record 20/45."""
import argparse
import hashlib
from pathlib import Path
import re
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
p.add_argument('--no-timer-kernel', type=Path, help='also test a realm with cap-timer omitted')
a = p.parse_args()
out = a.build_dir.resolve()
out.mkdir(parents=True, exist_ok=True)


def run(*cmd):
    subprocess.run(cmd, cwd=out, check=True)


def client(name, src, flag):
    run('clang-19','-target','armv6-apple-ios2.0','-isysroot',a.iphone_sdk.resolve(),'-marm','-O1',
        '-ffreestanding','-fno-stack-protector','-Wall','-Wextra','-Werror','-c',here/src,'-o','check.o')
    objdump = subprocess.check_output(['llvm-objdump-19','--macho','--reloc',out/'check.o'], text=True)
    assert 'Relocation information' not in objdump, objdump
    run('llvm-objcopy-19','--dump-section','__TEXT,__text=mach-page-client.text','check.o')
    run('clang-19','-target','armv6-none-eabi',flag,'-c',here/'mach-page-client.S','-o','wrapper.o')
    exe = out/(name+'.macho')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','wrapper.o','-o',exe)
    pack(name,exe,a.kernel)
    return exe


def pack(name,exe,kernel):
    run(sys.executable,root/'scripts/pack-sci-image.py',kernel.resolve(),out/(name+'.bin'),f'20:{exe}',
        f'21:{a.libsystem.resolve()}',f'45:{a.translator.resolve()}')


exe = client('ports','mach-rights-client.c','-DPORT_CLIENT')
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

exe = client('clock','mach-clock-client.c','-DCLOCK_CLIENT')
clock_entry = 0x101c + struct.unpack_from('<I',exe.read_bytes(),20)[0]
clock_header = f'ARMv6 entry {clock_entry:x} segments 4 dylibs 1 imports 13 indirect 13 relocations 0\n'


def check_clock(transact):
    def ticks():
        line = transact('ticks')
        m = re.fullmatch(r'  timer ticks 0x([a-f0-9]+)\n',line)
        assert m, line
        return int(m[1],16)

    name = 0
    for _ in range(2):
        before = ticks()
        reply = transact('darwinrun clock' + (f' {name}' if name else ''))
        m = re.fullmatch(re.escape(clock_header) + r'clock (\d+): (\d+) (\d+) -> (\d+) (\d+)\n'
                         r'ARM interpreted _exit\ndarwin: process exit 95\n', reply)
        assert m, reply
        live,s1,n1,s2,n2 = map(int,m.groups())
        assert live and live!=name and before <= s1*100+n1//10000000 < s2*100+n2//10000000 <= ticks(), reply
        name = live
    assert transact('darwinrun clock rx') == clock_header+'ARM memory denied\ndarwin: process exit 1\n'
    for _ in range(2):
        before=ticks()
        reply=transact('darwinrun clock sleep')
        after=ticks()
        m=re.fullmatch(re.escape(clock_header) + r'clock (\d+): (\d+) (\d+) -> (\d+) (\d+)\n'
                       r'ARM interpreted _exit\ndarwin: process exit 94\n',reply)
        assert m,reply
        _,s1,n1,s2,n2=map(int,m.groups())
        elapsed=(s2-s1)*100+(n2-n1)//10000000
        assert 501 <= elapsed <= after-before, (elapsed,before,after)
        before=ticks()
        assert transact('darwinrun clock child') == clock_header+'ARM interpreted _exit\ndarwin: process exit 98\n'
        assert ticks()-before >= 501


# QEMU advances its PIT from instructions, not host load. Even with no RPCs
# between the samples, the existing single user context must service IRQ0.
boot(out/'clock.bin',check_clock,out/'clock.log',qemu_args=('-icount','shift=5,sleep=off'))
if a.no_timer_kernel:
    pack('no-timer',exe,a.no_timer_kernel)
    boot(out/'no-timer.bin',[(f'darwinrun clock {arg}',clock_header+f'ARM interpreted _exit\ndarwin: process exit {code}')
                             for arg,code in [('denied',96),('cdenied',97)]],out/'no-timer.log')

exe = client('sem','mach-sem-client.c','-DSEM_CLIENT')
sem_entry = 0x101c + struct.unpack_from('<I',exe.read_bytes(),20)[0]
sem_header = f'ARMv6 entry {sem_entry:x} segments 4 dylibs 1 imports 15 indirect 15 relocations 0\n'


def check_sem(transact):
    name = 0
    for _ in range(2):
        result = transact('darwinrun sem' + (f' {name}' if name else ''))
        m = re.fullmatch(re.escape(sem_header) + r'semaphore (\d+) recycle (\d+)\n'
                         r'ARM interpreted _exit\ndarwin: process exit 97\n', result)
        assert m, result
        sem, recycle = map(int,m.groups())
        assert sem != name and sem != recycle and recycle and sem
        name = sem
    assert transact('darwinrun sem denied') == sem_header+'ARM interpreted _exit\ndarwin: process exit 98\n'


boot(out/'sem.bin',check_sem,out/'sem.log')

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
    prefix = f'ARMv6 entry {off+0x1000:x} segments 5 dylibs 1 imports 2 indirect 2 relocations 0\n'
    boot(out/'hook.bin',[('darwinrun crt',prefix+'ARM interpreted _exit\ndarwin: process exit 51')],out/'hook.log')

    run('clang-19','-target','armv6-apple-ios2.0','-isysroot',a.iphone_sdk.resolve(),'-marm','-ffixed-r9','-Os',
        '-ffreestanding','-fno-stack-protector','-Wall','-Wextra','-Werror','-c',here/'mach-start-client.c','-o','start.o')
    assert 'Relocation information' not in subprocess.check_output(['llvm-objdump-19','--macho','--reloc',out/'start.o'],text=True)
    run('llvm-objcopy-19','--dump-section','__TEXT,__text=mach-start-client.text','start.o')
    run('clang-19','-target','armv6-none-eabi','-DHISTORICAL_CRT','-DHISTORICAL_MACH_HOOK','-DMACH_START_CLIENT',
        '-c',here/'crt-common.S','-o','start.arm')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','start.arm','-o','start.macho')
    image=(out/'start.macho').read_bytes()
    assert image[off+0x44:off+0xfc] == (out/'crt1.text').read_bytes()[0x44:0xfc]
    prefix=f'ARMv6 entry {off+0x1000:x} segments 5 dylibs 1 imports 28 indirect 28 relocations 0\n'

    def check_start(transact):
        old=0
        for _ in range(2):
            line=transact('darwinrun start'+(f' {old}' if old else ''))
            m=re.fullmatch(re.escape(prefix)+r'startup task (\d+) clock (\d+) sem (\d+) recycle (\d+) key 4\n'
                           r'ARM interpreted _exit\ndarwin: process exit 99\n',line)
            assert m and len(set(m.groups()))==4 and int(m[3])!=old, line
            old=int(m[3])
        for mode in ('unmapped','zero'):
            assert transact('darwinrun start '+mode)==prefix+'ARM memory denied\ndarwin: process exit 1\n'

    pack('start',out/'start.macho',a.kernel)
    boot(out/'start.bin',check_start,out/'start.log')
    if a.no_timer_kernel:
        pack('start-denied',out/'start.macho',a.no_timer_kernel)
        boot(out/'start-denied.bin',[('darwinrun start',prefix+'ARM exception\ndarwin: process exit 1')],out/'start-denied.log')

    run('clang-19','-target','armv6-none-eabi','-DHISTORICAL_CRT','-DHISTORICAL_MACH_HOOK','-DMACH_START_CLIENT',
        '-DMACH_BOTH_HOOKS','-c',here/'crt-common.S','-o','pair.arm')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','pair.arm','-o','pair.macho')
    assert (out/'pair.macho').read_bytes()[off+0x44:off+0x120] == (out/'crt1.text').read_bytes()[0x44:0x120]
    pack('pair',out/'pair.macho',a.kernel)
    def check_pair(transact):
        line=transact('darwinrun start paired')
        assert re.fullmatch(re.escape(prefix)+r'startup task \d+ clock \d+ sem \d+ recycle \d+ key 4\n'
                            r'ARM interpreted _exit\ndarwin: process exit 99\n',line), line
    boot(out/'pair.bin',check_pair,out/'pair.log')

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
