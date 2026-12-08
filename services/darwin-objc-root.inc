; Static, untagged x86_64 ObjC2 root. Keep the original class addresses
; linkable by framework pages. The class and metaclass headers are 40 bytes.
%include "darwin-objc-root-layout.inc"

root_signature:
    push rbx
    mov rsi,rdx
    call method_types
    test rax,rax
    jz .done
    mov rbx,rax
    lea rdi,[signature_class_name]
    call lookup_class
    mov rdi,rax
    lea rsi,[signature_factory_name]
    mov rdx,rbx
    pop rbx
    jmp msg_send
.done:
    pop rbx
    ret

; Guest C ABI: const char *method_types(Class first, SEL selector). Borrow the
; winning method's validated type string without sending any messages.
method_types:
    call instance_method
    test rax,rax
    jz .done
    mov rax,[rax+8]              ; type string of the winning method_t
    jmp name_length             ; nonempty, NUL within image span and 256 bytes
.done:
    ret

root_instances_respond:
    mov rsi,rdx                 ; the selector argument, not _cmd
    call instance_method
    test rax,rax
    setnz al
    movzx eax,al
    ret

; RDI is the class itself, not its isa. Return the winning method_t or NULL.
instance_method:
    test rdi,rdi
    jz nil_result
    test rsi,rsi
    jz nil_result
    push rbx
    push r12
    push r13
    push r14
    push r15
    mov r12,rdi                  ; search the class's instance methods, not its isa
    mov rax,rsi
    call name_length
    mov ebx,r10d
    call lookup_method
    xor eax,eax
    test r11,r11
    cmovnz rax,r13
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    ret

root_class_sel: db 'class',0
root_signature_sel: db 'instanceMethodSignatureForSelector:',0
root_instances_sel: db 'instancesRespondToSelector:',0
root_instances_type: db 'c24@0:8:16',0  ; Darwin x86_64 BOOL is signed char
align 8, db 0
root_class_methods:
    dd 24, 7
    dq root_alloc_name, root_method_type, root_alloc
    dq root_new_name, root_method_type, root_new
    dq root_class_sel, root_class_type, root_init  ; +class returns self
    dq root_signature_sel, root_signature_type, root_signature
    dq root_instances_sel, root_instances_type, root_instances_respond
    ; Static class objects live for the activation. Instances do not inherit these.
    dq class_retain_sel, root_method_type, root_init
    dq class_release_sel, class_release_type, root_init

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
    dd 24, 3
    dq root_init_name, root_method_type, root_init
    dq root_copy_name, root_method_type, root_copy
    dq root_class_sel, root_class_type, object_class
class_retain_sel: db 'retain',0
class_release_sel: db 'release',0
class_release_type: db 'v16@0:8',0
root_signature_type: db '@24@0:8:16',0
signature_class_name: db 'NSMethodSignature',0
signature_factory_name: db 'signatureWithObjCTypes:',0
root_class_type:  db '#16@0:8',0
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

    call arena_reserve
    test rax,rax
    jz .done
    mov rdx,rax
    mov r9,rdi
    mov rdi,rdx
    xor eax,eax
    cld
    rep stosb
    mov [rdx],r9
    mov rax,rdx
.done:
    ret

global objc_arena_alloc
objc_arena_alloc:               ; C ABI, unsigned byte count
    mov ecx,edi
arena_reserve:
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
    add rax,r8
    ret
.full:
    xor eax,eax
    ret
