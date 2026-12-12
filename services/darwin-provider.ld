OUTPUT_FORMAT(binary)
PROVIDE(provider_limit = 4096);
SECTIONS {
    .header provider_base : {
        *(.provider)
    }
    body_file_address = DEFINED(provider_body) ? ALIGN(4096) : .;
    .body (DEFINED(provider_body) ? provider_body : body_file_address) : AT(body_file_address) {
        *(.string_exports)
        *(.text*) *(.rodata*)
        . = DEFINED(provider_tag) ? ABSOLUTE(provider_tag) : .;
        *(.provider_tag)
        . = ALIGN(4096);
    }
    ASSERT(SIZEOF(.header) <= 4096, "provider ABI outside first page")
    provider_image_size = LOADADDR(.body) + SIZEOF(.body) - provider_base;
    ASSERT(provider_image_size <= provider_limit, "provider exceeds reserved RX pages")
    .unexpected : { *(.data*) *(.bss*) *(COMMON) *(.got*) }
    ASSERT(SIZEOF(.unexpected) == 0, "provider state belongs in guest-private storage")
    /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) *(.llvm_addrsig) }
}
