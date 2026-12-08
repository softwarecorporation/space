; Private, instantiated class records in the loader-checked RX body. No new
; header exports: binding NSWindow/NSButton from arbitrary binaries is not
; supported by this projection. NSView geometry keeps the existing ABI.
extern app_new_projected_window, projected_action, projected_click, projected_hit_test
extern projected_window_dealloc, projected_content_dealloc, projected_control_dealloc
global win_class, content_class, control_class, field_class, button_class, image_view_class
section .rodata
appkit_class win, responder_class, responder_meta, 64, win_methods, 0
section .rodata
appkit_class content, view_class, view_meta, 56, content_methods, 0, VIEW_SIZE
section .rodata
appkit_class control, view_class, view_meta, 88, control_methods, 0, VIEW_SIZE
section .rodata
appkit_class field, control_class, control_meta, 88, field_methods, 0, 88
section .rodata
appkit_class button, control_class, control_meta, 88, button_methods, 0, 88
section .rodata
appkit_class image_view, control_class, control_meta, 88, image_view_methods, 0, 88
section .rodata
win_name: db 'NSWindow',0
content_name: db 'SpaceNibContentView',0
control_name: db 'NSControl',0
field_name: db 'NSTextField',0
button_name: db 'NSButton',0
image_view_name: db 'NSImageView',0
project_window_sel: db 'spaceNewWindowFromMainNibOutlet:',0
content_view_sel: db 'contentView',0
subviews_sel: db 'subviews',0
hit_test_sel: db 'hitTest:',0
hit_test_type: db '@32@0:8{CGPoint=dd}16',0
superview_sel: db 'superview',0
string_value_sel: db 'stringValue',0
perform_click_sel: db 'performClick:',0
resource_name_sel: db 'spaceUnresolvedImageResourceName',0
archive_id_sel: db 'spaceArchiveUID',0
target_id_sel: db 'spaceTargetArchiveUID',0
align 8, db 0
win_methods: dd 24, 5
    dq frame_sel, frame_types, frame
    dq title_sel, object_types, projected_word40
    dq content_view_sel, object_types, projected_word48
    dq archive_id_sel, count_type, projected_word56
    dq dealloc_menu_sel, void_type, projected_window_dealloc
content_methods: dd 24, 4
    dq subviews_sel, object_types, projected_word40
    dq hit_test_sel, hit_test_type, projected_hit_test
    dq archive_id_sel, count_type, projected_word48
    dq dealloc_menu_sel, void_type, projected_content_dealloc
control_methods: dd 24, 3
    dq superview_sel, object_types, projected_word40
    dq archive_id_sel, count_type, projected_word56
    dq dealloc_menu_sel, void_type, projected_control_dealloc
field_methods: dd 24, 1
    dq string_value_sel, object_types, projected_word48
button_methods: dd 24, 5
    dq title_sel, object_types, projected_word48
    dq action_sel, sel_type, projected_action
    dq target_sel, object_types, projected_target
    dq target_id_sel, count_type, projected_word72
    dq perform_click_sel, setter_types, projected_click
image_view_methods: dd 24, 1
    dq resource_name_sel, object_types, projected_word48
section .text
projected_word40: mov rax,[rdi+40]
    ret
projected_word48: mov rax,[rdi+48]
    ret
projected_word56: mov rax,[rdi+56]
    ret
projected_word72: mov rax,[rdi+72]
    ret
projected_target:
    mov rax,[rdi+80]
    test rax,rax
    jnz .done
    cmp qword [rdi+72],0
    jne appkit_unsupported       ; unresolved explicit target is not First Responder
.done: ret
