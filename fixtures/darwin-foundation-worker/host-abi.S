/* The two providers under test stay unmodified. Route their OS imports into
 * this Linux test process; none of this adapter is linked into a guest. */
.section .test_system,"ax",@progbits
base: .ascii "SPDYLIB1"
.long 0, 9
.irp name,calloc,free,open,read,close,malloc,pipe,write,__error
    .long key_\name-base, imp_\name-base
.endr
.irp name,calloc,free,open,read,close,malloc,pipe
key_\name: .asciz "_\name"
imp_\name: jmp \name
.endr
key_write: .asciz "_write"
imp_write: jmp fixture_write
key___error: .asciz "___error"
imp___error: jmp fixture_errno
.org 4092
    .ascii "GCD2"

.section .test_objc,"ax",@progbits
objc: .ascii "SPDYLIB1"
.long 0, 1, getclass_key-objc, getclass-objc
getclass_key: .asciz "_object_getClass"
getclass: mov %rdi, %rax
    ret
.org 0xfe0
    jmp fixture_types
.org 0xff0
    jmp fixture_send
.org 0xffc
    .long 128
.section .note.GNU-stack,"",@progbits
