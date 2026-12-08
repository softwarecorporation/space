bits 64
section .provider progbits alloc exec nowrite align=16
global provider_header
provider_header: db 'SPDYLIB1'
dd 0, 3
dd init_name-$$, init-$$, update_name-$$, update-$$, final_name-$$, final-$$
%macro function 2
    extern %2
    %1_name: db '_', %str(%2), 0
    %1: jmp %2
%endmacro
function init, CC_SHA1_Init
function update, CC_SHA1_Update
function final, CC_SHA1_Final

extern provider_image_size
times 4088-($-$$) db 0
dd provider_image_size
db 'SUM1'

section .license progbits alloc noexec nowrite
incbin 'mbedtls/LICENSE'
section .note.GNU-stack noalloc noexec nowrite progbits
