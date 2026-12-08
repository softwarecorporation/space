// Legacy iPhone OS load-command fixture; modern LLD does not link ARM32 Mach-O.
// exit-status.text is Clang's unmodified ARMv6 iPhone OS function body.
.syntax unified
.arm
.text
.macro name16 name
1: .ascii "\name"
   .zero 16-(.-1b)
.endm
.macro segment name, sections, va, vm, off, fs, max, prot
    .long 1,56+68*\sections
    name16 \name
    .long \va,\vm,\off,\fs,\max,\prot,\sections,0
.endm
.macro section name, seg, va, size, off, flags, first=0, stride=0
    name16 \name
    name16 \seg
    .long \va,\size,\off,2,0,0,\flags,\first,\stride
.endm
image:
.long 0xfeedface,12,6,2,9,code-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,2,0x1000,4096,0,4096,7,5
section __text,__TEXT,0x1000+code-image,stub-code,code-image,0x80000400
section __symbol_stub4,__TEXT,0x1000+stub-image,12,stub-image,8,0,12
segment __DATA,1,0x2000,4096,4096,4096,7,3
section __la_symbol_ptr,__DATA,0x2000,4,4096,7,1
segment __LINKEDIT,0,0x3000,4096,8192,end-linkedit,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
dylib:
.long 12,end_dylib-dylib,24,0,0,0
.asciz "/usr/lib/libSystem.B.dylib"
.balign 4
end_dylib:
.long 2,24,linkedit-image,1,strings-image,end-strings
.long 11,80,0,0,0,0,0,1,0,0,0,0,0,0,indirect-image,2,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x1000+code-image,0
code:
    ldr r0,[sp]
    add r1,sp,#4
    bl status
    b stub
status:
.incbin "exit-status.text"
stub:
    ldr ip,[pc,#0]
    ldr pc,[ip]
    .long 0x2000
.org 4096
.long 0  // cannot execute the function until the slot is bound
.org 8192
linkedit:
.long 1
.byte 1,0,1,1 // external undefined, lazy, library ordinal 1
.long 0
indirect: .long 0,0
strings: .asciz "","__exit"
end:
