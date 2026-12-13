section .rodata
extern item_owner, item_target, item_set_target, item_action, item_set_action, item_tag, item_set_tag
extern item_submenu, item_has_submenu, item_enabled, item_set_enabled, item_is_separator
extern item_key_mask, item_set_key_mask, item_check_state, item_set_state
extern item_tooltip, item_set_tooltip
extern item_represented, item_set_represented
extern item_image, item_set_image
global submenu_action_sel, about_panel_sel
align 8, db 0
extern menu_remove_all, menu_add_title, menu_find_title, menu_array, menu_popup
menu_methods: dd 24, (.end-$-8)/24
    dq delegate_sel, object_types, menu_delegate
    dq set_sel, setter_types, menu_set_delegate
    dq init_sel, object_types, menu_init
    dq init_title_sel, get_key_type, menu_init_title
    dq title_sel, object_types, get_title
    dq set_title_sel, setter_types, set_text_at_8
    dq supermenu_sel, object_types, menu_super
    dq autoenables_sel, bool_type, menu_autoenables
    dq set_autoenables_sel, set_enabled_type, menu_set_autoenables
    dq number_items_sel, integer_type, menu_count
    dq item_at_sel, index_object_type, menu_at
    dq add_item_sel, setter_types, menu_add
    dq .add_title, item_init_type, menu_add_title
    dq .find_title, get_key_type, menu_find_title
    dq .array, object_types, menu_array
    dq remove_item_sel, index_void_type, menu_remove
    dq remove_all_sel, void_type, menu_remove_all
    dq perform_item_sel, index_void_type, menu_perform
    dq .popup, .popup_type, menu_popup
    dq submenu_action_sel, setter_types, appkit_unsupported ; no cascading submenus
    dq dealloc_menu_sel, void_type, menu_dealloc
.end:
.add_title: db 'addItemWithTitle:action:keyEquivalent:',0
.find_title: db 'itemWithTitle:',0
.array: db 'itemArray',0
.popup: db 'popUpMenuPositioningItem:atLocation:inView:',0
.popup_type: db 'c48@0:8@16{CGPoint=dd}24@40',0
align 8, db 0
item_class_methods: dd 24, 1
    dq separator_item_sel, object_types, item_separator
item_methods: dd 24, (item_methods_end-$-8)/24
    dq init_item_sel, item_init_type, item_init_title
    dq title_sel, object_types, get_title
    dq set_title_sel, setter_types, set_text_at_8
    dq .tooltip, object_types, item_tooltip
    dq .set_tooltip, setter_types, item_set_tooltip
    dq .represented, object_types, item_represented
    dq .set_represented, setter_types, item_set_represented
    dq status_image_sel, object_types, item_image
    dq status_set_image_sel, setter_types, item_set_image
    dq key_equiv_sel, object_types, item_key
    dq set_key_equiv_sel, setter_types, set_text_at_16
    dq key_mask_sel, count_type, item_key_mask
    dq set_key_mask_sel, set_style_type, item_set_key_mask
    dq menu_sel, object_types, item_owner
    dq target_sel, object_types, item_target
    dq set_target_sel, setter_types, item_set_target
    dq action_sel, sel_type, item_action
    dq set_action_sel, set_sel_type, item_set_action
    dq tag_sel, integer_type, item_tag
    dq set_tag_sel, index_void_type, item_set_tag
    dq button_state_sel, integer_type, item_check_state
    dq set_button_state_sel, index_void_type, item_set_state
    dq enabled_sel, bool_type, item_enabled
    dq set_enabled_sel, set_enabled_type, item_set_enabled
    dq is_separator_sel, bool_type, item_is_separator
    dq submenu_sel, object_types, item_submenu
    dq set_submenu_sel, setter_types, item_set_submenu
    dq has_submenu_sel, bool_type, item_has_submenu
    dq parent_item_sel, object_types, item_parent
    dq dealloc_menu_sel, void_type, item_dealloc
item_methods_end:
item_methods.tooltip: db 'toolTip',0
item_methods.set_tooltip: db 'setToolTip:',0
item_methods.represented: db 'representedObject',0
item_methods.set_represented: db 'setRepresentedObject:',0
init_title_sel: db 'initWithTitle:',0
title_sel: db 'title',0
number_items_sel: db 'numberOfItems',0
item_at_sel: db 'itemAtIndex:',0
add_item_sel: db 'addItem:',0
remove_item_sel: db 'removeItemAtIndex:',0
perform_item_sel: db 'performActionForItemAtIndex:',0
init_item_sel: db 'initWithTitle:action:keyEquivalent:',0
key_equiv_sel: db 'keyEquivalent',0
set_key_equiv_sel: db 'setKeyEquivalent:',0
key_mask_sel: db 'keyEquivalentModifierMask',0
set_key_mask_sel: db 'setKeyEquivalentModifierMask:',0
menu_sel: db 'menu',0
target_sel: db 'target',0
set_target_sel: db 'setTarget:',0
action_sel: db 'action',0
set_action_sel: db 'setAction:',0
terminate_sel: db 'terminate:',0
submenu_action_sel: db 'submenuAction:',0
about_panel_sel: db 'orderFrontStandardAboutPanel:',0
tag_sel: db 'tag',0
set_tag_sel: db 'setTag:',0
enabled_sel: db 'isEnabled',0
set_enabled_sel: db 'setEnabled:',0
set_enabled_type: db 'v20@0:8c16',0
autoenables_sel: db 'autoenablesItems',0
set_autoenables_sel: db 'setAutoenablesItems:',0
separator_item_sel: db 'separatorItem',0
is_separator_sel: db 'isSeparatorItem',0
submenu_sel: db 'submenu',0
set_submenu_sel: db 'setSubmenu:',0
has_submenu_sel: db 'hasSubmenu',0
supermenu_sel: db 'supermenu',0
parent_item_sel: db 'parentItem',0
dealloc_menu_sel: db 'dealloc',0
index_object_type: db '@24@0:8q16',0
index_void_type: db 'v24@0:8q16',0
item_init_type: db '@40@0:8@16:24@32',0
sel_type: db ':16@0:8',0
set_sel_type: db 'v24@0:8:16',0

section .text
menu_init:
    lea rdx,[empty_text]
    jmp menu_init_title
get_title: mov rax,[rdi+8]
    ret
menu_count: mov rax,[rdi+24]
    ret
menu_at:
    cmp rdx,[rdi+24]
    jae appkit_unsupported
    mov rax,[rdi+16]
    mov rax,[rax+rdx*8]
    ret
item_key: mov rax,[rdi+16]
    ret
menu_autoenables: movzx eax,byte [rdi+40]
    ret
menu_set_autoenables: test dl,dl
    setne byte [rdi+40]
    ret
