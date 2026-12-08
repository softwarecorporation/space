/* The two providers under test stay unmodified. Route their OS imports into
 * this Linux test process; none of this adapter is linked into a guest. */
.section .test_system,"ax",@progbits
base: .ascii "SPDYLIB1"
.long 0, 5
.irp name,calloc,free,open,read,close
    .long key_\name-base, imp_\name-base
.endr
.irp name,calloc,free,open,read,close
key_\name: .asciz "_\name"
imp_\name: jmp \name
.endr
.org 4092
    .ascii "GCD2"

.section .test_objc,"ax",@progbits
.org 0xff0
    jmp fixture_send
.org 0xffc
    .long 0
.section .note.GNU-stack,"",@progbits
