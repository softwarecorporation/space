#!/usr/bin/env python3
"""Boot the real Darwin dispatcher and a disposable memory SpaciousFS in QEMU.

Compare every output byte, including untouched guards, against independent
XNU layouts. This is a trusted translator caller, not a foreign SYSCALL test.
"""
import argparse
from pathlib import Path
import os
import struct
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--in', required=True, dest='compiler', type=Path)
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]

FULL, RETURNED, VOLUME = 0x08000000, 0x80000000, 0x40000000
INFO = 0x80000000


def attrset(common, vol=0):
    return struct.pack('<5I', common, vol, 0, 0, 0)


def path_record(name, returned=False):
    string = name.encode() + b'\0'
    return ((attrset(RETURNED | FULL) if returned else b'') +
            struct.pack('<iI', 8, len(string)) + string + bytes(-len(string) % 4))


calls = []
expected = []


def case(label, path='"/"', common=FULL, vol=0, *, body=None, error=0, cap=64,
         options=0, head=5, other=(0, 0, 0), null_list=False, null_out=False,
         tag=False):
    # out starts at byte 1 (unaligned), with guard bytes on both ends.
    result = bytearray([0xa5] * 66)
    if not error:
        needed = 4 + len(body)
        copied = min(cap, needed)
        record = struct.pack('<I', needed if options == 4 else copied) + body
        result[1:1 + copied] = record[:copied]
    expected.append((label, f'{-error} {error or 99} {result.hex()}'))
    fields = (head, common, vol, *other)
    calls.extend(f'store32(list + {i*4}, {v})' for i, v in enumerate(fields))
    args = (0x20000dc if tag else 220, path, 0 if null_list else 'list',
            0 if null_out else 'guard + 1', cap, options)
    calls.extend(['memset(guard, 165, 66)', 'darwin-dispatch(port, 0x2001, 99, 0, 0, 0)',
                  'rc = darwin-dispatch5(port, ' + ', '.join(map(str, args)) + ')',
                  'dump-result(port, rc, guard)'])


supported = attrset(FULL | RETURNED, VOLUME) + bytes(20)
case('discover on root', common=0, vol=INFO | VOLUME, body=supported)
case('discover on file with returned attrs', '"/D/x"', RETURNED, INFO | VOLUME,
     body=attrset(RETURNED, VOLUME) + supported, tag=True)
case('relative path from non-root cwd', '"./sub/..//x"', body=path_record('/D/x'))
case('absolute path ignores cwd', '"/D///sub/../x"', FULL | RETURNED,
     body=path_record('/D/x', True), tag=True)
case('at root .. stays at root', '"/../.."', body=path_record('/'))
case('only returned attr', common=RETURNED, body=attrset(RETURNED))
for cap in (4, 5, 23, 24, 31, 33, 39, 40, 64):
    for option in (0, 4):
        case(f'path capacity={cap} options={option}', '"x"', FULL | RETURNED,
             body=path_record('/D/x', True), cap=cap, options=option)
case('volume fullsize probe', common=0, vol=INFO | VOLUME, body=supported, cap=4, options=4)
case('empty path', '""', error=2)
case('missing final', '"no-such"', error=2)
case('missing before ..', '"no-such/../x"', error=2)
case('file before ..', '"x/.."', error=20)
case('trailing slash on file', '"x/"', error=20)
case('input too long', 'longpath', error=63)
case('cwd plus name too long', 'longpath + 1', error=63)
case('short length field', cap=3, error=34)
case('null path', '0', error=14)
case('null attrlist', null_list=True, error=14)
case('null destination', null_out=True, error=14)
case('bad bitmap count', head=4, error=22)
case('reserved bits', head=0x10005, error=22)
case('unsupported common bit', common=FULL | RETURNED | 1, error=22)
case('unsupported volume bit', common=0, vol=INFO | VOLUME | 1, error=22)
case('missing volume selector', common=0, vol=VOLUME, error=22)
case('volume plus object fullpath', vol=INFO | VOLUME, error=22)
for index, group in enumerate(('dir', 'file', 'fork')):
    case(f'unsupported {group}', other=tuple(int(i == index) for i in range(3)), error=22)
case('unsupported options', options=8, error=22)

fixture = '''
package space.kernel
FIXTURE_IMPORTS

fn dump-result(port: Int, rc: Int, guard: Int) -> void {
  serial-write-cstr(port, "attr: ")
  serial-write-dec-wide(port, rc)
  serial-put(port, 32)
  serial-write-dec-wide(port, darwin-dispatch(port, 0x2000, 0, 0, 0, 0))
  serial-put(port, 32)
  let hex = "0123456789abcdef"
  let i = 0
  while i < 66 {
    let byte = load8(guard + i)
    serial-put(port, load8(hex + (byte >> 4)))
    serial-put(port, load8(hex + (byte & 15)))
    i = i + 1
  }
  serial-nl(port)
}

fn attr-test-entry(mb: Int) -> Int {
  let port = com1()
  serial-init(port)
  discover-memory(mb)
  fs-init()
  posix-init()
  if fs-mkdir("/D") < 0 || fs-mkdir("/D/sub") < 0 || fs-write-file("/D/x", "x", 1) != 0 { outb(0xf4, 1); return 1 }
  if darwin-dispatch(port, 12, "D", 0, 0, 0) != 0 { outb(0xf4, 2); return 2 }
  let list = alloc(24)
  let guard = alloc(66)
  let longpath = alloc(257)
  memset(longpath, 120, 256)
  store8(longpath + 256, 0)
  let rc = 0
  TEST_CALLS

  // A discovery-driven consumer: request the path only if advertised, then
  // use the returned reference (not the input spelling) to read the resource.
  if fs-mkdir("/Demo.app") < 0 || fs-write-file("/Demo.app/icon", "ok", 2) != 0 { outb(0xf4, 3); return 3 }
  memset(list, 0, 24)
  store32(list, 5)
  store32(list + 8, 0xc0000000)
  if darwin-dispatch(port, 220, "/", list, guard, 64) != 0 { outb(0xf4, 4); return 4 }
  let want = load32(guard + 4) & 0x08000000
  if want == 0 { outb(0xf4, 5); return 5 }
  store32(list + 4, want)
  store32(list + 8, 0)
  if darwin-dispatch(port, 220, "../Demo.app/./icon", list, guard, 64) != 0 { outb(0xf4, 6); return 6 }
  let ref = guard + 4
  if load32(ref) != 8 || load32(ref + 4) != 15 || load32(guard) != 28 { outb(0xf4, 7); return 7 }
  if fs-read-file(ref + load32(ref), guard + 48, 2) != 2 || load8(guard + 48) != 111 || load8(guard + 49) != 107 { outb(0xf4, 8); return 8 }
  outb(0xf4, 0)
  return 0
}
'''

with tempfile.TemporaryDirectory(prefix='darwin-attr-') as tmp:
    build = Path(tmp)
    src = build / 'attr.in'
    # The minimal kernel provides the same RAM SpaciousFS without the desktop.
    # Link the real dispatcher and its POSIX, socket and exec dependencies.
    modules = ('kernel/kernel-root-minimal.in', 'components/darwin/darwin.in', 'components/personalities/linux.in',
               'components/network/netstack.in', 'components/network/network.in', 'components/devices/pci.in',
               'components/personalities/foreign-exec.in', 'components/darwin/darwin-macho.in', 'components/personalities/windows-pe.in')
    imports = '\n'.join(f'import "{os.path.relpath(root / name, build)}"' for name in modules)
    src.write_text(fixture.replace('FIXTURE_IMPORTS', imports)
                   .replace('TEST_CALLS', '\n  '.join(calls)))
    subprocess.run(['nasm', '-f', 'bin', root / 'boot/multiboot.asm', '-o', build / 'trampoline'], check=True)
    subprocess.run([args.compiler.resolve(), 'compile', '--path', src, '--entry', 'attr-test-entry',
                    '--emit', 'boot', '--trampoline', build / 'trampoline', '--target', 'native',
                    '--target-triple', 'x86_64-unknown-none', '--linkage', 'static-lib', '--out', build / 'kernel'], check=True)
    run = subprocess.run(['qemu-system-x86_64', '-kernel', build / 'kernel', '-m', '512M',
                          '-display', 'none', '-serial', 'stdio', '-monitor', 'none', '-no-reboot',
                          '-device', 'isa-debug-exit,iobase=0xf4'], capture_output=True, text=True, timeout=30)
    if run.returncode != 1:  # isa-debug-exit encodes success as (0 << 1) | 1
        raise SystemExit(f'fixture exit {run.returncode}: {run.stdout}\n{run.stderr}')
    records = [line[6:] for line in run.stdout.splitlines() if line.startswith('attr: ')]
    if len(records) != len(expected):
        raise SystemExit(f'expected {len(expected)} records, got {len(records)}: {run.stdout}')
    for (label, want), got in zip(expected, records):
        if got != want:
            raise SystemExit(f'{label}: expected {want}, got {got}')
    print(f'PASS {len(records)} QEMU Darwin getattrlist requests: return/errno and all 66 caller bytes')
    print('PASS volume discovery -> canonical attrreference -> read /Demo.app/icon (ok)')
