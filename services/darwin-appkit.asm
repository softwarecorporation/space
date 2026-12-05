; Static x86_64 ObjC2 provider. The loader maps this page RX and supplies a
; separate, initially zeroed RW/NX state page for each synchronous launch.
bits 64
org 0x50004000
default rel
%include "darwin-objc-root-layout.inc"
APP_INSTANCE equ 0x50005000     ; isa, then a non-retaining delegate pointer
APP_GLOBAL equ APP_INSTANCE+24  ; after libobjc's cursor, before its arena at +32
VIEW_FRAME equ 8                ; isa only in the bounded NSResponder base
VIEW_SIZE equ VIEW_FRAME + 32   ; +alloc rounds to 48 bytes, after arena offset 32

db 'SPDYLIB1'
dd 0, (exports_end-exports)/8   ; no startup entry
exports:
dd class_export-$$, app_class-$$, meta_export-$$, app_meta-$$
dd responder_export-$$, responder_class-$$, responder_meta_export-$$, responder_meta-$$
dd view_export-$$, view_class-$$, view_meta_export-$$, view_meta-$$
dd global_export-$$, APP_GLOBAL-0x50004000
dd active_name-$$, active_slot-$$, terminate_name-$$, terminate_slot-$$
dd recycle_name-$$, recycle_slot-$$
dd power_off_name-$$, power_off_slot-$$
dd regular_weight_name-$$, regular_weight-$$
exports_end:
global_export: db '_NSApp',0
app_name:     db 'NSApplication',0
responder_name: db 'NSResponder',0
view_name:      db 'NSView',0
shared_sel:   db 'sharedApplication',0
delegate_sel: db 'delegate',0
set_sel:      db 'setDelegate:',0
init_frame_sel: db 'initWithFrame:',0
frame_sel:      db 'frame',0
set_frame_sel:  db 'setFrame:',0
origin_sel:     db 'setFrameOrigin:',0
size_sel:       db 'setFrameSize:',0
object_types: db '@16@0:8',0
setter_types: db 'v24@0:8@16',0
init_frame_types: db '@48@0:8{CGRect={CGPoint=dd}{CGSize=dd}}16',0
frame_types:      db '{CGRect={CGPoint=dd}{CGSize=dd}}16@0:8',0
set_frame_types:  db 'v48@0:8{CGRect={CGPoint=dd}{CGSize=dd}}16',0
origin_types:     db 'v32@0:8{CGPoint=dd}16',0
size_types:       db 'v32@0:8{CGSize=dd}16',0

; ObjC2 class and metaclass follow parallel superclass chains. All metaclasses
; are instances of the root metaclass; NSObject's +alloc uses the receiver's RO.
%macro appkit_class 6 ; prefix, superclass, supermeta, size, instance methods, class methods
align 8, db 0
%1_class: dq %1_meta, %2, 0, 0, %1_ro
%1_meta:  dq DARWIN_ROOT_META, %3, 0, 0, %1_meta_ro
%1_ro:
    dd 0, 8, %4, 0              ; flags, instanceStart, instanceSize, reserved
    dq 0, %1_name, %5, 0, 0, 0, 0
%1_meta_ro:
    dd 1, 40, 40, 0             ; RO_META
    dq 0, %1_name, %6, 0, 0, 0, 0
%endmacro
appkit_class responder, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, 0, 0
appkit_class app, responder_class, responder_meta, 16, instance_methods, class_methods
times (DARWIN_VIEW_CLASS-0x50004000)-($-$$) db 0
appkit_class view, responder_class, responder_meta, VIEW_SIZE, view_methods, 0

instance_methods:
    dd 24, 2                    ; method_t {name, types, imp}
    dq delegate_sel, object_types, delegate
    dq set_sel, setter_types, set_delegate
class_methods:
    dd 24, 1
    dq shared_sel, object_types, shared_application
view_methods:
    dd 24, 5
    dq init_frame_sel, init_frame_types, store_frame
    dq frame_sel, frame_types, frame
    dq set_frame_sel, set_frame_types, store_frame
    dq origin_sel, origin_types, set_origin
    dq size_sel, size_types, set_size

shared_application:
    mov eax, APP_INSTANCE
    lea rcx, [app_class]
    mov [rax], rcx              ; leave the delegate unchanged on repeated sends
    mov [abs APP_GLOBAL], rax
    ret
delegate:
    mov rax, [rdi+8]
    ret
set_delegate:
    mov [rdi+8], rdx            ; Darwin x86_64: self, _cmd, delegate
    ret

; Test IEEE binary64 as bits. Nonfinite values fail even with guest FP
; exceptions unmasked; negative subnormals are not rounded to zero. Both
; signs of zero are valid extents. Validate the whole argument before storing.
%macro require_coordinate 2 ; GPR with raw bits, nonnegative required
    mov rax,%1
    add rax,rax                 ; sign -> CF, exponent -> top 11 bits
%if %2
    jz %%valid
    jc invalid_geometry
%endif
    shr rax,53
    cmp eax,0x7ff
    je invalid_geometry
%%valid:
%endmacro

times (DARWIN_VIEW_INIT_FRAME-0x50004000)-($-$$) db 0
store_frame:                    ; NSRect by value: on stack above return PC
    mov r8, [rsp+8]
    mov r9, [rsp+16]
    mov r10,[rsp+24]
    mov r11,[rsp+32]
    require_coordinate r8, 0
    require_coordinate r9, 0
    require_coordinate r10, 1
    require_coordinate r11, 1
    mov [rdi+VIEW_FRAME],r8
    mov [rdi+VIEW_FRAME+8],r9
    mov [rdi+VIEW_FRAME+16],r10
    mov [rdi+VIEW_FRAME+24],r11
    mov rax,rdi                 ; -initWithFrame: returns self; setter is void
    ret

frame:                          ; stret: RDI destination, RSI self, RDX _cmd
    movups xmm0,[rsi+VIEW_FRAME]
    movups xmm1,[rsi+VIEW_FRAME+16]
    movups [rdi],xmm0
    movups [rdi+16],xmm1
    mov rax,rdi
    ret

; CGPoint and CGSize each occupy the low doubles in XMM0 and XMM1.
set_origin:
    movq r8,xmm0
    movq r9,xmm1
    require_coordinate r8, 0
    require_coordinate r9, 0
    mov [rdi+VIEW_FRAME],r8
    mov [rdi+VIEW_FRAME+8],r9
    ret
set_size:
    movq r8,xmm0
    movq r9,xmm1
    require_coordinate r8, 1
    require_coordinate r9, 1
    mov [rdi+VIEW_FRAME+16],r8
    mov [rdi+VIEW_FRAME+24],r9
    ret
invalid_geometry:
    xor eax,eax                 ; initializer returns nil; setters leave frame intact
    ret

class_export: db '_OBJC_CLASS_$_NSApplication',0
meta_export:  db '_OBJC_METACLASS_$_NSApplication',0
responder_export:      db '_OBJC_CLASS_$_NSResponder',0
responder_meta_export: db '_OBJC_METACLASS_$_NSResponder',0
view_export:           db '_OBJC_CLASS_$_NSView',0
view_meta_export:      db '_OBJC_METACLASS_$_NSView',0
regular_weight_name: db '_NSFontWeightRegular',0
align 8, db 0
regular_weight: dq 0.0          ; const CGFloat, not an Objective-C object

; Each exported variable points to an immutable Foundation NSString.
active_name: db '_NSApplicationDidBecomeActiveNotification',0
terminate_name: db '_NSApplicationWillTerminateNotification',0
recycle_name: db '_NSWorkspaceRecycleOperation',0
recycle_value: db 'recycle',0
power_off_name: db '_NSWorkspaceWillPowerOffNotification',0
align 8, db 0
active_string: dq DARWIN_STRING_CLASS, active_name+1
terminate_string: dq DARWIN_STRING_CLASS, terminate_name+1
recycle_string: dq DARWIN_STRING_CLASS, recycle_value
power_off_string: dq DARWIN_STRING_CLASS, power_off_name+1
; The binder requires Foundation for this trailing table, not for all of AppKit.
times 0xfe0-($-$$) db 0
power_off_slot: dq power_off_string
recycle_slot: dq recycle_string
active_slot: dq active_string
terminate_slot: dq terminate_string

times 4096-($-$$) db 0
