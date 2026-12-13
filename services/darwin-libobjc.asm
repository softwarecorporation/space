; Space CPL3 dispatch for static ObjC2 metadata and bounded guest class pairs. No cache
; mutation, class realization/initialization, forwarding or unwind.
bits 64
default rel
section .provider progbits alloc exec nowrite align=16
extern guest_add_property, guest_get_property, guest_property_name, guest_property_attrs
extern guest_add_protocol, guest_conforms, guest_copy_protocols
extern instance_size, ivar_lookup, ivar_layout, is_meta, ivar_name, ivar_type, ivar_offset
extern store_strong
extern root_observe, weak_check_edit
extern guest_allocate_pair, guest_register_pair, guest_lookup_class, guest_pair_name
extern guest_initialize_pair
global lookup_class, empty_cache
global msg_send, class_retain_sel, class_release_sel
global unsupported, superclass, protocol_name, object_class
db 'SPDYLIB1'
dd framework_start-$$, (exports_end-exports)/8
exports:
dd send_name-$$, msg_send-$$, cache_name-$$, empty_cache-$$
dd vtable_name-$$, empty_vtable-$$
dd super_name-$$, msg_send_super2-$$, get_name-$$, pair_lookup_entry-$$
dd lookup_name-$$, pair_lookup_entry-$$
dd sel_uid_name-$$, sel_uid_entry-$$
dd allocate_pair_name-$$, allocate_pair_entry-$$, register_pair_name-$$, register_pair_entry-$$
dd initialize_pair_name-$$, initialize_pair_entry-$$
dd construct_name-$$, construct_entry-$$
dd image_classes_name-$$, image_classes_entry-$$
dd root_export-$$, root_class-$$, root_meta_export-$$, root_meta-$$
dd alloc_export-$$, objc_alloc-$$
dd object_class_name-$$, object_class-$$, superclass_name-$$, superclass-$$
dd indexed_name-$$, indexed_entry-$$
dd class_name_export-$$, public_name_entry-$$, meta_name-$$, public_meta_entry-$$
dd add_method_name-$$, add_method_entry-$$
dd add_property_name-$$, add_property_entry-$$, get_property_name-$$, get_property_entry-$$
dd property_name_name-$$, property_name_entry-$$, property_attrs_name-$$, property_attrs_entry-$$
dd stret_name-$$, msg_send_stret-$$, super_stret_name-$$, msg_send_super2_stret-$$
dd get_protocol_export-$$, lookup_protocol-$$, protocol_name_export-$$, protocol_name-$$
dd protocol_description_name-$$, protocol_description_entry-$$
dd add_protocol_export-$$, add_protocol_entry-$$, conforms_export-$$, conforms_entry-$$
dd copy_protocols_export-$$, copy_protocols_entry-$$
dd instance_method_export-$$, instance_method-$$, responds_export-$$, class_responds-$$
dd instance_size_export-$$, size_entry-$$, variable_export-$$, variable_entry-$$
dd layout_export-$$, layout_entry-$$, is_meta_export-$$, meta_entry-$$
dd ivar_name_export-$$, ivar_name_entry-$$, ivar_offset_export-$$, offset_entry-$$
dd get_ivar_name-$$, get_ivar_entry-$$, set_ivar_name-$$, set_ivar_entry-$$
dd strong_export-$$, strong_entry-$$
dd init_weak_name-$$, init_weak_entry-$$, store_weak_name-$$, store_weak_entry-$$
dd destroy_weak_name-$$, destroy_weak_entry-$$, load_weak_name-$$, load_weak_entry-$$
dd replace_name-$$, replace_entry-$$, set_imp_name-$$, set_imp_entry-$$
dd types_name-$$, types_entry-$$
dd mutation_name-$$, unsupported-$$
dd eh_id_name-$$, eh_id-$$, eh_vtable_name-$$, eh_vtable-$$
dd retain_name-$$, retain_entry-$$, release_name-$$, release_entry-$$
dd retain_block_name-$$, retain_block_entry-$$
dd auto_name-$$, auto_entry-$$, auto_return_name-$$, auto_entry-$$
dd retain_return_name-$$, retain_entry-$$, retain_auto_return_name-$$, retain_auto_entry-$$
dd push_name-$$, push_entry-$$, pop_name-$$, pop_entry-$$
dd retain_auto_name-$$, retain_auto_entry-$$, required_name-$$, required_entry-$$
dd property_load_name-$$, property_load_entry-$$, property_store_name-$$, property_store_entry-$$
dd property_copy_name-$$, property_copy_entry-$$
dd property_atomic_name-$$, property_atomic_entry-$$
dd property_atomic_copy_name-$$, property_atomic_copy_entry-$$
dd attribute_list_name-$$, attribute_list_entry-$$
dd ivar_type_export-$$, ivar_type_entry-$$
exports_end:
; Grow the export table without moving existing entry points.
times 0x262-($-$$) db 0
initialize_pair_entry: jmp guest_initialize_pair
extern guest_indexed_ivars
indexed_name: db '_object_getIndexedIvars',0
indexed_entry: jmp guest_indexed_ivars
extern guest_get_ivar, guest_set_ivar
align 8, db 0
eh_id: dq eh_address_point, eh_id_name + 13, 0
get_protocol_export: db '_objc_getProtocol',0
protocol_name_export: db '_protocol_getName',0
add_protocol_export: db '_class_addProtocol',0
conforms_export: db '_class_conformsToProtocol',0
copy_protocols_export: db '_class_copyProtocolList',0
add_protocol_entry: jmp guest_add_protocol
conforms_entry: jmp guest_conforms
copy_protocols_entry: jmp guest_copy_protocols
instance_method_export: db '_class_getInstanceMethod',0
responds_export: db '_class_respondsToSelector',0
instance_size_export: db '_class_getInstanceSize',0
variable_export: db '_class_getInstanceVariable',0
layout_export: db '_class_getIvarLayout',0
is_meta_export: db '_class_isMetaClass',0
ivar_name_export: db '_ivar_getName',0
ivar_offset_export: db '_ivar_getOffset',0
size_entry: jmp instance_size
variable_entry: jmp ivar_lookup
layout_entry: jmp ivar_layout
meta_entry: jmp is_meta
ivar_name_entry: jmp ivar_name
offset_entry: jmp ivar_offset
strong_export: db '_objc_storeStrong',0
strong_entry: jmp store_strong
extern guest_init_weak, guest_store_weak, guest_destroy_weak, guest_load_weak_retained
init_weak_name: db '_objc_initWeak',0
store_weak_name: db '_objc_storeWeak',0
destroy_weak_name: db '_objc_destroyWeak',0
load_weak_name: db '_objc_loadWeakRetained',0
init_weak_entry: jmp guest_init_weak
store_weak_entry: jmp guest_store_weak
destroy_weak_entry: jmp guest_destroy_weak
load_weak_entry: jmp guest_load_weak_retained
replace_entry: jmp replace_method
set_imp_entry: jmp set_imp
types_entry: jmp handle_types
send_name:   db '_objc_msgSend',0
stret_name:  db '_objc_msgSend_stret',0
super_stret_name: db '_objc_msgSendSuper2_stret',0
cache_name:  db '__objc_empty_cache',0
vtable_name: db '__objc_empty_vtable',0
super_name:  db '_objc_msgSendSuper2',0
get_name:    db '_objc_getClass',0
root_export: db '_OBJC_CLASS_$_NSObject',0
root_meta_export: db '_OBJC_METACLASS_$_NSObject',0
alloc_export: db '_objc_alloc',0
object_class_name: db '_object_getClass',0
superclass_name: db '_class_getSuperclass',0
class_name_export: db '_class_getName',0
meta_name: db '_objc_getMetaClass',0
add_method_name: db '_class_addMethod',0
add_method_entry: jmp add_method
add_property_entry: jmp guest_add_property
get_property_entry: jmp guest_get_property
property_name_entry: jmp guest_property_name
property_attrs_entry: jmp guest_property_attrs
add_property_name: db '_class_addProperty',0
get_property_name: db '_class_getProperty',0
property_name_name: db '_property_getName',0
property_attrs_name: db '_property_getAttributes',0
empty_name: db 0

align 16, db 0
empty_cache:  dq 0,0
empty_vtable: dq 0

; Darwin-linked loader contract: immutable inspected Mach header in __TEXT,
; segments at preferred addresses, and private stacks. Restrict
; metadata to image mappings rather than following pointers across holes.
IMAGE_BASE equ 0x100000000
STACK_BASE equ 0x60000000
WORKER_STACK_BASE equ 0x60f90000
WORKER_STACK_TOP equ 0x61010000
LIB_BASE equ 0x50000000
DYLIB_HEADER equ LIB_BASE-20    ; loader-written u32 guest VA, zero if absent
CATEGORY_SLOT equ LIB_BASE-24   ; inspected __objc_catlist slot, zero if absent
LIB_HEADERS equ LIB_BASE-256   ; loader-written u32 header VAs, indexed by bitmap bit
LIB_MASK equ LIB_BASE-8       ; loader's read-only bitmap of present RX pages
BODY_BEGIN equ LIB_BASE-32    ; loader-published RX metadata range, empty on older images
BODY_END equ LIB_BASE-28
OBJECTS_BASE equ LIB_BASE+4096*5 ; slot five is private RW/NX, never in LIB_MASK
INSTANCE_BASE equ 0x60800000
INSTANCE_END equ LIB_BASE-64    ; INS2 exclusive end and first count

objc_alloc:
    lea rsi,[rel root_alloc_name] ; respect the receiver's +alloc override
msg_send:
    test rdi,rdi
    jz nil_result
    mov r11d,8                  ; instance's isa
    jmp dispatch
msg_send_super2:
    mov r11d,16                 ; objc_super: receiver and lexical class
dispatch:
    call lookup_imp
    jmp r11

msg_send_stret:
    test rsi,rsi
    jnz .receiver
    mov rax,rdi                 ; nil: return destination without writing it
    ret
.receiver:
    mov r11d,8
    jmp dispatch_stret
msg_send_super2_stret:
    mov r11d,16
dispatch_stret:
    ; The hidden result address precedes self and _cmd. Normalize just the
    ; lookup arguments, then tail-call the IMP with its original sret ABI.
    push rdi
    mov rdi,rsi
    mov rsi,rdx
    call lookup_imp
    mov rsi,rdi                 ; actual self, including for a super send
    pop rdi
    jmp r11

; Private lookup code has no exported address or method_t entry. Moving it
; into the RX body keeps the public class and call trampolines in page one.
section .text
lookup_imp:
    ; Preserve integer arguments (including variadic AL), XMM arguments,
    ; callee-saved state, and the original return address and stack arguments.
    push rax
    push rcx
    push rbx
    push r12
    push r13
    push r14
    push r15
    mov r14d,r11d
    mov rax,rsi
    call name_length
    mov ebx,r10d                ; bytes including NUL
    mov rax,rdi
    call receiver_span
    cmp rcx,r14
    jb unsupported
    mov r12,[rdi]               ; isa (class for an instance, metaclass for a class)
    cmp r14d,16
    jne .begin_lookup
    ; Super2 starts one level above the *lexical* class (metaclass for
    ; a class method). The IMP still receives the original self in RDI.
    mov rax,[rdi+8]
    mov rdi,r12
    call check_published_pair
    call check_class
    mov r12,[rax+8]
    mov rax,rdi                 ; Super2's actual self, not its objc_super
    call receiver_span
    cmp rcx,8
    jb unsupported
.begin_lookup:
    ; A metaclass or super send may skip the receiver's own pair. Foundation
    ; also embeds ordinary receivers at word boundaries in the same arena.
    mov rax,rdi
    call pair_region
    jnc .ready
    call find_pair
    jc .pair_receiver
    mov r10,IMAGE_BASE
    cmp rdi,r10
    jb .ready
    ; __bss can hold an ordinary constructed instance, but cannot hold a
    ; compiler-emitted class. Even a copied root metaclass must not dispatch.
    mov rax,[rdi]
    call class_ro_data
    test byte [rax],1
    jnz unsupported
    jmp .ready
.pair_receiver:
    call pair_checked
    test r11b,1
    jz unsupported
.ready:
    mov rax,[rdi]               ; also validate real isa on a lexical super send
    call check_published_pair
    jnc .lookup
    ; A class send may not borrow a published metaclass through a copied isa.
    test byte [rcx],1
    jz .lookup
    mov rax,rdi
    call find_pair
    jnc unsupported
    call pair_checked
.lookup:
    call lookup_method
    test r11,r11
    jz unsupported              ; ordinary dispatch has no forwarding
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    pop rcx
    pop rax
    ret

; R12: first class, RSI/EBX: checked selector and length. Return R11: IMP
; (zero for a clean miss), R13: matching method_t. Never invoke the IMP.
lookup_method:
    mov r15d,64                 ; includes the first lookup, bounds cycles
.class:
    call direct_method
    test r11,r11
    jnz .found
    mov r12,[r12+8]
    test r12,r12
    jz .found                   ; own_method returned zero
    dec r15d
    jnz .class
    jmp unsupported
.found:
    ret

; Search one class only: registration may override an inherited method,
; but cannot replace an existing entry (including an attached category).
direct_method:
    mov r13d,ADDED_BEGIN+8
.row:
    cmp qword [r13-8],0
    je .static
    cmp [r13-8],r12
    jne .next
    mov rax,r12
    call class_ro_data
    call match_method
    test r11,r11
    jnz added_imp               ; recheck the IMP from the writable guest row
.next:
    add r13,32
    cmp r13d,ADDED_END
    jb .row
.static:
    call main_category_method
    test r11,r11
    jnz .done
    cmp dword [abs CATEGORY_SLOT],0
    je own_method
    call category_method
    test r11,r11
    jz own_method
.done:
    ret

; R12 class or metaclass, RSI selector, EBX length including NUL. Return
; its own executable IMP in R11 (zero if absent), not an inherited method.
own_method:
    ; An additional static root method, shared by reflection and super sends.
    ; Keep the existing root class and public header layout unchanged.
    cmp r12,DARWIN_ROOT_CLASS
    jne .maybe_meta
    lea r13,[rel root_auto_method]
    call match_method
    test r11,r11
    jnz .found
    jmp .category
.maybe_meta:
    cmp r12,DARWIN_ROOT_META
    jne .base
.category:
    test byte [abs 0x4ffffff8],4    ; Foundation selected in this activation
    jz .base
    cmp dword [abs 0x50002920],'FRC1'
    jne .base
    mov rax,[abs 0x50002928]       ; immutable Foundation NSObject category
    cmp r12,DARWIN_ROOT_META
    jne .lookup
    mov eax,[abs 0x50002924]       ; optional class list (zero in original FRC1)
.lookup:
    call method_list_lookup        ; normal method_t bounds and executable IMP checks
    test r11,r11
    jnz .found
.base:
    mov rax,r12
    call class_ro_data
    mov rax,[rax+32]            ; class_ro_t.baseMethods
    jmp method_list_lookup
.found:
    ret
method_list_lookup:
    test rax,rax
    jz .absent
    test al,7
    jnz unsupported
    call image_span
    cmp rcx,8
    jb unsupported
    cmp dword [rax],24          ; exactly three absolute pointers, no flags
    jne unsupported
    mov r14d,[rax+4]
    cmp r14d,256
    ja unsupported
    imul r10,r14,24
    add r10,8
    cmp rcx,r10                 ; entire list must fit before traversal
    jb unsupported
    lea r13,[rax+8]
.method:
    test r14d,r14d
    jz .absent
    call match_method
    test r11,r11
    jnz .done
    add r13,24
    dec r14d
    jmp .method
.absent:
    xor r11d,r11d
.done:
    ret

match_method:
    mov rax,[r13]               ; method_t.name, .types, .imp
    call name_length
    cmp r10d,ebx
    jne .absent
    xor ecx,ecx
.compare:
    mov r11b,[rsi+rcx]
    cmp r11b,[rax+rcx]
    jne .absent
    inc ecx
    cmp ecx,ebx
    jb .compare
    mov rax,[r13+16]
    call image_span
    test r11b,4                 ; only jump into executable guest memory
    jz unsupported
    mov r11,rax
    call overlay_slot
    jnz .original
    mov rax,[rcx+24]
    jmp added_imp
.original:
    ret
.absent:
    xor r11d,r11d
    ret

; Find a replacement for static Method R13 without changing the handle. ZF
; indicates a hit; on a miss RCX is the free row or ADDED_END.
overlay_slot:
    lea r10,[r13+1]
    mov ecx,ADDED_BEGIN
.scan:
    cmp [rcx],r10
    je .done
    cmp qword [rcx],0
    je .miss
    add ecx,32
    cmp ecx,ADDED_END
    jb .scan
.miss:
    test ecx,ecx
.done:
    ret

; Validate the complete method record before reading its type or original IMP.
handle_span:
    test dil,7
    jnz unsupported
    cmp rdi,ADDED_BEGIN+8
    jb .static
    cmp rdi,ADDED_END
    jae .static
    lea rax,[rdi-8]
    test al,31
    jnz unsupported
    cmp qword [rax],0
    je unsupported
    test byte [rax],1
    jnz unsupported
    ret
.static:
    mov rax,rdi
    call image_span
    cmp rcx,24
    jb unsupported
    ret

handle_types:
    test rdi,rdi
    jz nil_result
    call handle_span
    mov rax,[rdi+8]
    jmp name_length

; GCD2 queue-page byte 0x101 serializes all method writers. Older libSystem
; launches are single-context and need no queue mapping. Lookup never takes
; this lock or calls an IMP; a checked failure terminates the activation.
METHOD_LOCK equ 0x61010101
method_writer_enter:
    cmp dword [abs LIB_BASE+4092],'GCD2'
    jne .done
.try:
    mov r11b,1
    xchg r11b,[abs METHOD_LOCK]
    test r11b,r11b
    jz .done
    pause
    jmp .try
.done:
    ret

method_writer_leave:
    cmp dword [abs LIB_BASE+4092],'GCD2'
    jne .done
    mov byte [abs METHOD_LOCK],0
.done:
    ret

replace_method:
    call method_writer_enter
    call replace_method_locked
    jmp method_writer_leave
replace_method_locked:
    test rdi,rdi
    jz nil_result
    test rsi,rsi
    jz nil_result
    test rdx,rdx
    jz nil_result
    push rbx
    push r12
    push r13
    push r14
    push rcx
    push rdx
    push rsi
    mov r12,rdi
    call require_editable
    pop rsi
    mov rax,rsi
    call name_length
    mov ebx,r10d
    call direct_method
    mov rdi,r13
    mov rax,r12
    pop rdx
    pop rcx
    pop r14
    pop r13
    pop r12
    pop rbx
    test r11,r11
    jz .add
    mov rsi,rdx
    jmp set_imp_locked
.add:
    mov rdi,rax
    call add_method_locked
    test eax,eax
    jz unsupported              ; no return value distinguishes capacity from success
    jmp nil_result

set_imp:
    call method_writer_enter
    call set_imp_locked
    jmp method_writer_leave
set_imp_locked:
    test rdi,rdi
    jz nil_result
    test rsi,rsi
    jz nil_result
    call handle_span
    push rdi
    push rsi
    mov rsi,rdi                 ; changing this particular Method
    xor edi,edi
    call weak_check_edit
    pop rsi
    pop rdi
    mov rax,rsi
    call added_imp
    cmp rdi,ADDED_BEGIN
    jb .static
    cmp rdi,ADDED_END
    jae .static
    mov rax,[rdi+16]
    call added_imp
    mov [rdi+16],rsi
    ret
.static:
    push r13
    mov r13,rdi
    call overlay_slot
    jz .existing
    cmp ecx,ADDED_END
    je unsupported
    push rcx
    mov rax,[rdi+16]
    call image_span
    test r11b,4
    jz unsupported
    pop rcx
    mov [rcx+24],rsi
    lea r10,[rdi+1]
    mov [rcx],r10               ; publish the overlay after its aligned IMP
    jmp .done
.existing:
    push rcx
    mov rax,[rcx+24]
    call added_imp
    pop rcx
    mov [rcx+24],rsi
.done:
    pop r13
    ret

; Six (Class, method_t) rows in the cleared launch stack, after the largest
; possible argv/apple vector and before its strings. No writes to class_t.
ADDED_BEGIN equ STACK_BASE+0xfd40
ADDED_END equ STACK_BASE+0xfe00
add_method:
    call method_writer_enter
    call add_method_locked
    jmp method_writer_leave
add_method_locked:
    test rdi,rdi
    jz .no
    test rsi,rsi
    jz .no
    test rdx,rdx
    jz .no
    test rcx,rcx
    jz .no                     ; this subset requires a type encoding
    push rbx
    push r12
    push r13
    push r14
    mov r12,rdi
    push rcx                    ; types, IMP and SEL across class lookup
    push rdx
    push rsi
    call require_editable
    pop rsi
    mov rax,rsi
    call name_length
    test r11b,2                 ; borrow only immutable names for this launch
    jnz unsupported
    mov ebx,r10d
    call direct_method
    pop rdx
    pop rdi                     ; types
    xor eax,eax
    test r11,r11
    jnz .done
    mov rax,rdx
    call added_imp
    mov rax,rdi
    call name_length
    test r11b,2
    jnz unsupported
    mov ecx,ADDED_BEGIN
.slot:
    cmp qword [rcx],0
    je .insert
    add ecx,32
    cmp ecx,ADDED_END
    jb .slot
    xor eax,eax
    jmp .done
.insert:
    push rcx
    push rdi
    push rsi
    push rdx
    mov rdi,r12                 ; introducing this selector on this class
    mov rdx,rsi
    xor esi,esi
    call weak_check_edit
    pop rdx
    pop rsi
    pop rdi
    pop rcx
    mov [rcx+8],rsi
    mov [rcx+16],rdi
    mov [rcx+24],rdx
    mov [rcx],r12               ; x86 store order: publish immutable key last
    mov eax,1
.done:
    pop r14
    pop r13
    pop r12
    pop rbx
    ret
.no:
    xor eax,eax
    ret

; RAX: candidate IMP. An RX Mach-O segment also holds names, constants and
; load commands. Only accept the app or bundled dylib's instruction section.
added_imp:
    push rbx
    mov r11,IMAGE_BASE
    xor ebx,ebx
    cmp rax,r11
    jae .image
    mov ebx,[abs DYLIB_HEADER]
    test ebx,ebx
    jz unsupported
    cmp rax,rbx
    jb unsupported
.image:
    call image_span             ; R10: containing inspected segment command
    test r11b,4
    jz unsupported
    mov ecx,[r10+64]
    lea r11,[r10+72]
.section:
    test ecx,ecx
    jz unsupported
    mov r10,'__text'
    cmp [r11],r10
    jne .next
    cmp qword [r11+8],0
    jne .next
    test dword [r11+64],0x80000000 ; S_ATTR_PURE_INSTRUCTIONS
    jz unsupported
    mov r10,rax
    sub r10,rbx
    sub r10,[r11+32]
    jb .next
    cmp r10,[r11+40]
    jb .found
.next:
    add r11,80
    dec ecx
    jmp .section
.found:
    mov r11,rax
    pop rbx
    ret
section .provider
nil_result:
    xor eax,eax
    xor edx,edx
    pxor xmm0,xmm0              ; integer/pointer and float/double scalar returns
    ret

section .text
; RAX: pointer, RCX: bytes left in a stack or zero. Keep main's existing
; range. The optional worker stack is known to exist only when running on it.
stack_span:
    cmp rax,STACK_BASE
    jb .miss
    mov ecx,STACK_BASE+65536
    cmp rax,rcx
    jb .inside
    cmp rsp,WORKER_STACK_BASE
    jb .miss
    mov ecx,WORKER_STACK_TOP
    cmp rsp,rcx
    jae .miss
    cmp rax,WORKER_STACK_BASE
    jb .miss
    cmp rax,rcx
    jae .miss
.inside:
    sub rcx,rax
    ret
.miss:
    xor ecx,ecx
    ret

; ARC also receives libSystem heap blocks, which are not general ObjC
; message receivers. Only inspect their isa here, never widen receiver_span.
global ownership_isa
ownership_isa:
    mov rax,rdi
    lea rcx,[rax-0x60010000]
    cmp rcx,4096
    jb .heap
    lea rcx,[rax-0x61010300]       ; HEP1 payload only, never queue metadata
    cmp rcx,2048
    jae .graphical
    cmp dword [abs 0x4fffffcc],0x61010300
    jne .receiver
    jmp .heap
.graphical:
    lea rcx,[rax-0x60810000]
    cmp rcx,32768
    jae .receiver
    cmp dword [abs 0x4fffffc4],0x60810000
    jne .receiver
.heap:
    test al,7
    jnz unsupported
    bt dword [abs LIB_MASK],0
    jnc unsupported
    jmp .read
.receiver:
    call receiver_span
    cmp rcx,8
    jb unsupported
.read:
    mov rax,[rdi]
    ret

receiver_span:
    test al,7
    jnz unsupported
    call stack_span             ; includes the compiler's stack-local objc_super
    jnz .done
    cmp rax,INSTANCE_BASE
    jb .legacy
    mov r11d,[abs INSTANCE_END]
    test r11d,r11d
    jnz .have_end
    mov r11d,INSTANCE_BASE+16384 ; INS1 loader (base without an end)
.have_end:
    cmp rax,r11
    jae .legacy
    cmp dword [abs LIB_BASE-56],INSTANCE_BASE
    jne unsupported
    lea rcx,[rax-INSTANCE_BASE]
    test cl,15
    jnz unsupported
    cmp ecx,32
    jb unsupported
    shr ecx,4
    cmp dword [r11+rcx*4],0
    je unsupported
    mov ecx,r11d
    sub rcx,rax
    ret
.legacy:
    cmp rax,OBJECTS_BASE
    jb image_span
    cmp rax,OBJECTS_BASE+4096
    jae cf_receiver_span
    mov ecx,OBJECTS_BASE+4096
    sub rcx,rax
.done:
    ret

check_class:
    test al,7
    jnz unsupported
    call pair_region
    jc pair_info
    call image_span
    cmp rcx,40                  ; class_t: isa, superclass, cache[16], data
    jb unsupported
    clc
    ret

class_ro_data:
    call check_class
    jnc .static
    mov rax,rcx                 ; exact class_ro_t checked by pair_info
    ret
.static:
    mov rax,[rax+32]
    test al,7                   ; only untagged class_ro_t*, not Swift data
    jnz unsupported
    call image_span
    cmp rcx,72
    jb unsupported
    test dword [rax],0xc0000000 ; future or realized data is not a static RO
    jnz unsupported
    ret

; Input RAX: guest metadata or code VA. Output RCX: readable bytes
; remaining, R11D: permissions. Never follow a pointer into a library hole.
image_span:
    cmp rax,LIB_BASE
    jb unsupported
    mov r11,IMAGE_BASE
    cmp rax,r11
    jae .main
    mov r11d,[abs DYLIB_HEADER]
    test r11d,r11d
    jz .provider
    cmp rax,r11
    jae .bundled
.provider:
    cmp rax,0x50163000
    jb .other_bodies
    mov ecx,[abs 0x50003ff8]   ; this provider's loader-checked sized format
    add rcx,0x50163000-4096
    sub rcx,rax
    ja .rx
.other_bodies:
    ; Three loader-published [begin,end) pairs. Unused pairs are zero.
    mov r11d,BODY_BEGIN-16
.body:
    cmp eax,[r11]
    jb .next_body
    mov ecx,[r11+4]
    sub rcx,rax
    ja .rx
.next_body:
    add r11,8
    cmp r11d,BODY_END
    jb .body
.headers:
    mov rcx,rax
    and rcx,-4096
    mov r11d,[abs LIB_MASK]
.header:
    bsf r10d,r11d
    jz unsupported
    btr r11d,r10d
    mov r10d,[abs LIB_HEADERS+r10*4]
    cmp rcx,r10
    jne .header
    mov ecx,eax
    and ecx,4095
    neg ecx
    add ecx,4096
.rx:
    mov r11d,5
    ret
.bundled:
    push rbx
    mov ebx,r11d                ; inspected dylib has preferred address zero
    jmp .commands
.main:
    push rbx
    xor ebx,ebx                 ; slide for the main executable is zero
.commands:
    mov r10d,[r11+16]           ; immutable, loader-inspected load commands
    add r11,32
.command:
    test r10d,r10d
    jz unsupported
    cmp dword [r11],0x19        ; LC_SEGMENT_64
    jne .advance
    test byte [r11+60],1        ; initprot; excludes __PAGEZERO
    jz .advance
    test ebx,ebx
    jz .range
    cmp dword [r11+60],1        ; LINKEDIT is not ObjC metadata (DATA_CONST starts at 3)
    je .advance
.range:
    mov rcx,[r11+24]            ; vmaddr
    add rcx,rbx
    cmp rax,rcx
    jb .advance
    add rcx,[r11+32]            ; vmaddr + vmsize
    sub rcx,rax
    ja .found
.advance:
    mov ecx,[r11+4]
    add r11,rcx
    dec r10d
    jmp .command
.found:
    pop rbx
    mov r10,r11                 ; Mach-O segment for added_imp's section check
    mov r11d,[r11+60]
    test byte [r10+68],16       ; SG_READ_ONLY: staging write permission is gone
    jz .done
    and r11d,~2
.done:
    ret

; Input RAX: selector name in the compiler-emitted image. Output R10D:
; length including NUL; refuse empty, overlong and unterminated names.
name_length:
    call image_span
bounded_name_length:             ; RCX is the validated, nonzero readable span
    xor r10d,r10d
.byte:
    cmp byte [rax+r10],0
    lea r10d,[r10+1]
    je .end
    cmp r10d,256
    jae unsupported
    cmp r10,rcx
    jb .byte
    jmp unsupported
.end:
    cmp r10d,1
    je unsupported
    ret

section .provider
unsupported:
    mov edi,127
    mov eax,0x2000001           ; Darwin Unix exit; no forwarding or fake result
    syscall
    ud2

%include "darwin-objc-root.inc"
%include "darwin-objc-class-lookup.inc"
%include "darwin-objc-load.inc"
section .text
%include "darwin-objc-category.inc"

align 8, db 0
extern root_autorelease, pool_push, pool_pop
root_auto_method: dq auto_selector, root_method_type, root_autorelease
auto_selector: db 'autorelease',0
retain_auto_body:
    sub rsp,8
    call retain_entry
    add rsp,8
    mov rdi,rax
    jmp auto_entry

section .provider
lookup_name: db '_objc_lookUpClass',0
extern guest_sel_get_uid
sel_uid_name: db '_sel_getUid',0
sel_uid_entry: jmp guest_sel_get_uid
mutation_name: db '_objc_enumerationMutation',0
extern guest_protocol_method_description
protocol_description_name: db '_protocol_getMethodDescription',0
protocol_description_entry: jmp guest_protocol_method_description
eh_vtable_name: db '_objc_ehtype_vtable',0
eh_id_name: db '_OBJC_EHTYPE_id',0
retain_name: db '_objc_retain',0
release_name: db '_objc_release',0
auto_name: db '_objc_autorelease',0
auto_return_name: db '_objc_autoreleaseReturnValue',0
retain_return_name: db '_objc_retainAutoreleasedReturnValue',0
retain_auto_return_name: db '_objc_retainAutoreleaseReturnValue',0
retain_auto_name: db '_objc_retainAutorelease',0
required_name: db '_objc_getRequiredClass',0
required_entry:
    sub rsp,8
    call guest_lookup_class
    add rsp,8
    test rax,rax
    jz unsupported
    ret
push_name: db '_objc_autoreleasePoolPush',0
pop_name: db '_objc_autoreleasePoolPop',0
retain_block_name: db '_objc_retainBlock',0
extern arc_retain_block, arc_retain, arc_release, arc_autorelease
retain_block_entry: jmp arc_retain_block
retain_entry: jmp arc_retain
release_entry: jmp arc_release
auto_entry: jmp arc_autorelease
retain_auto_entry: jmp retain_auto_body
push_entry: jmp pool_push
pop_entry: jmp pool_pop

replace_name: db '_class_replaceMethod',0
set_imp_name: db '_method_setImplementation',0
types_name: db '_method_getTypeEncoding',0
allocate_pair_name: db '_objc_allocateClassPair',0
register_pair_name: db '_objc_registerClassPair',0
allocate_pair_entry: jmp guest_allocate_pair
register_pair_entry: jmp guest_register_pair
extern guest_construct_instance
construct_name: db '_objc_constructInstance',0
construct_entry: jmp guest_construct_instance
extern guest_copy_image_classes
image_classes_name: db '_objc_copyClassNamesForImage',0
image_classes_entry: jmp guest_copy_image_classes
pair_lookup_entry: jmp guest_lookup_class
public_meta_entry: jmp public_meta
public_name_entry: jmp public_name
section .text
public_meta:
    sub rsp,8
    call guest_lookup_class
    add rsp,8
    mov rdi,rax
    jmp object_class

public_name:
    mov rax,rdi
    call pair_region
    jnc class_name
    jmp guest_pair_name

; Allocation lifetime: the existing arena or permanent zerofill cells in the
; main executable. Return CF; never add new ranges to image_span. Preserve
; all dispatch arguments and RAX. The C leaf uses preserve_all.
extern pair_bss_bytes
pair_region:
    cmp rax,OBJECTS_BASE
    jb .no
    cmp rax,OBJECTS_BASE+4096
    jb .yes
    mov r10,IMAGE_BASE
    cmp rax,r10
    jb .no
    push rdi
    push rax
    mov rdi,rax
    call pair_bss_bytes
    test rax,rax
    pop rax
    pop rdi
    jz .no
.yes:
    stc
    ret
.no:
    clc
    ret

; Only these exact, published class_t addresses admit arena class_ro_t data.
; Never make the arena a valid image_span, IMP, or static metadata range.
; Return RCX=RO, R11=ordinary class | live; clobber R10 as image_span does.
pair_info:
    call find_pair
    jnc unsupported
pair_checked:
    ; RCX points at the two expected headers' links and the owned RO pair.
    ; Do not trust mutable caller data bits, isa or superclass on later use.
    test al,7
    jnz unsupported
    cmp rax,OBJECTS_BASE+32
    jb unsupported
    cmp rax,OBJECTS_BASE+4096-40
    jbe .header
    push rdi
    push rax
    push r11
    mov rdi,rax
    call pair_bss_bytes
    cmp rax,256                 ; objc-internal.h: 32 pointers per buffer
    pop r11
    pop rax
    pop rdi
    jb unsupported
.header:
    cmp rax,r10
    jne .meta
    mov r10,[rcx]
    cmp [rax],r10
    jne unsupported
    mov r10,[rcx+8]
    add rcx,32
    test byte [rcx],1
    jnz unsupported
    jmp .check
.meta:
    mov r10,[rcx+16]
    cmp [rax],r10
    jne unsupported
    mov r10,[rcx+24]
    add rcx,104
    test byte [rcx],1
    jz unsupported
.check:
    cmp [rax+8],r10
    jne unsupported
    cmp [rax+32],rcx
    jne unsupported
    ; New pairs have no static method list. Their executable methods live
    ; exclusively in the existing, instruction-section-checked edit rows.
    cmp qword [rcx+32],0
    jne unsupported
    test dword [rcx],~3         ; only RO_ROOT and RO_META are valid here
    jnz unsupported
    stc
    ret

find_pair:
    mov ecx,0x50172f80           ; eight C PairSlots at the end of the count page
.scan:
    mov r11,[rcx]                ; x86 acquire; a zero key ends the table
    test r11,r11
    jz .miss
    mov r10,r11
    and r10,-2
    push rcx
    mov rcx,[rcx+8]
    cmp rcx,OBJECTS_BASE+32
    jb unsupported
    cmp rcx,OBJECTS_BASE+4096-176
    ja unsupported
    test cl,15
    jnz unsupported
    cmp rax,r10
    je .found
    cmp rax,[rcx]
    je .found
    pop rcx
    add ecx,16
    cmp ecx,0x50173000
    jb .scan
.miss:
    clc
    ret
.found:
    add rsp,8
    stc
    ret

check_published_pair:
    call pair_region
    jnc .done
    call pair_info
    test r11b,1
    jz unsupported
    stc
.done:
    ret

global require_editable
require_editable:
    mov rax,rdi
    call pair_region
    jc pair_info                 ; class_addMethod also accepts a pending pair
    jmp require_static

cf_receiver_span:
    ; Only the public isa of a live bridged object, never its reference count.
    lea rcx,[rax-0x50008010]
    cmp rcx,4096
    jae image_span
    test cl,63
    jnz image_span
    bt dword [abs LIB_MASK],7
    jnc unsupported
    cmp qword [rax-16],0
    je unsupported
    mov ecx,[rax-8]
    cmp ecx,0x53545231
    je .bridged
    cmp ecx,0x43464431
    je .bridged
    cmp ecx,0x44415431
    je .bridged
    cmp ecx,0x52445331           ; file-backed CFReadStream / NSInputStream
    je .bridged
    cmp ecx,0x48555231           ; bridged NSURL, not the opaque FSRef URL tag
    je .bridged
    cmp ecx,0x4e554d31           ; boxed CFNumber / NSNumber
    je .bridged
    cmp ecx,0x4e525631           ; NSValue's nonretaining pointer box
    jne unsupported
.bridged:
    mov ecx,48
    ret

section .provider
extern guest_property_load, guest_property_store, guest_property_store_nonatomic_copy
extern guest_property_store_atomic, guest_property_store_atomic_copy
property_load_name: db '_objc_getProperty',0
property_store_name: db '_objc_setProperty',0
property_copy_name: db '_objc_setProperty_nonatomic_copy',0
property_atomic_name: db '_objc_setProperty_atomic',0
property_atomic_copy_name: db '_objc_setProperty_atomic_copy',0
property_load_entry: jmp guest_property_load
property_store_entry: jmp guest_property_store
property_copy_entry: jmp guest_property_store_nonatomic_copy
property_atomic_entry: jmp guest_property_store_atomic
property_atomic_copy_entry: jmp guest_property_store_atomic_copy
extern guest_copy_attribute_list
attribute_list_name: db '_property_copyAttributeList',0
attribute_list_entry: jmp guest_copy_attribute_list
get_ivar_name: db '_object_getIvar',0
get_ivar_entry: jmp guest_get_ivar
set_ivar_name: db '_object_setIvar',0
set_ivar_entry: jmp guest_set_ivar
initialize_pair_name: db '_objc_initializeClassPair',0
ivar_type_export: db '_ivar_getTypeEncoding',0
ivar_type_entry: jmp ivar_type

times (DARWIN_IMMUTABLE_METHODS-8-0x50003000)-($-$$) db 0
db 'RRC1',0,0,0,0
root_immutable_methods:
dd 24,3
dq class_retain_sel,root_method_type,root_retain
dq class_release_sel,class_release_type,root_release
dq zone_copy_name,.zone_type,.copy
.zone_type: db '@24@0:8^{_NSZone=}16',0
.copy: jmp root_retain            ; immutable copyWithZone: owns +1 on self

; Itanium type_info address point (two words past the exported symbol).
; libc++abi calls slot four to match an Objective-C exception object.
times (DARWIN_EH_ADDRESS_POINT-16-0x50003000)-($-$$) db 0
eh_vtable: dq 0, eh_id
eh_address_point:
    dq identity_return, identity_return, nil_result, nil_result
    dq eh_can_catch, nil_result, nil_result
    dq unsupported, unsupported, unsupported, unsupported

; Fixed intra-provider ABI. Feature bit 1 also reserves object-page word +20.
times 0xfc8-($-$$) db 0
db 'PRV1'                       ; owned provider return, entry at 0xfd9
times 0xfd0-($-$$) db 0
db 'OWR1'
    jmp root_observe            ; private register / load-retained / forget
times 0xfd9-($-$$) db 0
extern pool_defer_owned
    jmp pool_defer_owned
times 0xfe0-($-$$) db 0
    jmp method_types            ; bit 7: checked guest C lookup, no message send
times 0xfe8-($-$$) db 0
    jmp registered_class_name
times 0xff0-($-$$) db 0
    jmp msg_send
times 4088-($-$$) db 0
extern provider_image_size
dd provider_image_size
dd 4095 | (1 << 12) | (1 << 13) | (1 << 14) | (1 << 15) | (1 << 16) | (1 << 17) | (1 << 18) ; ACX1, INS1, GHP1, INS2

section .text
global effective_imp
effective_imp:
    mov r11d,8
    call lookup_imp
    mov rax,r11
    ret

; C ABI: return {checked method_t, effective IMP} from this class only.
; Destructor chaining must not call an inherited body twice.
global direct_constructor, direct_destructor
direct_constructor:
    lea rsi,[rel ctor_name]
    mov ecx,ctor_end-ctor_name
    jmp direct_lifetime
direct_destructor:
    lea rsi,[rel dtor_name]
    mov ecx,dtor_end-dtor_name
direct_lifetime:
    push rbx
    push r12
    push r13
    push r14
    push r15
    mov r12,rdi
    mov ebx,ecx
    call direct_method
    xor eax,eax
    test r11,r11
    cmovnz rax,r13
    mov rdx,r11
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    ret
dtor_name: db '.cxx_destruct',0
dtor_end:
ctor_name: db '.cxx_construct',0
ctor_end:

global construction_span
construction_span:
    mov rax,rdi
    call stack_span
    jnz .done
    call image_span
    test r11b,2
    jz unsupported
.done:
    mov rax,rcx
    ret

; bool can_catch(catch_type, thrown_type, adjusted_payload&). Only an ObjC
; throw uses this address point. libc++abi expects even a failed typed match
; to unwrap the object once the thrown type is known to be Objective-C.
eh_can_catch:
    lea rax,[rel eh_address_point]
    cmp [rsi],rax
    jne .no
    mov rax,[rdx]
    mov rax,[rax]
    mov [rdx],rax
    lea rcx,[rel eh_id]
    cmp rdi,rcx
    je .yes
    mov r8,[rdi+16]
    test r8,r8                  ; missing weakly imported catch class
    jz .no
    mov rdi,rax
    call object_class
    mov r9d,64                  ; bound the same static superclass chain as dispatch
.class:
    test rax,rax
    jz .no
    cmp rax,r8
    je .yes
    mov rdi,rax
    call superclass
    dec r9d
    jnz .class
    jmp unsupported
.yes:
    mov eax,1
    ret
.no:
    xor eax,eax
    ret

global require_registered, property_base_list, property_category_list, protocol_base_list, image_bytes
global class_metadata
class_metadata:
    mov rax,rdi
    jmp class_ro_data

require_registered:
    mov rax,rdi
    call pair_region
    jnc require_static
    call pair_info
    test r11b,1
    jz unsupported
    ret
require_static:
    push rdi
    call class_name
    mov rdi,rax
    call lookup_class
    pop rdi
    test rax,rax
    jz unsupported
    cmp rax,rdi
    je .ok
    cmp [rax],rdi               ; registered metaclass of this name
    jne unsupported
.ok:
    ret

property_base_list:
    mov rax,rdi
    call class_ro_data
    mov rax,[rax+64]
    ret

protocol_base_list:
    mov rax,rdi
    call class_ro_data
    mov rax,[rax+40]
    ret

property_category_list:
    xor eax,eax
    cmp dword [abs CATEGORY_SLOT],0
    je .done
    push r13
    push r14
    call category_record
    xor eax,eax
    cmp rdi,r14
    jne .pop
    mov rax,[r13+40]            ; legacy category_t.instanceProperties
.pop:
    pop r14
    pop r13
.done:
    ret

image_bytes:
    mov rax,rdi
    call image_span
    mov rax,rcx
    ret
