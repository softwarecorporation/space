.syntax unified
.arm
.text
#include "macho-macros.inc"
.set imports, (indirect-symbols)/12
image:
.long 0xfeedface,12,6,2,10,entry-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,1,0x1000,4096,0,4096,7,5
section __text,__TEXT,0x1000+entry-image,text_end-entry,entry-image,0x80000400
segment __DATA,1,0x2000,4096,4096,4096,7,3
section __nl_symbol_ptr,__DATA,0x2000,4*imports,4096,6
segment __LINKEDIT,0,0x3000,4096,8192,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
system:
.long 12,cg-system,24,0,0x10000,0x10000
.asciz "/usr/lib/libSystem.B.dylib"
.balign 4
cg:
.long 12,symcmd-cg,24,0,0x1010000,0x400000
.asciz "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics"
.balign 4
symcmd:
.long 2,24,symbols-image,imports,strings-image,end-strings
.long 11,80,0,0,0,0,0,imports,0,0,0,0,0,0,indirect-image,imports,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x1000+entry-image,0
entry:
    mov r4,#0x2000
    add r0,r4,#4
    ldr r1,[sp]
    bl check
    ldr pc,[r4]
check:
.incbin "color-client.text"
text_end:
.org 8192
symbols:
.long raw-strings,0x01000001,0
#define CG_IMPORT(name) .long name-strings,0x02000001,0
#include "color-imports.inc"
#undef CG_IMPORT
indirect:
.rept imports
.long (.-indirect)/4
.endr
strings: .byte 0
raw: .asciz "__exit"
.macro cgname name
\name: .asciz "_\name"
.endm
#define CG_IMPORT(name) cgname name
#include "color-imports.inc"
end:
