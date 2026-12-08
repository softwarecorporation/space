.syntax unified
.arm
.text
#include "macho-macros.inc"
image:
.long 0xfeedface,12,6,2,11,cmd_end-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,3,0x1000,0x5000,0,0x5000,7,5
section __text,__TEXT,0x2400,text_end-entry,0x1400,0x80000400
section __cstring,__TEXT,0x5500,strings_end-names,0x4500,2
section __picsymbolstub4,__TEXT,0x5dc4,16,0x4dc4,8,0,16
segment __DATA,2,0x6000,4096,0x5000,4096,7,3
section __la_symbol_ptr,__DATA,0x6074,4,0x5074,7,1
section __nl_symbol_ptr,__DATA,0x6078,4,0x5078,6,2
segment __OBJC,8,0x8000,4096,0x6000,4096,7,3
.macro obsec name, begin, end, typ=0
section \name,__OBJC,0x8000+\begin-refs,\end-\begin,0x6000+\begin-refs,0x10000000+\typ
.endm
obsec __cls_refs,refs,refs_end,5
obsec __message_refs,sels,sels_end,5
obsec __class,cls,meta
obsec __meta_class,meta,methods
obsec __cls_meth,methods,syms
obsec __symbols,syms,mods
obsec __module_info,mods,info
obsec __image_info,info,info_end
segment __LINKEDIT,0,0x9000,4096,0x7000,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
.macro library path
1: .long 12,2f-1b,24,0,0x10000,0x10000
.asciz "\path"
.zero (1b-.) & 3
2:
.endm
library /usr/lib/libobjc.A.dylib
library /usr/lib/libSystem.B.dylib
.long 2,24,symbols-image,2,strings-image,end-strings
.long 11,80,0,0,0,0,0,2,0,0,0,0,0,0,indirect-image,3,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x2400,0
cmd_end:
.org 0x1400
entry:
    mov r7,sp
    sub sp,sp,#32
    b callsite
implementation:
.incbin "class-imp.text"
.org 0x1580
callsite:
    .incbin "send.bin"         // 0x2580..0x259b, through mov r2,r0
    b observe
.org 0x15d4
.incbin "literals.bin"
observe:
    ldr r3,=0x8000+child-refs
    cmp r2,r3                  // result is the class, not its name or metaclass
    movne r0,#1
    bne done
    ldr r4,[r2]
    ldr r5,[r4,#4]
    ldr r6,[r2,#4]
    ldr r1,[r6]
    cmp r5,r1                  // child's meta.super == root.isa
    ldreq r1,[r5]
    cmpeq r1,r5                // root metaclass is its own isa
    ldreq r1,[r5,#4]
    cmpeq r1,r6                // root metaclass.super == root class
    moveq r0,#93
    movne r0,#2
done:
    ldr ip,=0x6078
    ldr pc,[ip]
.ltorg
text_end:
.org 0x4500
names: rootname: .asciz "CheckRoot"
childname: .asciz "CheckChild"
selector: .asciz "class"
types: .asciz "#8@0:4"
external: .asciz "UnavailableParent"
empty: .byte 0
strings_end:
.org 0x4dc4
.incbin "stub.bin"
.org 0x5074
.long 0,0
.org 0x6000
.macro str name
.long 0x5500+\name-names
.endm
refs: str rootname
str childname
refs_end:
.org 0x604c
sels: str selector
sels_end:
cls: .long 0x8000+meta-refs,0
str rootname
.long 0,1,4,0,0,0,0,0,0
child: .long 0x8000+meta-refs+48
str rootname
str childname
.long 0,1,4,0,0,0,0,0,0
meta: str rootname
.long 0
str rootname
.long 0,2,48,0,0x8000+methods-refs,0,0,0,0
str rootname
str rootname
str childname
.long 0,2,48,0,0,0,0,0,0
methods: .long 0,1
str selector
str types
.long 0x2400+implementation-entry
syms: .long 0,0,2,0x8000+cls-refs,0x8000+child-refs
mods: .long 7,16
str empty
.long 0x8000+syms-refs
info: .long 0,0
info_end:
.org 0x7000
symbols: .long sendname-strings,0x01010001,0
.long exitname-strings,0x02000001,0
indirect: .long 0,0,1
strings: .byte 0
sendname: .asciz "_objc_msgSend"
exitname: .asciz "__exit"
end:
