; RX guest page. The PE binder uses these fixed offsets, not native exports.
BITS 64
ORG 0x281000
    db 'WCON0001'
    times 16-($-$$) db 0
WriteFile:
    xor eax, eax
    test r9, r9
    jz .return
    mov dword [r9], 0              ; guest stores only, including on failure
    cmp qword [rsp + 40], 0        ; synchronous writes only
    jne .return
    cmp rcx, 1
    je .write
    cmp rcx, 2
    jne .return
.write:
    push rdi
    push rsi
    push r9
    mov edi, ecx
    mov rsi, rdx
    mov edx, r8d
    mov eax, 1
    syscall                        ; console checks buffer bounds and grant
    pop r9
    pop rsi
    pop rdi
    test rax, rax
    js .error
    mov [r9], eax
    mov eax, 1
    ret
.error:
    xor eax, eax
.return:
    ret

    times 144-($-$$) db 0
ExitProcess:
    mov edi, ecx
    mov eax, 60
    syscall
    ud2
    times 4096-($-$$) db 0
