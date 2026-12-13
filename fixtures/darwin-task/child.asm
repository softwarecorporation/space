; Static Space Darwin helper. No dyld or libSystem mapping is needed.
BITS 64
guest_base equ 0x40000000
ORG guest_base
image:
    dd 0xfeedfacf, 0x01000007, 3, 2
    dd 2, commands_end-commands, 1, 0
commands:
    dd 0x19, 72
    db '__TEXT'
    times 10 db 0
    dq guest_base, 4096, 0, 4096
    dd 5, 5, 0, 0
    dd 0x80000028, 24
    dq entry-image, 0
commands_end:

entry:
    ; Deliberately overwrite both parent sentinels, even on the fault path.
    xor r12d, r12d
    pxor xmm15, xmm15
    mov ax, cs
    and eax, 3
    cmp eax, 3
    jne .bad
    ; Execution alone must not reveal even the parent's image name.
    mov eax, 0x3000118
    xor edi, edi
    lea rsi, [rsp-1024]
    syscall
    jnc .bad
    cmp eax, 13
    jne .bad
    cmp qword [rsp], 2
    jne .bad
    cmp qword [rsp+24], 0
    jne .bad
    mov rsi, [rsp+8]
    lea rdi, [rel path]
    mov ecx, path_end-path
    cld
    repe cmpsb
    jne .bad
    mov rsi, [rsp+16]
    ; All three modes use five bytes so the same stack slot is reused.
    cmp byte [rsi+5], 0
    jne .bad
    sub rsp, 256
    cmp qword [rsp], 0
    jne .bad
    mov qword [rsp], -1
    cmp byte [rsi], '!'
    jne .echo
    mov eax, [abs 0x50000000]   ; parent libSystem must not be mapped
    jmp .bad
.echo:
    mov eax, 0x2000004
    mov edi, 1
    mov edx, 5
    syscall
    jc .bad
    cmp rax, 5
    jne .bad
    mov eax, 0x2000003
    xor edi, edi
    lea rsi, [rsp+8]
    mov edx, 1
    syscall
    jc .bad
    test rax, rax
    jnz .bad
    mov eax, 0x2000004
    mov edi, 2
    lea rsi, [rel discarded]
    mov edx, 1
    syscall
    jc .bad
    cmp rax, 1
    jne .bad
    mov edi, 37
    jmp .exit
.bad:
    mov edi, 91
.exit:
    mov eax, 0x2000001
    syscall
    ud2

path: db '/Applications/Parent.app/Contents/Resources/child', 0
path_end:
discarded: db 'X'
    times 4096-($-$$) db 0
