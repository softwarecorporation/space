ENTRY(provider_header)
MEMORY {
    code (rx) : ORIGIN = 0x50100000, LENGTH = 128K
    state (rw) : ORIGIN = 0x60652000, LENGTH = 256K
}
SECTIONS {
    .header : { KEEP(*(.provider)) } >code
    ASSERT(SIZEOF(.header) == 4096, "expected XML1 header page")
    .text : { *(.text .text.*) } >code
    .rodata (READONLY) : {
        *(.rodata .rodata.*)
        KEEP(*(.license))
        . = ALIGN(4096);
    } >code
    image_size = . - ORIGIN(code);
    heap_start = ORIGIN(state);
    heap_end = heap_start + LENGTH(state);
    .unexpected : { *(.data .data.* .bss .bss.* COMMON .got .got.* .igot.* .iplt .rela.*) } >state
    ASSERT(SIZEOF(.unexpected) == 0, "unexpected static state or dynamic linkage")
    /DISCARD/ : { *(.comment .note.* .eh_frame* .llvm_addrsig) }
}
