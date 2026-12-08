#!/usr/bin/env python3
"""Run a compiled legacy ARM executable and inspect original Sudoku inside x86_64 Space."""
import argparse
import hashlib
from pathlib import Path
import plistlib
import runpy
import shutil
import struct
import subprocess
import sys


def ordinary_launches(root, out, args, cases, common, boot):
    fixture = out / 'exit.macho'
    versioned = args.translator.read_bytes()
    assert versioned[:8] == b'SPARMv1\0'
    native = out / 'direct.macho'
    native.write_bytes(versioned[8:])
    result = lambda n: f'{common}\nARM interpreted _exit\ndarwin: process exit {n}'

    def check(label, selected, commands, translator=True):
        image = out / (label + '.bin')
        cmd = [sys.executable, root/'scripts/pack-sci-image.py', args.kernel, image,
               f'20:{selected}', f'21:{args.libsystem}']
        if translator:
            cmd.append(f'45:{args.translator}')
        subprocess.run(cmd, check=True)
        # Check the ordinary image really selects ARM, not a native runner
        # with a similarly named resource. Flat iPhone bundles use Info.plist.
        blob = image.read_bytes()
        table = struct.unpack_from('<Q', blob, 0xf00)[0] - 0x100000
        rows = [(kind, addr-0x100000, size) for kind, addr, size, _ in
                struct.iter_unpack('<4Q', blob[table+16:])]
        assert sorted(k for k, _, _ in rows) == ([20, 21, 25, 45] if translator else [20, 21, 25])
        for kind, off, size in rows:
            if kind == 20:
                binary = args.sudoku if selected.is_dir() else selected
                assert blob[off:off+size] == binary.read_bytes()
            if kind == 45:
                assert blob[off:off+size] == versioned
        boot(image, commands, out/(label+'.log'))
        return image

    image = check('ordinary-compiled', fixture, [
        ('darwinrun compiled', result(119)), ('darwinrun compiled arg', result(132)),
        # last byte of executable_path=/exit.macho, plus both argument initials
        ('darwinrun compiled A B', result(ord('o') + ord('A') + ord('B'))),
        ('darwinrun compiled' + ' x'*31, result((32*13 + ord('c') + 7) & 255)),
        ('darwinrun compiled' + ' x'*32, 'darwin: expected 1 to 32 arguments'),
        ('darwinrun compiled', result(119))])
    # Version checks at both boundaries, including an image changed after packaging.
    corrupt = bytearray(image.read_bytes())
    offset = corrupt.index(versioned)
    corrupt[offset+6] = ord('2')
    image = out / 'ordinary-version.bin'
    image.write_bytes(corrupt)
    boot(image, [('darwinrun compiled', 'darwin: unsupported ARM translator version')], out/'ordinary-version.log')
    invalid = out / 'v2.translator'
    invalid.write_bytes(corrupt[offset:offset+len(versioned)])
    wrong_cpu = out / 'arm.translator'
    wrong_cpu.write_bytes(versioned[:8] + fixture.read_bytes())
    for specs, message in [([invalid], 'expected SPARMv1'), ([wrong_cpu], 'expected SPARMv1'),
                           ([args.translator]*2, 'duplicate Darwin ARM translator')]:
        rc = subprocess.run([sys.executable, root/'scripts/pack-sci-image.py', args.kernel, out/'reject.bin',
                             *(f'45:{path}' for path in specs)], capture_output=True, text=True)
        assert rc.returncode and message in rc.stderr, rc.stderr
    check('ordinary-missing', fixture, [('darwinrun compiled', 'darwin: no packaged ARM translator')], False)
    oversize = out / 'oversize'
    oversize.write_bytes(fixture.read_bytes().ljust(65537, b'\0'))
    check('ordinary-oversize', oversize, [('darwinrun oversize', 'ARM selected image unavailable\ndarwin: process exit 2')])
    check('ordinary-native', native, [('darwinrun direct', 'ARM selected image unavailable\ndarwin: process exit 2')])
    check('ordinary-static', root/'fixtures/darwin-armv6-exit.macho', [('darwinrun static', 'darwin: interpreted ARM exit 42')])
    for label, _, expected in cases:
        if label in ('missing-import', 'entry-in-header', 'Sudoku'):
            selected = args.sudoku.parent if label == 'Sudoku' else out/'Arm.app/Contents/Resources'/label
            check('ordinary-'+label, selected, [(f'darwinrun {label}', expected)]*2)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('runner', 'translator', 'kernel', 'libsystem', 'build-dir'):
        parser.add_argument('--' + name, required=True, type=Path)
    parser.add_argument('--sudoku', type=Path, help='unchanged Sudoku.app/Sudoku in its original flat bundle (not redistributed)')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    src = root / 'fixtures/arm1176-runner'
    out = args.build_dir.resolve()
    app = out / 'Arm.app'
    resources = app / 'Contents/Resources'
    resources.mkdir(parents=True, exist_ok=True)
    (app / 'Contents/MacOS').mkdir(exist_ok=True)
    (app / 'Contents/Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable': 'arm'}))
    shutil.copyfile(args.runner, app / 'Contents/MacOS/arm')
    run = lambda *cmd: subprocess.run(cmd, check=True, cwd=out)
    run('clang-19', '-target', 'armv6-apple-ios2.0', '-marm', '-O1', '-ffreestanding',
        '-fno-stack-protector', '-c', src / 'exit-status.c', '-o', 'status.o')
    run('llvm-objcopy-19', '--dump-section', '__TEXT,__text=exit-status.text', 'status.o')
    run('clang-19', '-target', 'armv6-none-eabi', '-c', src / 'dynamic-exit.S', '-o', 'fixture.o')
    run('ld.lld-19', '-m', 'armelf', '-Ttext=0', '--oformat=binary', 'fixture.o', '-o', 'exit.macho')
    original = (out / 'exit.macho').read_bytes()
    u32 = lambda off: struct.unpack_from('<I', original, off)[0]
    pos = 28
    cmd = {}
    for _ in range(u32(16)):
        cmd.setdefault(u32(pos), []).append(pos)
        pos += u32(pos+4)
    pagezero, text, data, link = cmd[1]
    state, sym, dysym = cmd[5][0], cmd[2][0], cmd[11][0]
    pc, stub = u32(state+76), u32(text+56+68+32)
    listing = subprocess.check_output(['llvm-objdump-19','--macho','--indirect-symbols',out/'exit.macho'], text=True)
    assert listing.count('__exit') == 2
    common = f'ARMv6 entry {pc:x} segments 4 dylibs 1 imports 1 indirect 2 relocations 0'
    denied = 'ARM invalid dynamic image\ndarwin: process exit 2'
    unsupported = 'ARM unsupported dynamic bindings; no entry\ndarwin: process exit 2'
    lib = '/usr/lib/libSystem.B.dylib'
    cases = [('compiled', original, common + '\nARM interpreted _exit\ndarwin: process exit 67')]
    # Binding claims only the one declared slot. The same compiled result
    # must not reach _exit through a neighboring word or by fetching RW data.
    stuboff = u32(text+56+68+40)
    for label, offset, instruction in [('unbound-neighbor', stuboff+8, 0x2004),
                                       ('fetch-data', stuboff+4, 0xe12fff1c)]:  # bx ip
        changed = bytearray(original)
        struct.pack_into('<I', changed, offset, instruction)
        cases.append((label, changed, common + '\nARM memory denied\ndarwin: process exit 1'))
    for label, off, val in [
        ('wrong-subtype',8,9), ('truncated-command',state+4,80), ('wrong-state',state+8,2),
        ('thumb-entry',state+80,32), ('entry-in-pointer',state+76,0x2000), ('entry-in-header',state+76,0x1010),
        ('overlap',data+24,0x1000), ('writable-code',text+44,7), ('past-eof',link+36,0xffffffff),
        ('section-fileoff',text+56+40,0), ('bad-dylib-offset',cmd[12][0]+8,16),
        ('bad-symbol-range',sym+8,0xfffffff0), ('bad-strx',u32(sym+8),0xffffffff),
        ('wrong-ordinal',u32(sym+8)+4,0x02010001), ('local-indirect',u32(dysym+56),0x80000000),
        ('slot-range',data+56+60,200), ('bad-stub-stride',text+56+68+64,0), ('unknown-command',cmd[14][0],0x777)]:
        changed = bytearray(original)
        struct.pack_into('<I',changed,off,val)
        cases.append((label,changed,denied))
    for label, old, new, symname, provider in [
        ('missing-import',b'__exit\0',b'__nope\0','__nope',lib),
        ('wrong-provider',lib.encode(),lib.replace('System','Boguss').encode(),'__exit',lib.replace('System','Boguss'))]:
        assert original.count(old) == 1 and len(old) == len(new)
        cases.append((label,original.replace(old,new),f'{common}\nARM first reference {stub:x} {symname} from {provider}\n{unsupported}'))
    if args.sudoku:
        release = args.sudoku.read_bytes()
        assert hashlib.sha256(release).hexdigest() == '1e6599a692bf3882d40c321515d730ebca98e37cba80489ad44ffaffddf3624c'
        cases.append(('Sudoku', release, 'ARMv6 entry 2310 segments 6 dylibs 10 imports 56 indirect 72 relocations 36\n'
                      'ARM first reference 5d90 ___keymgr_dwarf2_register_sections from /usr/lib/libSystem.B.dylib\n'+unsupported))
        # Ask the first stub to import the release's other real nlists. The
        # reported install name must follow the ordinal, not the section or a
        # hardcoded list of UIKit/ObjC names.
        for label, index, symbol, library in [
            ('ui-ordinal', 165, '_UIApplicationMain', '/System/Library/Frameworks/UIKit.framework/UIKit'),
            ('objc-ordinal', 182, '_objc_msgSend', '/usr/lib/libobjc.A.dylib'),
        ]:
            changed = bytearray(release)
            struct.pack_into('<I', changed, 31452, index)
            cases.append((label, changed, 'ARMv6 entry 2310 segments 6 dylibs 10 imports 56 indirect 72 relocations 36\n'
                          f'ARM first reference 5d90 {symbol} from {library}\n'+unsupported))
        damaged = bytearray(release)
        # LLVM reports 36 external VANILLA relocations. The last one's target
        # must be writable data even if every preceding import was well formed.
        struct.pack_into('<I',damaged,31164+35*8,0x2310)
        cases.append(('bad-release-relocation',damaged,denied))
    combined = out / 'arm-dynamic.bin'
    pack = [sys.executable,root/'scripts/pack-sci-image.py',args.kernel,combined,f'20:{app}',f'21:{args.libsystem}']
    commands = []
    for label, contents, expected in cases:
        (resources / label).write_bytes(contents)
        pack.extend(['--bundle-resource',label])
        commands.append((f'darwinrun arm /Applications/Arm.app/Contents/Resources/{label}',expected))
    subprocess.run(pack,check=True)
    boot = runpy.run_path(str(root/'scripts/check-arm1176-sudoku.py'))['boot']
    boot(combined,[*commands,commands[0]],out/'arm-dynamic-serial.log')
    ordinary_launches(root, out, args, cases, common, boot)


if __name__ == '__main__':
    main()
