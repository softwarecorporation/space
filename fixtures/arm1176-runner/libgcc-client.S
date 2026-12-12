.syntax unified
.arm
.text
#include "macho-macros.inc"
#ifdef ARMFP
#define HELPERS floatunsidf,floatunsisf
#define IMPORTS 3
#else
#define HELPERS divsi3,modsi3,udivsi3,umodsi3
#define IMPORTS 5
#endif
image: .long 0xfeedface,12,6,2,10,endcmds-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,2,0x1000,0x2000,0,0x2000,7,5
section __text,__TEXT,0x1800,endcode-entry,0x800,0x80000400
section __cstring,__TEXT,0x2800,endnames-names,0x1800,2
segment __DATA,2,0x3000,4096,0x2000,4096,7,3
section __nl_symbol_ptr,__DATA,0x3000,4*IMPORTS,0x2000,6
section __dyld,__DATA,0x3014,8,0x2014,0
segment __LINKEDIT,0,0x4000,4096,0x3000,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
.macro library path,stamp,version=65536
1: .long 12,2f-1b,24,\stamp,\version,\version
.asciz "\path"
.zero (1b-.) & 3
2:
.endm
library /usr/lib/libSystem.B.dylib,0
#ifdef ARMFP
library libarmfp.dylib,1185779324,0
#else
library /usr/local/arm-apple-darwin/lib/libgcc_s.1.dylib,1195628330
#endif
.long 2,24,symbols-image,IMPORTS,strings-image,end-strings
.long 11,80,0,0,0,0,0,IMPORTS,0,0,0,0,0,0,indirect-image,IMPORTS,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x1800,0
endcmds:
.org 0x800
entry: ldr r0,[sp,#8]
    cmp r0,#0
    ldrbne r0,[r0]
    bl observer
    mov r1,#0x3000
    ldr pc,[r1]
.org 0x900
observer: .incbin "observer.text"
endcode:
.org 0x1800
names: .incbin "observer.ro"
endnames:
.org 0x3000
symbols:
.macro nlist name,owner
.long \name-strings,(\owner<<24)+1,0
.endm
nlist raw,1
.irp name,HELPERS
nlist \name,2
.endr
indirect:
.rept IMPORTS
.long (.-indirect)/4
.endr
strings: .byte 0
raw: .asciz "__exit"
.irp name,HELPERS
\name: .asciz "___\name"
.endr
end:
