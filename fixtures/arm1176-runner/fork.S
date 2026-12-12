.syntax unified
.arm
.text
    svc #0x80
    // Only a resumed parent receives a handler in r1. Preserve the return
    // value of fork, forkpty, write or close across that guest callback.
    cmp r1,#1
    bxls lr
    push {r0,lr}
    mov r0,#20
    blx r1
    pop {r0,pc}
