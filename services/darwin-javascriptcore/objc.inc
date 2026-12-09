/* Static ObjC2 metadata must remain in the inspected provider header page. */
.macro bridge_class prefix, name, size, count
\prefix\()_export: .asciz "_OBJC_CLASS_$_\name"
\prefix\()_meta_export: .asciz "_OBJC_METACLASS_$_\name"
\prefix\()_name: .asciz "\name"
.balign 8
.globl \prefix\()_class
\prefix\()_class: .quad \prefix\()_meta,0x500036e0,0,0,\prefix\()_ro
\prefix\()_meta: .quad 0x50003708,0x50003708,0,0,\prefix\()_meta_ro
\prefix\()_ro: .long 0,8,\size,0
    .quad 0,\prefix\()_name,\prefix\()_methods,0,0,0,0
\prefix\()_meta_ro: .long 1,40,40,0
    .quad 0,\prefix\()_name,0,0,0,0,0
\prefix\()_methods: .long 24,\count
.endm
.macro method name, sel, type
    .quad sel_\name,type_\name,entry_\name
    .subsection 1
sel_\name: .asciz "\sel"
type_\name: .asciz "\type"
entry_\name: jmp objc_\name
    .previous
.endm
bridge_class ctx,JSContext,40,10
method init,init,@16@0:8
method evaluate,evaluateScript:,@24@0:8@16
method exception,exception,@16@0:8
.globl sel_set_exception
method set_exception,setException:,v24@0:8@16
method handler,exceptionHandler,@?16@0:8
method set_handler,setExceptionHandler:,v24@0:8@?16
method set_global,setObject:forKeyedSubscript:,v32@0:8@16@24
method get_global,objectForKeyedSubscript:,@24@0:8@16
method release,release,v16@0:8
method dealloc,dealloc,v16@0:8
bridge_class val,JSValue,32,6
method to_object,toObject,@16@0:8
method number,isNumber,c16@0:8
method undefined,isUndefined,c16@0:8
method double,toDouble,d16@0:8
method value_retain,retain,@16@0:8
method value_release,release,v16@0:8
.globl sel_alloc, sel_length, sel_copy, sel_release
sel_alloc: .asciz "alloc"
sel_length: .asciz "lengthOfBytesUsingEncoding:"
sel_copy: .asciz "getCString:maxLength:encoding:"
.globl sel_native_retain
sel_native_retain: .asciz "retain"
