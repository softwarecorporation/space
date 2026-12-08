.section .provider,"ax",@progbits
.globl provider_header
provider_header:
    .ascii "SPDYLIB1"
    .long 0, 1
    .long name - provider_header, entry - provider_header
name:
    .asciz "_space_xml_parse_v2"
entry:
    jmp space_xml_parse_v2
    .org 4084
    .ascii "XMW1"
    .long image_size
    .ascii "XML2"

.section .license,"a",@progbits
.incbin "expat/COPYING"
.byte 0
.section .note.GNU-stack,"",@progbits
