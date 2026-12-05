OUTPUT_FORMAT(binary)
PROVIDE(provider_limit = 4096);
SECTIONS {
    .page provider_base : {
        *(.provider)
        provider_abi_end = .;
        *(.text*) *(.rodata*)
        . = ALIGN(4096);
    }
    ASSERT(provider_abi_end - ADDR(.page) <= 4096, "provider ABI outside first page")
    ASSERT(SIZEOF(.page) <= provider_limit, "provider exceeds reserved RX pages")
    .unexpected : { *(.data*) *(.bss*) *(COMMON) *(.got*) }
    ASSERT(SIZEOF(.unexpected) == 0, "provider state belongs in guest-private storage")
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.llvm_addrsig) }
}
