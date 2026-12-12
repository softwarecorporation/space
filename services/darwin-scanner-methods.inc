section .rodata
style_names scanner, 'NSScanner'
appkit_class scanner, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 32, scanner_methods, scanner_factories
section .rodata
extern scanner_create, scanner_init, scanner_string, scanner_location, scanner_set_location
extern scanner_end, scanner_decimal, scanner_hex, scanner_dealloc
align 8, db 0
scanner_factories: dd 24,1
    dq .create, get_key_type, scanner_create
.create: db 'scannerWithString:',0
align 8, db 0
scanner_methods: dd 24,(.end-$-8)/24
    dq init_sel, object_types, appkit_unsupported
    dq .init, get_key_type, scanner_init
    dq .string, object_types, scanner_string
    dq .location, count_type, scanner_location
    dq .set_location, set_style_type, scanner_set_location
    dq .at_end, bool_type, scanner_end
    dq .decimal, .int_type, scanner_decimal
    dq .hex, .uint_type, scanner_hex
    dq dealloc_menu_sel, void_type, scanner_dealloc
.end:
.init: db 'initWithString:',0
.string: db 'string',0
.location: db 'scanLocation',0
.set_location: db 'setScanLocation:',0
.at_end: db 'isAtEnd',0
.decimal: db 'scanInt:',0
.hex: db 'scanHexInt:',0
.int_type: db 'c24@0:8^i16',0
.uint_type: db 'c24@0:8^I16',0
