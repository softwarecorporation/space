#!/usr/bin/env python3
"""Exercise physical memory discovery in JIT and the packed boot extent under QEMU."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--in', dest='compiler', required=True)
parser.add_argument('--memory', type=Path, default=Path(__file__).resolve().parents[1] / 'components/core/memory.in')
parser.add_argument('--out', type=Path, default=Path(__file__).resolve().parents[1] / 'target/verification/boot-data-reservation')
args = parser.parse_args()
args.out.mkdir(parents=True, exist_ok=True)
text = args.memory.read_text()
start = text.index('var boot-record-base:')
function = text[start:text.index('\n// --- virtual', start)]
cases = [
    ('legacy', 0, 0, 0x100000, 0x1ff00000, 0x300000, 0x20000000),
    ('small-data', 0x200000, 24, 0x100000, 0x1ff00000, 0x300000, 0x20000000),
    ('unaligned-end', 0x200000, 0x100001, 0x100000, 0x1ff00000, 0x301000, 0x20000000),
    ('aligned-end', 0x200000, 0x101000, 0x100000, 0x1ff00000, 0x301000, 0x20000000),
    ('relocated', 0x310000, 24, 0x100000, 0x1ff00000, 0x311000, 0x20000000),
    ('relocated-data', 0x210000, 24, 0x100000, 0x1ff00000, 0x300000, 0x20000000),
    ('relocated-after-old-reserve', 0x310000, 0x1001, 0x100000, 0x1ff00000, 0x312000, 0x20000000),
    ('out-of-map-base', 0x100000000, 24, 0x100000, 0x200000000, None, None),
    ('below-floor', 0x1ff000, 24, 0x100000, 0x1ff00000, None, None),
    ('unaligned-floor', 0x200001, 24, 0x100000, 0x1ff00000, None, None),
    ('bad-base', 0x210001, 24, 0x100000, 0x1ff00000, None, None),
    ('relocated-overflow', 0xfffff000, 4097, 0x100000, 0x200000000, None, None),
    ('missing-size', 0x200000, 0, 0x100000, 0x1ff00000, None, None),
    ('missing-base', 0, 24, 0x100000, 0x1ff00000, None, None),
    ('negative-size', 0x200000, -1, 0x100000, 0x1ff00000, None, None),
    ('overflow-size', 0x200000, 0xffe00001, 0x100000, 0x1ff00000, None, None),
    ('no-heap-capacity', 0x200000, 0x100001, 0x100000, 0x200000, None, None),
    ('large-ram', 0x200000, 24, 0x100000, 0x200000000, 0x300000, 0x100000000),
    ('end-at-4g', 0x200000, 0xffe00000, 0x100000, 0x200000000, None, None),
    ('packed-end', 0x200000, 24, 0x100000, 0x1ff00000, 0x3a1000, 0x20000000, 0x3a0010),
    ('packed-missing-data', 0, 0, 0x100000, 0x1ff00000, None, None, 0x3a0010),
    ('extent-truncates-data', 0x200000, 24, 0x100000, 0x1ff00000, None, None, 0x200017),
    ('extent-exhausts-ram', 0x200000, 24, 0x100000, 0x200000, None, None, 0x300001),
]
results = []
for name, database, size, base, length, expected_start, expected_end, *extent in cases:
    source = f'''
var total-ram:Int=0;
var region-count:Int=0;
var heap-next:Int=123;
var heap-end:Int=456;
fn load32(p:Int)->Int{{if p==0x100014{{return {extent[0] if extent else 0};}}if p==4096{{return 64;}}if p==4140{{return 24;}}if p==4144{{return 8192;}}if p==8192{{return 20;}}if p==8212{{return 1;}}return 0;}}
fn load64(p:Int)->Int{{if p==0x101040{{return {database};}}if p==0x101048{{return {size};}}if p==8196{{return {base};}}if p==8204{{return {length};}}return 0;}}
fn panic(message:String)->void{{throw 9;}}
''' + function
    success = expected_start is not None
    source += f'''
fn main()->Int{{
 try{{discover-memory(4096);
 if {str(not success).lower()}{{return 1;}}
 if heap-next!={expected_start or 0} || heap-end!={expected_end or 0}{{return 2;}}
 if region-count!=1 || total-ram!={length}{{return 3;}}
 return 42;
 }}catch 9{{if {str(success).lower()}{{return 4;}}if heap-next!=123 || heap-end!=456{{return 5;}}return 42;}}
 return 6;
}}
'''
    path = args.out / (name + '.in')
    path.write_text(source)
    for profile in ('default', 'lean', 'harden'):
        run = subprocess.run([args.compiler, 'compile', '--path', str(path),
                              '--out', str(args.out / 'artifact'), '--target',
                              'jit', '--entry', 'main', '--profile', profile,
                              '--json'], capture_output=True, text=True)
        (args.out / f'{name}-{profile}.json').write_text(run.stdout)
        report = json.loads(run.stdout)
        ok = report.get('success') and report.get('eval_result') == {'Int': 42}
        results.append({'case': name, 'profile': profile, 'pass': bool(ok)})
        if not ok:
            raise SystemExit(f'FAIL {name}/{profile}: {run.stdout}\n{run.stderr}')
print(f'PASS {len(results)} actual-function checks ({len(cases)} cases, 3 profiles)')

# Boot the same reader and allocator, without depending on a particular app.
# isa-debug-exit distinguishes clean refusal from an invalid-pointer fault.
root = Path(__file__).resolve().parents[1]
loader = (root / 'components/runtime/sci-loader.in').read_text()
out = args.out
probe = out / 'extent-probe.in'
probe.write_text((root / 'components/sci-validate.in').read_text() + '''
var total-ram:Int=0; var region-count:Int=0; var heap-next:Int=0; var heap-end:Int=0;
const BOOT-IMAGE-TABLE-MAGIC=0x5350414345424F4F;
const SCI-MAGIC=0x5343490000000001;
const SCI-MAGIC-V2=0x5343490000000002; const SCI-V2-HEADER=64;
// isa-debug-exit requests shutdown asynchronously; do not return to the reader.
fn panic(msg:Int)->void{outb(0xf4, 15); cli(); while true { hlt(); }}
''' + text[text.index('fn alloc('):text.index('// --- physical')] + function +
    loader[loader.index('fn boot-image-find('):loader.index('fn comp-thread-wrapper(')] + '''
fn kernel-entry(mb:Int)->Int {
  discover-memory(mb)
  let payload = boot-image-find(2)
  if payload == 0 { outb(0xf4, 10); return 0 }
  let first = alloc(4096)
  store64(first, 12345)
  if first != ((load32(0x100014) + 4095) & -4096) || payload <= 0x300000 || load64(payload + 32) != 98765 { outb(0xf4, 12); return 0 }
  outb(0xf4, 11); return 0
}
''')
tramp, kernel, packed = (out / n for n in ('trampoline.bin', 'probe.bin', 'packed.bin'))
subprocess.run(['nasm', '-f', 'bin', root / 'boot/multiboot.asm', '-o', tramp], check=True)
subprocess.run([args.compiler, 'compile', '--path', probe, '--entry', 'kernel-entry', '--emit', 'boot',
                '--trampoline', tramp, '--target', 'native', '--target-triple', 'x86_64-unknown-none',
                '--linkage', 'static-lib', '--out', kernel], check=True)
magic = 0x5343490000000001
pad, target = out / 'padding.sci', out / 'target.sci'
pad.write_bytes(struct.pack('<4Q', magic, 0, 32, 0x110000).ljust(0x110000, b'\0'))
target.write_bytes(struct.pack('<5Q', magic, 0, 32, 40, 98765).ljust(96, b'\0'))
subprocess.run([sys.executable, root / 'scripts/pack-sci-image.py', kernel, packed,
                f'1:{pad}', f'2:{target}'], check=True)
original = packed.read_bytes()
table = struct.unpack_from('<Q', original, 0xf00)[0] - 0x100000
record = table + 48
phys = struct.unpack_from('<Q', original, record + 8)[0]
if not 0x100000 + len(original) == struct.unpack_from('<I', original, 20)[0] > 0x300000:
    raise AssertionError('boot image extent must match the file and extend beyond 3 MiB')
for name, offset, fmt, value in [
    ('large', None, '', 0), ('no-bound', 20, 'I', 0),
    ('no-data-boundary', 0x1040, '16s', bytes(16)),
    ('short-table', 20, 'I', 0x100000 + len(original) - 1),
    ('before-data', 0xf00, 'Q', 0x200000), ('unmapped-table', 0xf00, 'Q', 0x100000000),
    ('too-many', table + 8, 'Q', 65), ('too-few', table + 8, 'Q', 1),
    ('kernel-alias', record + 8, 'Q', 0x101000), ('misaligned', record + 8, 'Q', phys + 1),
    ('overlap', record + 8, 'Q', phys - 4096), ('table-alias', record + 8, 'Q', table + 0x100000),
    ('short', record + 16, 'Q', 31), ('oversized', record + 16, 'Q', 0x200001),
    ('wrap', record + 8, 'Q', 0xfffffffffffff000), ('image-overclaim', phys - 0x100000 + 24, 'Q', 97),
    ('short-manifest-v1', phys - 0x100000 + 24, 'Q', 31), ('short-manifest-v2', phys - 0x100000, 'Q', magic + 1),
    ('unknown-manifest', phys - 0x100000, 'Q', 0),
]:
    case = bytearray(original)
    if offset is not None:
        struct.pack_into('<' + fmt, case, offset, value)
    image = out / 'qemu-case.bin'
    image.write_bytes(case)
    run = subprocess.run(['qemu-system-x86_64', '-kernel', image, '-m', '64M', '-display', 'none',
                          '-monitor', 'none', '-serial', 'none', '-no-reboot',
                          '-device', 'isa-debug-exit,iobase=0xf4'], timeout=15)
    expected = {'large': 23, 'no-bound': 31, 'no-data-boundary': 31}.get(name, 21)
    if run.returncode != expected:
        raise SystemExit(f'FAIL QEMU/{name}: exit {run.returncode}, expected {expected}')
    print(f'PASS QEMU/{name} (exit {expected})')
    results.append({'case': name, 'profile': 'qemu', 'pass': True})
(args.out / 'summary.json').write_text(json.dumps(results, indent=2))
