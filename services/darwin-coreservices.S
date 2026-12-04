.section .provider,"a",@progbits
header:
    .ascii "SPDYLIB1"
    .long 0, 1
    .long name - header, UCKeyTranslate - header
name:
    .asciz "_UCKeyTranslate"
.section .note.GNU-stack,"",@progbits
