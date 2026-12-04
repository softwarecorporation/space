; Search the inspected Mach images' static class lists, then provider exports.
; Keep one result across all sources; ambiguous names are not registered.
lookup_class:
    test rdi,rdi
    jz .nil
    push rbx
    push rbp
    push r12
    mov rax,rdi
    cmp rax,STACK_BASE
    jb .image_name
    mov ecx,STACK_BASE+65536
    cmp rax,rcx
    jae .image_name
    sub rcx,rax
    jmp .measure
.image_name:
    call image_span
.measure:
    xor r8d,r8d                 ; query length including NUL, at most 256
.byte:
    cmp r8,rcx
    jae unsupported
    cmp r8d,256
    jae unsupported
    cmp byte [rdi+r8],0
    lea r8d,[r8+1]
    jne .byte

    xor ebx,ebx                 ; result
    xor r12d,r12d               ; executable slide
    mov r9,IMAGE_BASE
    call .image
    mov r12d,[abs DYLIB_HEADER]
    test r12d,r12d
    jz .libraries
    mov r9,r12
    call .image
    jmp .libraries

.image:
    xor esi,esi                 ; class list address, zero if absent
    xor edx,edx                 ; class list byte size
    mov r11d,[r9+16]
    add r9,32
.command:
    test r11d,r11d
    jz .classes
    cmp dword [r9],0x19         ; LC_SEGMENT_64; inspected command extents
    jne .next_command
    mov ecx,[r9+64]             ; inspector checked cmdsize == 72 + 80*nsects
    lea rbp,[r9+72]
.section:
    test ecx,ecx
    jz .next_command
    mov rax,'__objc_c'
    cmp [rbp],rax
    jne .next_section
    mov rax,'lasslist'          ; exact 16-byte section_64.sectname
    cmp [rbp+8],rax
    jne .next_section
    test rsi,rsi                ; multiple lists are outside this subset
    jnz unsupported
    cmp dword [r9+60],3         ; inspected __DATA / __DATA_CONST initprot
    jne unsupported
    cmp byte [rbp+64],0         ; S_REGULAR, not a zero-fill section
    jne unsupported
    mov rsi,[rbp+32]
    mov rdx,[rbp+40]
    test sil,7
    jnz unsupported
    test dl,7
    jnz unsupported
    cmp rdx,256*8
    ja unsupported
    ; Prove the entire array is in the containing readable segment, not just
    ; that section.size is plausible. Its file-backed extent is <= vmsize.
    mov rax,rsi
    sub rax,[r9+24]
    jb unsupported
    mov r10,[r9+48]             ; segment.filesize
    sub r10,rax
    jb unsupported
    cmp rdx,r10
    ja unsupported
    add rsi,r12                 ; entries themselves were rebased before launch
.next_section:
    add rbp,80
    dec ecx
    jmp .section
.next_command:
    mov eax,[r9+4]
    add r9,rax
    dec r11d
    jmp .command

.classes:
.entry:
    test edx,edx
    jz .image_done
    mov r9,[rsi]
    mov rax,r9
    call class_ro_data
    test byte [rax],1           ; classlist entries must not be metaclasses
    jnz unsupported
    mov rax,[rax+24]            ; class_ro_t.name
    call name_length            ; image string, nonempty, <= 256 including NUL
    cmp r10d,r8d
    jne .next_entry
    xor ecx,ecx
.compare:
    mov r11b,[rdi+rcx]
    cmp r11b,[rax+rcx]
    jne .next_entry
    inc ecx
    cmp ecx,r8d
    jb .compare
    test rbx,rbx                ; do not select an ambiguous matching class
    jnz unsupported
    mov rbx,r9
.next_entry:
    add rsi,8
    sub edx,8
    jmp .entry
.image_done:
    ret
.libraries:
    mov edx,[abs LIB_MASK]
.library:
    bsf esi,edx
    jz .done
    btr edx,esi
    mov esi,[abs LIB_HEADERS+rsi*4]
    mov r9d,[rsi+12]            ; loader checked count <= 128
    lea r10,[rsi+16]
.export:
    test r9d,r9d
    jz .next_library
    mov eax,[r10]
    lea rcx,[rax+r8+14]         ; prefix + query including NUL
    cmp rcx,4096
    ja .next_export
    add rax,rsi
    mov rcx,'_OBJC_CL'
    cmp [rax],rcx
    jne .next_export
    cmp dword [rax+8],'ASS_'
    jne .next_export
    cmp word [rax+12],'$_'
    jne .next_export
    xor ecx,ecx
.match_export:
    mov r11b,[rdi+rcx]
    cmp r11b,[rax+rcx+14]
    jne .next_export
    inc ecx
    cmp ecx,r8d
    jb .match_export
    test rbx,rbx
    jnz unsupported
    mov ebx,[r10+4]
    cmp ebx,4096-40             ; room for the class object
    ja unsupported
    add rbx,rsi
.next_export:
    add r10,8
    dec r9d
    jmp .export
.next_library:
    jmp .library
.done:
    mov rax,rbx
    pop r12
    pop rbp
    pop rbx
    ret
.nil:
    xor eax,eax
    ret

lookup_meta:
    call lookup_class
    mov rdi,rax
object_class:
    mov rax,rdi
    test rax,rax
    jz identity_return
    call receiver_span
    cmp rcx,8
    jb unsupported
    mov rax,[rax]
    jmp check_class

superclass:
    mov rax,rdi
    test rax,rax
    jz identity_return
    call check_class
    mov rax,[rax+8]
    test rax,rax
    jnz check_class
identity_return:
    ret

class_name:
    lea rax,[rel empty_name]
    test rdi,rdi
    jz identity_return
    mov rax,rdi
    call class_ro_data
    mov rax,[rax+24]
    jmp name_length
