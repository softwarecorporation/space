section .rodata
style_names menu_item_cell, 'NSMenuItemCell'
appkit_class menu_item_cell, bcell_class, bcell_meta, 120, 0, 0, 120
section .rodata
style_names popup_cell, 'NSPopUpButtonCell'
appkit_class popup_cell, menu_item_cell_class, menu_item_cell_meta, 120, popup_cell_methods, 0, 120
section .rodata
global popup_action_sel
extern popup_item_action
popup_action_sel: db '_popUpItemAction:',0
align 8, db 0
popup_cell_methods: dd 24,1
    dq popup_action_sel, setter_types, popup_item_action
style_names popup, 'NSPopUpButton'
align 8, db 0
popup_properties: dd 16,1
    dq menu_sel, .attrs
.attrs: db 'T@"NSMenu",&',0
appkit_class popup, button_class, button_meta, 184, popup_methods, popup_class_methods, 168, popup_properties
section .rodata
extern popup_menu, popup_set_menu, popup_at, popup_count, popup_add, popup_remove_all, popup_dealloc
extern popup_selected, popup_index, popup_title, popup_select, popup_select_index
align 8, db 0
popup_class_methods: dd 24,1
    dq cell_class_sel, class_type, popup_cell_class_get
section .text
popup_cell_class_get: lea rax,[popup_cell_class]
    ret
section .rodata
popup_methods: dd 24,(.end-$-8)/24
    dq .decode, get_key_type, popup_decode
    dq menu_sel, object_types, popup_menu
    dq status_set_menu_sel, setter_types, popup_set_menu
    dq item_at_sel, index_object_type, popup_at
    dq number_items_sel, integer_type, popup_count
    dq .add, setter_types, popup_add
    dq remove_all_sel, void_type, popup_remove_all
    dq .selected, object_types, popup_selected
    dq .index, integer_type, popup_index
    dq .title, object_types, popup_title
    dq .select, setter_types, popup_select
    dq .select_index, index_void_type, popup_select_index
    dq dealloc_menu_sel, void_type, popup_dealloc
.end:
.decode: db 'initWithCoder:',0
.add: db 'addItemWithTitle:',0
.selected: db 'selectedItem',0
.index: db 'indexOfSelectedItem',0
.title: db 'titleOfSelectedItem',0
.select: db 'selectItem:',0
.select_index: db 'selectItemAtIndex:',0
remove_all_sel: db 'removeAllItems',0

extern popup_decode, popup_decode_key
style_names popup_coder, 'SpacePopupDecoder'
appkit_class popup_coder, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 40, popup_coder_methods, 0
section .rodata
align 8, db 0
popup_coder_methods: dd 24,2
    dq .decode, get_key_type, popup_decode_key
    dq .keyed, bool_type, immediate
.decode: db 'decodeObjectForKey:',0
.keyed: db 'allowsKeyedCoding',0
