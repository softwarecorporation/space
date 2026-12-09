extern graphics_with_window, graphics_current, graphics_select, graphics_current_screen
extern graphics_screen, graphics_save, graphics_restore, graphics_push, graphics_pop, graphics_flush
section .rodata
align 8, db 0
gc_factories: dd 24,(.end-$-8)/24
    dq gc_window, get_key_type, graphics_with_window
    dq gc_current, object_types, graphics_current
    dq gc_select, setter_types, graphics_select
    dq gc_current_screen, bool_type, graphics_current_screen
    dq gc_save, void_type, graphics_push
    dq gc_restore, void_type, graphics_pop
.end:
gc_methods: dd 24,(.end-$-8)/24
    dq init_sel, object_types, appkit_unsupported
    dq gc_screen, bool_type, graphics_screen
    dq gc_save, void_type, graphics_save
    dq gc_restore, void_type, graphics_restore
    dq gc_flush, void_type, graphics_flush
.end:
gc_window: db 'graphicsContextWithWindow:',0
gc_current: db 'currentContext',0
gc_select: db 'setCurrentContext:',0
gc_current_screen: db 'currentContextDrawingToScreen',0
gc_screen: db 'isDrawingToScreen',0
gc_save: db 'saveGraphicsState',0
gc_restore: db 'restoreGraphicsState',0
gc_flush: db 'flushGraphics',0
section .provider
