; RX guest page. The PE binder uses these fixed offsets, not native exports.
BITS 64
ORG 0x2f1000
%ifdef STD_HANDLES
    db 'WCON0003'
%else
    db 'WCON0002'
%endif
    times 16-($-$$) db 0
WriteFile:
    mov eax, 1
transfer:
    test r9, r9
    jz .error
    mov dword [r9], 0              ; guest stores only, including on failure
    cmp qword [rsp + 40], 0        ; synchronous transfers only
    jne .error
%ifdef STD_HANDLES
    sub rcx, 4                    ; handles 4,5,6 map to descriptors 0,1,2
%endif
    test eax, eax
    jnz .output
    test rcx, rcx
    jnz .error
    jmp .call
.output:
    cmp rcx, 1
    je .call
    cmp rcx, 2
    jne .error
.call:
    push rdi
    push rsi
    push r9
    mov edi, ecx
    mov rsi, rdx
    mov edx, r8d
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
    ret

    times 144-($-$$) db 0
ExitProcess:
    mov edi, ecx
    mov eax, 60
    syscall
    ud2
    times 400-($-$$) db 0
ReadFile:
    xor eax, eax
    jmp transfer
%ifdef STD_HANDLES
    times 528-($-$$) db 0
GetStdHandle:
    mov eax, -6
    sub eax, ecx
    cmp eax, 4
    jb .invalid
    cmp eax, 6
    jbe .done
.invalid:
    mov rax, -1
.done:
    ret
%endif
    times 4096-($-$$) db 0
