#include "live-layout.h"
.syntax unified
.arm
.text
// Darwin A32: int putchar(int). Keep one guest byte alive across write(1,p,1).
    mov r1,#1
    // Internal formatter entry: r1 is stdout or stderr.
    push {r0,r1}
    mov r0,r1
    mov r1,sp
    mov r2,#1
    mov ip,#4
.global putchar_write_svc
putchar_write_svc:
    svc #0x80
    bcs error
    cmp r0,#1
    ldrbeq r0,[sp]
    beq done
    mov r0,#5              // EIO: no byte written
error:
    ldr r1,=ARM_ERRNO
    str r0,[r1]
    mvn r0,#0              // EOF
done:
    add sp,sp,#8
    bx lr
