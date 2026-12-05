; Static, untagged x86_64 ObjC2 root. Keep the original class addresses
; linkable by framework pages. The class and metaclass headers are 40 bytes.
%include "darwin-objc-root-layout.inc"
times (DARWIN_ROOT_CLASS-0x50003000)-($-$$) db 0
root_class: dq root_meta, 0, empty_cache, 0, root_ro
root_meta:  dq root_meta, root_class, empty_cache, 0, root_meta_ro
root_ro:
    dd 2, 0, 8, 0                ; RO_ROOT: instances start with an isa
    dq 0, root_name, root_instance_methods, 0, 0, 0, 0
root_meta_ro:
    dd 3, 40, 40, 0              ; RO_ROOT | RO_META
    dq 0, root_name, root_class_methods, 0, 0, 0, 0
root_instance_methods:
    dd 24, 2
    dq root_init_name, root_method_type, root_init
    dq root_copy_name, root_method_type, root_copy
root_class_methods:
    dd 24, 2
    dq root_alloc_name, root_method_type, root_alloc
    dq root_new_name, root_method_type, root_new
root_name:        db 'NSObject', 0
root_init_name:   db 'init', 0
root_alloc_name:  db 'alloc', 0
root_new_name:    db 'new', 0
root_method_type: db '@16@0:8', 0

root_copy_name: db 'copy',0
zone_copy_name: db 'copyWithZone:',0
root_copy:
    lea rsi,[zone_copy_name]     ; the receiver must implement NSCopying
    xor edx,edx
    jmp msg_send

root_new:
    sub rsp,8                   ; align stack for the subclass's +alloc IMP
    call objc_alloc
    add rsp,8
    mov rdi,rax                 ; init the returned object, not the original class
    lea rsi,[rel root_init_name]
    jmp msg_send

root_init:
    mov rax,rdi
    ret

; RDI is the actual receiver of +alloc, including on inherited sends. Check
; both guest metadata records before reading the receiver's declared size.
root_alloc:
    mov rax,rdi
    call class_ro_data
    test byte [rax],1            ; do not allocate instances of a metaclass
    jnz unsupported
    mov ecx,[rax+8]              ; zero-extended instanceSize
    cmp ecx,8
    jb unsupported
    cmp ecx,[rax+4]              ; instanceStart cannot be past instanceSize
    jb unsupported

    ; Per-launch RW/NX page, no concurrent allocators. Never use the cursor
    ; as a pointer until both it and the full aligned extent fit the arena.
    mov r8d,OBJECTS_BASE
    mov eax,[r8+16]
    test eax,eax
    jnz .cursor
    mov eax,32
.cursor:
    cmp eax,32
    jb unsupported
    test al,15
    jnz unsupported
    lea rdx,[rax+rcx+15]         ; 64-bit sum of two u32s cannot overflow
    and rdx,-16
    cmp rdx,4096
    ja .full
    mov r9d,[r8+20]              ; immutable name objects grow down from the end
    test r9d,r9d
    jz .reserve
    cmp rdx,r9
    ja .full
.reserve:
    mov [r8+16],edx
    lea rdx,[r8+rax]
    mov r9,rdi
    mov rdi,rdx
    xor eax,eax
    cld
    rep stosb
    mov [rdx],r9
    mov rax,rdx
    ret
.full:
    xor eax,eax
    ret
