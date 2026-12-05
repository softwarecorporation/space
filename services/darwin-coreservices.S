.section .provider,"a",@progbits
header:
    .ascii "SPDYLIB1"
    .long 0, 2
    .long name - header, UCKeyTranslate - header
    .long path_ref - header, FSPathMakeRef - header
name:
    .asciz "_UCKeyTranslate"
path_ref:
    .asciz "_FSPathMakeRef"
.section .note.GNU-stack,"",@progbits
