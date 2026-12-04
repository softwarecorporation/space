// llvm-mc -triple=armv6-none-eabi -filetype=obj darwin-armv6-exit.S -o exit.o
// ld.lld -m armelf -Ttext=0 --oformat=binary exit.o -o darwin-armv6-exit.macho
.syntax unified
.arm
.text
image:
.long 0xfeedface, 12, 6, 2, 2, entry-commands, 1
commands:
.long 1, 124
.ascii "__TEXT"
.zero 10
.long 0x1000, 4096, 0, end-image, 5, 5, 1, 0
.ascii "__text"
.zero 10
.ascii "__TEXT"
.zero 10
.long 0x1000+entry-image, end-entry, entry-image, 2, 0, 0, 0x80000400, 0, 0
.long 5, 84, 1, 17
.zero 60
.long 0x1000+entry-image, 0
entry:
    mov r0, #33
    bl compute
    mov r0, #0
compute:
    add r0, r0, #12
    sub r0, r0, #3
    mov r12, #1
    svc #0x80
end:
