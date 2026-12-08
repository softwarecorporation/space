section .rodata
align 8, db 0
menu_methods: dd 24, 13
    dq delegate_sel, object_types, menu_delegate
    dq set_sel, setter_types, menu_set_delegate
    dq init_title_sel, get_key_type, menu_init_title
    dq title_sel, object_types, get_title
    dq supermenu_sel, object_types, menu_super
    dq autoenables_sel, bool_type, menu_autoenables
    dq set_autoenables_sel, set_enabled_type, menu_set_autoenables
    dq number_items_sel, integer_type, menu_count
    dq item_at_sel, index_object_type, menu_at
    dq add_item_sel, setter_types, menu_add
    dq remove_item_sel, index_void_type, menu_remove
    dq perform_item_sel, index_void_type, menu_perform
    dq dealloc_menu_sel, void_type, menu_dealloc
align 8, db 0
item_class_methods: dd 24, 1
    dq separator_item_sel, object_types, item_separator
item_methods: dd 24, 18
    dq init_item_sel, item_init_type, item_init_title
    dq title_sel, object_types, get_title
    dq key_equiv_sel, object_types, item_key
    dq menu_sel, object_types, item_owner
    dq target_sel, object_types, item_target
    dq set_target_sel, setter_types, item_set_target
    dq action_sel, sel_type, item_action
    dq set_action_sel, set_sel_type, item_set_action
    dq tag_sel, integer_type, item_tag
    dq set_tag_sel, index_void_type, item_set_tag
    dq enabled_sel, bool_type, item_enabled
    dq set_enabled_sel, set_enabled_type, item_set_enabled
    dq is_separator_sel, bool_type, item_is_separator
    dq submenu_sel, object_types, item_submenu
    dq set_submenu_sel, setter_types, item_set_submenu
    dq has_submenu_sel, bool_type, item_has_submenu
    dq parent_item_sel, object_types, item_parent
    dq dealloc_menu_sel, void_type, item_dealloc
init_title_sel: db 'initWithTitle:',0
title_sel: db 'title',0
number_items_sel: db 'numberOfItems',0
item_at_sel: db 'itemAtIndex:',0
add_item_sel: db 'addItem:',0
remove_item_sel: db 'removeItemAtIndex:',0
perform_item_sel: db 'performActionForItemAtIndex:',0
init_item_sel: db 'initWithTitle:action:keyEquivalent:',0
key_equiv_sel: db 'keyEquivalent',0
menu_sel: db 'menu',0
target_sel: db 'target',0
set_target_sel: db 'setTarget:',0
action_sel: db 'action',0
set_action_sel: db 'setAction:',0
terminate_sel: db 'terminate:',0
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
item_owner: mov rax,[rdi+24]
    ret
item_target: mov rax,[rdi+32]
    ret
item_set_target: mov [rdi+32],rdx
    ret
item_action: mov rax,[rdi+40]
    ret
item_set_action: mov [rdi+40],rdx
    ret
item_tag: mov rax,[rdi+48]
    ret
item_set_tag: mov [rdi+48],rdx
    ret
item_submenu: mov rax,[rdi+56]
    ret
item_has_submenu: cmp qword [rdi+56],0
    setne al
    ret
item_enabled: movzx eax,byte [rdi+64]
    ret
item_set_enabled: mov rax,[rdi+24]
    test rax,rax
    jz .manual
    cmp byte [rax+40],0
    jne .done                    ; attached items ignore manual writes in autoenable mode
.manual: test dl,dl
    setne byte [rdi+64]
.done: ret
item_is_separator: movzx eax,byte [rdi+65]
    ret
menu_autoenables: movzx eax,byte [rdi+40]
    ret
menu_set_autoenables: test dl,dl
    setne byte [rdi+40]
    ret
