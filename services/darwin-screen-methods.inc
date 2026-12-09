section .rodata
style_names screen, 'NSScreen'
appkit_class screen, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 56, screen_methods, screen_factories
section .rodata
extern screen_main, screen_list, screen_frame, screen_visible_frame, screen_scale
align 8, db 0
global primary_screen:data hidden
primary_screen: dq screen_class
    times 6 dq 0                 ; rest of the 10.12 x86_64 private instance
screen_factories: dd 24,3
    dq main_screen_sel, object_types, screen_main
    dq screens_sel, object_types, screen_list
    dq alloc_sel, object_types, appkit_unsupported
screen_methods: dd 24,5
    dq frame_sel, frame_types, screen_frame
    dq visible_frame_sel, frame_types, screen_visible_frame
    dq backing_scale_sel, double_type, screen_scale
    dq retain_sel, object_types, font_self
    dq release_sel, void_type, font_self
main_screen_sel: db 'mainScreen',0
screens_sel: db 'screens',0
visible_frame_sel: db 'visibleFrame',0
backing_scale_sel: db 'backingScaleFactor',0
