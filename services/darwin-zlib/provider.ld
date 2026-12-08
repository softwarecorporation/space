ENTRY(provider_header)
MEMORY {
    code (rx) : ORIGIN = 0x5009e000, LENGTH = 64K
}
SECTIONS {
    .header : {
        KEEP(*(.provider))
        . = 4088;
        LONG(ADDR(.rodata) + SIZEOF(.rodata) - ORIGIN(code))
        LONG(0x314d5553) /* SUM1: immutable tables and caller-owned checksum state */
    } >code
    .text ALIGN(4096) : { *(.text .text.*) } >code
    .rodata (READONLY) : {
        *(.rodata .rodata.*)
        KEEP(*(.license))
        . = ALIGN(4096);
    } >code
    .unexpected : {
        *(.data .data.* .bss .bss.* COMMON .got .got.* .igot.* .iplt .rela.*)
    } >code
    ASSERT(SIZEOF(.unexpected) == 0, "unexpected writable state or dynamic linkage")
    /DISCARD/ : { *(.comment .note.* .eh_frame* .llvm_addrsig) }
}
