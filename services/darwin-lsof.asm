; Static Darwin helper for Sloth's field list. Only the suspended parent's
; executable and four descriptor slots are visible through the child trap.
BITS 64
DEFAULT REL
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
    cld
    mov r8, [rsp]
    cmp r8, 4
    jb usage
    cmp r8, 6
    ja usage
    lea rdi, [format_flag]
    mov rsi, [rsp+16]
    mov ecx, fields-format_flag
    repe cmpsb
    jne usage
    mov rsi, [rsp+24]
    mov ecx, command-fields
    repe cmpsb
    jne usage
    mov rsi, [rsp+32]
    mov ecx, required_end-command
    repe cmpsb
    jne usage
    xor edx, edx
.options:
    cmp r8, 4
    je .start
    mov rsi, [rsp+r8*8]
    dec r8
    cmp byte [rsi], '-'
    jne usage
    cmp byte [rsi+1], 0
    je usage
    cmp byte [rsi+2], 0
    jne usage
    cmp byte [rsi+1], 'n'
    je .numeric_host
    cmp byte [rsi+1], 'P'
    jne usage
    bts edx, 0
    jc usage
    jmp .options
.numeric_host:
    bts edx, 1
    jc usage
    jmp .options

.start:
    sub rsp, 1024
    mov r12, rsp                  ; path buffer
    sub rsp, 32                   ; decimal PID / descriptor header
    xor edi, edi
    call query
    jc failure
    test rax, rax
    jle failure
    cmp r14, r13                  ; empty basename
    je failure

    lea rsi, [rsp+32]
    mov ecx, 10
.digit:
    xor edx, edx
    div rcx
    add dl, '0'
    dec rsi
    mov [rsi], dl
    test rax, rax
    jnz .digit
    dec rsi
    mov byte [rsi], 'p'
    lea rdx, [rsp+32]
    sub rdx, rsi
    call write
    lea rsi, [name_field]
    mov edx, 2
    call write
    mov rsi, r14
    mov rdx, r13
    sub rdx, rsi
    call write
    lea rsi, [text_fields]
    mov edx, text_end-text_fields
    call write
    call write_path

    lea r15, [slots]
.slot:
    movzx edi, byte [r15]
    call query
    jnc .live
    cmp eax, 9                    ; EBADF: unoccupied slot
    jne failure
    jmp .next
.live:
    cmp rax, 2
    ja failure
    lea rsi, [modes]
    mov dl, [rsi+rax]
    movzx eax, byte [r15]
    lea rdi, [rsp]
    mov byte [rdi], 'f'
    cmp eax, 10
    jb .units
    inc rdi
    mov byte [rdi], '1'
    sub eax, 10
.units:
    add al, '0'
    mov [rdi+1], al
    mov byte [rdi+2], 10
    mov byte [rdi+3], 'a'
    mov [rdi+4], dl
    lea rdx, [rdi+5]
    mov rsi, rsp
    sub rdx, rsi
    call write
    lea rsi, [regular]
    cmp byte [r15], 10
    jb .type
    lea rsi, [character]
.type:
    mov edx, text_end-regular
    call write
    call write_path
.next:
    inc r15
    cmp byte [r15], 0
    jne .slot
    xor edi, edi
    jmp exit

; Return RAX and carry from the trap. On success R13 points to the NUL,
; R14 to the last component. Never send an unchecked path to the pipe.
query:
    mov esi, edi
    mov rdi, r12
    xor eax, eax
    mov ecx, 128
    rep stosq
    mov edi, esi
    mov rsi, r12
    mov eax, 0x3000118
    syscall
    jc .return
    cmp byte [r12], '/'
    jne failure
    mov r13, r12
    lea rcx, [r12+1024]
.scan:
    mov dl, [r13]
    test dl, dl
    jz .return                    ; test cleared carry
    cmp dl, 10
    je failure
    cmp dl, 13
    je failure
    cmp dl, '/'
    jne .advance
    lea r14, [r13+1]
.advance:
    inc r13
    cmp r13, rcx
    jb .scan
    jmp failure
.return:
    ret

write_path:
    mov byte [r13], 10
    mov rsi, r12
    lea rdx, [r13+1]
    sub rdx, rsi
write:
    mov edi, 1
    mov eax, 0x2000004
    syscall
    jc failure
    cmp rax, rdx
    jne failure
    ret

usage:
    mov edi, 2
    jmp exit
failure:
    mov edi, 1
exit:
    mov eax, 0x2000001
    syscall
    ud2

format_flag: db '-F', 0
fields: db 'fpPcntuaTdDiR', 0
command: db '+c0', 0
required_end:
slots: db 3, 4, 13, 14, 0
modes: db 'rwu'
name_field: db 10, 'c'
text_fields: db 10, 'u0', 10, 'ftxt'
regular: db 10, 'tREG', 10, 'n'
text_end:
character: db 10, 'tCHR', 10, 'n'
    times 4096-($-$$) db 0
