/* Legacy, 32-bit Objective-C instance dispatch for a single on-disk method list.
 * r0=self, r1=selector, r2/r3 and stack=arguments. Tail dispatch keeps lr and
 * the caller's stack intact; no host callbacks or application-specific IMPs.
 */
.syntax unified
.arch armv6
.arm
.text
.global objc_msgSend
.type objc_msgSend,%function
objc_msgSend:
    cmp r0, #0
    moveq r1, #0
    bxeq lr
    push {r4-r8, r10, r11, lr}
    ldr r10, [r0]               @ isa; keep receiver and arguments intact
.Llookup:
    mov lr, r1                  @ return address is already saved
.Lsearch:
    mov r11, #20                @ 16 image metaclasses, UIApplication/UIResponder/NSObject, root class
    ldrb r8, [lr]               @ most rejected selectors differ in their first byte
.Llist:
    ldr r4, [r10, #28]          @ direct on-disk list or connected single list
    cmp r4, #0
    beq .Lsuper
    ldr r5, [r4, #4]            @ objc_method_list.method_count
    add r4, r4, #8
    cmp r5, #0
    ble .Lsuper
.Lnext:
    ldr r6, [r4], #12           @ method_name; advance to next objc_method
    ldrb r12, [r6], #1
    cmp r12, r8
    bne .Ladvance
    cmp r12, #0
    beq .Lfound
    add r7, lr, #1
.Lcompare:
    ldrb r12, [r6], #1
    ldrb r8, [r7], #1
    cmp r12, r8
    bne .Lreload
    cmp r12, #0
    bne .Lcompare
.Lfound:
    ldr r12, [r4, #-4]          @ preceding objc_method.method_imp (ARM or Thumb)
    pop {r4-r8, r10, r11, lr}
    bx r12
.Lreload:
    ldrb r8, [lr]
.Ladvance:
    subs r5, r5, #1
    bne .Lnext
.Lsuper:
    ldr r12, [r10, #16]
    tst r12, #0x4000            @ loader attached a single method list
    beq .Lmiss                  @ unconnected record: super is a name, not a Class
    ldr r10, [r10, #4]
    cmp r10, #0
    beq .Lmiss
    subs r11, r11, #1
    bne .Llist
.Lmiss:
    udf #0                      @ no forwarding or guessed result
.size objc_msgSend, .-objc_msgSend

.global objc_msgSendSuper
.type objc_msgSendSuper,%function
objc_msgSendSuper:
    push {r4-r8, r10, r11, lr}
    ldr r10, [r0, #4]           @ objc_super.super_class is the first class to search
    ldr r0, [r0]                @ the IMP receives the original receiver
    b .Llookup
.size objc_msgSendSuper, .-objc_msgSendSuper

/* A structure result occupies r0. Receiver, selector and the first explicit
 * argument shift to r1-r3; additional arguments remain on the caller's stack. */
.global objc_msgSend_stret
.type objc_msgSend_stret,%function
objc_msgSend_stret:
    cmp r1, #0
    bxeq lr
    push {r4-r8, r10, r11, lr}
    ldr r10, [r1]
    mov lr, r2
    b .Lsearch
.size objc_msgSend_stret, .-objc_msgSend_stret

.global objc_msgSendSuper_stret
.type objc_msgSendSuper_stret,%function
objc_msgSendSuper_stret:
    push {r4-r8, r10, r11, lr}
    ldr r10, [r1, #4]
    ldr r1, [r1]
    mov lr, r2
    b .Lsearch
.size objc_msgSendSuper_stret, .-objc_msgSendSuper_stret
