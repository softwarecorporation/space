/* SPDYLIB1 contains page-relative offsets, not ELF or Mach-O pointers. */
.section .provider,"a",@progbits
header:
    .ascii "SPDYLIB1"
    .long 0, (exports_end - exports) / 8
exports:
.macro export name
    .long label_\name - header, \name - header
    .pushsection .rodata.names,"a",@progbits
label_\name:
    .asciz "_\name"
    .popsection
.endm
    export CreateEvent
    export RetainEvent
    export ReleaseEvent
    export GetEventClass
    export GetEventKind
    export SetEventParameter
    export GetEventParameter
    export CopySymbolicHotKeys
exports_end:
    .ascii "EVT2"   /* EVT1 events plus a CF-owned shortcut snapshot. */
.section .note.GNU-stack,"",@progbits
