; Static x86_64 ObjC2 provider. The loader maps this page RX and supplies a
; separate, initially zeroed RW/NX state page for each synchronous launch.
bits 64
org 0x50004000
default rel
APP_INSTANCE equ 0x50005000     ; isa, then a non-retaining delegate pointer

db 'SPDYLIB1'
dd 0, 2                         ; no startup entry
dd class_export-$$, app_class-$$, meta_export-$$, app_meta-$$
class_export: db '_OBJC_CLASS_$_NSApplication',0
meta_export:  db '_OBJC_METACLASS_$_NSApplication',0
app_name:     db 'NSApplication',0
shared_sel:   db 'sharedApplication',0
delegate_sel: db 'delegate',0
set_sel:      db 'setDelegate:',0
object_types: db '@16@0:8',0
setter_types: db 'v24@0:8@16',0

; Both chains stop here; this provider has no NSResponder superclass yet.
; class_t: isa, superclass, unused cache words, static class_ro_t pointer.
align 8, db 0
app_class: dq app_meta, 0, 0, 0, class_ro
app_meta:  dq app_meta, 0, 0, 0, meta_ro

class_ro:
    dd 0, 0, 16, 0              ; flags, instanceStart, instanceSize, reserved
    dq 0, app_name, instance_methods, 0, 0, 0, 0
meta_ro:
    dd 1, 40, 40, 0             ; RO_META
    dq 0, app_name, class_methods, 0, 0, 0, 0

instance_methods:
    dd 24, 2                    ; method_t {name, types, imp}
    dq delegate_sel, object_types, delegate
    dq set_sel, setter_types, set_delegate
class_methods:
    dd 24, 1
    dq shared_sel, object_types, shared_application

shared_application:
    mov eax, APP_INSTANCE
    lea rcx, [app_class]
    mov [rax], rcx              ; leave the delegate unchanged on repeated sends
    ret
delegate:
    mov rax, [rdi+8]
    ret
set_delegate:
    mov [rdi+8], rdx            ; Darwin x86_64: self, _cmd, delegate
    ret

times 4096-($-$$) db 0
