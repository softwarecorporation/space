.syntax unified
.arch armv6
.arm
.text
/* Darwin A32: r0 = destination and return value, r1 = byte, r2 = count. */
    mov ip, r0
    cmp r2, #0
    bxeq lr
1:  strb r1, [ip], #1
    subs r2, r2, #1
    bne 1b
    bx lr
