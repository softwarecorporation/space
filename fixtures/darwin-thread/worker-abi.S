/* Test adapters only. NSThread and dictionary methods come from foundation.bin. */
.section .test_system,"ax",@progbits
base:
    .ascii "SPDYLIB1"
    .long 0, 3, err-base, error_slot-base, alloc-base, allocate-base, drop-base, deallocate-base
err: .asciz "___error"
alloc: .asciz "_calloc"
drop: .asciz "_free"
error_slot: jmp fixture_errno
allocate: jmp calloc
deallocate: jmp free
.org 4092
    .ascii "GCD2"

.section .test_objc,"ax",@progbits
.org 0xff0
    jmp fixture_send
.org 0xffc
    .long 0  /* NSString byte equality; no class-reflection trampoline */
.section .note.GNU-stack,"",@progbits
