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
trap sem_signal,33
trap sem_wait,36
trap sem_timedwait,38

// ARM address-space operations are owned by the interpreter's checked bus.
// These are internal veneers, not new Mach kernel traps.
.macro local name
.global mach_\name
mach_\name:
    svc #0x80
    bx lr
.endm
local ports_register
local ports_lookup
local vm_drop
local guard_page
local clock_delay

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
