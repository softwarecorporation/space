section .rodata
style_names sort, 'NSSortDescriptor'
appkit_class sort, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 40, sort_methods, sort_factories
section .rodata
extern sort_init_block, sort_init_selector, sort_create, sort_reverse, sort_compare, sort_dealloc
extern sort_key, sort_ascending, sort_selector, sort_comparator
align 8, db 0
sort_factories: dd 24,1
    dq .create, .type, sort_create
.create: db 'sortDescriptorWithKey:ascending:comparator:',0
.type: db '@36@0:8@16c24@?28',0
align 8, db 0
sort_methods: dd 24,(.end-$-8)/24
    dq init_sel, object_types, appkit_unsupported
    dq .block, sort_factories.type, sort_init_block
    dq .sel, .sel_type, sort_init_selector
    dq .key, object_types, sort_key
    dq .ascending, bool_type, sort_ascending
    dq .selector, sel_type, sort_selector
    dq .comparator, .block_type, sort_comparator
    dq .reverse, object_types, sort_reverse
    dq .compare, .compare_type, sort_compare
    dq copy_zone_sel, zone_type, text_run_copy
    dq dealloc_menu_sel, void_type, sort_dealloc
.end:
.block: db 'initWithKey:ascending:comparator:',0
.sel: db 'initWithKey:ascending:selector:',0
.sel_type: db '@36@0:8@16c24:28',0
.key: db 'key',0
.ascending: db 'ascending',0
.selector: db 'selector',0
.comparator: db 'comparator',0
.block_type: db '@?16@0:8',0
.reverse: db 'reversedSortDescriptor',0
.compare: db 'compareObject:toObject:',0
.compare_type: db 'q32@0:8@16@24',0
