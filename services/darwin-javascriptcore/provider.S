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
    export JSGlobalContextCreate
    export JSGlobalContextRelease
    export JSStringCreateWithUTF8CString
    export JSStringRelease
    export JSEvaluateScript
    export JSValueToNumber
    export JSValueIsNumber
    .long ctx_export-provider_header, ctx_class-provider_header
    .long ctx_meta_export-provider_header, ctx_meta-provider_header
    .long val_export-provider_header, val_class-provider_header
    .long val_meta_export-provider_header, val_meta-provider_header
exports_end:

#include "objc.inc"

.section .license,"a",@progbits
.incbin "LICENSE"
.incbin "source-notices"
.byte 0
.section .note.GNU-stack,"",@progbits
