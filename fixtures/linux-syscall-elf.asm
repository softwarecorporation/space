; Fixed-address CPL3 x86_64 ELF fixture. No return address, no ret: entry
; uses raw Linux syscalls and must exit the process itself. Loaded RX at
; 0x280000; data kept inside the single 4096-byte PT_LOAD.
BITS 64
ORG 0x280000
image:
    dd 0x464c457f, 0x00010102, 0, 0
    dw 2, 62
    dd 1
    dq entry
    dq 64
    dq 0
    dd 0
    dw 64, 56, 1, 0, 0, 0
    dd 1, 5
    dq 0
    dq image, image
    dq 4096, 4096, 4096
    times 128-($-$$) db 0
entry:
    mov ax, cs
    and eax, 3
    cmp eax, 3
    jne fail
    test rsp, 15
    jnz fail
    cmp qword [rsp], 0
    jne fail
    cmp qword [rsp-8], 0
    jne fail
    push 10
    mov rax, 9999
    syscall
    cmp rax, -38
    jne fail

    mov rax, 1
    mov rdi, 9
    lea rsi, [rel msg]
    mov rdx, msg.len
    syscall
    cmp rax, -9
    jne fail

    mov rax, 1
    mov rdi, 1
    xor esi, esi
    mov rdx, msg.len
    syscall
    cmp rax, -14
    jne fail

    mov eax, 1
    mov esi, image+4095
    mov edx, 2
    syscall
    cmp rax, -14
    jne fail

    mov rbx, 0x1111111111111111
    mov rbp, 0x2222222222222222
    mov r12, 0x3333333333333333
    mov r13, 0x4444444444444444
    mov r14, 0x5555555555555555
    mov r15, 0x6666666666666666

    mov rax, 1
    mov rdi, 1
    lea rsi, [rel msg]
    mov rdx, msg.len
    syscall
    cmp rax, -13
    je denied
    cmp rax, msg.len
    jne fail
    mov rax, 0x1111111111111111
    cmp rbx, rax
    jne fail
    mov rax, 0x2222222222222222
    cmp rbp, rax
    jne fail
    mov rax, 0x3333333333333333
    cmp r12, rax
    jne fail
    mov rax, 0x4444444444444444
    cmp r13, rax
    jne fail
    mov rax, 0x5555555555555555
    cmp r14, rax
    jne fail
    mov rax, 0x6666666666666666
    cmp r15, rax
    jne fail

    xor ebx, ebx
    xor ebp, ebp
    xor r12d, r12d
    xor r13d, r13d
    xor r14d, r14d
    xor r15d, r15d

    mov eax, 1
    mov edi, 2
    mov rsi, rsp
    mov edx, 1
    syscall
    cmp rax, 1
    jne fail

%macro read_byte 2
    xor eax, eax
    mov edi, %1
    lea rsi, [%2]
    mov edx, 1
    syscall
%endmacro
%ifdef INTERACTIVE
    read_byte 9, rsp
    cmp rax, -9
    jne fail
    read_byte 0, rel msg
    cmp rax, -14
    jne fail
    read_byte 0, 0x4f001000
    cmp rax, -14
    jne fail
    read_byte 0, rsp
    cmp rax, 1
    jne fail
    cmp byte [rsp], 'a'
    jb .emit
    cmp byte [rsp], 'z'
    ja .emit
    sub byte [rsp], 'a' - 'A'
.emit:
    mov byte [rsp + 1], 10
    mov eax, 1
    mov edi, 1
    mov rsi, rsp
    mov edx, 2
    syscall
    cmp rax, 2
    jne fail
%else
    ; A serial output grant alone must not consume the next shell command.
    read_byte 0, rsp
    cmp rax, -13
    jne fail
%endif
    mov eax, 60
    mov edi, 42
    syscall
    ud2
denied:
    read_byte 0, rsp
    cmp rax, -13
    jne fail
    mov eax, 231
    mov edi, 43
    syscall
    ud2
fail:
    mov eax, 60
    mov edi, 99
    syscall
    ud2
msg:
    db 'linux: hardware syscall hello'
.len equ $ - msg
    times 4096-($-$$) db 0
