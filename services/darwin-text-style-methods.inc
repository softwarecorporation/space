section .rodata
align 8, db 0
style_exports:
%macro style_export 1
    dd %1_export-0x500f0000, %1_class-0x500f0000
    dd %1_meta_export-0x500f0000, %1_meta-0x500f0000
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
style_exports_end:

%macro style_names 2
%1_export: db '_OBJC_CLASS_$_', %2,0
%1_meta_export: db '_OBJC_METACLASS_$_', %2,0
%1_name equ %1_export+14
global %1_class:data hidden
%endmacro
style_names paragraph, 'NSParagraphStyle'
style_names mutable_paragraph, 'NSMutableParagraphStyle'
style_names shadow, 'NSShadow'
appkit_class paragraph, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 96, para_methods, para_factories
section .rodata
appkit_class mutable_paragraph, paragraph_class, paragraph_meta, 96, mutable_methods, 0, 96
section .rodata
appkit_class shadow, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 80, shadow_methods, 0
section .rodata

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
