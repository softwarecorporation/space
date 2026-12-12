/* Test image, not the release: a window with a drawable backing and the
 * original drawRect: entry through its first fill, at its original VA. */
.syntax unified
.arm
.text
#include "macho-macros.inc"
#ifdef CELL_TEXT
.set imports,18
.set sels,11
.set ob_count,8
.set method_list,0x8190
.set instance_size,32
#elif defined(GRID)
#ifdef GSTATE
.set imports,16
#else
.set imports,15
#endif
.set sels,4
#else
.set imports,11
.set sels,1
#endif
#ifndef CELL_TEXT
.set ob_count,7
.set method_list,0
.set instance_size,4
#endif
image:
.long 0xfeedface,12,6,2,14,end_cmds-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,2,0x1000,0x5000,0,0x5000,7,5
section __cstring,__TEXT,0x2000,names_end-names,0x1000,2
section __text,__TEXT,0x2400,text_end-entry,0x1400,0x80000400
segment __DATA,1,0x6000,4096,0x5000,4096,7,3
section __nl_symbol_ptr,__DATA,0x6000,4*imports,0x5000,6,0
segment __OBJC,ob_count,0x8000,4096,0x6000,4096,7,3
.macro ob name,va,len,type=0
section \name,__OBJC,\va,\len,\va-0x2000,0x10000000+\type
.endm
ob __cls_refs,0x8000,8,5
ob __message_refs,0x80b8,4*sels,5
ob __class,0x8100,48
ob __meta_class,0x8130,48
ob __symbols,0x8160,16
ob __module_info,0x8170,16
ob __image_info,0x8180,8
#ifdef CELL_TEXT
ob __inst_meth,method_list,8+12*7
#endif
segment __LINKEDIT,0,0x9000,4096,0x7000,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
.macro library path,compat
1: .long 12,2f-1b,24,0,\compat,\compat
.asciz "\path"
.zero (1b-.) & 3
2:
.endm
library /usr/lib/libobjc.A.dylib,65536
library /usr/lib/libSystem.B.dylib,65536
library /System/Library/Frameworks/UIKit.framework/UIKit,65536
library /System/Library/Frameworks/Foundation.framework/Foundation,300<<16
library /System/Library/Frameworks/CoreGraphics.framework/CoreGraphics,64<<16
.long 2,24,symbols-image,imports,strings-image,end-strings
.long 11,80,0,0,0,0,0,imports,0,0,0,0,0,0,indirect-image,imports,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x2400,0
end_cmds:
.org 0x1000
names:
root: .asciz "NSObject"
probe: .asciz "FillObserver"
window: .asciz "UIWindow"
hardware: .asciz "UIHardware"
cells: .asciz "cells"
#ifdef GRID
atindex: .asciz "objectAtIndex:"
render: .asciz "renderCell:"
count: .asciz "count"
#endif
#ifdef CELL_TEXT
rectsel: .asciz "rect"
number: .asciz "number"
editable: .asciz "editable"
recttype: .asciz "{CGRect={CGPoint=ff}{CGSize=ff}}8@0:4"
inttype: .asciz "i8@0:4"
booltype: .asciz "c8@0:4"
idtype: .asciz "@8@0:4"
indextype: .asciz "@12@0:4I8"
rendertype: .asciz "v12@0:4@8"
#endif
names_end:
.org 0x1400
entry:
    ldr r0,=0x8000
    ldr r2,[r0,#4]
    ldr r0,[r0]
    ldr r1,[sp,#8]
    ldrb r1,[r1]
    ldr r3,=0x6004
    ldr r3,[r3]
    bl observer
    ldr ip,=0x6008
    ldr pc,[ip]
.ltorg
.org 0x1ec4
#ifdef GRID
.incbin "grid-method.bin"    // full method including its return and literal pool
#else
.incbin "draw-prefix.bin"
    sub sp,r7,#4
    pop {r4,r7,pc}  // fixture return instead of entering the cell/path loop
.org 0x2194
.incbin "draw-literals.bin"
#endif
#ifdef CELL_TEXT
.org 0x237c
.incbin "render-method.bin" // original renderCell:, literals and local transform constructor
.org 0x28ec
.incbin "cell-rect.bin"
.org 0x2a0c
.incbin "cell-fields.bin"
.org 0x2b00
cells_imp: bx lr
count_imp: ldr r0,[r0,#4]
    bx lr
at_imp: add r0,r0,#8
    ldr r0,[r0,r2,lsl #2]
    bx lr
#elif defined(GSTATE)
/* Isolated renderCell: call sites. The caller supplies the r7-relative
 * frame; the original matrix sequence performs its own argument split. */
.org 0x24b8
    push {r7,lr}
    mov r7,r0
.incbin "save-call.bin"
    pop {r7,pc}
.org 0x250c
    push {r4,r5,r7,lr}
    sub sp,sp,#16
    mov r7,r0
.incbin "matrix-call.bin"
    add sp,sp,#16
    pop {r4,r5,r7,pc}
.org 0x256c
    push {r7,lr}
    mov r7,r0
.incbin "restore-call.bin"
    pop {r7,pc}
#endif
#ifdef CELL_TEXT
.org 0x3000
#else
.org 0x2800
#endif
observer: .incbin "observer.bin"
#ifdef CELL_TEXT
.org 0x4780
.incbin "render-font.bin"
#endif
/* Indirect veneers at the addresses called by the unaltered release code. */
.macro veneer offset,slot
.org \offset
    ldr ip,=\slot
    ldr pc,[ip]
.ltorg
.endm
veneer 0x4dc4,0x6000
#ifdef CELL_TEXT
veneer 0x4dd4,0x6004
#endif
#ifdef GRID
veneer 0x4de4,0x6018
veneer 0x4df4,0x601c
veneer 0x4e04,0x6020
veneer 0x4e14,0x6024
#endif
veneer 0x4e24,0x6014
#ifdef GRID
veneer 0x4e34,0x6028
#endif
#ifdef GSTATE
veneer 0x4e44,0x6030
veneer 0x4e54,0x6034
#endif
#ifdef CELL_TEXT
veneer 0x4e64,0x6040
#endif
veneer 0x4e74,0x6010
#ifdef GRID
veneer 0x4e84,0x602c
#endif
#ifdef GSTATE
veneer 0x4e94,0x6038
#endif
#ifdef CELL_TEXT
veneer 0x4ea4,0x6044
#endif
veneer 0x4ec4,0x600c
#ifndef GRID
veneer 0x4f00,0x6018
veneer 0x4f10,0x601c
veneer 0x4f20,0x6020
veneer 0x4f30,0x6024
veneer 0x4f40,0x6028
#endif
#ifdef GSTATE
veneer 0x4f00,0x603c  // fixture getter, not a release call site
#endif
#if defined(GRID) && !defined(GSTATE)
veneer 0x4f00,0x6030
veneer 0x4f10,0x6034
veneer 0x4f20,0x6038
#endif
.org 0x4fa4
.incbin "draw-colors.bin"
#ifdef CELL_TEXT
.incbin "render-colors.bin"
#endif
text_end:
.org 0x5000
.zero imports*4
.org 0x6000
.long 0x1000+window,0x1000+hardware
.org 0x60b8
.long 0x1000+cells
#ifdef GRID
.long 0x1000+atindex,0x1000+render,0x1000+count
#endif
#ifdef CELL_TEXT
.long 0x1000+cells,0x1000+cells,0x1000+cells,0x1000+rectsel
.long 0x1000+cells,0x1000+number,0x1000+editable
#endif
.org 0x6100
.long 0x8130,0x1000+root,0x1000+probe,0,1,instance_size,0,method_list,0,0,0,0
.long 0x1000+root,0x1000+root,0x1000+probe,0,2,48,0,0,0,0,0,0
.long 0,0,1,0x8100
.long 7,16,0x1000+probe,0x8160
.long 0,0
#ifdef CELL_TEXT
.org 0x6190
.long 0,7
.long 0x1000+rectsel,0x1000+recttype,0x38ec
.long 0x1000+number,0x1000+inttype,0x3a0c
.long 0x1000+editable,0x1000+booltype,0x3a7c
.long 0x1000+cells,0x1000+idtype,0x1000+cells_imp
.long 0x1000+count,0x1000+inttype,0x1000+count_imp
.long 0x1000+atindex,0x1000+indextype,0x1000+at_imp
.long 0x1000+render,0x1000+rendertype,0x337c
#endif
.org 0x7000
symbols:
.macro sym name,ord
.long \name-strings,(\ord<<24)|1,0
.endm
sym msg,1
sym stret,1
sym raw,2
sym current,3
sym color,5
sym fill,5
#ifndef GRID
sym rgb,5
sym create,5
sym setobject,5
sym dropcolor,5
sym dropspace,5
#endif
#ifdef GRID
sym addline,5
sym beginpath,5
sym closepath,5
sym drawpath,5
sym moveto,5
sym linewidth,5
#ifndef GSTATE
sym strokeonly,5
sym fillonly,5
sym eofillonly,5
#endif
#endif
#ifdef GSTATE
sym restore,5
sym save,5
sym matrixset,5
sym matrixget,5
#endif
#ifdef CELL_TEXT
sym selectfont,5
sym showtext,5
#endif
indirect: .long 0,1,2,3,4,5
#ifndef GRID
.long 6,7,8,9,10
#endif
#ifdef GRID
.long 6,7,8,9,10,11
#ifndef GSTATE
.long 12,13,14
#endif
#endif
#ifdef GSTATE
.long 12,13,14,15
#endif
#ifdef CELL_TEXT
.long 16,17
#endif
strings: .byte 0
msg: .asciz "_objc_msgSend"
stret: .asciz "_objc_msgSend_stret"
raw: .asciz "__exit"
current: .asciz "_UICurrentContext"
color: .asciz "_CGContextSetFillColor"
fill: .asciz "_CGContextFillRect"
#ifndef GRID
rgb: .asciz "_CGColorSpaceCreateDeviceRGB"
create: .asciz "_CGColorCreate"
setobject: .asciz "_CGContextSetFillColorWithColor"
dropcolor: .asciz "_CGColorRelease"
dropspace: .asciz "_CGColorSpaceRelease"
#endif
#ifdef GRID
addline: .asciz "_CGContextAddLineToPoint"
beginpath: .asciz "_CGContextBeginPath"
closepath: .asciz "_CGContextClosePath"
drawpath: .asciz "_CGContextDrawPath"
moveto: .asciz "_CGContextMoveToPoint"
linewidth: .asciz "_CGContextSetLineWidth"
#ifndef GSTATE
strokeonly: .asciz "_CGContextStrokePath"
fillonly: .asciz "_CGContextFillPath"
eofillonly: .asciz "_CGContextEOFillPath"
#endif
#endif
#ifdef GSTATE
restore: .asciz "_CGContextRestoreGState"
save: .asciz "_CGContextSaveGState"
matrixset: .asciz "_CGContextSetTextMatrix"
matrixget: .asciz "_CGContextGetTextMatrix"
#endif
#ifdef CELL_TEXT
selectfont: .asciz "_CGContextSelectFont"
showtext: .asciz "_CGContextShowTextAtPoint"
#endif
end:
