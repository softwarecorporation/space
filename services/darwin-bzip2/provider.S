.section .provider,"ax",@progbits
.globl provider_header
provider_header:
    .ascii "SPDYLIB1"
    .long 0, (exports_end - exports) / 8
exports:
.macro export name
    .long name_\name - provider_header, entry_\name - provider_header
    .subsection 1
name_\name:
    .asciz "_\name"
entry_\name:
    jmp \name
    .previous
.endm
    export BZ2_bzReadOpen
    export BZ2_bzRead
    export BZ2_bzReadClose
exports_end:
.section .license,"a",@progbits
.incbin "LICENSE"
.byte 0
.section .note.GNU-stack,"",@progbits
