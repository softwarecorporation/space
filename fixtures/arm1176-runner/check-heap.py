"""Boot ARM heap and variadic clients, optionally with original Sudoku board methods."""
import hashlib
from pathlib import Path
import plistlib
import struct
import subprocess


def check(args, out, boot):
    here = Path(__file__).resolve().parent
    app = out/'Heap.app'; app.mkdir(parents=True, exist_ok=True)
    flags = []
    if args.sudoku:
        original = args.sudoku.read_bytes()
        assert hashlib.sha256(original).hexdigest() == '1e6599a692bf3882d40c321515d730ebca98e37cba80489ad44ffaffddf3624c'
        for name, lo, hi in [('init-board.text',0x47b4,0x4838),('free-board.text',0x4f90,0x5010),
                             ('stubs.text',0x5f44,0x5f64),('print-board.text',0x4dd8,0x4e80),
                             ('board-format.data',0x5b0c,0x5b10),('output-stubs.text',0x5f84,0x5fa4)]:
            (out/name).write_bytes(original[lo-0x1000:hi-0x1000])
        flags = ['-DRELEASE_METHODS']
    def run(*cmd): subprocess.run(cmd, cwd=out, check=True)
    run('clang-19','-target','armv6-apple-ios2.0','-marm','-O1','-ffreestanding','-fno-jump-tables',
        '-fno-stack-protector','-isysroot',args.iphone_sdk.resolve(),*flags,'-c',here/'heap-client.c','-o','client.o')
    assert 'Relocation information' not in subprocess.check_output(['llvm-objdump-19','--macho','--reloc',out/'client.o'],text=True)
    run('llvm-objcopy-19','--dump-section','__TEXT,__text=heap-client.text','client.o')
    run('clang-19','-target','armv6-none-eabi',*flags,'-c',here/'heap-client.S','-o','heap.o')
    run('ld.lld-19','-m','armelf','-Ttext=0','--oformat=binary','heap.o','-o',app/'heap')
    (app/'Info.plist').write_bytes(plistlib.dumps({'CFBundleExecutable':'heap'}))
    image = out/'heap.bin'
    run('python3',here.parents[1]/'scripts/pack-sci-image.py',args.kernel.resolve(),image,
        f'20:{app}',f'21:{args.libsystem.resolve()}',f'45:{args.translator.resolve()}')
    entry = 0x1000+28+struct.unpack_from('<I',(app/'heap').read_bytes(),20)[0]
    imports = 6 if flags else 5
    header = f'ARMv6 entry {entry:x} segments 4 dylibs 1 imports {imports} indirect {imports} relocations 0\n'
    cases = []
    for label in ['General','Fragmentation','Double-free','Interior-free','Stack-free','Use-after-free',
                  'Write-padding','X-heap','Vector-page','Loan-absent',*(['Board-methods'] if flags else []),'Fragmentation']:
        status = 'ARM interpreted _exit\ndarwin: process exit 0'
        if label[0] in 'DIS': status = 'ARM invalid free\ndarwin: process exit 1'
        if label[0] in 'UWXVL': status = 'ARM memory denied\ndarwin: process exit 1'
        cases.append(('darwinrun heap '+label,header+status))
    end='ARM interpreted _exit\ndarwin: process exit '
    mixed='%d:%x:%c:%s:%u:%X:%i:%%:%c'
    for word in ('asym','100%s'):
        output=f'-2147483648:fabc0281:Q:{word}:4294967295:745C:-173:%:\n'
        cases.append((f'darwinrun heap Mixed {mixed} {word}',header+output+end+str(len(output))))
    for spec in ('%n','%lld','%08x','%f','%'):
        cases.append(('darwinrun heap Reject literal'+spec+' unused',header+end+'79'))
    cases.append(('darwinrun heap Address %s unused',header+'ARM memory denied\ndarwin: process exit 1'))
    if flags:
        grid=[[(i+3*j)&7 for j in range(9)] for i in range(9)]
        grid[2][3],grid[8][7]=-7,64
        output=''.join(''.join(f'{v} ' for v in row)+'\n' for row in grid)
        cases.append(('darwinrun heap Print-board',header+output+end+'0'))
    boot(image,cases,out/'heap.log')
    if args.no_serial_kernel:
        denied=out/'no-serial.bin'
        run('python3',here.parents[1]/'scripts/pack-sci-image.py',args.no_serial_kernel.resolve(),denied,
            f'20:{app}',f'21:{args.libsystem.resolve()}',f'45:{args.translator.resolve()}')
        boot(denied,[(f'darwinrun heap Denied {mixed} asym','darwin: process exit 78')],out/'no-serial.log')
