; Static x86_64 ObjC2 provider. Header and body are RX; the historical page
; after the header remains private RW/NX instance storage, not body code.
bits 64
section .provider progbits alloc exec nowrite align=16
default rel
%include "darwin-objc-root-layout.inc"
%include "darwin-string-exports.inc"
string_exports_begin
string_export 'NSFontAttributeName', 'NSFont'
global foreground_key:data hidden
align 8, db 0
foreground_key:
string_export 'NSForegroundColorAttributeName', 'NSColor'
string_export 'NSParagraphStyleAttributeName', 'NSParagraphStyle'
string_export 'NSShadowAttributeName', 'NSShadow'
string_export 'NSMenuDidSendActionNotification', 'NSMenuDidSendActionNotification'
string_export 'NSTextInputContextKeyboardSelectionDidChangeNotification', 'NSTextInputContextKeyboardSelectionDidChangeNotification'
string_export 'NSWorkspaceApplicationKey', 'NSWorkspaceApplicationKey'
string_export 'NSWorkspaceDidActivateApplicationNotification', 'NSWorkspaceDidActivateApplicationNotification'
string_export 'NSWorkspaceDidDeactivateApplicationNotification', 'NSWorkspaceDidDeactivateApplicationNotification'
string_export 'NSWorkspaceRecycleOperation', 'recycle'
string_export 'NSWorkspaceWillPowerOffNotification', 'NSWorkspaceWillPowerOffNotification'
align 8, db 0
active_string equ $+8           ; STR1 slot immediately precedes its NSString
string_export 'NSApplicationDidBecomeActiveNotification', 'NSApplicationDidBecomeActiveNotification'
align 8, db 0
terminate_string equ $+8
string_export 'NSApplicationWillTerminateNotification', 'NSApplicationWillTerminateNotification'
align 8, db 0
global will_launch_string, did_launch_string
will_launch_string equ $+8
string_export 'NSApplicationWillFinishLaunchingNotification', 'NSApplicationWillFinishLaunchingNotification'
align 8, db 0
did_launch_string equ $+8
string_export 'NSApplicationDidFinishLaunchingNotification', 'NSApplicationDidFinishLaunchingNotification'
string_export 'NSFilenamesPboardType', 'NSFilenamesPboardType'
string_export 'NSStringPboardType', 'NSStringPboardType'
string_export 'NSImageNameActionTemplate', 'NSActionTemplate'
string_export 'NSImageNameCaution', 'NSCaution'
string_export 'NSImageNameFolder', 'NSFolder'
string_export 'NSImageNameNetwork', 'NSNetwork'
string_export 'NSImageNamePreferencesGeneral', 'NSPreferencesGeneral'
string_export 'NSImageNameSmartBadgeTemplate', 'NSSmartBadgeTemplate'
string_export 'NSWorkspaceDidMountNotification', 'NSWorkspaceDidMountNotification'
string_export 'NSWorkspaceDidRenameVolumeNotification', 'NSWorkspaceDidRenameVolumeNotification'
string_export 'NSWorkspaceDidUnmountNotification', 'NSWorkspaceDidUnmountNotification'
align 8, db 0
global text_change_string
text_change_string equ $+8
string_export 'NSControlTextDidChangeNotification', 'NSControlTextDidChangeNotification'
string_exports_finish
section .string_exports
times (DARWIN_RUNNING_APP-8-0x50182000)-($-$$) db 0
db 'PID4'
dd workspace_class
global current_running_app:data hidden
current_running_app: dq running_app_class
    times 16 dq 0                ; SDK 10.12 x86_64 private instance extent
    dq image_class
section .provider
extern image_init_file, image_tiff, image_size
extern provider_image_size
extern constraint_create, constraint_first, constraint_second, constraint_attr1, constraint_attr2
extern constraint_constant, constraint_set_constant, constraint_multiplier, constraint_zero
extern constraint_priority, constraint_set_priority
extern standard_defaults, defaults_proxy_get, defaults_proxy_set
extern wc_init, wc_init_window, wc_init_name, wc_init_name_owner, wc_window, wc_loaded
extern wc_nib_name, wc_owner, wc_dealloc
global wc_class
extern workspace_center
global workspace_shared
workspace_shared equ DARWIN_WORKSPACE_SHARED
extern app_send_action, app_ownership
extern application_main
extern menu_init_title, menu_add, menu_remove, menu_perform, menu_dealloc
extern menu_delegate, menu_set_delegate
extern menu_super, item_parent, item_set_submenu, item_separator
extern item_init_title, item_dealloc, app_terminate
global menu_class, item_class, terminate_string, empty_text
global app_class
global appkit_unsupported
global appkit_send
appkit_send equ 0x50003ff0      ; direct calls to the fixed guest libobjc trampoline
global view_class, constraint_class, workspace_class
global init_window_sel, init_nib_owner_sel, init_item_sel, init_title_sel, font_factory_sel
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
dd alert_export-$$, alert_class-$$, alert_meta_export-$$, alert_meta-$$
dd global_export-$$, APP_GLOBAL-0x50004000
dd gc_export-$$, gc_class-$$, gc_meta_export-$$, gc_meta-$$
dd bezier_export-$$, bezier_class-$$, bezier_meta_export-$$, bezier_meta-$$
dd color_export-$$, color_class-$$, color_meta_export-$$, color_meta-$$
dd event_export-$$, event_class-$$, event_meta_export-$$, event_meta-$$
dd regular_weight_name-$$, regular_weight-$$
dd font_export-$$, font_class-$$, font_meta_export-$$, font_meta-$$
dd image_export-$$, image_class-$$, image_meta_export-$$, image_meta-$$
dd constraint_export-$$, constraint_class-$$, constraint_meta_export-$$, constraint_meta-$$
dd progress_export-$$, progress_class-$$, progress_meta_export-$$, progress_meta-$$
dd defaults_export-$$, defaults_class-$$, defaults_meta_export-$$, defaults_meta-$$
dd wc_export-$$, wc_class-$$, wc_meta_export-$$, wc_meta-$$
dd workspace_export-$$, workspace_class-$$, workspace_meta_export-$$, workspace_meta-$$
dd main_export-$$, main_entry-$$
dd menu_export-$$, menu_class-$$, menu_meta_export-$$, menu_meta-$$
dd item_export-$$, item_class-$$, item_meta_export-$$, item_meta-$$
dd win_export-$$, win_class-$$, win_meta_export-$$, win_meta-$$
dd button_export-$$, button_class-$$, button_meta_export-$$, button_meta-$$
dd field_export-$$, field_class-$$, field_meta_export-$$, field_meta-$$
dd fm_export-$$, fm_class-$$, fm_meta_export-$$, fm_meta-$$
dd cell_export-$$, cell_class-$$, cell_meta_export-$$, cell_meta-$$
dd acell_export-$$, acell_class-$$, acell_meta_export-$$, acell_meta-$$
dd bcell_export-$$, bcell_class-$$, bcell_meta_export-$$, bcell_meta-$$
dd beep_export-$$, beep_entry-$$
dd gradient_export-$$, gradient_class-$$, gradient_meta_export-$$, gradient_meta-$$
exports_end:
app_name equ class_export+14
responder_name equ responder_export+14
view_name equ view_export+14
section .rodata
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
%macro appkit_class 6-8 8, 0 ; prefix, superclass, supermeta, size, methods, class methods, instanceStart, properties
align 8, db 0
%1_class: dq %1_meta, %2, 0, 0, %1_ro
%1_meta:  dq DARWIN_ROOT_META, %3, 0, 0, %1_meta_ro
section .rodata
align 8, db 0
%1_ro:
    dd 0, %7, %4, 0             ; flags, instanceStart, instanceSize, reserved
    dq 0, %1_name, %5, 0, 0, 0, %8
%1_meta_ro:
    dd 1, 40, 40, 0             ; RO_META
    dq 0, %1_name, %6, 0, 0, 0, 0
section .provider
%endmacro
section .rodata
align 8, db 0
app_properties: dd 16, 1
    dq delegate_sel, app_delegate_attrs
menu_properties: dd 16, 1
    dq delegate_sel, menu_delegate_attrs
win_properties: dd 16, 3
    dq delegate_sel, win_delegate_attrs
    dq initial_sel, initial_attrs
    dq represented_url_sel, represented_url_attrs
represented_url_attrs: db 'T@"NSURL",C',0
initial_attrs: db 'T@"NSView"',0
win_delegate_attrs: db 'T@"<NSWindowDelegate>",W',0
app_delegate_attrs: db 'T@"<NSApplicationDelegate>"',0
menu_delegate_attrs: db 'T@"<NSMenuDelegate>",W',0
section .provider
menu_name equ menu_export+14
item_name equ item_export+14
menu_export: db '_OBJC_CLASS_$_NSMenu',0
menu_meta_export: db '_OBJC_METACLASS_$_NSMenu',0
gradient_export: db '_OBJC_CLASS_$_NSGradient',0
gradient_name equ gradient_export+14
times 0x208-($-$$) db 0             ; preserve existing class addresses
appkit_class responder, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, 0, 0
appkit_class app, responder_class, responder_meta, 16, instance_methods, class_methods, 8, app_properties
progress_export: db '_OBJC_CLASS_$_NSProgressIndicator',0
progress_meta_export: db '_OBJC_METACLASS_$_NSProgressIndicator',0
progress_name equ progress_export+14
global progress_class:data hidden
appkit_class progress, view_class, view_meta, 64, progress_methods, 0, VIEW_SIZE
section .rodata
align 8, db 0
constraint_methods:
    dd 24, 11
    dq first_item_sel, object_types, constraint_first
    dq second_item_sel, object_types, constraint_second
    dq first_attr_sel, integer_type, constraint_attr1
    dq second_attr_sel, integer_type, constraint_attr2
    dq relation_sel, integer_type, constraint_zero
    dq multiplier_sel, double_type, constraint_multiplier
    dq constant_sel, double_type, constraint_constant
    dq set_constant_sel, set_constant_type, constraint_set_constant
    dq priority_sel, priority_type, constraint_priority
    dq set_priority_sel, set_priority_type, constraint_set_priority
    dq active_sel, bool_type, constraint_zero
constraint_class_methods:
    dd 24, 1
    dq constraint_factory_sel, constraint_factory_type, constraint_create
extern progress_mask, progress_set_mask, resize_content
extern progress_threaded, progress_set_threaded, progress_start, progress_stop
progress_methods:
    dd 24, (.end-$-8)/24
    dq superview_sel, object_types, projected_word40
    dq archive_id_sel, count_type, control_uid
    dq style_sel, count_type, projected_word48
    dq set_style_sel, set_style_type, progress_set_style
    dq .mask, count_type, progress_mask
    dq .set_mask, set_style_type, progress_set_mask
    dq .threaded, bool_type, progress_threaded
    dq .set_threaded, set_enabled_type, progress_set_threaded
    dq .start, setter_types, progress_start
    dq .stop, setter_types, progress_stop
.end:
.threaded: db 'usesThreadedAnimation',0
.set_threaded: db 'setUsesThreadedAnimation:',0
.start: db 'startAnimation:',0
.stop: db 'stopAnimation:',0
.mask: db 'autoresizingMask',0
.set_mask: db 'setAutoresizingMask:',0
style_sel: db 'style',0
set_style_sel: db 'setStyle:',0
set_style_type: db 'v24@0:8Q16',0
section .text
box_set_type:
    cmp rdx,4                   ; NSBoxPrimary through NSBoxCustom
    jmp store_view_style
progress_set_style:
    cmp rdx,1                   ; NSProgressIndicatorStyle: bar or spinning
store_view_style:
    ja appkit_unsupported
    mov [rdi+48],rdx
    ret
section .provider
defaults_export: db '_OBJC_CLASS_$_NSUserDefaultsController',0
defaults_meta_export: db '_OBJC_METACLASS_$_NSUserDefaultsController',0
defaults_name equ defaults_export+14
appkit_class defaults, controller_class, controller_meta, 8, defaults_methods, defaults_class_methods
section .rodata
appkit_class controller, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, 0, 0
section .rodata
appkit_class values, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, values_methods, 0
section .rodata
align 8, db 0
global defaults_object, defaults_class, shared_controller
extern defaults_observe, defaults_unobserve, defaults_unobserve_context
defaults_object: dq defaults_class
values_object: dq values_class
defaults_class_methods: dd 24, 2
    dq shared_defaults_sel, object_types, shared_controller
    dq alloc_sel, object_types, appkit_unsupported
defaults_methods: dd 24, 9
    dq observe_defaults_sel, observe_defaults_type, defaults_observe
    dq unobserve_defaults_sel, set_key_type, defaults_unobserve
    dq unobserve_context_sel, unobserve_context_type, defaults_unobserve_context
    dq defaults_sel, object_types, standard_defaults
    dq values_sel, object_types, controller_values
    dq immediate_sel, bool_type, immediate
    dq pending_sel, bool_type, constraint_zero
    dq retain_sel, object_types, font_self
    dq release_sel, void_type, font_self
values_methods: dd 24, 4
    dq get_key_sel, get_key_type, defaults_proxy_get
    dq set_key_sel, set_key_type, defaults_proxy_set
    dq retain_sel, object_types, font_self
    dq release_sel, void_type, font_self
controller_name: db 'NSController',0
values_name: db 'SpaceDefaultsValues',0
observe_defaults_sel: db 'addObserver:forKeyPath:options:context:',0
observe_defaults_type: db 'v48@0:8@16@24Q32^v40',0
unobserve_defaults_sel: db 'removeObserver:forKeyPath:',0
unobserve_context_sel: db 'removeObserver:forKeyPath:context:',0
unobserve_context_type: db 'v40@0:8@16@24^v32',0
shared_defaults_sel: db 'sharedUserDefaultsController',0
defaults_sel: db 'defaults',0
values_sel: db 'values',0
immediate_sel: db 'appliesImmediately',0
pending_sel: db 'hasUnappliedChanges',0
get_key_sel: db 'valueForKey:',0
set_key_sel: db 'setValue:forKey:',0
get_key_type: db '@24@0:8@16',0
set_key_type: db 'v32@0:8@16@24',0
section .text
shared_controller:
    sub rsp,8
    call standard_defaults          ; refuse an absent backing provider before returning a controller
    add rsp,8
    lea rax,[defaults_object]
    ret
controller_values:
    lea rax,[values_object]
    ret
immediate:
    mov eax,1
    ret
section .provider
main_export: db '_NSApplicationMain',0
main_entry: jmp application_main
times (DARWIN_VIEW_CLASS-0x50004000)-($-$$) db 0
appkit_class view, responder_class, responder_meta, VIEW_SIZE, view_methods, 0

section .rodata
align 8, db 0
extern app_hide, app_unhide, app_hidden, application_icon
instance_methods:
    dd 24, (.end-$-8)/24
    dq .icon, object_types, application_icon
    dq delegate_sel, object_types, delegate
    dq set_sel, setter_types, set_delegate
    dq send_action_sel, send_action_type, app_send_action
    dq retain_sel, object_types, app_ownership
    dq release_sel, void_type, app_ownership
    dq terminate_sel, setter_types, app_terminate
    dq about_panel_sel, setter_types, appkit_unsupported ; no standard About panel backend
    dq project_window_sel, get_key_type, app_new_projected_window
    dq stop_modal_sel, index_void_type, stop_modal
    dq modal_window_sel, object_types, modal_window
    dq run_modal_sel, run_modal_type, run_modal
    dq app_hide_sel, setter_types, app_hide
    dq app_unhide_sel, setter_types, app_unhide
    dq .hidden, bool_type, app_hidden
.end:
.hidden: db 'isHidden',0
.icon: db 'applicationIconImage',0
global app_hide_sel, app_unhide_sel
app_hide_sel: db 'hide:',0
app_unhide_sel: db 'unhide:',0
send_action_sel: db 'sendAction:to:from:',0
send_action_type: db 'c40@0:8:16@24@32',0
section .provider
appkit_class win, responder_class, responder_meta, 104, win_methods, 0, 8, win_properties
appkit_class menu, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 64, menu_methods, 0, 8, menu_properties
section .rodata
class_methods:
    dd 24, 1
    dq shared_sel, object_types, shared_application
view_methods:
    dd 24, (.end-$-8)/24
    dq init_frame_sel, init_frame_types, store_frame
    dq frame_sel, frame_types, frame
    dq bounds_sel, frame_types, view_bounds
    dq set_frame_sel, set_frame_types, store_frame
    dq origin_sel, origin_types, set_origin
    dq size_sel, size_types, set_size
    dq add_area_sel, setter_types, tracking_add
    dq remove_area_sel, setter_types, tracking_remove
    dq areas_sel, object_types, tracking_areas
    dq dealloc_menu_sel, void_type, tracking_view_dealloc
.end:

section .provider
times 0x4f0-($-$$) db 0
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

appkit_class font, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 16, font_methods, font_class_methods
image_export: db '_OBJC_CLASS_$_NSImage',0
image_meta_export: db '_OBJC_METACLASS_$_NSImage',0
image_name equ image_export+14
appkit_class image, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 48, image_methods, image_factories

wc_export: db '_OBJC_CLASS_$_NSWindowController',0
wc_meta_export: db '_OBJC_METACLASS_$_NSWindowController',0
wc_name equ wc_export+14
appkit_class wc, responder_class, responder_meta, 32, wc_methods, 0
item_meta_export: db '_OBJC_METACLASS_$_NSMenuItem',0
gc_export: db '_OBJC_CLASS_$_NSGraphicsContext',0
gc_name equ gc_export+14
gc_meta_export: db '_OBJC_METACLASS_$_NSGraphicsContext',0
times 0x6e2-($-$$) db 0        ; keep NSLayoutConstraint and later exports in place
constraint_export: db '_OBJC_CLASS_$_NSLayoutConstraint',0
constraint_meta_export: db '_OBJC_METACLASS_$_NSLayoutConstraint',0
constraint_name equ constraint_export+14
appkit_class constraint, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 48, constraint_methods, constraint_class_methods
global fm_class, font_class
extern fm_shared, fm_factory, fm_select, fm_resize, fm_dealloc
extern fm_selected, fm_multiple
appkit_class fm, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 72, fm_methods, fm_class_methods, 8, fm_properties
section .rodata
constraint_factory_sel: db 'constraintWithItem:attribute:relatedBy:toItem:attribute:multiplier:constant:',0
constraint_factory_type: db '@72@0:8@16q24q32@40q48d56d64',0
align 8, db 0
fm_class_methods: dd 24,2
    dq fm_shared_sel, object_types, fm_shared
    dq fm_factory_sel, fm_factory_type, fm_factory
fm_methods: dd 24,5
    dq dealloc_menu_sel, void_type, fm_dealloc
    dq fm_select_sel, fm_select_type, fm_select
    dq fm_selected_sel, object_types, fm_selected
    dq fm_multiple_sel, bool_type, fm_multiple
    dq fm_resize_sel, fm_resize_type, fm_resize
fm_shared_sel: db 'sharedFontManager',0
fm_factory_sel: db 'setFontManagerFactory:',0
fm_select_sel: db 'setSelectedFont:isMultiple:',0
fm_selected_sel: db 'selectedFont',0
fm_multiple_sel: db 'isMultiple',0
fm_resize_sel: db 'convertFont:toSize:',0
fm_factory_type: db 'v24@0:8#16',0
fm_select_type: db 'v28@0:8@16c24',0
fm_resize_type: db '@32@0:8@16d24',0
align 8, db 0
fm_properties: dd 16,2
    dq fm_selected_sel, fm_selected_attrs
    dq fm_multiple_name, fm_multiple_attrs
fm_selected_attrs: db 'T@"NSFont",R,&',0
fm_multiple_name: db 'multiple',0
fm_multiple_attrs: db 'Tc,R,GisMultiple',0
section .provider
event_export: db '_OBJC_CLASS_$_NSEvent',0
event_meta_export: db '_OBJC_METACLASS_$_NSEvent',0
event_name equ event_export+14
global_export: db '_NSApp',0
times (DARWIN_VIEW_INIT_FRAME-0x50004000)-($-$$) db 0
store_frame: jmp store_frame_body       ; WebKit calls this fixed header entry
%include "darwin-color-methods.inc"
%include "darwin-event-methods.inc"
section .text
; Test IEEE binary64 as bits even with guest FP exceptions unmasked.
; Carry returns true for a valid pair. Unsigned encodings above -0.0
; include every negative nonzero size, even negative subnormals.
valid_size:
    mov rax,0x8000000000000000
    cmp r10,rax
    ja .negative
    cmp r11,rax
    ja .negative
    lea rax,[r10+r10]
    lea rcx,[r11+r11]
    jmp finite_pair
.negative:                       ; ja implies carry clear
    ret
valid_origin:
    lea rax,[r8+r8]
    lea rcx,[r9+r9]
finite_pair:
    ; Doubling removed the signs. Only the larger exponent needs checking.
    cmp rax,rcx
    cmovb rax,rcx
    shr rax,53
    cmp eax,0x7ff
    ret
store_frame_body:                ; NSRect by value: on stack above return PC
    mov r8, [rsp+8]
    mov r9, [rsp+16]
    mov r10,[rsp+24]
    mov r11,[rsp+32]
    call valid_origin
    jnc invalid_geometry
    call valid_size
    jnc invalid_geometry
    mov [rdi+VIEW_FRAME],r8
    mov [rdi+VIEW_FRAME+8],r9
    jmp store_size

section .provider               ; keep the frame getter in the worker-denied header
frame:                          ; stret: RDI destination, RSI self, RDX _cmd
    movups xmm0,[rsi+VIEW_FRAME]
frame_with_origin:
    movups xmm1,[rsi+VIEW_FRAME+16]
    movups [rdi],xmm0
    movups [rdi+16],xmm1
    mov rax,rdi
    ret
gradient_meta_export: db '_OBJC_METACLASS_$_NSGradient',0

section .text
view_bounds:                    ; untransformed views have a local zero origin
    xorps xmm0,xmm0
    jmp frame_with_origin
bounds_sel: db 'bounds',0
; CGPoint and CGSize each occupy the low doubles in XMM0 and XMM1.
set_origin:
    movq r8,xmm0
    movq r9,xmm1
    call valid_origin
    jnc invalid_geometry
    mov [rdi+VIEW_FRAME],r8
    mov [rdi+VIEW_FRAME+8],r9
    ret
set_size:
    movq r10,xmm0
    movq r11,xmm1
    call valid_size
    jnc invalid_geometry
store_size:
    lea rax,[rel content_class]
    cmp [rdi],rax
    jne .plain
    movq xmm0,r10
    movq xmm1,r11
    jmp resize_content
.plain:
    mov [rdi+VIEW_FRAME+16],r10
    mov [rdi+VIEW_FRAME+24],r11
    mov rax,rdi                 ; -initWithFrame: returns self; setter is void
    ret
invalid_geometry:
    xor eax,eax                 ; initializer returns nil; setters leave frame intact
    ret

section .provider
times 0x914-($-$$) db 0         ; preserve NSAlert and the following exports
alert_export: db '_OBJC_CLASS_$_NSAlert',0
alert_meta_export: db '_OBJC_METACLASS_$_NSAlert',0
alert_name equ alert_export + 14
global alert_class
appkit_class alert, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 64, alert_methods, 0
appkit_class button, control_class, control_meta, 88, button_methods, button_class_methods, 88, button_properties
appkit_class field, control_class, control_meta, 88, field_methods, 0, 88
win_export: db '_OBJC_CLASS_$_NSWindow',0
win_meta_export: db '_OBJC_METACLASS_$_NSWindow',0
button_export: db '_OBJC_CLASS_$_NSButton',0
button_meta_export: db '_OBJC_METACLASS_$_NSButton',0
field_export: db '_OBJC_CLASS_$_NSTextField',0
field_meta_export: db '_OBJC_METACLASS_$_NSTextField',0
section .rodata
extern alert_add_button, alert_window, alert_run, alert_style, alert_set_style, alert_dealloc
alert_methods:
    dd 24, (.end-$-8)/24
    dq init_sel, object_types, init_alert
    dq message_sel, object_types, alert_message
    dq info_sel, object_types, alert_info
    dq set_message_sel, setter_types, set_text_at_8
    dq set_info_sel, setter_types, set_text_at_16
    dq .add, get_key_type, alert_add_button
    dq .style, count_type, alert_style
    dq .set_style, set_style_type, alert_set_style
    dq window_sel, object_types, alert_window
    dq save_panel_methods.modal, integer_type, alert_run
    dq dealloc_menu_sel, void_type, alert_dealloc
.end:
.add: db 'addButtonWithTitle:',0
.style: db 'alertStyle',0
.set_style: db 'setAlertStyle:',0
init_sel: db 'init',0
message_sel: db 'messageText',0
info_sel: db 'informativeText',0
set_message_sel: db 'setMessageText:',0
set_info_sel: db 'setInformativeText:',0
copy_sel: db 'copy',0
release_sel: db 'release',0
align 8, db 0
empty_text: dq DARWIN_STRING_CLASS, empty_bytes
empty_bytes: db 0
%macro picker_text 2
align 8, db 0
global %1
%1: dq DARWIN_STRING_CLASS, .bytes
.bytes: db %2, 0
%endmacro
picker_text picker_applications_text, '/Applications'
picker_text picker_ext_text, 'app'
picker_text picker_uti_text, 'com.apple.application-bundle'
picker_text picker_heading_text, 'Choose an application'
picker_text picker_cancel_text, 'Cancel'
picker_text picker_none_text, 'No matching applications'
align 8, db 0
global outline_change_string
outline_change_string: dq DARWIN_STRING_CLASS, .name
.name: db 'NSOutlineViewSelectionDidChangeNotification',0

section .text
init_alert:
    bt dword [abs 0x4ffffff8],2 ; other AppKit classes work without Foundation
    jnc appkit_unsupported
    lea rax,[empty_text]
    mov [rdi+8],rax
    mov [rdi+16],rax
    mov rax,rdi
    ret
alert_message:
    mov rax,[rdi+8]
    ret
alert_info:
    mov rax,[rdi+16]
    ret
set_text_at_8:                  ; NSAlert messageText / NSMenu title
    add rdi,8
    jmp replace_owned_text
set_text_at_16:                 ; NSAlert informativeText / NSMenuItem keyEquivalent
    add rdi,16
replace_owned_text:
    push rdi                    ; preserve the property slot across guest dispatch
    mov rdi,rdx
    lea rsi,[copy_sel]
    mov eax,0x50003ff0
    call rax
    pop rcx
    test rax,rax
    jz appkit_unsupported
    mov rdi,[rcx]               ; acquire first, even when setting the same value
    mov [rcx],rax
    lea rsi,[release_sel]
    mov eax,0x50003ff0
    jmp rax
appkit_unsupported:
    mov edi,127
    mov eax,0x2000001
    syscall
    ud2

section .provider
item_export: db '_OBJC_CLASS_$_NSMenuItem',0
times 0xaed-($-$$) db 0
class_export: db '_OBJC_CLASS_$_NSApplication',0
meta_export:  db '_OBJC_METACLASS_$_NSApplication',0
responder_export:      db '_OBJC_CLASS_$_NSResponder',0
responder_meta_export: db '_OBJC_METACLASS_$_NSResponder',0
view_export:           db '_OBJC_CLASS_$_NSView',0
view_meta_export:      db '_OBJC_METACLASS_$_NSView',0
regular_weight_name: db '_NSFontWeightRegular',0
align 8, db 0
regular_weight: dq 0.0          ; const CGFloat, not an Objective-C object

font_export: db '_OBJC_CLASS_$_NSFont',0
font_meta_export: db '_OBJC_METACLASS_$_NSFont',0
font_name equ font_export+14
; Keep exported class objects and names in the binder's first page. Private
; font method tables and implementations live in the existing RX body.
appkit_class item, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 32, item_methods, item_class_methods
cell_export: db '_OBJC_CLASS_$_NSCell',0
cell_meta_export: db '_OBJC_METACLASS_$_NSCell',0
acell_export: db '_OBJC_CLASS_$_NSActionCell',0
acell_meta_export: db '_OBJC_METACLASS_$_NSActionCell',0
bcell_export: db '_OBJC_CLASS_$_NSButtonCell',0
bcell_meta_export: db '_OBJC_METACLASS_$_NSButtonCell',0
cell_name equ cell_export+14
acell_name equ acell_export+14
bcell_name equ bcell_export+14
global acell_class, bcell_class
appkit_class cell, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 32, cell_methods, 0
appkit_class acell, cell_class, cell_meta, 64, acell_methods, 0, 32, acell_properties
appkit_class bcell, acell_class, acell_meta, 120, bcell_methods, 0, 64
section .rodata
font_size_sel: db 'systemFontSize',0
font_factory_sel: db 'monospacedDigitSystemFontOfSize:weight:',0
point_size_sel: db 'pointSize',0
glyph_count_sel: db 'numberOfGlyphs',0
advance_sel: db 'advancementForGlyph:',0
alloc_sel: db 'alloc',0
retain_sel: db 'retain',0
copy_zone_sel: db 'copyWithZone:',0
double_type: db 'd16@0:8',0
align 8, db 0
system_point_size: dq 13.0
font_class_methods: dd 24,2
    dq font_size_sel, double_type, system_font_size
    dq font_factory_sel, factory_type, digit_font
font_methods: dd 24,6
    dq point_size_sel, double_type, point_size
    dq glyph_count_sel, count_type, glyph_count
    dq advance_sel, advance_type, glyph_advance
    dq retain_sel, object_types, font_self
    dq release_sel, void_type, font_self
    dq copy_zone_sel, zone_type, font_self
factory_type equ cc_gray_type           ; @32@0:8d16d24
count_type: db 'Q16@0:8',0
advance_type: db '{CGSize=dd}20@0:8I16',0
void_type: db 'v16@0:8',0
zone_type: db '@24@0:8^{_NSZone=}16',0

section .text
system_font_size:
    movsd xmm0,[system_point_size]
    ret
digit_font:
    movq rcx,xmm1               ; only regular weight, either sign of zero
    add rcx,rcx
    jnz appkit_unsupported
    movq rax,xmm0
    mov rcx,rax
    add rcx,rcx
    shr rcx,53
    cmp ecx,0x7ff
    je appkit_unsupported
    test rax,rax                ; finite nonpositive size selects the system size
    jg .allocate
    mov rax,[system_point_size]
.allocate:
    push rax
    lea rdi,[font_class]
    lea rsi,[alloc_sel]
    mov eax,0x50003ff0
    call rax
    pop rcx
    test rax,rax
    jz .done
    mov [rax+8],rcx
.done:
    ret
point_size:
    movsd xmm0,[rdi+8]
    ret
glyph_count:
    mov eax,font_glyph_count
    ret
glyph_advance:
    cmp edx,font_glyph_count
    jae appkit_unsupported
    mov edx,edx
    lea rcx,[font_metrics]
    movzx eax,word [rcx+rdx*2+2]
    cvtsi2sd xmm0,eax
    movzx eax,word [rcx]
    cvtsi2sd xmm1,eax
    divsd xmm0,xmm1
    mulsd xmm0,[rdi+8]
    xorpd xmm1,xmm1             ; NSSize returns width in XMM0, height in XMM1
    ret
font_self:
    mov rax,rdi
    ret

section .provider
global gc_class:data hidden
appkit_class gc, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, gc_methods, gc_factories
bezier_export: db '_OBJC_CLASS_$_NSBezierPath',0
bezier_meta_export: db '_OBJC_METACLASS_$_NSBezierPath',0
bezier_name equ bezier_export+14
%include "darwin-gradient-methods.inc"
%include "darwin-appkit-context-methods.inc"
section .provider
times 0xea8-($-$$) db 0
workspace_export: db '_OBJC_CLASS_$_NSWorkspace',0
workspace_meta_export: db '_OBJC_METACLASS_$_NSWorkspace',0
workspace_name equ workspace_export+14
appkit_class workspace, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 16, workspace_methods, workspace_class_methods
section .rodata
align 8, db 0
workspace_class_methods: dd 24,2
    dq shared_workspace_sel, object_types, workspace_shared
    dq alloc_sel, object_types, appkit_unsupported
global image_class:data hidden
extern workspace_frontmost, workspace_handler, workspace_package, workspace_open, workspace_type_icon
workspace_methods: dd 24,11
    dq notification_center_sel, object_types, workspace_center
    dq frontmost_sel, object_types, workspace_frontmost
    dq .handler, get_key_type, workspace_handler
    dq .package, .package_type, workspace_package
    dq .icon, get_key_type, DARWIN_WORKSPACE_ICON
    dq .type, .type_encoding, DARWIN_WORKSPACE_TYPE
    dq .conforms, .open_type, DARWIN_WORKSPACE_CONFORMS
    dq .type_icon, get_key_type, workspace_type_icon
    dq .open, .open_type, workspace_open
    dq retain_sel, object_types, DARWIN_RUNNING_SELF
    dq release_sel, void_type, DARWIN_RUNNING_SELF
.open: db 'openFile:withApplication:',0
.open_type: db 'c32@0:8@16@24',0
.icon: db 'iconForFile:',0
.type: db 'typeOfFile:error:',0
.type_encoding: db '@32@0:8@16^@24',0
.conforms: db 'type:conformsToType:',0
.type_icon: db 'iconForFileType:',0
.handler: db 'URLForApplicationToOpenURL:',0
.package: db 'isFilePackageAtPath:',0
.package_type: db 'c24@0:8@16',0
shared_workspace_sel: db 'sharedWorkspace',0
notification_center_sel: db 'notificationCenter',0
frontmost_sel: db 'frontmostApplication',0
shared_sel: db 'sharedApplication',0
first_item_sel: db 'firstItem',0
second_item_sel: db 'secondItem',0
first_attr_sel: db 'firstAttribute',0
second_attr_sel: db 'secondAttribute',0
relation_sel: db 'relation',0
multiplier_sel: db 'multiplier',0
constant_sel: db 'constant',0
set_constant_sel: db 'setConstant:',0
priority_sel: db 'priority',0
set_priority_sel: db 'setPriority:',0
active_sel: db 'isActive',0
integer_type: db 'q16@0:8',0
set_constant_type: db 'v24@0:8d16',0
priority_type: db 'f16@0:8',0
set_priority_type: db 'v20@0:8f16',0
bool_type: db 'c16@0:8',0
section .provider
fm_export: db '_OBJC_CLASS_$_NSFontManager',0
fm_meta_export: db '_OBJC_METACLASS_$_NSFontManager',0
fm_name equ fm_export+14
beep_export: db '_NSBeep',0
beep_entry:
    mov eax,0x3000113
    syscall
    ret                         ; NSBeep(void) has no error return
%include "darwin-bezier-methods.inc"
times 0xfd0-($-$$) db 0
db 'MUI1'                       ; readable metadata; execute all provider text on main only
%ifdef SPACE_APPKIT_CATALOG
times 0xfd4-($-$$) db 0
db 'CAR1'
%endif
times 0xfd8-($-$$) db 0
dd provider_image_size
db 'AKT4'                       ; RX body follows Carbon, retaining AKT3 system alerts
db 'ACX1'                       ; additive RX body directory; old header exports stay put
%define APPKIT_BODY 0x50182000
dd style_exports-APPKIT_BODY, (style_exports_end-style_exports)/8
; The binder requires Foundation for this trailing table, not for all of AppKit.
times 0xff0-($-$$) db 0
active_slot: dq active_string
terminate_slot: dq terminate_string

times 4096-($-$$) db 0

section .rodata
align 8, db 0
extern image_named, image_from_resources, image_template, image_set_template
image_factories: dd 24,2
    dq .named, get_key_type, image_named
    dq .public, get_key_type, image_from_resources
.public: db 'imageNamed:',0
.named: db 'spaceMainBundleImageForResource:',0
align 8, db 0
extern image_set_size
image_methods: dd 24,7
    dq image_file_sel, image_file_type, image_init_file
    dq tiff_sel, object_types, image_tiff
    dq image_size_sel, image_size_type, image_size
    dq .set_size, size_types, image_set_size
    dq dealloc_menu_sel, void_type, DARWIN_IMAGE_DEALLOC
    dq .template, bool_type, image_template
    dq .set_template, set_enabled_type, image_set_template
.set_size: db 'setSize:',0
.template: db 'isTemplate',0
.set_template: db 'setTemplate:',0
image_file_sel: db 'initWithContentsOfFile:',0
image_file_type equ get_key_type        ; @24@0:8@16
tiff_sel: db 'TIFFRepresentation',0
image_size_sel: db 'size',0
image_size_type: db '{CGSize=dd}16@0:8',0

align 8, db 0
wc_methods: dd 24,9
    dq init_sel, object_types, wc_init
    dq init_window_sel, get_key_type, wc_init_window
    dq init_nib_sel, get_key_type, wc_init_name
    dq init_nib_owner_sel, init_nib_owner_type, wc_init_name_owner
    dq window_sel, object_types, wc_window
    dq loaded_sel, bool_type, wc_loaded
    dq nib_name_sel, object_types, wc_nib_name
    dq owner_sel, object_types, wc_owner
    dq dealloc_menu_sel, void_type, wc_dealloc
init_window_sel: db 'initWithWindow:',0
init_nib_sel: db 'initWithWindowNibName:',0
init_nib_owner_sel: db 'initWithWindowNibName:owner:',0
init_nib_owner_type equ gr_init_type    ; @32@0:8@16@24
window_sel: db 'window',0
loaded_sel: db 'isWindowLoaded',0
nib_name_sel: db 'windowNibName',0
owner_sel: db 'owner',0

align 2, db 0
font_metrics: incbin 'tabular-advances.bin' ; u16 units/em, then widths indexed by glyph ID
font_glyph_count equ ($-font_metrics)/2-1

%include "darwin-appkit-menu.inc"
%include "darwin-appkit-window.inc"
%include "darwin-text-style-methods.inc"
%include "darwin-screen-methods.inc"
%include "darwin-status-methods.inc"
%include "darwin-tracking-methods.inc"
%include "darwin-open-panel-methods.inc"
%include "darwin-pasteboard-methods.inc"
%include "darwin-popup-methods.inc"
%include "darwin-regex-methods.inc"
%include "darwin-scanner-methods.inc"
%include "darwin-sort-methods.inc"
%include "darwin-tree-methods.inc"
%include "darwin-scroll-methods.inc"

section .rodata
style_names host, 'NSHost'
appkit_class host, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 32, host_methods, host_factories
section .rodata
extern host_create, host_address, host_name_unresolved, host_dealloc
align 8, db 0
host_factories: dd 24,1
    dq .address, get_key_type, host_create
.address: db 'hostWithAddress:',0
align 8, db 0
host_methods: dd 24,4
    dq init_sel, object_types, appkit_unsupported
    dq .address, object_types, host_address
    dq .name, object_types, host_name_unresolved
    dq dealloc_menu_sel, void_type, host_dealloc
.address: db 'address',0
.name: db 'name',0

style_names vc, 'NSViewController'
appkit_class vc, responder_class, responder_meta, 104, vc_methods, 0, 16
section .rodata
extern vc_view, vc_set_view, vc_loaded, vc_dealloc, vc_did_load
align 8, db 0
vc_methods: dd 24, (.end-$-8)/24
    dq .view, object_types, vc_view
    dq .set, setter_types, vc_set_view
    dq .loaded, bool_type, vc_loaded
    dq .load, void_type, appkit_unsupported
    dq .did, void_type, vc_did_load
    dq dealloc_menu_sel, void_type, vc_dealloc
.end:
.view: db 'view',0
.set: db 'setView:',0
.loaded: db 'isViewLoaded',0
.load: db 'loadView',0
.did: db 'viewDidLoad',0

section .rodata
style_names box, 'NSBox'
appkit_class box, view_class, view_meta, 64, box_methods, 0, VIEW_SIZE
section .rodata
align 8, db 0
box_methods: dd 24, 4
    dq superview_sel, object_types, projected_word40
    dq archive_id_sel, count_type, projected_word56
    dq .type, count_type, projected_word48
    dq .set_type, set_style_type, box_set_type
.type: db 'boxType',0
.set_type: db 'setBoxType:',0

style_names running_app, 'NSRunningApplication'
appkit_class running_app, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 136, running_methods, running_factories
section .rodata
align 8, db 0
extern running_bundle_id
running_factories: dd 24,3
    dq current_app_sel, object_types, DARWIN_RUNNING_CURRENT
    dq .lookup, .type, DARWIN_RUNNING_LOOKUP
    dq alloc_sel, object_types, appkit_unsupported
.lookup: db 'runningApplicationWithProcessIdentifier:',0
.type: db '@20@0:8i16',0
align 8, db 0
running_methods: dd 24,5
    dq bundle_id_sel, object_types, running_bundle_id
    dq .url, object_types, DARWIN_RUNNING_URL
    dq pid_sel, pid_type, DARWIN_RUNNING_PID
    dq retain_sel, object_types, DARWIN_RUNNING_SELF
    dq release_sel, void_type, DARWIN_RUNNING_SELF
.url: db 'bundleURL',0
current_app_sel: db 'currentApplication',0
bundle_id_sel: db 'bundleIdentifier',0
pid_sel: db 'processIdentifier',0
pid_type: db 'i16@0:8',0
