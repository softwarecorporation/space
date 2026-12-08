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
    mov r11, #17                @ 16 metaclasses plus root class
.Llist:
    ldr r4, [r10, #28]          @ direct on-disk list or connected single list
    cmp r4, #0
    beq .Lsuper
    ldr r5, [r4, #4]            @ objc_method_list.method_count
    add r4, r4, #8
.Lnext:
    cmp r5, #0
    ble .Lsuper
    ldr r6, [r4]                @ objc_method.method_name, a guest C string
    mov r7, r1
.Lcompare:
    ldrb r12, [r6], #1
    ldrb r8, [r7], #1
    cmp r12, r8
    bne .Ladvance
    cmp r12, #0
    bne .Lcompare
    ldr r12, [r4, #8]           @ objc_method.method_imp (ARM or Thumb)
    pop {r4-r8, r10, r11, lr}
    bx r12
.Ladvance:
    add r4, r4, #12
    sub r5, r5, #1
    b .Lnext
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
