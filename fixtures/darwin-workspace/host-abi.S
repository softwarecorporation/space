/* Read-only activation flags and the host stand-in for objc_msgSend. */
.section .test_activation,"a",@progbits
.org 0xff8
    .long 1 << 2       /* Foundation selected */
.org 0x1ffc
    .ascii "GCD2"      /* libSystem's worker-page tag */

.section .test_objc,"ax",@progbits
.org 0xff0
    jmp fixture_send
.org 0xffc
    .long 2 | 128      /* class singletons and ObjC sends */
.section .note.GNU-stack,"",@progbits
