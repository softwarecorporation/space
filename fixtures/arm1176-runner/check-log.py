"""Check Foundation NSLog's complete serial replies across independent ARM launches."""
from pathlib import Path
import struct
import subprocess
import sys


def check(args, out, boot):
    here = Path(__file__).resolve().parent
    out = out.resolve()
    out.mkdir(parents=True, exist_ok=True)

    def run(*cmd):
        subprocess.run(cmd, cwd=out, check=True)

    run('clang-19', '-target', 'armv6-apple-ios2.0', '-marm', '-ffixed-r9',
        '-isysroot', args.iphone_sdk.resolve(), '-O1', '-ffreestanding', '-fno-stack-protector',
        '-c', here/'log-client.m', '-o', 'client.o')
    listing = subprocess.check_output(['llvm-objdump-19', '--macho', '--reloc', out/'client.o'], text=True)
    assert 'Relocation information (__TEXT,__text)' not in listing
    assert listing.count('___CFConstantStringClassReference') == 5
    assert listing.count('(__TEXT,__cstring)') == 5
    run('llvm-objcopy-19', '--dump-section', '__TEXT,__text=log-client.text',
        '--dump-section', '__TEXT,__cstring=payload.bin',
        '--dump-section', '__DATA,__cfstring=records.bin', 'client.o')

    # Rebase Clang's local backing pointers; dyld resolves the external isa words.
    records = bytearray((out/'records.bin').read_bytes())
    payload = (out/'payload.bin').read_bytes()
    assert len(records) == 5 * 16
    base = (out/'log-client.text').stat().st_size
    for offset in range(0, len(records), 16):
        isa, flags, ptr, length = struct.unpack_from('<4I', records, offset)
        assert (isa, flags) == (0, 0x7c8)
        assert 0 <= ptr-base < len(payload) and payload.index(0, ptr-base) == ptr-base+length
        struct.pack_into('<I', records, offset+8, 0x53ac+ptr-base)
    (out/'literals.bin').write_bytes(records)

    exe = out/'log.macho'
    image = out/'selected.bin'
    run('clang-19', '-target', 'armv6-none-eabi', '-c', here/'log-client.S', '-o', 'fixture.o')
    run('ld.lld-19', '-m', 'armelf', '-Ttext=0', '--oformat=binary', 'fixture.o', '-o', exe)
    run(sys.executable, here.parents[1]/'scripts/pack-sci-image.py', args.kernel.resolve(), image,
        f'20:{exe}', f'21:{args.libsystem.resolve()}', f'45:{args.translator.resolve()}')
    pc = 0x1000 + 28 + struct.unpack_from('<I', exe.read_bytes(), 20)[0]
    header = f'ARMv6 entry {pc:x} segments 4 dylibs 4 imports 3 indirect 2 relocations 5\n'
    done = 'ARM interpreted _exit\ndarwin: process exit 0'
    boot(image, [
        ('darwinrun log M', header+'first -17 % (null) 253 last\n'+done),
        ('darwinrun log F', header+'ARM unsupported log format\ndarwin: process exit 1'),
        ('darwinrun log L', header+'after refusal\n'+done),
    ], out/'serial.log')
