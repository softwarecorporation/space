#include "live-layout.h"
.syntax unified
.arm
.text
.macro trap name, number
.global mach_\name
mach_\name:
    mvn ip,#(\number-1)
    svc #0x80
    bx lr
.endm
trap task,28
trap host,29
trap reply,26
trap thread,27
trap pid,46

.global mach_pthread_self
mach_pthread_self:
    mov r0,r9
    bx lr
.global mach_install_self
mach_install_self:
    mov r9,r0
    bx lr

.global mach_message
mach_message:
    mov ip,sp
    push {r4-r6,r8}
    ldm ip,{r4-r6}
    mvn ip,#30
.global mach_message_svc
mach_message_svc:
    svc #0x80
    pop {r4-r6,r8}
    bx lr
