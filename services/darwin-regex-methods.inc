section .rodata
style_names expression, 'NSRegularExpression'
style_names checking, 'NSTextCheckingResult'
appkit_class expression, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 48, expression_methods, expression_factories
section .rodata
appkit_class checking, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 32, checking_methods, 0
section .rodata
extern expression_create, expression_init, expression_pattern, expression_options, expression_groups
extern expression_match, expression_range, expression_dealloc, checking_dealloc, checking_range, checking_expression
align 8, db 0
expression_factories: dd 24,1
    dq .create, .type, expression_create
.create: db 'regularExpressionWithPattern:options:error:',0
.type: db '@40@0:8@16Q24^@32',0
align 8, db 0
expression_methods: dd 24,(.end-$-8)/24
    dq init_sel, object_types, appkit_unsupported
    dq .init, expression_factories.type, expression_init
    dq .pattern, object_types, expression_pattern
    dq .options, count_type, expression_options
    dq .groups, count_type, expression_groups
    dq .match, .match_type, expression_match
    dq .range, .range_type, expression_range
    dq copy_zone_sel, zone_type, text_run_copy
    dq dealloc_menu_sel, void_type, expression_dealloc
.end:
.init: db 'initWithPattern:options:error:',0
.pattern: db 'pattern',0
.options: db 'options',0
.groups: db 'numberOfCaptureGroups',0
.match: db 'firstMatchInString:options:range:',0
.match_type: db '@48@0:8@16Q24{_NSRange=QQ}32',0
.range: db 'rangeOfFirstMatchInString:options:range:',0
.range_type: db '{_NSRange=QQ}48@0:8@16Q24{_NSRange=QQ}32',0
align 8, db 0
checking_methods: dd 24,(.end-$-8)/24
    dq .range, .range_type, checking_range
    dq .expression, object_types, checking_expression
    dq copy_zone_sel, zone_type, text_run_copy
    dq dealloc_menu_sel, void_type, checking_dealloc
.end:
.range: db 'range',0
.range_type: db '{_NSRange=QQ}16@0:8',0
.expression: db 'regularExpression',0
