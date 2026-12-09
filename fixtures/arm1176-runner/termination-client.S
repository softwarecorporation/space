.syntax unified
.arm
.text
#include "macho-macros.inc"
.include "termination-offsets.inc"
image:
.long 0xfeedface,12,6,2,9,code-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,1,0x1000,4096,0,4096,7,5
section __text,__TEXT,0x1000+code-image,text_end-code,code-image,0x80000400
segment __DATA,2,0x2000,4096,4096,4096,7,3
section __nl_symbol_ptr,__DATA,0x2000,20,4096,6
section __data,__DATA,0x2100,28,4352,0
segment __LINKEDIT,0,0x3000,4096,8192,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
dylib:
.long 12,symcmd-dylib,24,0,0x10000,0x10000
.asciz "/usr/lib/libSystem.B.dylib"
.balign 4
symcmd:
.long 2,24,symbols-image,5,strings-image,end-strings
.long 11,80,0,0,0,0,0,5,0,0,0,0,0,0,indirect-image,5,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x1000+code-image,0
code:
    ldr r0,[sp]
    add r1,sp,#4
    ldr ip,main_ptr
    blx ip
    mov ip,#0x2000
    ldr pc,[ip,#4]  // CRT exit(main(...)); LC_UNIXTHREAD is not main
main_ptr: .long base+off_main
client:
.incbin "termination-client.text"
text_end:
.org 4096
.zero 20
.org 4352
#ifdef THUMB_CLIENT
.set base,0x1001+client-image  // interworking function pointers
#else
.set base,0x1000+client-image
#endif
.long base+off_finish,base+off_one,base+off_two,base+off_late,base+off_tick,0,0
.org 8192
symbols:
.macro undef str
    .long \str-strings
    .byte 1,0,0,1
    .long 0
.endm
undef reg
undef normal
undef raw
undef err
undef out
indirect: .long 0,1,2,3,4
strings: .byte 0
reg: .asciz "_atexit"
normal: .asciz "_exit"
raw: .asciz "__exit"
err: .asciz "_errno"
out: .asciz "_putchar"
end:
