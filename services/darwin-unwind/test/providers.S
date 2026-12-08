/* Test services at the guest header VAs. All language/EH entry points come
 * from the unmodified RX unwind.bin, not from the host Objective-C runtime. */
.macro header name, count
    .section .test_\name,"ax",@progbits
\name:
    .ascii "SPDYLIB1"
    .long 0, \count
.endm
.macro entry base, symbol, target
    .long name_\symbol - \base, jump_\symbol - \base
    .subsection 1
name_\symbol: .asciz "\symbol"
jump_\symbol: jmp \target
    .previous
.endm
header system, 5
entry system, _malloc, malloc
entry system, _free, free
entry system, _abort, abort
entry system, __dyld_find_unwind_sections, fixture_sections
entry system, ___error, fixture_errno
.section .test_tag,"a",@progbits
    .ascii "GCD2"
header objc, 1
entry objc, _objc_msgSend, fixture_ownership
.section .note.GNU-stack,"",@progbits
