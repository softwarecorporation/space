section .rodata
style_names status_bar, 'NSStatusBar'
style_names status_item, 'NSStatusItem'
appkit_class status_bar, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 40, status_bar_methods, status_factories
section .rodata
appkit_class status_item, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 88, status_item_methods, 0
section .rodata
extern status_system, status_new, status_remove, status_dealloc
%macro status_method 4
    dq %1, %2, %3
    [section .rodata.status_strings]
%1: db %4,0
    [section .rodata]
%endmacro
align 8, db 0
status_factories: dd 24,1
    status_method system_bar_sel, object_types, status_system, 'systemStatusBar'
status_bar_methods: dd 24,2
    status_method new_status_sel, status_factory_type, status_new, 'statusItemWithLength:'
    status_method remove_status_sel, setter_types, status_remove, 'removeStatusItem:'
status_factory_type: db '@24@0:8d16',0
align 8, db 0
extern status_owner, status_length, status_set_length, status_image, status_menu, status_tip
extern status_set_image, status_set_menu, status_set_tip, status_highlight, status_set_highlight, status_set_visible
status_item_methods: dd 24,(status_item_methods_end-$-8)/24
    status_method status_owner_sel, object_types, status_owner, 'statusBar'
    status_method status_len_sel, double_type, status_length, 'length'
    status_method status_set_len_sel, set_constant_type, status_set_length, 'setLength:'
    status_method status_image_sel, object_types, status_image, 'image'
    status_method status_set_image_sel, setter_types, status_set_image, 'setImage:'
    dq menu_sel, object_types, status_menu
    status_method status_set_menu_sel, setter_types, status_set_menu, 'setMenu:'
    status_method status_tip_sel, object_types, status_tip, 'toolTip'
    status_method status_set_tip_sel, setter_types, status_set_tip, 'setToolTip:'
    status_method status_highlight_sel, bool_type, status_highlight, 'highlightMode'
    status_method status_set_highlight_sel, set_enabled_type, status_set_highlight, 'setHighlightMode:'
    status_method status_visible_sel, bool_type, constraint_zero, 'isVisible'
    status_method status_set_visible_sel, set_enabled_type, status_set_visible, 'setVisible:'
    status_method status_popup_sel, setter_types, appkit_unsupported, 'popUpStatusItemMenu:'
    dq dealloc_menu_sel, void_type, status_dealloc
status_item_methods_end:
