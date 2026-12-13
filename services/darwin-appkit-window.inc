; Nib projection and public constructors share the same window/control classes.
extern app_new_projected_window, projected_action, projected_click, projected_hit_test
extern projected_window_dealloc, projected_content_dealloc, projected_control_dealloc
extern window_init_rect, content_add, control_set_value, control_set_action, control_set_target
extern field_set_plain, field_set_run, field_run, field_dealloc
extern button_cell, button_set_cell, control_target, button_target_uid, button_dealloc
extern button_key, button_set_key, cell_key, cell_set_key
extern button_state, button_set_state, button_set_type, cell_state, cell_set_state, cell_set_type
extern cell_action, cell_set_action, cell_target, cell_set_target, cell_dealloc
extern run_modal, stop_modal, modal_window
global win_class, content_class, control_class, field_class, button_class, image_view_class
section .rodata
appkit_class content, view_class, view_meta, 56, content_methods, 0, VIEW_SIZE
section .rodata
appkit_class control, view_class, view_meta, 88, control_methods, 0, VIEW_SIZE
section .rodata
appkit_class image_view, control_class, control_meta, 88, image_view_methods, 0, 88
section .rodata
win_name equ win_export+14
content_name: db 'SpaceNibContentView',0
control_name: db 'NSControl',0
field_name equ field_export+14
button_name equ button_export+14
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
init_rect_sel: db 'initWithContentRect:styleMask:backing:defer:',0
init_rect_type: db '@68@0:8{CGRect={CGPoint=dd}{CGSize=dd}}16Q48Q56c64',0
add_subview_sel: db 'addSubview:',0
set_title_sel: db 'setTitle:',0
set_value_sel: db 'setStringValue:',0
set_run_sel: db 'setAttributedStringValue:',0
run_sel: db 'attributedStringValue',0
run_modal_sel: db 'runModalForWindow:',0
run_modal_type: db 'q24@0:8@16',0
modal_window_sel: db 'modalWindow',0
stop_modal_sel: db 'stopModalWithCode:',0
extern window_graphics
window_gc_sel: db 'graphicsContext',0
initial_sel: db 'initialFirstResponder',0
global set_initial_sel
set_initial_sel: db 'setInitialFirstResponder:',0
align 8, db 0
extern window_delegate, window_set_delegate
extern window_initial, window_set_initial
extern window_prevents, window_set_prevents
extern window_url, window_set_url, window_standard_button
win_methods: dd 24, (.end-$-8)/24
    dq .standard, .standard_type, window_standard_button
    dq represented_url_sel, object_types, window_url
    dq .set_url, setter_types, window_set_url
    dq .prevents, bool_type, window_prevents
    dq .set_prevents, set_enabled_type, window_set_prevents
    dq initial_sel, object_types, window_initial
    dq set_initial_sel, setter_types, window_set_initial
    dq delegate_sel, object_types, window_delegate
    dq set_sel, setter_types, window_set_delegate
    dq window_gc_sel, object_types, window_graphics
    dq init_rect_sel, init_rect_type, window_init_rect
    dq frame_sel, frame_types, frame
    dq title_sel, object_types, projected_word40
    dq content_view_sel, object_types, projected_word48
    dq archive_id_sel, count_type, control_uid
    dq dealloc_menu_sel, void_type, projected_window_dealloc
.end:
.set_url: db 'setRepresentedURL:',0
.standard: db 'standardWindowButton:',0
.standard_type: db '@24@0:8Q16',0
.prevents: db 'preventsApplicationTerminationWhenModal',0
.set_prevents: db 'setPreventsApplicationTerminationWhenModal:',0
represented_url_sel: db 'representedURL',0
align 8, db 0
content_methods: dd 24, 5
    dq add_subview_sel, setter_types, content_add
    dq subviews_sel, object_types, projected_word40
    dq hit_test_sel, hit_test_type, projected_hit_test
    dq archive_id_sel, count_type, projected_word48
    dq dealloc_menu_sel, void_type, projected_content_dealloc
extern control_tooltip, control_set_tooltip, control_enabled, control_set_enabled
control_methods: dd 24, 7
    dq enabled_sel, bool_type, control_enabled
    dq set_enabled_sel, set_enabled_type, control_set_enabled
    dq item_methods.tooltip, object_types, control_tooltip
    dq item_methods.set_tooltip, setter_types, control_set_tooltip
    dq superview_sel, object_types, projected_word40
    dq archive_id_sel, count_type, control_uid
    dq dealloc_menu_sel, void_type, projected_control_dealloc
field_methods: dd 24, 5
    dq set_value_sel, setter_types, field_set_plain
    dq string_value_sel, object_types, projected_word48
    dq set_run_sel, setter_types, field_set_run
    dq run_sel, object_types, field_run
    dq dealloc_menu_sel, void_type, field_dealloc
extern button_image, button_set_image, button_cell_dealloc
extern button_hidden, button_set_hidden, button_set_int
button_methods: dd 24, (.end-$-8)/24
    dq instance_methods.hidden, bool_type, button_hidden
    dq .set_hidden, set_enabled_type, button_set_hidden
    dq status_image_sel, object_types, button_image
    dq status_set_image_sel, setter_types, button_set_image
    dq button_type_sel, set_style_type, button_set_type
    dq button_state_sel, integer_type, button_state
    dq set_button_state_sel, index_void_type, button_set_state
    dq .int, pid_type, button_state
    dq .set_int, .set_int_type, button_set_int
    dq key_equiv_sel, object_types, button_key
    dq set_key_equiv_sel, setter_types, button_set_key
    dq cell_sel, object_types, button_cell
    dq set_cell_sel, setter_types, button_set_cell
    dq dealloc_menu_sel, void_type, button_dealloc
    dq set_title_sel, setter_types, control_set_value
    dq set_target_sel, setter_types, control_set_target
    dq set_action_sel, set_sel_type, control_set_action
    dq title_sel, object_types, projected_word48
    dq action_sel, sel_type, projected_action
    dq target_sel, object_types, control_target
    dq target_id_sel, count_type, button_target_uid
    dq perform_click_sel, setter_types, projected_click
.end:
.set_hidden: db 'setHidden:',0
.int: db 'intValue',0
.set_int: db 'setIntValue:',0
.set_int_type: db 'v20@0:8i16',0
align 8, db 0
button_class_methods: dd 24, 1
    dq cell_class_sel, class_type, button_cell_class
bcell_methods: dd 24, 6
    dq dealloc_menu_sel, void_type, button_cell_dealloc
    dq button_type_sel, set_style_type, cell_set_type
    dq button_state_sel, integer_type, cell_state
    dq set_button_state_sel, index_void_type, cell_set_state
    dq key_equiv_sel, object_types, cell_key
    dq set_key_equiv_sel, setter_types, cell_set_key
cell_methods: dd 24, 1
    dq control_view_sel, object_types, cell_control_view
acell_methods: dd 24, 5
    dq set_target_sel, setter_types, cell_set_target
    dq target_sel, object_types, cell_target
    dq set_action_sel, set_sel_type, cell_set_action
    dq action_sel, sel_type, cell_action
    dq dealloc_menu_sel, void_type, cell_dealloc
button_properties: dd 16,1
    dq cell_sel, cell_attrs
acell_properties: dd 16,2
    dq target_sel, target_attrs
    dq action_sel, action_attrs
cell_sel: db 'cell',0
button_type_sel: db 'setButtonType:',0
button_state_sel: db 'state',0
set_button_state_sel: db 'setState:',0
set_cell_sel: db 'setCell:',0
control_view_sel: db 'controlView',0
cell_class_sel: db 'cellClass',0
class_type: db '#16@0:8',0
cell_attrs: db 'T@"NSCell",&',0
target_attrs: db 'T@,W',0
action_attrs: db 'T:',0
align 8, db 0
image_view_methods: dd 24, 1
    dq resource_name_sel, object_types, projected_word48
section .text
projected_word40: mov rax,[rdi+40]
    ret
projected_word48: mov rax,[rdi+48]
    ret
projected_word56: mov rax,[rdi+56]
    ret
control_uid: mov eax,[rdi+56]
    ret
button_cell_class: lea rax,[bcell_class]
    ret
cell_control_view: mov rax,[rdi+8]
    ret
