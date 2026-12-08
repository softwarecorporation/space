section .rodata
align 8, db 0
menu_methods: dd 24, 8
    dq init_title_sel, get_key_type, menu_init_title
    dq title_sel, object_types, get_title
    dq number_items_sel, integer_type, menu_count
    dq item_at_sel, index_object_type, menu_at
    dq add_item_sel, setter_types, menu_add
    dq remove_item_sel, index_void_type, menu_remove
    dq perform_item_sel, index_void_type, menu_perform
    dq dealloc_menu_sel, void_type, menu_dealloc
align 8, db 0
item_methods: dd 24, 9
    dq init_item_sel, item_init_type, item_init_title
    dq title_sel, object_types, get_title
    dq key_equiv_sel, object_types, item_key
    dq menu_sel, object_types, item_owner
    dq target_sel, object_types, item_target
    dq set_target_sel, setter_types, item_set_target
    dq action_sel, sel_type, item_action
    dq set_action_sel, set_sel_type, item_set_action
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
