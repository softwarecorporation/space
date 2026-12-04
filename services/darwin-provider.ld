OUTPUT_FORMAT(binary)
SECTIONS {
    .page provider_base : { *(.provider) *(.text*) *(.rodata*) . = 4095; BYTE(0) }
    .unexpected : { *(.data*) *(.bss*) *(COMMON) *(.got*) }
    ASSERT(SIZEOF(.unexpected) == 0, "provider state belongs in guest-private storage")
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.llvm_addrsig) }
}
