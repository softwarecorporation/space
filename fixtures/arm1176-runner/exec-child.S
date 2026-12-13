// A different ARM image at the same preferred __TEXT VA as the calling app.
.syntax unified
.arm
.text
#include "macho-macros.inc"
image:
.long 0xfeedface,12,6,2,9,entry-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,1,0x1000,4096,0,4096,7,5
section __text,__TEXT,0x1000+entry-image,text_end-entry,entry-image,0x80000400
segment __DATA,3,0x2000,16384,4096,4096,7,3
section __nl_symbol_ptr,__DATA,0x2000,16,4096,6
section __bss,__DATA,0x3000,4096,0,1
section __common,__DATA,0x4000,4,0,1
segment __LINKEDIT,0,0x6000,4096,8192,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
dylib:
.long 12,symcmd-dylib,24,0,0x10000,0x10000
.asciz "/usr/lib/libSystem.B.dylib"
.balign 4
symcmd:
.long 2,24,symbols-image,4,strings-image,end-strings
.long 11,80,0,0,0,0,0,4,0,0,0,0,0,0,indirect-image,4,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x1000+entry-image,0
entry:
#ifdef GUEST_SHELL
    bl shell
    mov r1,#0x2000
    ldr pc,[r1]
.org 1024
shell:
.incbin "shell.text"
#else
    mov r4,#0x2000
    mov r7,#0x3000
    mov r8,#0x4000
    ldr r0,[r7]
    cmp r0,#0
    bne fail
    str r4,[r7]
    ldr r0,[r8]
    cmp r0,#0                  // common and bss must not alias
    bne fail
    str r8,[r8]
    ldr r5,[r4,#12]
    ldr r0,[r5]
    cmp r0,#0                  // fresh errno
    bne fail
    ldr r0,[sp]
    cmp r0,#4
    bne fail
    ldr r0,[sp,#16]            // argv[3], spilled for execlp
    ldrb r6,[r0]
    ldr r1,[sp,#20]            // argv terminator
    cmp r1,#0
    bne fail
    ldr r1,[sp,#24]            // empty env or one copy of the final X=1 word
    cmp r6,#'X'
    bne check_null
    cmp r1,#0
    beq fail
compare_env:
    ldrb r2,[r0],#1
    ldrb r3,[r1],#1
    cmp r2,r3
    bne fail
    cmp r2,#0
    bne compare_env
    ldr r1,[sp,#28]
check_null:
    cmp r1,#0
    bne fail
    mov r0,#9216               // 18,432 steps; exec must not refill the turn
1:  subs r0,r0,#1
    bne 1b
    sub sp,sp,#8
    mov r0,#2                  // closed stderr stays closed
    mov r1,sp
    mov r2,#1
    ldr ip,[r4,#8]
    blx ip
    cmn r0,#1
    bne fail
    mov r0,#6                  // CLOEXEC writer gone, dup2 alias on stdout survives
    mov r1,sp
    mov r2,#1
    ldr ip,[r4,#8]
    blx ip
    cmn r0,#1
    bne fail
    mov r0,#0                  // inherited pipe or PTY slave
    mov r1,sp
    mov r2,#1
    ldr ip,[r4,#4]
    blx ip
    cmp r0,#1
    bne fail
    ldrb r0,[sp]
    add r0,r0,#1
    strb r0,[sp]
    strb r6,[sp,#1]
    mov r0,#1
    mov r1,sp
    mov r2,#2
    ldr ip,[r4,#8]
    blx ip
    cmp r0,#2
    bne fail
    cmp r6,#'X'
    bne done
    mov r0,#0                  // wait for the parent to close the last writer
    mov r1,sp
    mov r2,#1
    ldr ip,[r4,#4]
    blx ip
    cmp r0,#0
    bne fail
done:
    ldr r0,[r7]
    cmp r0,r4
    bne fail
    ldr r0,[r8]
    cmp r0,r8
    bne fail
    mov r0,#37
    ldr pc,[r4]
fail:
    mov r0,#1
    ldr pc,[r4]
#endif
text_end:
.org 4096
.org 8192
symbols:
.irp name,raw,read,write,extra
    .long \name-strings,0x01000001,0
.endr
indirect: .long 0,1,2,3
strings: .byte 0
raw: .asciz "__exit"
read: .asciz "_read"
write: .asciz "_write"
extra:
#ifdef GUEST_SHELL
.asciz "_ioctl"
#else
.asciz "_errno"
#endif
end:
