ENTRY(provider_header)
MEMORY { code (rx) : ORIGIN = 0x50123000, LENGTH = 256K }
/* Synchronous guest thread, above argv storage and below errno. */
space_objc_catch_top = 0x6000fff0;
SECTIONS {
    .header : {
        KEEP(*(.provider))
        . = 4088;
        LONG(image_end - ORIGIN(code))
        BYTE(0x55) BYTE(0x4e) BYTE(0x57) BYTE(0x32) /* UNW2 */
    } >code
    .text : { text_begin = .; *(.text .text.*) text_end = .; } >code
    .eh_frame (READONLY) : {
        frames_begin = .; KEEP(*(.eh_frame .eh_frame.*)) frames_end = .;
    } >code
    ASSERT(SIZEOF(.eh_frame) > 0, "missing provider call-frame information")
    .rodata (READONLY) : {
        *(.rodata .rodata.*) KEEP(*(.license)) . = ALIGN(4096); image_end = .;
    } >code
    .unexpected : { *(.data .data.* .bss .bss.* COMMON .got .got.* .igot.* .iplt .rela.*) } >code
    ASSERT(SIZEOF(.unexpected) == 0, "unexpected mutable state or dynamic linkage")
    /DISCARD/ : { *(.comment .note.* .llvm_addrsig) }
}
