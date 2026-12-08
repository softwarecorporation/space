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
#ifdef ORDINAL_CLIENT
.long 0xfeedface,12,6,2,10,code-commands,0x85
#else
.long 0xfeedface,12,6,2,9,code-commands,0x85
#endif
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,2,0x1000,4096,0,4096,7,5
section __text,__TEXT,0x1000+code-image,stub-code,code-image,0x80000400
section __symbol_stub4,__TEXT,0x1000+stub-image,12,stub-image,8,0,12
#ifdef ORDINAL_CLIENT
segment __DATA,3,0x2000,4096,4096,4096,7,3
section __la_symbol_ptr,__DATA,0x2000,4,4096,7,1
section __nl_symbol_ptr,__DATA,0x2004,12,4100,6,2
section __data,__DATA,0x2010,4,4112,0x200
#else
segment __DATA,1,0x2000,4096,4096,4096,7,3
section __la_symbol_ptr,__DATA,0x2000,4,4096,7,1
#endif
segment __LINKEDIT,0,0x3000,4096,8192,end-linkedit,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
#ifdef ORDINAL_CLIENT
objc:
.long 12,dylib-objc,24,0,0x10000,0x10000
.asciz "/usr/lib/libobjc.A.dylib"
.zero (objc-.) & 3
#endif
dylib:
.long 12,end_dylib-dylib,24,0,0,0
.asciz "/usr/lib/libSystem.B.dylib"
.balign 4
end_dylib:
#ifdef ORDINAL_CLIENT
.long 2,24,linkedit-image,4,strings-image,end-strings
.long 11,80,0,0,0,0,0,4,0,0,0,0,0,0,indirect-image,5,reloc-image,1,0,0
#else
.long 2,24,linkedit-image,1,strings-image,end-strings
.long 11,80,0,0,0,0,0,1,0,0,0,0,0,0,indirect-image,2,0,0,0,0
#endif
.long 5,84,1,17
.zero 60
.long 0x1000+code-image,0
code:
    ldr r0,[sp]
#ifdef ORDINAL_CLIENT
    mov r1,#0x2000
    add r1,r1,#4
    adr r2,method
    bl status
    b stub
method:
    ldr r0,[r0,#4]
    add r0,r0,r2
    bx lr
status:
.incbin "ordinal-client.text"
#else
    add r1,sp,#4
    bl status
    b stub
status:
.incbin "exit-status.text"
#endif
stub:
    ldr ip,[pc,#0]
    ldr pc,[ip]
    .long 0x2000
.org 4096
.long 0  // cannot execute the function until the slot is bound
#ifdef ORDINAL_CLIENT
.long 0,0,0,1  // non-lazy pointer slots, then the VANILLA addend
#endif
.org 8192
linkedit:
#ifdef ORDINAL_CLIENT
.macro undef str, lazy, ordinal
    .long \str-strings
    .byte 1,0,\lazy,\ordinal
    .long 0
.endm
undef exitname,1,2
undef msgname,0,1
undef fillname,0,2
undef errname,0,2
reloc: .long 0x2010,0x0c000003 // external, long, non-PC-relative ARM_RELOC_VANILLA
indirect: .long 0,0,1,2,3
strings: .byte 0
exitname: .asciz "__exit"
msgname: .asciz "_objc_msgSend"
fillname: .asciz "_memset"
errname: .asciz "_errno"
#else
.long 1
.byte 1,0,1,1 // external undefined, lazy, library ordinal 1
.long 0
indirect: .long 0,0
strings: .asciz "","__exit"
#endif
end:
