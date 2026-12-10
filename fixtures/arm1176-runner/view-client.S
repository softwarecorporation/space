/* Only ZBBoardView's class pair, ivars and bounds override from the release.
 * Keep their addresses so the original IMP can load its connected superclass. */
.syntax unified
.arm
.text
#include "macho-macros.inc"
image:
#ifdef LAYER_CLIENT
.long 0xfeedface,12,6,2,14,end_cmds-commands,0x85
#else
.long 0xfeedface,12,6,2,13,end_cmds-commands,0x85
#endif
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,3,0x1000,0x5000,0,0x5000,7,5
section __text,__TEXT,0x2400,text_end-entry,0x1400,0x80000400
section __cstring,__TEXT,0x53ac,names_end-names,0x43ac,2
section __picsymbolstub4,__TEXT,0x5ee4,16,0x4ee4,8,0,16
#ifdef LAYER_CLIENT
segment __DATA,2,0x6000,4096,0x5000,4096,7,3
section __data,__DATA,0x6000,4,0x5000,0x200
#else
segment __DATA,1,0x6000,4096,0x5000,4096,7,3
#endif
section __nl_symbol_ptr,__DATA,0x60b0,16,0x50b0,6,1
segment __OBJC,9,0x8000,4096,0x6000,4096,7,3
.macro obsec name,va,len,type=0
section \name,__OBJC,\va,\len,\va-0x2000,0x10000000+\type
.endm
obsec __cls_refs,0x8000,class_refs_end-class_refs,5
obsec __message_refs,0x80b4,4,5
obsec __instance_vars,0x8278,28
obsec __inst_meth,0x8350,20
obsec __meta_class,0x8538,48
obsec __class,0x85f8,48
obsec __symbols,0x8630,16
obsec __module_info,0x8640,16
obsec __image_info,0x8650,8
segment __LINKEDIT,0,0x9000,4096,0x7000,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
.macro library path,current,compat
1: .long 12,2f-1b,24,0,\current,\compat
.asciz "\path"
.zero (1b-.) & 3
2:
.endm
library /usr/lib/libobjc.A.dylib,65536,65536
library /usr/lib/libSystem.B.dylib,65536,65536
library /System/Library/Frameworks/UIKit.framework/UIKit,229<<16,1<<16
library /System/Library/Frameworks/Foundation.framework/Foundation,610<<16,300<<16
#ifdef LAYER_CLIENT
library /System/Library/Frameworks/LayerKit.framework/LayerKit,0x100,0x100
.long 2,24,symbols-image,5,strings-image,end-strings
.long 11,80,0,0,0,0,0,5,0,0,0,0,0,0,indirect-image,5,relocs-image,1,0,0
#else
.long 2,24,symbols-image,4,strings-image,end-strings
.long 11,80,0,0,0,0,0,4,0,0,0,0,0,0,indirect-image,5,0,0,0,0
#endif
.long 5,84,1,17
.zero 60
.long 0x2400,0
end_cmds:
.org 0x1400
entry:
    ldr r0,=0x8000
    ldr r0,[r0]
    ldr r4,=0x60b0
    ldr r1,[r4,#4]             // objc_msgSend
    ldr r2,[r4,#8]             // objc_msgSend_stret
#ifdef LAYER_CLIENT
    ldr r3,[sp,#8]
    cmp r3,#0
    ldrbne r3,[r3]
#endif
    bl observer
    ldr pc,[r4]                // _exit
.ltorg
.org 0x1800
observer: .incbin "observer.bin"
.org 0x275c
.incbin "board-bounds.bin"
text_end:
.org 0x43ac
names: .incbin "board-strings.bin"
#ifdef LAYER_CLIENT
layer_name: .asciz "LKLayer"
#endif
names_end:
.org 0x4ee4
.incbin "board-super-stub.bin"
.org 0x50b0
.long 0,0,0,0
.org 0x6000
class_refs:
.long 0x547c                   // ZBBoardView
#ifdef LAYER_CLIENT
.long layer_name+0x1000
#endif
class_refs_end:
.org 0x60b4
.long 0x5890                   // bounds
.org 0x6278
.incbin "board-ivars.bin"
.org 0x6350
.long 0,1
.incbin "board-method.bin"
.org 0x6538
.incbin "board-meta.bin"
.org 0x65f8
.incbin "board-class.bin"
.org 0x6630
.long 0,0,1,0x85f8
.long 7,16,0x547c,0x8630
.long 0,0
.org 0x7000
symbols:
.long raw-strings,0x02000001,0,send-strings,0x01000001,0
.long stret-strings,0x01000001,0,super-strings,0x01000001,0
#ifdef LAYER_CLIENT
.long dependency-strings,0x05000001,0
relocs: .long 0x6000,0x0c000004
#endif
indirect: .long 3,0,1,2,3
strings: .byte 0
raw: .asciz "__exit"
send: .asciz "_objc_msgSend"
stret: .asciz "_objc_msgSend_stret"
super: .asciz "_objc_msgSendSuper_stret"
#ifdef LAYER_CLIENT
dependency: .asciz ".objc_class_name_LKLayer"
#endif
end:
