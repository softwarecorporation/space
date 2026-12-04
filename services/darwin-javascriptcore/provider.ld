ENTRY(provider_header)
SECTIONS {
    . = 0x5000c000;
    .header : { KEEP(*(.provider)) }
    ASSERT(SIZEOF(.header) <= 4096, "export name or trampoline outside first page")
    . = ALIGN(4096);
    .text : { *(.text .text.*) }
    .rodata (READONLY) : { *(.rodata .rodata.*) KEEP(*(.license)) . = ALIGN(4096); }
    ASSERT(. <= 0x5004c000, "provider exceeds RX mapping")
    .state 0x60012000 (NOLOAD) : { *(.bss .bss.*) *(COMMON) }
    ASSERT(SIZEOF(.state) <= 256K, "provider exceeds private state mapping")
    .unexpected : { *(.data .data.* .got .got.* .igot.* .iplt .rela.*) }
    ASSERT(SIZEOF(.unexpected) == 0, "initialized writable data or dynamic linkage")
    /DISCARD/ : { *(.comment .note.* .eh_frame* .llvm_addrsig .note.GNU-stack) }
}
