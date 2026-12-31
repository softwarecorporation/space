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
kernel = Path(os.environ.get('KERNEL_BIN', build / 'kernel.bin')).resolve()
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


if 'KERNEL_BIN' not in os.environ:
    compile_kernel(root / 'kernel/kernel-root.in', 'kernel-entry', kernel)

original = root / 'fixtures/darwin-armv6-exit.macho'
header = original.read_bytes()[:236]  # canonical fixture: two commands, then __text
if struct.unpack_from('<II', header, 16) != (2, len(header) - 28):
    raise AssertionError('invalid Mach-O command count or command size')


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

# Read back the high byte so the exit status observes the rotated immediate.
for op, result in [('and', 0x24), ('eor', 0x99), ('orr', 0xbd)]:
    fixture(f'{op}-immediate', asm(f'''
        mov r1, #0xa5000000
        {op} r1, r1, #0x3c000000
        str r1, [sp, #-4]
        ldrb r0, [sp, #-1]'''), f'interpreted ARM exit {result}')
    fixture(f'{op}-lsl', asm(f'''
        mov r1, #0xa5
        mov r2, #15
        {op} r0, r1, r2, lsl #2'''), f'interpreted ARM exit {result}')

# Exit reports only the low byte. Inspect the top byte for shifts by one.
for shift, high, result in [('lsr', 0xa5, 0x52), ('asr', 0xa5, 0xd2), ('ror', 0x25, 0x92)]:
    fixture(f'{shift}-1', asm(f'''
        mov r2, #{high << 24}
        orr r2, r2, #1
        mov r2, r2, {shift} #1
        str r2, [sp, #-4]
        ldrb r0, [sp, #-1]'''), f'interpreted ARM exit {result}')

# Nonzero low bits distinguish an encoded count of zero (#32) from no shift.
for label, instr, result in [
        ('lsr-31', 'add r0, r1, r2, lsr #31', 0x36),
        ('lsr-32', 'add r0, r1, r2, lsr #32', 0x35),
        ('asr-31', 'sub r0, r1, r2, asr #31', 0x36),
        ('asr-32', 'sub r0, r1, r2, asr #32', 0x36),
        ('asr-positive-32', 'mov r0, r1, asr #32', 0),
        ('asr-positive', 'mov r0, r1, asr #28', 6),
        ('ror-31', 'mov r0, r2, ror #31', 0x0f),
        ('orr-ror', 'orr r0, r1, r2, ror #28', 0x7f),
        ('bic-register', 'bic r0, r1, r2', 0x30),
        ('bic-shift', 'bic r0, r1, r2, lsl #2', 0x21),
        ('mvn-shift', 'mvn r0, r2, lsr #24', 0x5a),
        ('mvn-immediate', 'mvn r0, #0x40000000\n        mov r0, r0, lsr #24', 0xbf),
        ('rsb-negate', 'rsb r0, r1, #0', 0xcb),
        ('rsb-shift', 'rsb r0, r1, r2, lsl #4', 0x3b),
        ('and-asr', 'and r0, r1, r2, asr #28', 0x30),
        ('eor-asr', 'eor r0, r1, r2, asr #28', 0xcf),
        ('orr-lsr', 'orr r0, r1, r2, lsr #28', 0x3f)]:
    fixture(label, asm(f'''
        mov r1, #0x65000000
        orr r1, r1, #0x35
        mov r2, #0xa5000000
        orr r2, r2, #7
        {instr}'''), f'interpreted ARM exit {result}')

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
fixture('pre-index-transfer', asm('''
    mov r1, sp
    mov r12, #43
    str r12, [sp, #-4]!
    mov r12, #79
    str r12, [sp, #-4]!
    ldr r0, [r1, #-8]
    ldr r2, [sp, #4]!
    add r0, r0, r2
    mov r2, #5
    strb r2, [sp, #-1]!
    ldrb r2, [r1, #-5]
    add r0, r0, r2
    ldrb r2, [sp, #1]!
    add r0, r0, r2'''), 'interpreted ARM exit 170')

# The five instructions at Sudoku's dyld_stub_binding_helper, with a local
# target cell instead of a dyld resolver. Observe both arguments at the target.
fixture('indirect-thunk', asm('''
    adr r0, Ltarget
    sub sp, sp, #4
    str r0, [sp]
    mov r12, #73
    str r12, [sp, #-4]!
    ldr r12, [pc, #8]
    str r12, [sp, #-4]!
    ldr r12, [pc, #4]
    ldr pc, [r12], #0
    .long 31
    .long 0x70000ffc
Ltarget:
    ldr r0, [sp]
    ldr r1, [sp, #4]
    add r0, r0, r1'''), 'interpreted ARM exit 104')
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
for label, instr in [('pre-alias', '.long 0xe5a11004'),  # str r1,[r1,#4]!
                     ('unprivileged', 'ldrt r0, [sp], #4'),
                     ('aliased-writeback', '.long 0xe4900004'),  # ldr r0,[r0],#4
                     ('pc-writeback', '.long 0xe49f0004'),  # ldr r0,[pc],#4
                     ('shift-register', 'add r0, sp, r1, lsl r2'),
                     ('lsr-register', 'add r0, r1, r2, lsr r3'),
                     ('asr-register', 'mov r0, r1, asr r2'),
                     ('asr-flags', 'movs r0, r1, asr #32'),
                     ('flag-setting', 'bics r0, r0, #7'),
                     ('and-flags', 'ands r0, r1, #7'),
                     ('eor-shift-register', 'eor r0, r1, r2, lsl r3'),
                     ('ror-register', 'orr r0, r1, r2, ror r3'),
                     ('ror-flags', 'movs r0, r1, ror #1'),
                     ('rrx', 'mov r0, r1, rrx'),
                     ('blx-register', 'blx lr'),
                     ('bx-conditional', 'bxne lr'),
                     ('and-conditional', 'andne r0, r1, r2'),
                     ('orr-pc', '.long 0xe381f001'),  # orr pc,r1,#1
                     ('bic-register-count', 'bic r0, r1, r2, lsl r3'),
                     ('mvn-reserved-rn', '.long 0xe1e10002'),
                     ('rsb-flags', 'rsbs r0, r1, #0'),
                     ('register-offset', 'ldr r0, [sp, r1]'),
                     ('byte-load-pc', '.long 0xe5ddf000'), ('store-pc', 'str pc, [sp, #-4]')]:
    fixture(label, asm(instr), 'unsupported ARM instruction')
fixture('bx-return', asm('''
    bl Lleaf
    add r0, r0, #7
    b Ldone
Lleaf:
    mov r0, #36
    bx lr
Ldone:'''), 'interpreted ARM exit 43')
fixture('bx-register', asm('''
    add r1, pc, #4
    bx r1
    .long 0
    mov r0, #57'''), 'interpreted ARM exit 57')
fixture('bx-loop', asm('sub r1, pc, #4\nbx r1'), 'ARM instruction budget exhausted')
for label, instr in [('bx-thumb', 'add r1, pc, #1\nbx r1'),
                     ('bx-unaligned', 'add r1, pc, #2\nbx r1'),
                     ('bx-stack', 'bx sp'),
                     ('bl-outside', '.long 0xeb000001')]:  # PC + 12: just past SVC
    fixture(label, asm(instr), 'ARM instruction fetch outside executable text')
fixture('load-pc', asm('ldr pc, [sp, #-4]'), 'ARM instruction fetch outside executable text')
fixture('stack-fetch', asm('mov r0, #1'), 'ARM instruction fetch outside executable text',
        [(228, 0x70000000)])
fixture('overlapping-segment', asm('mov r0, #1'), 'invalid ARM launch commands',
        [(52, 0x6ffff800), (116, 0x6ffff800 + len(header)), (228, 0x6ffff800 + len(header))])
fixture('foreign-sp', asm('mov r0, #1'), 'invalid ARM initial stack', [(220, 0x1000)])
fixture('dynamic', asm('mov r0, #1'), 'no packaged ARM translator', [(24, 5)])

def data_fixture(label, code, initial, expected, *, data_va=0x3000, fileoff=4096):
    def section(name, va, size, off, flags):
        return struct.pack('<16s16s9I', name, b'__DATA', va, size, off, 2, 0, 0, flags, 0, 0)

    sections = section(b'__data', data_va, len(initial), fileoff, 0)
    if len(initial) < 4096:
        sections += section(b'__bss', data_va + len(initial), 4096 - len(initial), 0, 1)
    data = struct.pack('<II16s8I', 1, 56 + len(sections), b'__DATA', data_va, 4096,
                       fileoff, len(initial), 3, 3, len(sections) // 68, 0) + sections
    image = bytearray(header[:152] + data + header[152:])
    entry = 0x1000 + len(image)
    for pos, value in [(16, 3), (20, len(image)-28), (52, 0x1000), (56, 4096), (64, 4096),
                       (116, entry), (120, len(code)), (124, len(image)), (len(image)-8, entry)]:
        struct.pack_into('<I', image, pos, value)
    path = build / (label + '.macho')
    path.write_bytes((image + code).ljust(4096, b'\0') + initial)
    boot(label, path, expected)


# Reload all three writes. The initialized word and both ends of BSS must
# reset between launches, giving (37 + 7) + 2 * 19 + 5 both times.
initial = struct.pack('<I', 37)
data_fixture('data-and-bss', asm('''
    mov r1, #0x3000
    ldr r2, [r1]
    add r2, r2, #7
    str r2, [r1]
    ldr r3, [r1, #4]
    add r3, r3, #19
    str r3, [r1, #4]
    ldrb r4, [r1, #4095]
    add r4, r4, #5
    strb r4, [r1, #4095]
    ldr r0, [r1]
    ldr r2, [r1, #4]
    add r0, r0, r2, lsl #1
    ldrb r2, [r1, #4095]
    add r0, r0, r2'''), initial, 'interpreted ARM exit 87')
data_fixture('full-data', asm('mov r1, #0x3000\nldrb r0, [r1]\nldrb r2, [r1, #4095]\nadd r0, r0, r2'),
             b'\x03' + bytes(4094) + b'\xc7', 'interpreted ARM exit 202')
data_fixture('data-fetch', asm('ldr pc, Ltarget\nLtarget: .long 0x3000'), asm('mov r0, #71'),
             'ARM instruction fetch outside executable text')
for label, instr in [('word-spans-end', 'mov r1, #0x3000\nldr r0, [r1, #4094]'),
                     ('byte-past-end', 'mov r1, #0x4000\nldrb r0, [r1]')]:
    data_fixture(label, asm(instr), initial, 'ARM data access denied')
for label, fields in [('overlap-text', {'data_va': 0x1000}), ('bad-fileoff', {'fileoff': 4092})]:
    data_fixture(label, asm('mov r0, #71'), initial, 'invalid ARM launch commands', **fields)
fixture('missing-arm-command', asm('mov r0, #71'), 'invalid ARM launch commands', [(16, 3)])

# Sudoku's ARM __start at 0x2354 begins with the first three instructions
# of Louter. Use local calls instead of its unavailable dyld dependencies.
nested = asm('''
    mov r7, #73
    bl Louter
    add r0, r0, r7
    b Ldone
Louter:
    push {r7, lr}
    mov r7, sp
    sub sp, sp, #28
    mov r9, lr
    bl Linner
    mov r4, sp
    mov r5, r7
    mov sp, r7
    add r0, r0, #5
    pop {r7, pc}
Linner:
    push {r7, lr}
    mov r10, lr
    mov r7, #99
    mov r0, #11
    pop {r7, pc}
Ldone:''')
fixture('nested-stack-return', nested, 'interpreted ARM exit 89')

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
  store32(regs + 56, 0xabcdef00)
  store32(regs + 60, 0x1000)
  let rc = armv6-run(text, 0x1000, 4, regs, stack, 0x2000, 4, 1, 0, 0, 0)
  if rc != error || load32(text) != insn || load32(stack) != 0x98765432 { return 0 }
  if load32(regs + 56) != 0xabcdef00 { return 0 }
  if load32(regs) != 0x12345678 || load32(regs + 4) != base || load32(regs + 60) != 0x1000 { return 0 }
  return 1
}

fn nested-frames() -> Int {
  let text = 0x300000
  let regs = 0x300100
  let stack = 0x300200
  NESTED_WORDS
  for i in 0..16 { store32(regs + i * 4, 0); store32(stack + i * 4, 0) }
  store32(regs + 52, 0x2040)
  store32(regs + 60, 0x1000)
  let rc = armv6-run(text, 0x1000, NESTED_SIZE, regs, stack, 0x2000, 64, 64, 0, 0, 0)
  if rc != 1 || load32(regs) != 89 || load32(regs + 60) != 0x1000 + NESTED_SIZE { return 0 }
  // Check both frames in memory, separately from the inverse POP. The two
  // BL return addresses were also captured by the guest in r9 and r10.
  if load32(stack + 56) != 73 || load32(stack + 60) != load32(regs + 36) { return 0 }
  if load32(stack + 20) != 0x2038 || load32(stack + 24) != load32(regs + 40) { return 0 }
  if load32(regs + 16) != 0x201c || load32(regs + 20) != 0x2038 { return 0 }
  if load32(regs + 52) != 0x2040 || load32(regs + 28) != 73 { return 0 }
  return 1
}

fn denied-list(insn: Int, sp: Int, target: Int, error: Int) -> Int {
  let text = 0x300000
  let regs = 0x300100
  let stack = 0x300200
  store32(text, insn)
  for i in 0..16 { store32(regs + i * 4, 0xabc000 + i) }
  store32(regs + 52, sp)
  store32(regs + 60, 0x1000)
  store32(stack - 4, 0xa5a5a5a5)
  store32(stack, 0x12345678)
  store32(stack + 4, target)
  store32(stack + 8, 0x5a5a5a5a)
  let rc = armv6-run(text, 0x1000, 4, regs, stack, 0x2000, 8, 1, 0, 0, 0)
  if rc != error || load32(text) != insn { return 0 }
  if load32(stack - 4) != 0xa5a5a5a5 || load32(stack + 8) != 0x5a5a5a5a { return 0 }
  if load32(stack) != 0x12345678 || load32(stack + 4) != target { return 0 }
  for i in 0..16 {
    let expected = 0xabc000 + i
    if i == 13 { expected = sp } else if i == 15 { expected = 0x1000 }
    if load32(regs + i * 4) != expected { return 0 }
  }
  return 1
}

fn atomic-entry(mb: Int) -> Int {
  let code = 42
  if atomic(0xe4110004, 0x2004, -4) == 0 { code = 1 }       // ldr r0,[r1],#-4: old base out of range
  else if atomic(0xe4810001, 0x2001, -4) == 0 { code = 2 }  // str r0,[r1],#1: unaligned
  else if atomic(0xe4c10001, 0x1000, -4) == 0 { code = 3 }  // strb r0,[r1],#1: RX
  else if atomic(0xe4911004, 0x2000, -1) == 0 { code = 4 }  // ldr r1,[r1],#4: aliased writeback
  else if denied-list(0xe92d4080, 0x2004, 0x1000, -4) == 0 { code = 5 } // PUSH crosses bottom
  else if denied-list(0xe8bd8080, 0x2004, 0x1000, -4) == 0 { code = 6 } // POP crosses top
  else if denied-list(0xe92d4080, 0x200c, 0x1000, -4) == 0 { code = 7 } // only first store fits
  else if denied-list(0xe8bd8080, 0x2000, 0x1001, -2) == 0 { code = 8 } // Thumb return
  else if denied-list(0xe8bd8080, 0x2000, 0x1004, -2) == 0 { code = 9 } // return past RX
  else if denied-list(0xe8bd8080, 0x2000, 0x1002, -2) == 0 { code = 10 } // unaligned A32 return
  else if denied-list(0xe92d0000, 0x2008, 0x1000, -1) == 0 { code = 11 } // empty PUSH
  else if denied-list(0xe8bd0000, 0x2000, 0x1000, -1) == 0 { code = 12 } // empty POP
  else if denied-list(0xe92d2080, 0x2008, 0x1000, -1) == 0 { code = 13 } // PUSH includes sp
  else if denied-list(0xe8bd2080, 0x2000, 0x1000, -1) == 0 { code = 14 } // POP includes sp
  else if nested-frames() == 0 { code = 15 }
  else if atomic(0xe5210004, 0x2000, -4) == 0 { code = 16 } // pre-index below stack
  else if atomic(0xe5b10004, 0x2000, -4) == 0 { code = 17 } // adjusted load above stack
  else if atomic(0xe5a10003, 0x1ffe, -4) == 0 { code = 18 } // adjusted store unaligned
  else if atomic(0xe491f004, 0x2000, -2) == 0 { code = 19 } // invalid indirect target; no writeback
  else if atomic(0xe12fff11, 0x1001, -2) == 0 { code = 20 } // BX r1: Thumb
  else if atomic(0xe12fff11, 0x1002, -2) == 0 { code = 21 } // unaligned A32
  else if atomic(0xe12fff11, 0x1004, -2) == 0 { code = 22 } // past RX
  else if atomic(0xe12fff11, 0x1000, -3) == 0 { code = 23 } // self branch spends one step
  else if atomic(0xeb000000, 0x2000, -2) == 0 { code = 24 } // invalid BL leaves LR unchanged
  outb(0xf4, code)
  return code
}
'''.replace('ARM_EXEC', os.path.relpath(root / 'components/personalities/armv6-exec.in', build))
    .replace('NESTED_SIZE', str(len(nested)))
    .replace('NESTED_WORDS', '\n  '.join(f'store32(text + {4*i}, {word:#x})'
                                        for i, (word,) in enumerate(struct.iter_unpack('<I', nested)))))
compile_kernel(probe, 'atomic-entry', build / 'atomic.bin')
vm = run(['qemu-system-x86_64', '-kernel', build / 'atomic.bin', '-display', 'none',
          '-monitor', 'none', '-serial', 'none', '-no-reboot', '-device', 'isa-debug-exit,iobase=0xf4'],
         timeout=30)
if vm.returncode != 85:  # isa-debug-exit: (42 << 1) | 1
    raise AssertionError(f'atomic failure probe QEMU exit: {vm.returncode}')
print('PASS denied pre/post-index transfers leave base, destination, PC, text and stack unchanged')
print('PASS nested A32 frame order, stack restoration and atomic list-transfer denials')
print('PASS BX consumes budget; denied BX and BL preserve PC and LR')
