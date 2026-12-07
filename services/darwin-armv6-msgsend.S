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
    push {r4-r8, lr}
    ldr r4, [r0]                @ isa
    ldr r4, [r4, #28]           @ objc_class.methodLists before realization
    cmp r4, #0
    beq .Lmiss
    ldr r5, [r4, #4]            @ objc_method_list.method_count
    add r4, r4, #8
.Lnext:
    cmp r5, #0
    ble .Lmiss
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
    pop {r4-r8, lr}
    bx r12
.Ladvance:
    add r4, r4, #12
    sub r5, r5, #1
    b .Lnext
.Lmiss:
    udf #0                      @ no guessed superclass, forwarding or result
.size objc_msgSend, .-objc_msgSend
