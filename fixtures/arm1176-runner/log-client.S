// Legacy ARM Mach-O: two non-lazy function imports and five CFSTR isa relocations.
.syntax unified
.arm
.text
#include "macho-macros.inc"
image: .long 0xfeedface,12,6,2,12,entry-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,2,0x1000,0x5000,0,0x5000,7,5
section __text,__TEXT,0x1000+entry-image,text_end-entry,entry-image,0x80000400
section __cstring,__TEXT,0x53ac,strings_end-payload,0x43ac,2
segment __DATA,2,0x6000,4096,0x5000,0x150,7,3
section __nl_symbol_ptr,__DATA,0x6000,8,0x5000,6
section __cfstring,__DATA,0x6100,80,0x5100,0x200
segment __LINKEDIT,0,0x7000,4096,0x6000,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
.macro dylib path,compat
1: .long 12,2f-1b,24,0,\compat,\compat
.asciz "\path"
.zero (1b-.) & 3
2:
.endm
dylib /System/Library/Frameworks/Foundation.framework/Foundation,300<<16
dylib /usr/lib/libobjc.A.dylib,65536
dylib /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation,150<<16
dylib /usr/lib/libSystem.B.dylib,65536
.long 2,24,symbols-image,3,names-image,end-names
.long 11,80,0,0,0,0,0,3,0,0,0,0,0,0,indirect-image,2,relocs-image,5,0,0
.long 5,84,1,17
.zero 60
.long 0x1000+entry-image,0
entry:
    mov r4,#0x6000
    ldr r0,[r4,#4]
    add r1,r4,#256
    ldr r2,[sp,#8]
    cmp r2,#0
    ldrbne r2,[r2]
    bl check
    ldr pc,[r4]
.balign 8
check: .incbin "log-client.text"
text_end:
.org 0x43ac
payload: .incbin "payload.bin"
strings_end:
.org 0x5100
.incbin "literals.bin"
.org 0x6000
symbols: .long raw-names,0x04000001,0,log-names,0x01000001,0,cf-names,0x03000001,0
relocs:
.set obj,0x6100
.rept 5
.long obj,0x0c000002
.set obj,obj+16
.endr
indirect: .long 0,1
names: .byte 0
raw: .asciz "__exit"
log: .asciz "_NSLog"
cf: .asciz "___CFConstantStringClassReference"
end:
