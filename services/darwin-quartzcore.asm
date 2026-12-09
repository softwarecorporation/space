; Guest x86_64 transition descriptors only. No animation scheduling or rendering.
bits 64
org 0x5004c000
default rel
%include "darwin-objc-root-layout.inc"
MSG_SEND equ 0x50003ff0           ; libobjc's fixed guest dispatch trampoline

db 'SPDYLIB1'
dd 0, (exports_end-exports)/8
exports:
dd anim_export-$$, anim_class-$$, anim_meta_export-$$, anim_meta-$$
dd trans_export-$$, trans_class-$$, trans_meta_export-$$, trans_meta-$$
%macro constant_export 1
    dd %1_export-$$, %1_slot-$$
%endmacro
constant_export Fade
constant_export MoveIn
constant_export Push
constant_export Reveal
constant_export FromRight
constant_export FromLeft
constant_export FromTop
constant_export FromBottom
exports_end:

anim_export: db '_OBJC_CLASS_$_CAAnimation',0
anim_meta_export: db '_OBJC_METACLASS_$_CAAnimation',0
trans_export: db '_OBJC_CLASS_$_CATransition',0
trans_meta_export: db '_OBJC_METACLASS_$_CATransition',0
anim_name: db 'CAAnimation',0
trans_name: db 'CATransition',0

align 8, db 0
anim_class: dq anim_meta, DARWIN_ROOT_CLASS, 0, 0, anim_ro
anim_meta:  dq DARWIN_ROOT_META, DARWIN_ROOT_META, 0, 0, anim_meta_ro
trans_class: dq trans_meta, anim_class, 0, 0, trans_ro
trans_meta:  dq DARWIN_ROOT_META, anim_meta, 0, 0, trans_meta_ro
anim_ro: dd 0, 8, 8, 0
    dq 0, anim_name, 0, 0, 0, 0, 0
anim_meta_ro: dd 1, 40, 40, 0
    dq 0, anim_name, anim_class_methods, 0, 0, 0, 0
trans_ro: dd 0, 8, 24, 0       ; isa, type, subtype
    dq 0, trans_name, trans_methods, 0, 0, 0, 0
trans_meta_ro: dd 1, 40, 40, 0
    dq 0, trans_name, 0, 0, 0, 0, 0

anim_class_methods: dd 24, 1
    dq animation_sel, object_type, animation
trans_methods: dd 24, 5
    dq init_sel, object_type, trans_init
    dq type_sel, object_type, get_type
    dq subtype_sel, object_type, get_subtype
    dq set_type_sel, setter_type, set_type
    dq set_subtype_sel, setter_type, set_subtype
animation_sel: db 'animation',0
init_sel: db 'init',0
alloc_sel: db 'alloc',0
type_sel: db 'type',0
subtype_sel: db 'subtype',0
set_type_sel: db 'setType:',0
set_subtype_sel: db 'setSubtype:',0
object_type: db '@16@0:8',0
setter_type: db 'v24@0:8@16',0

; Export NSString * const variables (not the objects or their C strings).
%macro constant_slot 2
%1_export: db '_kCATransition', %str(%1),0
%1_bytes: db %2,0
align 8, db 0
%1_slot: dq %1_string
%endmacro
constant_slot Fade, 'fade'
constant_slot MoveIn, 'moveIn'
constant_slot Push, 'push'
constant_slot Reveal, 'reveal'
constant_slot FromRight, 'fromRight'
constant_slot FromLeft, 'fromLeft'
constant_slot FromTop, 'fromTop'
constant_slot FromBottom, 'fromBottom'

; Foundation's NSString layout: isa, NUL-terminated UTF-8 payload. Both the
; objects and the bytes are RX. Each row is exactly one 16-byte NSString.
%macro constant_object 1
%1_string: dq DARWIN_STRING_CLASS, %1_bytes
%endmacro
type_strings:
constant_object Fade
constant_object MoveIn
constant_object Push
constant_object Reveal
subtype_strings:
constant_object FromRight
constant_object FromLeft
constant_object FromTop
constant_object FromBottom
strings_end:

animation:
    ; Use the actual class receiver for allocation and the result for init.
    ; If the per-launch arena is full, messaging nil returns nil.
    sub rsp,8
    lea rsi,[alloc_sel]
    call MSG_SEND
    add rsp,8
    mov rdi,rax
    lea rsi,[init_sel]
    jmp MSG_SEND
trans_init:
    lea rax,[Fade_string]
    mov [rdi+8],rax
    mov qword [rdi+16],0
    mov rax,rdi
    ret
get_type:
    mov rax,[rdi+8]
    ret
get_subtype:
    mov rax,[rdi+16]
    ret

; A copy property can reuse an immutable constant. Accept only exact objects
; in the appropriate table, plus nil for the nullable subtype. Never borrow
; an arbitrary caller's string or dereference it to guess its mutability.
%macro require_constant 2
    mov rax,rdx
    sub rax,%1
    cmp rax,%2-%1
    jae unsupported
    test al,15
    jnz unsupported
%endmacro
set_type:
    require_constant type_strings, subtype_strings
    mov [rdi+8],rdx
    ret
set_subtype:
    test rdx,rdx
    jz .store
    require_constant subtype_strings, strings_end
.store:
    mov [rdi+16],rdx
    ret
unsupported:
    mov edi,127                  ; existing Darwin unsupported-operation exit
    mov eax,0x2000001
    syscall
    ud2

; All mutable descriptor fields belong to the receiver. Both workers use the
; counted libobjc allocator and the same eight immutable NSString constants.
times 4092-($-$$) db 0
db 'QCW1'
