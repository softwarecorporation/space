/* Only the Space context selector and heap are adapted to Linux. */
.section .test_system,"ax",@progbits
base: .ascii "SPDYLIB1"
.long 0, 2, error_name-base, errno_slot-base, calloc_name-base, allocate-base
error_name: .asciz "___error"
errno_slot: jmp fixture_errno
calloc_name: .asciz "_calloc"
allocate: jmp calloc
.org 4092
    .ascii "GCD2"
.section .note.GNU-stack,"",@progbits
