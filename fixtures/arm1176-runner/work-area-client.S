/* A separate Mach-O executes the first structure send from -initApplication.
 * No UIWindow or presentation provider is in this image. */
.syntax unified
.arm
.text
#include "macho-macros.inc"
image:
.long 0xfeedface,12,6,2,13,end_cmds-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,3,0x1000,0x5000,0,0x5000,7,5
section __text,__TEXT,0x2400,text_end-entry,0x1400,0x80000400
section __cstring,__TEXT,0x53ac,names_end-names,0x43ac,2
section __picsymbolstub4,__TEXT,0x5dd4,16,0x4dd4,8,0,16
segment __DATA,2,0x6000,4096,0x5000,4096,7,3
section __la_symbol_ptr,__DATA,0x6078,4,0x5078,7,1
section __nl_symbol_ptr,__DATA,0x607c,4,0x507c,6,2
segment __OBJC,7,0x8000,4096,0x6000,4096,7,3
.macro ob name,va,len,type=0
section \name,__OBJC,\va,\len,\va-0x2000,0x10000000+\type
.endm
ob __cls_refs,0x8008,4,5
ob __message_refs,0x8050,4,5
ob __class,0x8100,48
ob __meta_class,0x8130,48
ob __symbols,0x8160,16
ob __module_info,0x8170,16
ob __image_info,0x8180,8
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
.long 2,24,symbols-image,2,strings-image,end-strings
.long 11,80,0,0,0,0,0,2,0,0,0,0,0,0,indirect-image,3,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x2400,0
end_cmds:
.org 0x1400
entry:
    ldr r9,=0x7153a63c
    str r9,[sp,#-156]
    str r9,[sp,#-136]
    ldr r10,=0x200ff8         // invalid 16-byte destination used in the negative control
    b prefix
.ltorg
.org 0x15dc
prefix: .incbin "work-area-send.bin"   // 0x25dc through bl objc_msgSend_stret at 0x262c
    mov r0,#1
    ldr r3,[r7,#-148]
    cmp r3,r9
    ldreq r3,[r7,#-128]
    cmpeq r3,r9
    bne done
    sub ip,r7,#144
    ldm ip,{r1-r4}
    cmp r1,#0
    ldreq ip,=0x41e00000      // 28.0f
    cmpeq r2,ip
    bne done
    ldr ip,=0x44f00000        // 1920.0f by 1024.0f
    cmp r3,ip
    ldreq ip,=0x44800000
    cmpeq r4,ip
    moveq r0,#105
    beq done
    ldr ip,=0x44a00000        // 1280.0f by 664.0f
    cmp r3,ip
    ldreq ip,=0x44260000
    cmpeq r4,ip
    moveq r0,#106
done: ldr ip,=0x607c
    ldr pc,[ip]
.ltorg
.org 0x1890
.incbin "work-area-literals.bin"
text_end:
.org 0x43ac
names: .incbin "board-strings.bin"
root: .asciz "NSObject"
probe: .asciz "AreaObserver"
names_end:
.org 0x4dd4
.incbin "work-area-stub.bin"
.org 0x5078
.long 0,0
.org 0x6008
.long 0x54a4                   // UIHardware
.org 0x6050
.long 0x54cc                   // fullScreenApplicationContentRect
.org 0x6100
.long 0x8130,0x1000+root,0x1000+probe,0,1,4,0,0,0,0,0,0
.long 0x1000+root,0x1000+root,0x1000+probe,0,2,48,0,0,0,0,0,0
.long 0,0,1,0x8100
.long 7,16,0x1000+probe,0x8160
.long 0,0
.org 0x7000
symbols: .long stret-strings,0x01000001,0,raw-strings,0x02000001,0
indirect: .long 0,0,1
strings: .byte 0
stret: .asciz "_objc_msgSend_stret"
raw: .asciz "__exit"
end:
