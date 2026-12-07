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
    .asciz "__Unwind_\name"
entry_\name:
    jmp _Unwind_\name
    .previous
.endm
    export RaiseException
    export Resume
    export GetIP
    export SetIP
    export SetGR
    export GetRegionStart
    export GetLanguageSpecificData
exports_end:
.section .license,"a",@progbits
.incbin "LICENSE.TXT"
.byte 0
.section .note.GNU-stack,"",@progbits
