// Call through a libSystem lazy stub and print the two full ARM words: result, errno.
.syntax unified
.arm
.text
#include "macho-macros.inc"
image:
.long 0xfeedface,12,6,2,9,code-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,2,0x1000,4096,0,4096,7,5
section __text,__TEXT,0x1000+code-image,stub-code,code-image,0x80000400
section __symbol_stub4,__TEXT,0x1000+stub-image,12,stub-image,8,0,12
segment __DATA,3,0x2000,4096,4096,4096,7,3
section __la_symbol_ptr,__DATA,0x2000,4,4096,7,1
section __nl_symbol_ptr,__DATA,0x2004,16,4100,6,2
section __data,__DATA,0x2014,2,4116,0
segment __LINKEDIT,0,0x3000,4096,8192,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
dylib:
.long 12,symcmd-dylib,24,0,0x10000,0x10000
.asciz "/usr/lib/libSystem.B.dylib"
.balign 4
symcmd:
.long 2,24,symbols-image,5,strings-image,end-strings
.long 11,80,0,0,0,0,0,5,0,0,0,0,0,0,indirect-image,6,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x1000+code-image,0
code:
    mov r6,#0x2000
    ldr r7,[r6,#8]  // errno cell
    ldr r8,[r6,#12] // putchar
    ldr r3,[r6,#16]
    blx r3
    cmp r0,r7
    movne r0,#1
    ldrne pc,[r6,#4]
    mov r1,#73
    str r1,[r0]
    ldr r1,[sp]
    cmp r1,#1
    adreq r0,spaced
    ldrne r0,[sp,#8] // argv[1]
    cmp r1,#3
    bne call
    ldr r1,[sp,#12]
    ldrb r1,[r1]
    cmp r1,#'e' // edge: final mapped byte comes from argv[1]
    moveq r1,r0
    ldrbeq r1,[r1]
    addeq r0,r6,#20
    strbeq r1,[r0,#1]
    movne r0,#0 // nil
call:
    bl stub
    ldr r7,[r7]
    bl hex
    mov r0,#32
    blx r8
    mov r0,r7
    bl hex
    mov r0,#10
    blx r8
    mov r0,#0
    ldr pc,[r6,#4]
hex:
    push {r4,r5,r9,lr}
    mov r4,r0
    mov r5,#8
1:  mov r0,r4,lsr #28
    cmp r0,#10
    addlo r0,r0,#48
    addhs r0,r0,#87
    blx r8
    lsl r4,r4,#4
    subs r5,r5,#1
    bne 1b
    pop {r4,r5,r9,pc}
spaced: .byte 32,9,10,11,12,13
    .asciz "-00073!9"
.balign 4
stub:
    ldr ip,[pc,#0]
    ldr pc,[ip]
    .long 0x2000
.org 4096
.zero 20
.ascii "4x"
.org 8192
symbols:
.long decname-strings,0x01010001,0,raw-strings,0x01000001,0
.long err-strings,0x01000001,0,out-strings,0x01000001,0
.long accessor-strings,0x01000001,0
indirect: .long 0,0,1,2,3,4
strings: .byte 0
decname: .asciz "_atoi"
raw: .asciz "__exit"
err: .asciz "_errno"
out: .asciz "_putchar"
accessor: .asciz "___error"
end:
