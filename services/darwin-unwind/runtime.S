/* The freestanding engine uses no libc. Preserve the SysV return value. */
.text
.globl memcpy
memcpy:
    mov %rdi, %rax
    mov %rdx, %rcx
    rep movsb
    ret
.globl memset
memset:
    mov %rdi, %r8
    mov %esi, %eax
    mov %rdx, %rcx
    rep stosb
    mov %r8, %rax
    ret
.globl abort
abort:
    ud2
.section .note.GNU-stack,"",@progbits
