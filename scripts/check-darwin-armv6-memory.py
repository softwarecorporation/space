#!/usr/bin/env python3
"""Boot each static ARM fixture as Space's packaged Darwin executable."""
import os
from pathlib import Path
import selectors
import shutil
import struct
import subprocess
import sys
import time


root = Path(__file__).resolve().parents[1]
build = Path(os.environ['BUILD_DIR']).resolve()
build.mkdir(parents=True, exist_ok=True)
kernel = build / 'kernel.bin'
run = subprocess.run


def boot(label, image, expected):
    combined = build / 'combined.bin'
    run([sys.executable, root / 'scripts/pack-sci-image.py', kernel, combined,
         f'20:{image}'], stdout=subprocess.DEVNULL, check=True)
    with subprocess.Popen(['qemu-system-x86_64', '-kernel', combined, '-m', '512M',
                           '-display', 'none', '-monitor', 'none', '-serial', 'stdio', '-no-reboot'],
                          stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, bufsize=0) as vm:
        log = bytearray()
        try:
            with selectors.DefaultSelector() as sel:
                sel.register(vm.stdout, selectors.EVENT_READ)

                def wait_for(marker):
                    deadline = time.monotonic() + 30
                    while marker not in log and time.monotonic() < deadline:
                        if sel.select(0.2):
                            chunk = vm.stdout.read(4096)
                            if not chunk:
                                break
                            log.extend(chunk)
                    if marker not in log:
                        raise RuntimeError(f'{label}: missing {marker!r}: {log[-512:]!r}')

                wait_for(b'space> ')
                vm.stdin.write(b'darwinrun arm\ndarwinrun arm\nhalt\n')
                wait_for(b'halting on request\n')
        finally:
            vm.terminate()
            vm.wait(5)
            (build / f'{label}.log').write_bytes(log)
    transcript = (f'space> darwinrun arm\ndarwin: {expected}\n' * 2
                  + 'space> halt\n  halting on request\n').encode()
    if not log.endswith(transcript):
        raise AssertionError(f'{label}: expected {transcript!r}, got {log[-512:]!r}')
    print(f'PASS {label}: {expected} (twice; shell resumed)', flush=True)


run(['nasm', '-f', 'bin', root / 'boot/multiboot.asm', '-o', build / 'trampoline'], check=True)


def compile_kernel(source, entry, output):
    run([os.environ['IN'], 'compile', '--path', source, '--entry', entry,
         '--emit', 'boot', '--trampoline', build / 'trampoline', '--target', 'native',
         '--target-triple', 'x86_64-unknown-none', '--linkage', 'static-lib', '--out', output], check=True)


compile_kernel(root / 'kernel/kernel-root.in', 'kernel-entry', kernel)

original = root / 'fixtures/darwin-armv6-exit.macho'
header = original.read_bytes()[:236]  # canonical fixture: two commands, then __text
assert struct.unpack_from('<II', header, 16) == (2, len(header) - 28)


def fixture(label, text, expected, fields=()):
    image = bytearray(header + text)
    for off, value in [(64, len(image)), (120, len(text)), *fields]:
        struct.pack_into('<I', image, off, value)
    path = build / (label + '.macho')
    path.write_bytes(image)
    boot(label, path, expected)


clang = os.environ.get('CLANG', 'clang')
objcopy = os.environ.get('LLVM_OBJCOPY') or shutil.which('llvm-objcopy') or 'llvm-objcopy-19'


def compile_text(*args, source=None):
    obj, code = build / 'arm.o', build / 'arm.text'
    run([clang, '-target', 'armv6-apple-ios2.0', '-marm', *args, '-c', '-o', obj],
        input=source, text=True, check=True)
    run([objcopy, '--dump-section', f'__TEXT,__text={code}', obj], check=True)
    return code.read_bytes()


def asm(body):
    return compile_text('-x', 'assembler', '-', source='.syntax unified\n.arm\n.text\n' + body
                        + '\nmov r12, #1\nsvc #0x80\n')


boot('exit42', original, 'interpreted ARM exit 42')
fixture('compiled', compile_text('-ffreestanding', '-O1', root / 'fixtures/darwin-armv6-stack.c'),
        'interpreted ARM exit 69')

# Set up our own argc and sentinels; the static loader has no iOS startup
# stack. After the five entry operations the indexed address must select 89
# and the aligned SP must select 7 (not the argc word).
fixture('entry-prologue', asm('''
    sub sp, sp, #28
    mov r3, #2
    str r3, [sp]
    mov r3, #89
    str r3, [sp, #16]
    mov r3, #7
    str r3, [sp, #-4]
    ldr r0, [sp], #0
    add r1, sp, #4
    add r4, r0, #1
    add r2, r1, r4, lsl #2
    bic sp, sp, #7
    ldr r0, [r2]
    ldr r1, [sp]
    add r0, r0, r1'''), 'interpreted ARM exit 96')

# Post-index uses the original address and updates by the signed byte
# offset, not the access width. Observe the store effects through a fixed
# base before trying the post-index loads (matching errors can't cancel).
fixture('post-index-transfer', asm('''
    sub sp, sp, #16
    mov r1, sp
    mov r2, #27
    str r2, [r1], #8
    mov r2, #41
    strb r2, [r1], #-3
    mov r2, #59
    strb r2, [r1]
    ldr r0, [sp]
    ldrb r2, [sp, #8]
    add r0, r0, r2, lsl #1
    ldrb r2, [sp, #5]
    add r0, r0, r2
    ldr r2, [sp], #8
    add r0, r0, r2
    ldrb r2, [sp], #-3
    add r0, r0, r2
    ldrb r2, [sp]
    add r0, r0, r2'''), 'interpreted ARM exit 39')

# On a second invocation this returns 99 unless the backing was cleared.
fixture('clean-stack', asm('ldrb r0, [sp, #-1]\nmov r1, #99\nstrb r1, [sp, #-1]'),
        'interpreted ARM exit 0')
fixture('bottom-word', asm('sub r1, sp, #4096\nmov r0, #83\nstr r0, [r1]\nldr r0, [r1]'),
        'interpreted ARM exit 83')
# A byte store must leave the neighboring 0x43 intact. A byte load of 0xfe
# must zero-extend so the calculated address lands back on that neighbor.
fixture('byte-lanes', asm('''
    ldr r0, literal
    str r0, [sp, #-4]
    mov r0, #0x3400
    add r0, r0, #0xfe
    strb r0, [sp, #-4]
    ldrb r2, [sp, #-4]
    sub r1, sp, #256
    add r1, r1, r2
    ldrb r0, [r1]
    b done
literal: .long 0x294313f1
done:'''), 'interpreted ARM exit 67')
for label, instr in [('above-stack', 'ldrb r0, [sp]'),
                     ('below-stack', 'sub r1, sp, #4096\nstrb r0, [r1, #-1]'),
                     ('unaligned-word', 'ldr r0, [sp, #-3]'),
                     ('text-store', 'str r0, [pc]'),
                     ('post-index', 'ldr r0, [sp], #-4'),
                     ('header-read', 'ldr r0, [pc, #-12]')]:
    fixture(label, asm(instr), 'ARM data access denied')
for label, instr in [('writeback', 'str r0, [sp, #-4]!'),
                     ('unprivileged', 'ldrt r0, [sp], #4'),
                     ('aliased-writeback', '.long 0xe4900004'),  # ldr r0,[r0],#4
                     ('pc-writeback', '.long 0xe49f0004'),  # ldr r0,[pc],#4
                     ('shift-register', 'add r0, sp, r1, lsl r2'),
                     ('right-shift', 'add r0, sp, r1, lsr #2'),
                     ('flag-setting', 'bics r0, r0, #7'),
                     ('bic-register', 'bic r0, r0, r1'),
                     ('register-offset', 'ldr r0, [sp, r1]'),
                     ('load-pc', 'ldr pc, [sp, #-4]')]:
    fixture(label, asm(instr), 'unsupported ARM instruction')
fixture('stack-fetch', asm('mov r0, #1'), 'ARM instruction fetch outside executable text',
        [(228, 0x70000000)])
fixture('overlapping-segment', asm('mov r0, #1'), 'invalid ARM launch commands',
        [(52, 0x6ffff800), (116, 0x6ffff800 + len(header)), (228, 0x6ffff800 + len(header))])
fixture('foreign-sp', asm('mov r0, #1'), 'invalid ARM initial stack', [(220, 0x1000)])
fixture('dynamic', asm('mov r0, #1'), 'ARM dynamic linking not implemented', [(24, 5)])

# The shell reports denial but does not expose the stopped register bank.
# Probe the interpreter directly in a separate QEMU kernel: RX word at guest
# 0x1000, one RW word at 0x2000, Rn=r1, Rd=r0. Check both sides of transfer.
probe = build / 'atomic.in'
probe.write_text('''package space.kernel
import "ARM_EXEC"

fn atomic(insn: Int, base: Int, error: Int) -> Int {
  let text = 0x300000
  let regs = 0x300100
  let stack = 0x300200
  store32(text, insn)
  store32(stack, 0x98765432)
  store32(regs, 0x12345678)
  store32(regs + 4, base)
  store32(regs + 60, 0x1000)
  let rc = armv6-run(text, 0x1000, 4, regs, stack, 0x2000, 4, 1)
  if rc != error || load32(text) != insn || load32(stack) != 0x98765432 { return 0 }
  if load32(regs) != 0x12345678 || load32(regs + 4) != base || load32(regs + 60) != 0x1000 { return 0 }
  return 1
}

fn atomic-entry(mb: Int) -> Int {
  let code = 42
  if atomic(0xe4110004, 0x2004, -4) == 0 { code = 1 }       // ldr r0,[r1],#-4: old base out of range
  else if atomic(0xe4810001, 0x2001, -4) == 0 { code = 2 }  // str r0,[r1],#1: unaligned
  else if atomic(0xe4c10001, 0x1000, -4) == 0 { code = 3 }  // strb r0,[r1],#1: RX
  else if atomic(0xe4911004, 0x2000, -1) == 0 { code = 4 }  // ldr r1,[r1],#4: aliased writeback
  outb(0xf4, code)
  return code
}
'''.replace('ARM_EXEC', os.path.relpath(root / 'components/armv6-exec.in', build)))
compile_kernel(probe, 'atomic-entry', build / 'atomic.bin')
vm = run(['qemu-system-x86_64', '-kernel', build / 'atomic.bin', '-display', 'none',
          '-monitor', 'none', '-serial', 'none', '-no-reboot', '-device', 'isa-debug-exit,iobase=0xf4'],
         timeout=30)
if vm.returncode != 85:  # isa-debug-exit: (42 << 1) | 1
    raise AssertionError(f'atomic failure probe QEMU exit: {vm.returncode}')
print('PASS denied post-index transfers leave base, destination, PC, text and stack unchanged')
