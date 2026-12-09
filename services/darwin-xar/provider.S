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
    export xar_open
    export xar_close
    export xar_iter_new
    export xar_iter_free
    export xar_file_first
    export xar_file_next
    export xar_get_path
    export xar_prop_get
    export xar_subdoc_first
    export xar_subdoc_next
    export xar_subdoc_name
    export xar_subdoc_prop_get
    export xar_extract_tofile
exports_end:

.section .license,"a",@progbits
.incbin "expat/expat/COPYING"
.byte 0
.incbin "zlib/LICENSE"
.byte 0
.asciz "SHA-1 implementation: Copyright The Mbed TLS Contributors; used under Apache-2.0."
.incbin "mbedtls/LICENSE"
.byte 0
.section .note.GNU-stack,"",@progbits
