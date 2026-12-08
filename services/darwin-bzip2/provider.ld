ENTRY(provider_header)
SECTIONS {
    . = 0x5004e000;
    .header : {
        KEEP(*(.provider))
        . = 4088;
        LONG(ADDR(.rodata) + SIZEOF(.rodata) - ADDR(.header))
        LONG(0x31525a42) /* BZR1: synchronized two-reader workspace */
    }
    . = ALIGN(4096);
    .text : { *(.text .text.*) }
    .rodata (READONLY) : {
        *(.rodata .rodata.*)
        /* Upstream lookup tables are never written by the decompressor. */
        *(.data.BZ2_crc32Table .data.BZ2_rNums)
        KEEP(*(.license))
        . = ALIGN(4096);
    }
    ASSERT(. <= 0x5005e000, "provider exceeds 64 KiB RX mapping")
    .state 0x60052000 (NOLOAD) : { *(.bss .bss.*) *(COMMON) }
    ASSERT(SIZEOF(.state) <= 4M, "provider exceeds private 4 MiB RW mapping")
    .unexpected : { *(.data .data.* .got .got.* .igot.* .iplt .rela.*) }
    ASSERT(SIZEOF(.unexpected) == 0, "unexpected writable data or dynamic linkage")
    /DISCARD/ : { *(.comment .note.* .eh_frame* .llvm_addrsig) }
}
