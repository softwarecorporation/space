; Validate the live, rebased category_t rather than patching another image's
; class or caching a pointer to mutable framework data. R13: category, R14:
; target class. Preserve all message arguments (including the startup RDI).
category_record:
    mov eax,[abs CATEGORY_SLOT]
    mov r13,[rax]               ; the loader proved a whole pointer in __DATA
    mov eax,[abs DYLIB_HEADER]
    cmp r13,rax
    jb unsupported
    cmp r13,STACK_BASE
    jae unsupported
check_category:
    test r13b,7
    jnz unsupported
    mov rax,r13
    call image_span
    cmp rcx,48                  ; legacy prefix through instanceProperties
    jb unsupported
    test r11b,4
    jnz unsupported
    cmp qword [r13+32],0        ; no protocol adoption in this subset
    jne unsupported
    mov rax,[r13]
    call name_length
    mov r14,[r13+8]             ; target is bound by the framework's own ordinal
    mov rax,r14
    call class_ro_data
    test byte [rax],1
    jnz unsupported
    ret

category_method:
    call category_record
category_lookup:
    cmp r12,r14
    je .instance
    cmp r12,[r14]               ; only the target metaclass gets class methods
    jne .absent
    mov rax,r12
    call class_ro_data
    test byte [rax],1
    jz unsupported
    mov rax,[r13+24]
    jmp method_list_lookup
.instance:
    mov rax,[r13+16]
    jmp method_list_lookup
.absent:
    xor r11d,r11d
    ret

; Search main-image extensions in reverse attachment order. Keep the live
; selector and message registers intact across the shared section walker.
main_category_method:
    push rbp
    push r9
    push rdx
    push rsi
    push r12
    mov r9,IMAGE_BASE
    xor r12d,r12d
    lea r14,[rel category_list_name]
    call lookup_named.list
    mov rbp,rsi
    mov r9,rdx
    pop r12
    pop rsi
    xor r11d,r11d
.next:
    test r9,r9
    jz .done
    sub r9,8
    mov r13,[rbp+r9]
    mov rax,IMAGE_BASE
    cmp r13,rax
    jb unsupported
    call check_category
    call category_lookup
    test r11,r11
    jz .next
.done:
    pop rdx
    pop r9
    pop rbp
    ret
