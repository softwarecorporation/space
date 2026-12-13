; Only classes can also come from provider exports. Protocols are coalesced
; by name across the inspected images; duplicate class names remain ambiguous.
lookup_class:
    lea rax,[rel class_list_name]
    jmp lookup_named
lookup_protocol:
    lea rax,[rel protocol_list_name]
    jmp lookup_named
section .text                   ; the shared scanner is not a public entry
lookup_named:
    push r15
    xor r15d,r15d               ; ordinary name lookup
.begin:
    test rdi,rdi
    jz .nil
    push rbx
    push rbp
    push r12
    push r14
    mov r14,rax
    mov rax,rdi
    call stack_span
    jnz .measure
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
    call .list
    jmp .classes
.list:
    xor esi,esi                 ; class list address, zero if absent
    xor edx,edx                 ; class list byte size
    mov r11d,[r9+16]
    add r9,32
.command:
    test r11d,r11d
    jz .list_done
    cmp dword [r9],0x19         ; LC_SEGMENT_64; inspected command extents
    jne .next_command
    mov ecx,[r9+64]             ; inspector checked cmdsize == 72 + 80*nsects
    lea rbp,[r9+72]
.section:
    test ecx,ecx
    jz .next_command
    mov rax,[r14]
    cmp [rbp],rax
    jne .next_section
    mov rax,[r14+8]             ; exact 16-byte section_64.sectname
    cmp [rbp+8],rax
    jne .next_section
    test rsi,rsi                ; multiple lists are outside this subset
    jnz unsupported
    cmp dword [r9+60],3         ; inspected __DATA / __DATA_CONST initprot
    jne unsupported
    cmp byte [rbp+64],0         ; S_REGULAR, not a zero-fill section
    je .extent
    cmp r14d,protocol_list_name
    jne unsupported
    cmp dword [rbp+64],0x1000000b ; LLD's final coalesced protocol pointers
    jne unsupported
.extent:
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
.list_done:
    ret

.classes:
.entry:
    test edx,edx
    jz .image_done
    mov r9,[rsi]
    mov rax,r9
    cmp r14d,protocol_list_name
    jne .class
    call protocol_record_name
    jmp .name
.class:
    call class_ro_data
    test byte [rax],1           ; classlist entries must not be metaclasses
    jnz unsupported
    mov rax,[rax+24]            ; class_ro_t.name
.name:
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
    cmp r15,r9                  ; requested record really occurs in a list
    jne .matched
    mov r15d,1
.matched:
    test rbx,rbx
    jz .first
    cmp r14d,protocol_list_name
    jne unsupported
    jmp .next_entry             ; keep the first registered protocol
.first:
    mov rbx,r9
.next_entry:
    add rsi,8
    sub edx,8
    jmp .entry
.image_done:
    ret
.libraries:
    cmp r14d,protocol_list_name
    je .done
    mov edx,[abs LIB_MASK]
.library:
    bsf esi,edx
    jz .done
    btr edx,esi
    mov esi,[abs LIB_HEADERS+rsi*4]
    mov r9d,[rsi+12]            ; loader checked count <= 128
    lea r10,[rsi+16]
    mov r12d,4096               ; primary directory uses header-relative offsets
.export:
    test r9d,r9d
    jz .next_library
    mov eax,[r10]
    lea rcx,[rax+r8+14]         ; prefix + query including NUL
    cmp rcx,r12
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
    lea rcx,[rbx+40]            ; room for the class object
    cmp rcx,r12
    ja unsupported
    add rbx,rsi
.next_export:
    add r10,8
    dec r9d
    jmp .export
.next_library:
    cmp esi,0x50004000
    jne .library
    cmp dword [rsi+4064],'ACX1'
    jne .library
    mov r9d,[rsi+4072]
    cmp r9d,128
    ja unsupported
    mov r10d,[rsi+4068]
    mov esi,[abs BODY_BEGIN-8]  ; loader-published AppKit body span
    mov r12d,[abs BODY_END-8]
    sub r12d,esi
    jbe unsupported
    lea rcx,[r10+r9*8]
    cmp rcx,r12
    ja unsupported
    add r10,rsi
    jmp .export
.done:
    cmp r15,1
    ja unsupported              ; a same-name lookalike is not registered
    mov rax,rbx
    pop r14
    pop r12
    pop rbp
    pop rbx
    pop r15
    ret
.nil:
    test r15,r15
    jnz unsupported
    xor eax,eax
    pop r15
    ret

class_list_name: db '__objc_classlist'
category_list_name: db '__objc_catlist',0,0
protocol_list_name: db '__objc_protolist'

; The 64-bit static ObjC2 protocol prefix ends with its size and flags.
; Use only the un-mangled name; do not realize a Protocol class, follow
; inherited protocols or interpret method/property descriptions.
protocol_record_name:
    test al,7
    jnz unsupported
    call image_span
    test r11b,4
    jnz unsupported
    cmp rcx,72
    jb unsupported
    mov r10d,[rax+64]
    cmp r10d,72
    jb unsupported
    cmp rcx,r10
    jb unsupported
    cmp dword [rax+68],0
    jne unsupported
    mov rax,[rax+8]
    ret

; Validate membership by identity, then return the shared protocol for name
; lookup, direct adoption and conformance, regardless of the image of origin.
global canonical_protocol
canonical_protocol:
    mov rax,rdi
    call protocol_record_name
    push r15
    mov r15,rdi
    mov rdi,rax
    lea rax,[rel protocol_list_name]
    jmp lookup_named.begin

section .provider
protocol_name:
    test rdi,rdi
    jz .nil
    call canonical_protocol
    mov rax,[rax+8]
    ret
.nil:
    lea rax,[rel nil_protocol_name]
    ret
nil_protocol_name: db 'nil',0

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

; A name borrowed for the whole activation needs immutable backing and a
; registered class, not just memory shaped like class_t.
registered_class_name:
    test rdi,rdi
    jz unsupported
    push rdi
    call class_name
    test r11b,2                 ; image_span permissions from name_length
    jnz unsupported
    mov rdi,rax
    push rax
    call lookup_class
    pop rcx
    pop rdi
    cmp rax,rdi
    jne unsupported
    mov rax,rcx
    ret
