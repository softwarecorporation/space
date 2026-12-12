// Clang's SDK-typed ARM body with classic Mach-O indirect and VANILLA imports.
.syntax unified
.arm
.text
#include "macho-macros.inc"
image:
.long 0xfeedface,12,6,2,10,entry-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,1,0x1000,4096,0,4096,7,5
section __text,__TEXT,0x1000+entry-image,text_end-entry,entry-image,0x80000400
segment __DATA,2,0x2000,4096,4096,4096,7,3
section __nl_symbol_ptr,__DATA,0x2000,16,4096,6
section __data,__DATA,0x2010,4,4112,0x200
segment __LINKEDIT,0,0x3000,4096,8192,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
system:
.long 12,objc-system,24,0,0x5e0000,0x10000
.asciz "/usr/lib/libSystem.B.dylib"
.balign 4
objc:
.long 12,symcmd-objc,24,0,0x10000,0x10000
.asciz "/usr/lib/libobjc.A.dylib"
.zero (objc-.) & 3
symcmd:
.long 2,24,symbols-image,4,strings-image,end-strings
.long 11,80,0,0,0,0,0,4,0,0,0,0,0,0,indirect-image,4,reloc-image,1,0,0
.long 5,84,1,17
.zero 60
.long 0x1000+entry-image,0
entry:
    mov r4,#0x2000
    ldr r0,[r4,#4]
    ldr r1,[r4,#16]
    ldr r2,[sp,#8] // argv[1] or NULL
    add r3,r4,#8
    bl check
    ldr pc,[r4]
check:
.incbin "rune-client.text"
text_end:
.org 4096
.long 0,0,0,0,3155 // address of the last byte, after relocation
.org 8192
symbols:
.long raw-strings,0x01000001,0,rune-strings,0x01000001,0
.long mask-strings,0x01000001,0,lower-strings,0x01000001,0
reloc: .long 0x2010,0x0c000001
indirect: .long 0,1,2,3
strings: .byte 0
raw: .asciz "__exit"
rune: .asciz "__DefaultRuneLocale"
mask: .asciz "___maskrune"
lower: .asciz "___tolower"
end:
