ENTRY(provider_header)
MEMORY {
    code (rx) : ORIGIN = 0x5005e000, LENGTH = 256K
    state (rw) : ORIGIN = 0x60452000, LENGTH = 2M
}
SECTIONS {
    .header : {
        KEEP(*(.provider))
        . = 4088;
        LONG(ADDR(.rodata) + SIZEOF(.rodata) - ORIGIN(code))
        LONG(0x31524158) /* XAR1: independent archive handles */
    } >code
    .text ALIGN(4096) : { *(.text .text.*) } >code
    .rodata (READONLY) : {
        *(.rodata .rodata.*)
        KEEP(*(.license))
        . = ALIGN(4096);
    } >code
    .state (NOLOAD) : {
        *(.bss .bss.*) *(COMMON)
        . = ALIGN(16);
        heap_start = .;
    } >state
    heap_end = ORIGIN(state) + LENGTH(state);
    ASSERT(heap_start + 128K <= heap_end, "insufficient private parser heap")
    .unexpected : { *(.data .data.* .got .got.* .igot.* .iplt .rela.*) } >state
    ASSERT(SIZEOF(.unexpected) == 0, "unexpected initialized state or dynamic linkage")
    /DISCARD/ : { *(.comment .note.* .eh_frame* .llvm_addrsig) }
}
