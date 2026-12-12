/* Separate process image. Real initApplication instructions through its
 * self+12 store; a local observer inspects the result instead of launching. */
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
section __picsymbolstub4,__TEXT,0x5dc4,32,0x4dc4,8,0,16
segment __DATA,2,0x6000,4096,0x5000,4096,7,3
section __la_symbol_ptr,__DATA,0x6074,8,0x5074,7,2
section __nl_symbol_ptr,__DATA,0x607c,12,0x507c,6,4
segment __OBJC,7,0x8000,4096,0x6000,4096,7,3
.macro ob name,va,len,type=0
section \name,__OBJC,\va,\len,\va-0x2000,0x10000000+\type
.endm
ob __cls_refs,0x8008,8,5
ob __message_refs,0x8044,32,5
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
.long 2,24,symbols-image,5,strings-image,end-strings
.long 11,80,0,0,0,0,0,5,0,0,0,0,0,0,indirect-image,7,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x2400,0
end_cmds:
.org 0x1400
entry:
    ldr r10,[sp,#8]
    ldrb r10,[r10]
    sub sp,sp,#16              // stand-in receiver for the original self+12 store
    mov r0,sp
#ifdef DIRECT_WINDOW
    adr r9,observe_original
    b prefix
#else
    cmp r10,#'g'
    beq prefix
    cmp r10,#'f'
    beq prefix
    mov r0,#0
    b inspect
#endif
.org 0x15dc
prefix: .incbin "window-prefix.bin"
#ifdef DIRECT_WINDOW
    .incbin "window-receiver.bin" // keep 0x25dc..0x26f7 byte-for-byte contiguous
#else
    b observe_original
#endif
order_sends: .incbin "window-sends.bin" // 0x26a8..0x26f7, through _setHidden:NO
    bx r9
return_to_c:
    add sp,sp,#96
    pop {r6,r7,r9,pc}
observe_original:
    ldr r3,[r7,#-20]
    ldr r0,[r3,#12]
inspect:
    mov r1,r10
    ldr r2,=0x800c
    ldr r2,[r2]
    ldr r3,=0x6078
    ldr r3,[r3]
    bl observer
    ldr ip,=0x607c
    ldr pc,[ip]
.ltorg
.org 0x1780
order_sequence:
    push {r6,r7,r9,lr}
    adr r9,return_to_c
    sub sp,sp,#96
    add r7,sp,#88
    mov r3,sp
    str r0,[r3,#12]            // fixture sender's _window
    str r3,[r7,#-20]           // self in the release's stack frame
    mov r6,#0
    b order_sends
.org 0x1890
.incbin "window-literals.bin"
.org 0x1c00
observer: .incbin "observer.bin"
text_end:
.org 0x43ac
names: .incbin "board-strings.bin"
root: .asciz "NSObject"
probe: .asciz "WindowObserver"
names_end:
.org 0x4dc4
.incbin "stub.bin"
.incbin "work-area-stub.bin"
.org 0x5074
.long 0,0,0,0,0
.org 0x6008
.long 0x54a4,0x5498
.org 0x6044
.incbin "window-selectors.bin"
.org 0x6100
.long 0x8130,0x1000+root,0x1000+probe,0,1,4,0,0,0,0,0,0
.long 0x1000+root,0x1000+root,0x1000+probe,0,2,48,0,0,0,0,0,0
.long 0,0,1,0x8100
.long 7,16,0x1000+probe,0x8160
.long 0,0
.org 0x7000
symbols: .long msg-strings,0x01000001,0,stret-strings,0x01000001,0,raw-strings,0x02000001,0
.long fork_fn-strings,0x02000001,0,wait_fn-strings,0x02000001,0
indirect: .long 0,1,0,1,2,3,4
strings: .byte 0
msg: .asciz "_objc_msgSend"
stret: .asciz "_objc_msgSend_stret"
raw: .asciz "__exit"
fork_fn: .asciz "_fork"
wait_fn: .asciz "_wait"
end:
