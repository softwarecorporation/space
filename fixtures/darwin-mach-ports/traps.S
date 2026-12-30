// Thin x86_64 Darwin syscall veneers. Make an unexpected BSD carry observable.
.text
.macro trap name, number
.globl _\name
_\name:
    movq %rcx, %r10
    movl $(0x1000000 + \number), %eax
    syscall
    jnc 1f
    negl %eax
1:  ret
.endm
trap mach_thread_self, 27
trap task_self_trap, 28
trap host_self_trap, 29
trap mach_reply_port, 26
trap pid_for_task, 46
trap task_for_pid, 45
trap legacy_message, 31
trap timed_wait_trap, 38
