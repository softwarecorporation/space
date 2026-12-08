/* Test-only SPDYLIB1 import tables for the unmodified guest CF binary. */
.macro row name
    .long key_\name-base, imp_\name-base
.endm
.macro entry name, target
    key_\name: .asciz "_\name"
    imp_\name: jmp \target
.endm
.section test_system,"ax",@progbits
.set base, .
.ascii "SPDYLIB1"
.long 0, 6
row open
row read
row close
row __error
row malloc
row free
entry open, test_open
entry read, test_read
entry close, test_close
entry __error, __errno_location
entry malloc, malloc
entry free, free

.section test_objc,"ax",@progbits
objc_base:
.ascii "SPDYLIB1"
.long 0, 1, key_objc_msgSend-objc_base, imp_objc_msgSend-objc_base
entry objc_msgSend, test_string_message
.section .note.GNU-stack,"",@progbits
