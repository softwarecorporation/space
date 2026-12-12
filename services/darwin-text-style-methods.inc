section .rodata
align 8, db 0
style_exports:
%macro style_export 1
    dd %1_export-APPKIT_BODY, %1_class-APPKIT_BODY
    dd %1_meta_export-APPKIT_BODY, %1_meta-APPKIT_BODY
%endmacro
style_export paragraph
style_export mutable_paragraph
style_export shadow
style_export screen
style_export status_bar
style_export status_item
style_export tracking
style_export running_app
style_export box
style_export vc
style_export attributed
style_export host
style_export panel
style_export save_panel
style_export open_panel
style_export pasteboard
style_export popup
style_export expression
style_export checking
style_export scanner
style_export sort
style_export text_cell
style_export search_cell
style_export search
style_export menu_item_cell
style_export popup_cell
style_export object_controller
style_export tree_controller
style_export tree_node
style_export scroll
style_export clip
style_export table
style_export outline
style_export table_header
style_export scroller
style_export table_column
style_exports_end:

%macro style_names 2
%1_export: db '_OBJC_CLASS_$_', %2,0
%1_meta_export: db '_OBJC_METACLASS_$_', %2,0
%1_name equ %1_export+14
global %1_class:data hidden
%endmacro
style_names text_cell, 'NSTextFieldCell'
appkit_class text_cell, acell_class, acell_meta, 64, 0, 0, 64
section .rodata
style_names search_cell, 'NSSearchFieldCell'
appkit_class search_cell, text_cell_class, text_cell_meta, 64, 0, 0, 64
section .rodata
style_names search, 'NSSearchField'
appkit_class search, field_class, field_meta, 136, search_methods, 0, 88, search_properties
section .rodata
extern search_placeholder, search_set_placeholder, search_whole, search_set_whole
extern search_value, search_dealloc, search_cell
extern search_delegate, search_set_delegate
extern search_menu, search_set_menu
global set_search_menu_sel
set_search_menu_sel: db 'setSearchMenuTemplate:',0
search_menu_sel: db 'searchMenuTemplate',0
search_delegate_attrs: db 'T@"<NSSearchFieldDelegate>",W',0
align 8, db 0
search_properties: dd 16,2
    dq delegate_sel, search_delegate_attrs
    dq search_menu_sel, popup_properties.attrs
search_methods: dd 24,(.end-$-8)/24
    dq search_menu_sel, object_types, search_menu
    dq set_search_menu_sel, setter_types, search_set_menu
    dq delegate_sel, object_types, search_delegate
    dq set_sel, setter_types, search_set_delegate
    dq .placeholder, object_types, search_placeholder
    dq .set_placeholder, setter_types, search_set_placeholder
    dq .whole, bool_type, search_whole
    dq .set_whole, set_enabled_type, search_set_whole
    dq string_value_sel, object_types, search_value
    dq cell_sel, object_types, search_cell
    dq set_target_sel, setter_types, control_set_target
    dq set_action_sel, set_sel_type, control_set_action
    dq action_sel, sel_type, projected_action
    dq target_sel, object_types, control_target
    dq perform_click_sel, setter_types, projected_click
    dq dealloc_menu_sel, void_type, search_dealloc
.end:
.placeholder: db 'placeholderString',0
.set_placeholder: db 'setPlaceholderString:',0
.whole: db 'sendsWholeSearchString',0
.set_whole: db 'setSendsWholeSearchString:',0
style_names paragraph, 'NSParagraphStyle'
style_names mutable_paragraph, 'NSMutableParagraphStyle'
style_names shadow, 'NSShadow'
appkit_class paragraph, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 96, para_methods, para_factories
section .rodata
appkit_class mutable_paragraph, paragraph_class, paragraph_meta, 96, mutable_methods, 0, 96
section .rodata
appkit_class shadow, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 80, shadow_methods, 0
section .rodata

style_names attributed, 'NSAttributedString'
appkit_class attributed, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, attributed_methods, 0
section .rodata
global text_run_class:data hidden
text_run_name: db 'SpaceTextRun',0
appkit_class text_run, attributed_class, attributed_meta, 24, text_run_methods, 0
section .rodata
extern attributed_init, text_run_string, text_run_length, text_run_attributes, text_run_copy, text_run_dealloc
align 8, db 0
attributed_methods: dd 24,2
    dq init_sel, object_types, appkit_unsupported
    dq .init, gr_init_type, attributed_init
.init: db 'initWithString:attributes:',0
align 8, db 0
text_run_methods: dd 24,(.end-$-8)/24
    dq .string, object_types, text_run_string
    dq .length, count_type, text_run_length
    dq .attributes, .attributes_type, text_run_attributes
    dq copy_zone_sel, zone_type, text_run_copy
    dq dealloc_menu_sel, void_type, text_run_dealloc
.end:
.string: db 'string',0
.length: db 'length',0
.attributes: db 'attributesAtIndex:effectiveRange:',0
.attributes_type: db '@32@0:8Q16^{_NSRange=QQ}24',0

extern para_default, para_init, para_copy, para_snapshot, para_mutable_copy, para_mutable_zone
extern para_align, para_wrap, para_set_align, para_set_wrap
extern shadow_init, shadow_copy, shadow_dealloc, shadow_color, shadow_set_color
extern shadow_offset, shadow_set_offset, shadow_blur, shadow_set_blur
align 8, db 0
para_factories: dd 24,1
    dq default_style_sel, object_types, para_default
para_methods: dd 24,(.end-$-8)/24
    dq init_sel, object_types, para_init
    dq align_sel, count_type, para_align
    dq wrap_sel, count_type, para_wrap
    dq copy_zone_sel, zone_type, para_copy
    dq mutable_copy_sel, object_types, para_mutable_copy
    dq mutable_zone_sel, zone_type, para_mutable_zone
.end:
mutable_methods: dd 24,(.end-$-8)/24
    dq set_align_sel, set_style_type, para_set_align
    dq set_wrap_sel, set_style_type, para_set_wrap
    dq copy_zone_sel, zone_type, para_snapshot
.end:
shadow_methods: dd 24,(.end-$-8)/24
    dq init_sel, object_types, shadow_init
    dq copy_zone_sel, zone_type, shadow_copy
    dq dealloc_menu_sel, void_type, shadow_dealloc
    dq sh_color, object_types, shadow_color
    dq sh_set_color, setter_types, shadow_set_color
    dq sh_offset, image_size_type, shadow_offset
    dq sh_set_offset, size_types, shadow_set_offset
    dq sh_blur, double_type, shadow_blur
    dq sh_set_blur, set_constant_type, shadow_set_blur
    dq cc_set, void_type, appkit_unsupported
.end:
default_style_sel: db 'defaultParagraphStyle',0
align_sel: db 'alignment',0
wrap_sel: db 'lineBreakMode',0
set_align_sel: db 'setAlignment:',0
set_wrap_sel: db 'setLineBreakMode:',0
mutable_copy_sel: db 'mutableCopy',0
mutable_zone_sel: db 'mutableCopyWithZone:',0
sh_color: db 'shadowColor',0
sh_set_color: db 'setShadowColor:',0
sh_offset: db 'shadowOffset',0
sh_set_offset: db 'setShadowOffset:',0
sh_blur: db 'shadowBlurRadius',0
sh_set_blur: db 'setShadowBlurRadius:',0
