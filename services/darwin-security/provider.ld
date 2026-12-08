ENTRY(provider_header)
MEMORY { code (rx) : ORIGIN = provider_base, LENGTH = 64K }
SECTIONS {
    .header : { KEEP(*(.provider)) } >code
    ASSERT(SIZEOF(.header) <= 4096, "exports outside first page")
    .text ALIGN(4096) : { *(.text .text.*) } >code
    .rodata (READONLY) : {
        *(.rodata .rodata.*)
        KEEP(*(.license))
        . = ALIGN(4096);
    } >code
    PROVIDE(provider_image_size = ADDR(.rodata) + SIZEOF(.rodata) - ORIGIN(code));
    .unexpected : {
        *(.data .data.* .bss .bss.* COMMON .got .got.* .igot.* .iplt .rela.*)
    } >code
    ASSERT(SIZEOF(.unexpected) == 0, "unexpected writable state or dynamic linkage")
    /DISCARD/ : { *(.comment .note.* .eh_frame* .llvm_addrsig) }
}
