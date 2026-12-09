.syntax unified
.arm
.text
#include "macho-macros.inc"
#ifdef RELEASE_METHODS
#define IMPORTS 6
#else
#define IMPORTS 5
#endif
image:
.long 0xfeedface,12,6,2,9,entry-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,1,0x1000,0x5000,0,0x5000,7,5
section __text,__TEXT,0x1000+entry-image,text_end-entry,entry-image,0x80000400
segment __DATA,1,0x6000,4096,0x5000,4096,7,3
section __nl_symbol_ptr,__DATA,0x60d4,4*IMPORTS,0x50d4,6
segment __LINKEDIT,0,0x7000,4096,0x6000,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
dylib:
.long 12,symcmd-dylib,24,0,0x10000,0x10000
.asciz "/usr/lib/libSystem.B.dylib"
.balign 4
symcmd:
.long 2,24,symbols-image,IMPORTS,strings-image,end-strings
.long 11,80,0,0,0,0,0,IMPORTS,0,0,0,0,0,0,indirect-image,IMPORTS,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x1000+entry-image,0
entry:
    ldr r0,[sp]
    add r1,sp,#4
    bl check
    ldr r1,=0x60e0
    ldr pc,[r1]
    .ltorg
check:
.incbin "heap-client.text"
#ifdef RELEASE_METHODS
/* Original PCs, including both PC-relative import stubs. No copied app
 * bytes in the repository; the gate extracts them from the verified image. */
.org 0x37b4
.incbin "init-board.text"
.org 0x3dd8
.incbin "print-board.text"
.org 0x3f90
.incbin "free-board.text"
.org 0x4b0c
.incbin "board-format.data"
.org 0x4f44
.incbin "stubs.text"
.org 0x4f84
.incbin "output-stubs.text"
#endif
text_end:
.org 0x50d4
.zero 4*IMPORTS
.org 0x6000
symbols:
.irp name,release,alloc,err,raw,print
    .long \name-strings,0x01000001,0
.endr
#ifdef RELEASE_METHODS
    .long put-strings,0x01000001,0
#endif
indirect: .long 0,1,2,3,4
#ifdef RELEASE_METHODS
    .long 5
#endif
strings: .byte 0
raw: .asciz "__exit"
release: .asciz "_free"
alloc: .asciz "_malloc"
err: .asciz "_errno"
print: .asciz "_printf"
put: .asciz "_putchar"
end:
