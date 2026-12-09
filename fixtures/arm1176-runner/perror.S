.syntax unified
.arm
.text
// Count the terminator under the guest's ordinary instruction and bus limits.
    mov r1,#0
    cmp r0,#0
    beq 2f
1:  ldrb r2,[r0,r1]
    add r1,r1,#1
    cmp r2,#0
    bne 1b
.global perror_svc
perror_svc:
2:  svc #0x80
    bx lr
