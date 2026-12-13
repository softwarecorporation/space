%include "windows-pe-header.asm"
%define written rsp + 40
%macro expect_failure 2
    mov dword [written], -1
    mov rcx, %1
    mov rdx, %2
    mov r8d, msglen
    lea r9, [written]
    call [rel iat]
    test eax, eax
    jnz fail
    cmp dword [written], 0
    jne fail
%endmacro

%ifdef INTERACTIVE
%define buffer rsp + 48
%macro read_byte 2
    mov dword [written], -1
    mov ecx, %1
    lea rdx, [%2]
    mov r8d, 1
    lea r9, [written]
    call [rel iat + 16]
%endmacro
%macro expect_read_failure 2
    read_byte %1, %2
    test eax, eax
    jnz fail
    cmp dword [written], 0
    jne fail
%endmacro
%endif

entry:
    sub rsp, 56                    ; shadow space, fifth arg, count, padding
    test rsp, 15                   ; entry rsp % 16 must have been 8
    jnz fail
    mov ax, cs
    and eax, 3
    cmp eax, 3
    jne fail
    mov qword [rsp + 32], 0
    expect_failure 9, msg
    expect_failure 0x100000001, msg
    expect_failure 1, 0
    mov ecx, 1
    lea rdx, [rel msg]
    mov r8d, msglen
    xor r9d, r9d
    call [rel iat]
    test eax, eax
    jnz fail
    mov qword [rsp + 32], 1
    expect_failure 1, msg
    mov qword [rsp + 32], 0
    mov dword [written], -1
    mov rdi, 0x12345678
    mov rsi, 0x23456789
    mov ecx, 1
    lea rdx, [rel msg]
    mov r8d, msglen
    lea r9, [written]
    call [rel iat]
    cmp rdi, 0x12345678
    jne fail
    cmp rsi, 0x23456789
    jne fail
    test eax, eax
    jz denied
    cmp eax, 1
    jne fail
    cmp dword [written], msglen
    jne fail
%ifdef INTERACTIVE
    expect_read_failure 9, buffer
    expect_read_failure 0, rel msg
    read_byte 0, buffer
    cmp eax, 1
    jne fail
    cmp dword [written], 1
    jne fail
    cmp byte [buffer], 'a'
    jb .emit
    cmp byte [buffer], 'z'
    ja .emit
    sub byte [buffer], 'a' - 'A'
.emit:
    mov byte [buffer + 1], 10
    mov ecx, 1
    lea rdx, [buffer]
    mov r8d, 2
    lea r9, [written]
    call [rel iat]
    cmp eax, 1
    jne fail
    cmp dword [written], 2
    jne fail
%endif
    mov ecx, 42
    call [rel iat + 8]
    ud2
denied:
    cmp dword [written], 0
    jne fail
%ifdef INTERACTIVE
    expect_read_failure 0, buffer
%endif
    mov ecx, 43
    call [rel iat + 8]
    ud2
fail:
    mov ecx, 99
    call [rel iat + 8]
    ud2
    times 0x800-($-$$) db 0
imports:
    dd lookup-image, 0, 0, dll-image, iat-image
    times 5 dd 0
    times 0x840-($-$$) db 0
lookup:
    dq write_name-image, exit_name-image
%ifdef INTERACTIVE
    dq read_name-image
%endif
    dq 0
    times 0x880-($-$$) db 0
iat:
    dq write_name-image, exit_name-image
%ifdef INTERACTIVE
    dq read_name-image
%endif
    dq 0
    times 0x900-($-$$) db 0
dll: db 'KERNEL32.dll', 0
    times 0x920-($-$$) db 0
write_name: dw 0
    db 'WriteFile', 0
    times 0x940-($-$$) db 0
exit_name: dw 0
    db 'ExitProcess', 0
%ifdef INTERACTIVE
    times 0x960-($-$$) db 0
read_name: dw 0
    db 'ReadFile', 0
%endif
    times 0xA00-($-$$) db 0
msg: db 'windows: PE import hello', 10
msglen equ $-msg
    times 4096-($-$$) db 0
