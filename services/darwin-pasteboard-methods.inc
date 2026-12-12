section .rodata
style_names pasteboard, 'NSPasteboard'
appkit_class pasteboard, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 280, board_methods, board_factories
section .rodata
extern pasteboard_general, board_clear, board_declare, board_changes, board_types
extern board_read, board_text, board_write, board_set_text, board_dealloc
align 8, db 0
board_factories: dd 24,1
    dq .general, object_types, pasteboard_general
.general: db 'generalPasteboard',0
align 8, db 0
board_methods: dd 24,(.end-$-8)/24
    dq .clear, integer_type, board_clear
    dq .declare, .declare_type, board_declare
    dq .changes, integer_type, board_changes
    dq .types, object_types, board_types
    dq .text, get_key_type, board_text
    dq .read, get_key_type, board_read
    dq .write, .write_type, board_write
    dq .set_text, .write_type, board_set_text
    dq dealloc_menu_sel, void_type, board_dealloc
.end:
.clear: db 'clearContents',0
.declare: db 'declareTypes:owner:',0
.declare_type: db 'q32@0:8@16@24',0
.changes: db 'changeCount',0
.types: db 'types',0
.text: db 'stringForType:',0
.read: db 'propertyListForType:',0
.write: db 'setPropertyList:forType:',0
.set_text: db 'setString:forType:',0
.write_type: db 'c32@0:8@16@24',0
