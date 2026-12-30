; A static Mach-O page for Space's CPL3 Darwin fixture ABI, not a dyld client.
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

payload equ 0x6d616368
entry:
    mov ax, cs
    and eax, 3
    cmp eax, 3
    jne .wrong_cpl
    mov r12d, edi               ; Task-local service send right, or zero.
    mov eax, 0x2ffffff          ; Unknown BSD call sets carry and returns ENOSYS.
    clc
    syscall
    jnc .bad_status
    cmp eax, 78
    jne .bad_status
    mov eax, 0x1ffffff          ; Unknown Mach call clears carry even on error.
    stc
    syscall
    jc .bad_status
    cmp eax, 46
    jne .bad_status
    mov eax, 0x100001a          ; mach_reply_port()
    syscall
    test eax, eax
    jz .no_reply_port
    cmp eax, -1                 ; MACH_PORT_DEAD
    je .no_reply_port
    mov r13d, eax

    sub rsp, 80                 ; Stack argument at +8, 64-byte msg at +16.
    mov qword [rsp+8], 0        ; notify = MACH_PORT_NULL
    lea rdi, [rsp+16]
    mov dword [rdi], 0x1513     ; COPY_SEND remote, MAKE_SEND_ONCE local
    mov dword [rdi+4], 28
    mov eax, r12d
    test eax, eax
    jnz .have_destination
    mov eax, 0x103              ; Same name as the granted task; no such right here.
.have_destination:
    mov [rdi+8], eax
    mov [rdi+12], r13d
    mov dword [rdi+16], 0       ; voucher
    mov dword [rdi+20], 100
    mov dword [rdi+24], payload

    mov esi, 3                  ; MACH_SEND_MSG | MACH_RCV_MSG
    mov edx, 28
    mov r10d, 64
    mov r8d, r13d               ; receive on our reply port
    xor r9d, r9d                ; no timeout
    mov eax, 0x100001f          ; mach_msg_trap
    syscall
    test r12d, r12d
    jz .denied
    test eax, eax
    jnz .msg_failed
    lea rdi, [rsp+16]
    cmp dword [rdi+4], 28
    jne .bad_reply
    cmp dword [rdi+12], r13d    ; reply destination is now the local port
    jne .bad_reply
    cmp dword [rdi+20], 200
    jne .bad_reply
    cmp dword [rdi+24], payload
    jne .bad_reply
    jmp .attributes
.denied:
    cmp eax, 0x10000003         ; MACH_SEND_INVALID_DEST, not just any error
    jne .bad_denial

.attributes:
    ; Reuse the private stack: path at +0, struct attrlist at +8, reply at +32.
    mov dword [rsp], '/'
    mov qword [rsp+8], 5        ; bitmapcount=5, reserved=0, commonattr=0
    mov dword [rsp+16], 0xc0000000 ; ATTR_VOL_INFO | ATTR_VOL_ATTRIBUTES
    mov dword [rsp+20], 0
    mov qword [rsp+24], 0
    mov dword [rsp+32], -1
    mov dword [rsp+76], -1      ; immediately after 44-byte volume record
    lea rdi, [rsp]
    lea rsi, [rsp+8]
    lea rdx, [rsp+32]
    mov r10d, 44
    xor r8d, r8d
    mov eax, 0x20000dc          ; BSD getattrlist
    syscall
    jc .attr_error
    test r12d, r12d
    jz .bad_attr_denial
    test eax, eax
    jnz .bad_volume
    cmp dword [rsp+32], 44
    jne .bad_volume
    cmp dword [rsp+76], -1
    jne .bad_volume
    mov eax, [rsp+36]           ; validattr.commonattr, not nativeattr
    and eax, 0x08000000         ; discover ATTR_CMN_FULLPATH before using it
    jz .bad_volume

    mov [rsp+12], eax
    mov dword [rsp+16], 0
    mov dword [rsp], '/.'
    lea rdi, [rsp]
    lea rsi, [rsp+8]
    lea rdx, [rsp+32]
    mov dword [rdx+12], -1      ; slash, NUL and both padding bytes must change
    mov dword [rdx+16], -1
    mov r10d, 44
    xor r8d, r8d
    mov eax, 0x20000dc
    syscall
    jc .bad_path
    test eax, eax
    jnz .bad_path
    cmp dword [rsp+32], 16
    jne .bad_path
    cmp dword [rsp+36], 8       ; relative to attrreference at reply+4
    jne .bad_path
    cmp dword [rsp+40], 2
    jne .bad_path
    cmp dword [rsp+44], '/'     ; canonical "/\0", not "/.\0"
    jne .bad_path
    cmp dword [rsp+48], -1
    jne .bad_path
    mov edi, 42
    jmp .exit
.attr_error:
    test r12d, r12d
    jnz .bad_volume
    cmp eax, 13                 ; BSD positive EACCES with carry, not Mach error
    jne .bad_attr_denial
    cmp dword [rsp+32], -1
    jne .bad_attr_denial
    mov edi, 43
    jmp .exit
.wrong_cpl:
    mov edi, 90
    jmp .exit
.no_reply_port:
    mov edi, 91
    jmp .exit
.msg_failed:
    mov edi, 92
    jmp .exit
.bad_reply:
    mov edi, 93
    jmp .exit
.bad_denial:
    mov edi, 94
    jmp .exit
.bad_volume:
    mov edi, 95
    jmp .exit
.bad_path:
    mov edi, 96
    jmp .exit
.bad_attr_denial:
    mov edi, 97
    jmp .exit
.bad_status:
    mov edi, 98
.exit:
    mov eax, 0x2000001          ; Unix-class exit(status), not a function return
    syscall
    ud2

    times 4096-($-$$) db 0
