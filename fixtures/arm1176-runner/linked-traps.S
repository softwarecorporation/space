// Called by the x86_64 CPL3 translator, not by the ARM instruction engine.
// Carry indicates a BSD failure (e.g. an older Space kernel's ENOSYS), not a name.
.text
.globl _linked_call
_linked_call:
    movq %rdi,%rax
    movq %rsi,%rdi
    movq %rdx,%rsi
    syscall
    jnc 1f
    negq %rax
1:  ret

// Three arguments; a pointer, if any, belongs to the linked translator.
.globl _linked_call3
_linked_call3:
    movq %rdi,%rax
    movq %rsi,%rdi
    movq %rdx,%rsi
    movq %rcx,%rdx
    syscall
    jnc 1f
    negq %rax
1:  ret

.globl _linked_mach_message
_linked_mach_message:
    movq %rcx,%r10
    movl $0x100001f,%eax
    syscall
    jnc 1f
    negq %rax
1:  ret
