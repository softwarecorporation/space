; x86_64 Foundation functions, called entirely in guest userspace.
bits 64
section .provider progbits alloc exec nowrite align=16
default rel
%include "darwin-objc-root-layout.inc"
%include "darwin-string-exports.inc"
string_exports_begin
string_export 'NSLocalizedRecoveryOptionsErrorKey', 'NSLocalizedRecoveryOptions'
string_export 'NSLocalizedRecoverySuggestionErrorKey', 'NSLocalizedRecoverySuggestion'
string_export 'NSFileGroupOwnerAccountID', 'NSFileGroupOwnerAccountID'
string_export 'NSFileModificationDate', 'NSFileModificationDate'
string_export 'NSFileOwnerAccountID', 'NSFileOwnerAccountID'
string_export 'NSFilePosixPermissions', 'NSFilePosixPermissions'
string_export 'NSFileSize', 'NSFileSize'
string_export 'NSFileTypeDirectory', 'NSFileTypeDirectory'
string_export 'NSFileTypeSymbolicLink', 'NSFileTypeSymbolicLink'
string_export 'NSLocalizedFailureReasonErrorKey', 'NSLocalizedFailureReason'
string_export 'NSOSStatusErrorDomain', 'NSOSStatusErrorDomain'
string_export 'NSPOSIXErrorDomain', 'NSPOSIXErrorDomain'
string_export 'NSURLErrorFailingURLErrorKey', 'NSErrorFailingURLKey'
string_export 'NSUnderlyingErrorKey', 'NSUnderlyingError'
align 8, db 0
script_number_key:
string_export 'NSAppleScriptErrorNumber', 'NSAppleScriptErrorNumber'
align 8, db 0
script_message_key:
string_export 'NSAppleScriptErrorMessage', 'NSAppleScriptErrorMessage'
string_export 'NSKeyValueChangeKindKey', 'kind'
string_export 'NSFileType', 'NSFileType'
align 8, db 0
NSLocalizedDescriptionKey_object equ $+8
string_export 'NSLocalizedDescriptionKey', 'NSLocalizedDescription'
align 8, db 0
NSAssertionHandlerKey_object equ $+8
string_export 'NSAssertionHandlerKey', 'NSAssertionHandler'
string_exports_finish
section .string_exports
times (DARWIN_RUNNING_LOOKUP-4-0x500e0000)-($-$$) db 0
db 'PID4'
extern running_lookup, running_url
    jmp near running_lookup
    jmp near running_pid
    mov eax,DARWIN_RUNNING_APP
    ret
    mov rax,rdi
    ret
    jmp near running_bundle_url
extern workspace_slot
    mov eax,[abs DARWIN_RUNNING_APP-4]
    cmp rdi,rax
    jne foundation_unsupported
    jmp workspace_slot
times (DARWIN_WORKSPACE_ICON-0x500e0000)-($-$$) db 0
extern workspace_icon, image_dealloc, workspace_queries
    jmp near workspace_icon
    jmp near image_dealloc
    ; Forward the two explicit ObjC arguments to the checked WKSP0001 entry.
    push byte 16
    jmp short workspace_query
    push byte 24
workspace_query:
    push rcx
    push rdx
    call workspace_queries
    pop rdi
    pop rsi
    pop rdx
    test rax,rax
    jz foundation_unsupported
    jmp [rax+rdx]
section .text
running_pid:
    cmp rdi,DARWIN_RUNNING_APP
    jne foundation_unsupported
    jmp process_identifier
running_bundle_url:
    cmp rdi,DARWIN_RUNNING_APP
    jne foundation_unsupported
    jmp running_url
section .provider
global script_class:data hidden, script_number_key:data hidden, script_message_key:data hidden
extern script_init, script_init_url, script_copy, script_dealloc, script_run, script_event
extern write_description, formatted_string
extern foundation_search_paths
extern foundation_temporary_directory
extern foundation_hfs_file_type
extern foundation_selector
extern foundation_class_from_string
extern foundation_string_from_class
extern foundation_string_from_selector
extern current_handler
global assertion_class:data hidden, NSAssertionHandlerKey_object:data hidden
extern byte_count_string
extern string_from_utf8
extern provider_image_size, charset_member
extern charset_from_string, charset_builtin, charset_union, charset_invert, string_trim, string_unit
global charset_class, mutable_charset_class
extern dictionary_create, dictionary_empty, dictionary_lookup, dictionary_init_from, dictionary_init, dictionary_init_file
extern dictionary_copy, dictionary_retain, dictionary_release, dictionary_all_keys, dictionary_all_values
extern mutable_dict_set, mutable_dict_remove, mutable_dict_subscript, dictionary_batch
extern mutable_array_create, mutable_array_add, mutable_array_remove, array_dealloc
extern array_from_objects, array_appending, array_copy, array_mutable_copy, mutable_array_extend
extern array_enumerate, array_next, array_next_batch, enumerator_retain, enumerator_release
global array_class, owned_array_class, array_enumerator_class
extern task_init, task_path, task_set_path, task_args, task_set_args, task_in, task_set_in
extern task_out, task_set_out, task_err, task_set_err, task_retain, task_release
extern task_launch, task_status
global launch_helper
global task_class
extern thread_current, thread_main, thread_current_is_main, thread_is_main, thread_dictionary, thread_retain, thread_release
global thread_class:data hidden
extern timer_create_unscheduled, timer_fire, timer_invalidate, timer_valid, timer_interval, timer_info, timer_retain, timer_release
global timer_class:data hidden
extern request_create, request_default, request_init, request_init_default
extern request_get_url, request_policy, request_timeout, request_http_method, request_field, request_set_field
extern request_copy, request_mutable_copy, request_mutable_copy_zone, request_retain, request_release
extern download_can_resume
global request_class, mutable_request_class, get_method_string
global center_class, notification_class
extern center_default, center_init, center_add, center_remove, center_remove_all, center_post, center_post_plain
extern center_retain, center_release, notice_retain, notice_release, notice_copy
extern error_init, error_create, error_description, error_retain, error_release
extern exception_init, exception_create, exception_raise
extern handle_open, handle_null, handle_close, handle_write, handle_read_to_end, handle_retain, handle_release
extern pipe_create, pipe_init, pipe_reader, pipe_writer, pipe_retain, pipe_release
global pipe_class, handle_class
global stdin_object:data hidden, stdout_object:data hidden, stderr_object:data hidden
extern manager_access, manager_directory, manager_directories, manager_volumes
extern process_identifier
extern bundle_resource_path, bundle_resource_paths
extern signature_create, invocation_create, invocation_set_target, invocation_set_selector
extern invocation_set_argument, invocation_invoke
global signatures, signature_class, invocation_class
extern main_bundle
global bundle_class:data hidden, legacy_bundle_object:data hidden
global executable_path
global NSLocalizedDescriptionKey_object
global dict_class, mutable_dict_class, mutable_array_class
global foundation_send, foundation_write_log, foundation_unsupported
global empty_paths, local_paths, applications_path, applications_string
global temp_path, temp_string
global string_class, alloc_sel
global utf8_sel, byte_length_sel, description_sel
global init_error_sel, exception_init_sel, script_source_init_sel
foundation_header:
db 'SPDYLIB1'
dd 0, (exports_end-exports)/8
exports:
dd inset_name-$$, inset-$$
dd zero_rect_name-$$, zero_rect-$$
dd log_name-$$, foundation_log_stub-$$
dd bundle_export-$$, bundle_class-$$, pipe_export-$$, pipe_class-$$
dd string_export-$$, string_class-$$, thread_export-$$, thread_class-$$
dd paths_export-$$, foundation_search_paths_stub-$$
dd array_export-$$, array_class-$$, process_export-$$, process_class-$$
dd selector_export-$$, foundation_selector_stub-$$
dd class_lookup_export-$$, class_lookup_stub-$$
dd class_string_export-$$, foundation_string_from_class_stub-$$
dd selector_string_export-$$, foundation_string_from_selector_stub-$$
dd temp_export-$$, foundation_temporary_directory_stub-$$
dd home_export-$$, home_directory-$$
dd hfs_export-$$, hfs_stub-$$
dd assertion_export-$$, assertion_class-$$, task_export-$$, task_class-$$
dd formatter_export-$$, formatter_class-$$, timer_export-$$, timer_class-$$
dd count_export-$$, count_class-$$
dd charset_export-$$, charset_class-$$, dict_export-$$, dict_class-$$
dd error_export-$$, error_class-$$, exception_export-$$, exception_class-$$
dd handle_export-$$, handle_class-$$, manager_export-$$, manager_class-$$
dd download_export-$$, download_class-$$
dd NSCocoaErrorDomain_symbol-$$, NSCocoaErrorDomain_slot-$$
dd signature_export-$$, signature_class-$$, request_export-$$, request_class-$$
dd invocation_export-$$, invocation_class-$$, mutable_request_export-$$, mutable_request_class-$$
dd mutable_array_export-$$, mutable_array_class-$$, center_export-$$, center_class-$$
dd mutable_charset_export-$$, mutable_charset_class-$$, mutable_dict_export-$$, mutable_dict_class-$$
dd script_export-$$, script_class-$$
dd json_export-$$, json_class-$$
dd archiver_export-$$, archiver_class-$$, unarchiver_export-$$, unarchiver_class-$$
dd operation_queue_export-$$, operation_queue_class-$$
%ifdef SPACE_FOUNDATION_XML
dd xml_export-$$, xml_class-$$
dd xml_element_export-$$, xml_element_class-$$, xml_node_export-$$, xml_node_class-$$
%else
dd operation_queue_meta_export-$$, operation_queue_meta-$$
%endif
exports_end:

; NSRect is a 32-byte aggregate: input on stack, result via hidden pointer.
; Unlike CGRectInset, NSInsetRect preserves negative result extents.
section .text
inset_impl:
    unpcklpd xmm0,xmm1
    movupd xmm2,[rsp+8]
    movupd xmm3,[rsp+24]
    addpd xmm2,xmm0
    addpd xmm0,xmm0
    subpd xmm3,xmm0
    movupd [rdi],xmm2
    movupd [rdi+16],xmm3
    mov rax,rdi
    ret

section .provider
; Immutable objects: the bundle belongs to this executable, not to argv[0].
; The path bytes live in its read-only launch mapping, not in a host file.
%macro foundation_class 4-8 DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, 0
align 8, db 0
%1_class: dq %1_meta, %5, 0, 0, %1_ro
%if %8
section .rodata
align 8, db 0
%endif
%1_meta:  dq DARWIN_ROOT_META, %6, 0, 0, %1_meta_ro
section .rodata
align 8, db 0
%1_ro: dd 0, %7, %2, 0
    dq 0, %1_name, %3, 0, 0, 0, 0
%1_meta_ro: dd 1, 40, 40, 0
    dq 0, %1_name, %4, 0, 0, 0, 0
section .provider
%endmacro
; The shared NSString ABI does not move when XML classes are selected.
hfs_export: db '_NSFileTypeForHFSTypeCode',0
array_name equ array_export + 14
timer_name equ timer_export + 14
archiver_export: db '_OBJC_CLASS_$_NSKeyedArchiver',0
times (DARWIN_STRING_CLASS-0x50002000)-($-$$) db 0
foundation_class string, 16, string_methods, string_class_methods
string_export: db '_OBJC_CLASS_$_NSString',0
foundation_class thread, 24, thread_methods, thread_class_methods
foundation_class bundle, 8, bundle_methods, bundle_class_methods
temp_export: db '_NSTemporaryDirectory',0
times 0x2d8-($-$$) db 0
section .rodata
align 8, db 0
legacy_bundle_object: dq bundle_class
path_string:   dq string_class, 0x4ffff010 ; skip "executable_path="
section .provider
; Reuse the former method-list space for exported classes. The lists may
; live in the body; class headers and primary names stay in the first page.
foundation_class signature, 16, signature_methods, signature_class_methods
foundation_class invocation, 40, invocation_methods, invocation_class_methods
json_export: db '_OBJC_CLASS_$_NSJSONSerialization',0
exception_export: db '_OBJC_CLASS_$_NSException',0
process_name equ process_export + 14
signature_name equ signature_export + 14
%ifdef SPACE_FOUNDATION_XML
xml_export: db '_OBJC_CLASS_$_NSXMLDocument',0
%else
class_string_export: db '_NSStringFromClass',0
%endif
; The main directory ends at the shared NSString ABI. All class exports stay
; there for objc_getClass. Only static metaclass imports need this continuation.
times 0x3d0-($-$$) db 0
%define body_offset(sym) (sym - 0x500e0000 + 4096)
db 'FEX3'
dd body_offset(extra_exports), (extra_exports_end-extra_exports)/8
%ifdef SPACE_FOUNDATION_XML
db 'XFD2'                        ; attribute-aware XML2 parser required
%else
db 'FWP1'                        ; plain Foundation, counted two-context ABI
%endif
times 0x3e0-($-$$) db 0         ; retain the following Foundation header layout
; Primary names, all targets and the name-bound NSInsetRect thunk stay in page one.
; Move private selectors and IMPs to the body rather than moving old classes.
inset: jmp inset_impl
; Reuse the former character-set export spellings for two class headers.
foundation_class task, 144, task_methods, 0
foundation_class mutable_charset, 16, mutable_charset_methods, 0, charset_class, charset_meta, 16
mutable_dict_export: db '_OBJC_CLASS_$_NSMutableDictionary',0
mutable_dict_name equ mutable_dict_export + 14
task_export: db '_OBJC_CLASS_$_NSTask',0
home_export: db '_NSHomeDirectory',0
mutable_charset_name equ mutable_charset_export + 14
section .rodata
align 8, db 0
bundle_methods:
    dd 24, 8
    dq equal_sel, path_bool_type, bundle_equal
    dq path_sel, object_type, executable_path
    dq resource_sel, resource_type, bundle_resource_path
    dq .list_sel, resource_type, bundle_resource_paths
    dq .image_sel, lookup_type, bundle_image
    dq bundle_identifier_sel, object_type, bundle_identifier
    dq bundle_info_sel, lookup_type, bundle_lookup
    dq .info, object_type, bundle_dictionary
.info: db 'infoDictionary',0
.image_sel: db 'imageForResource:',0
.list_sel: db 'pathsForResourcesOfType:inDirectory:',0
global equal_sel:data hidden, lookup_sel:data hidden
global set_object_type:data hidden, void_type:data hidden, path_bool_type:data hidden
equal_sel: db 'isEqual:',0
extern bundle_identifier, bundle_lookup, bundle_dictionary
extern bundle_image, string_append, bundle_equal, comparison_equal
align 8, db 0
bundle_class_methods:
    dd 24, 3
    dq main_sel, object_type, main_bundle
    dq bundle_class_sel, lookup_type, bundle_for_class
    dq .path, lookup_type, bundle_with_path
.path: db 'bundleWithPath:',0
extern bundle_for_class, bundle_with_path, framework_executable_path
align 8, db 0
string_methods:
    dd 24, (.end-$-8)/24
    dq .data, object_options_type, string_init_data
    dq .format, .format_type, string_init_format
    dq .upper, object_type, string_uppercase
    dq utf8_sel, bytes_type, string_bytes
    dq length_sel, length_type, string_length
    dq description_sel, object_type, string_self
    dq byte_length_sel, byte_length_type, string_byte_length
    dq zone_copy_sel, zone_type, immutable_self
    dq retain_sel, object_type, immutable_self
    dq release_sel, void_type, immutable_self
    dq unit_sel, unit_type, string_unit
    dq trim_sel, lookup_type, string_trim
    dq .append_sel, lookup_type, string_append
    dq .equal_sel, path_bool_type, string_equal
    dq .prefix, path_bool_type, string_has_prefix
    dq .suffix, path_bool_type, string_has_suffix
    dq .cstring, .cstring_type, string_get_cstring
    dq .split, lookup_type, string_split
    dq .from_index, at_type, string_from_index
    dq .int, fd_type, string_int
    dq .last, object_type, string_last_component
.end:
section .rodata.messages align=1
extern string_int
.int: db 'intValue',0
extern string_from_index
.from_index: db 'substringFromIndex:',0
extern string_last_component
.last: db 'lastPathComponent',0
extern string_init_format, string_init_data
.data: db 'initWithData:encoding:',0
.format: db 'initWithFormat:arguments:',0
.format_type: db '@32@0:8@16^{__va_list_tag=II^v^v}24',0
.split: db 'componentsSeparatedByString:',0
.cstring: db 'getCString:maxLength:encoding:',0
.cstring_type: db 'c40@0:8*16Q24Q32',0
.append_sel: db 'stringByAppendingString:',0
.equal_sel: db 'isEqualToString:',0
extern string_has_prefix, string_has_suffix
.prefix: db 'hasPrefix:',0
.suffix: db 'hasSuffix:',0
extern string_equal, string_get_cstring, string_read_file, string_split
.upper: db 'uppercaseString',0
extern string_uppercase
section .rodata
align 8, db 0
string_class_methods:
    dd 24, 3
    dq from_utf8_sel, encoding_type, string_from_utf8
    dq .read, json_data_type, string_read_file
    dq .format, lookup_type, string_with_format
.format: db 'stringWithFormat:',0
.read: db 'stringWithContentsOfFile:encoding:error:',0
from_utf8_sel: db 'stringWithUTF8String:',0
bundle_name equ bundle_export + 14 ; public name after _OBJC_CLASS_$_
string_name equ string_export + 14
path_sel: db 'executablePath',0
resource_sel: db 'pathForResource:ofType:',0
resource_type: db '@32@0:8@16@24',0
main_sel: db 'mainBundle',0
utf8_sel: db 'UTF8String',0
global length_sel:data hidden, unit_sel:data hidden
length_sel: db 'length',0
description_sel: db 'description',0
byte_length_sel: db 'lengthOfBytesUsingEncoding:',0
global zone_copy_sel:data hidden, release_sel:data hidden, retain_sel:data hidden, count_sel:data hidden, at_sel:data hidden
zone_copy_sel: db 'copyWithZone:',0
release_sel: db 'release',0
unit_sel: db 'characterAtIndex:',0
unit_type: db 'S24@0:8Q16',0
trim_sel: db 'stringByTrimmingCharactersInSet:',0

section .text
executable_path:
    push rdi
    call main_bundle
    pop rdi
    cmp rdi,rax
    jne framework_executable_path
    mov rax,[path_string+8]
    cmp byte [rax],'/'
    jne .absent
    lea rax,[path_string]
    ret
.absent:
    xor eax,eax
    ret
string_bytes:
    mov rax,[rdi+8]
    test rax,rax
    jnz .done
    lea rax,[empty_string]
.done:
    ret
immutable_self:
    lea rax,[string_class]      ; only the concrete launch-lifetime representation
    cmp [rdi],rax
    jne foundation_unsupported
string_self:
    mov rax,rdi
    ret
string_byte_length:
    cmp rdx,4                   ; NSUTF8StringEncoding
    jne foundation_unsupported
    call string_bytes
    mov rdx,rax
.byte:
    cmp byte [rax],0
    je .done
    inc rax
    jmp .byte
.done:
    sub rax,rdx
    ret
string_length:
    mov rdx,[rdi+8]
    xor eax,eax
    test rdx,rdx
    jz .done
.byte:
    movzx ecx,byte [rdx]
    inc rdx
    test ecx,ecx
    jz .done
    cmp ecx,0x80
    jb .unit
    cmp ecx,0xc0
    jb .byte                     ; continuation of a UTF-8 scalar
    cmp ecx,0xf0
    jb .unit
    inc eax                      ; supplementary scalar: UTF-16 surrogate pair
.unit:
    inc eax
    jmp .byte
.done:
    ret

; Keep pointer slots and objects naturally aligned without padding each name.
section .provider
times 0x4d0-($-$$) db 0
NSCocoaErrorDomain_slot: dq NSCocoaErrorDomain_object
section .rodata
align 8, db 0
NSCocoaErrorDomain_object: dq string_class, NSCocoaErrorDomain_symbol+1
section .provider
mutable_charset_export: db '_OBJC_CLASS_$_NSMutableCharacterSet',0
times 0x4fc-($-$$) db 0
db 'NBR1'                       ; JSON consumes Create-rule numbers via NUMBOX01
class_lookup_export: db '_NSClassFromString',0
hfs_stub: jmp foundation_hfs_file_type
times 0x518-($-$$) db 0
foundation_class archiver, 24, archiver_methods, archiver_class_methods, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, 1
foundation_class pipe, 32, pipe_methods, pipe_class_methods
pipe_export: db '_OBJC_CLASS_$_NSPipe',0
dict_export: db '_OBJC_CLASS_$_NSDictionary',0
thread_name equ thread_export + 14
pipe_name equ pipe_export + 14
inset_name: db '_NSInsetRect',0
timer_export: db '_OBJC_CLASS_$_NSTimer',0
class_lookup_stub: jmp foundation_class_from_string
align 8, db 0
zero_rect: dq 0, 0, 0, 0
times 0x608-($-$$) db 0
db 'INS2'                       ; honors the loader-published instance end
db 'INS1'                       ; notification senders may use the split instance arena
center_class: dq center_meta, DARWIN_ROOT_CLASS, 0, 0, center_ro
; FEX3 moves the directory too. Offset pairs address the file, not the
; discontiguous guest mapping. All exported class targets stay in page one.
%ifdef SPACE_FOUNDATION_XML
foundation_class xml_node, 24, xml_node_methods, 0, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, 1
foundation_class xml, 24, xml_methods, 0, xml_node_class, xml_node_meta, 24, 1
foundation_class xml_element, 24, xml_element_methods, 0, xml_node_class, xml_node_meta, 24, 1
xml_element_export: db '_OBJC_CLASS_$_NSXMLElement',0
xml_element_name equ xml_element_export + 14
xml_node_name equ xml_node_export + 14
xml_name equ xml_export + 14
%else
operation_queue_meta_export: db '_OBJC_METACLASS_$_NSOperationQueue',0
times 0x680-($-$$) db 0
foundation_class operation_queue, 8, operation_methods, operation_factories
times 0x6ea-($-$$) db 0         ; NSArray name ends at the former directory boundary
%endif
operation_queue_name equ operation_queue_export + 14
section .rodata
align 8, db 0
extern operation_submit
operation_main: dq operation_queue_class
operation_factories: dd 24, 2
    dq .main, object_type, operation_main_queue
    dq alloc_sel, object_type, foundation_unsupported
section .rodata.messages align=1
.main: db 'mainQueue',0
section .rodata
align 8, db 0
operation_methods: dd 24, 3
    dq .add, visit_type, operation_submit
    dq retain_sel, object_type, string_self
    dq release_sel, void_type, string_self
section .rodata.messages align=1
.add: db 'addOperationWithBlock:',0
section .text
operation_main_queue:
    lea rax,[operation_main]
    ret
section .rodata
align 8, db 0
%macro meta_rows 1-*
%rep %0
    dd body_offset(%1 %+ _meta_export), %1 %+ _meta-foundation_header
    %rotate 1
%endrep
%endmacro
extra_exports:
meta_rows mutable_charset, mutable_dict, signature, invocation, request, mutable_request, mutable_array
meta_rows bundle, pipe, array, process, assertion, task, string, thread, formatter, count
meta_rows dict, timer, charset, error, exception, handle, manager, download
extra_exports_end:
section .provider
array_export: db '_OBJC_CLASS_$_NSArray',0
%ifdef SPACE_FOUNDATION_XML
charset_export: db '_OBJC_CLASS_$_NSCharacterSet',0
xml_node_export: db '_OBJC_CLASS_$_NSXMLNode',0
foundation_class operation_queue, 8, operation_methods, operation_factories, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, 1
%else
NSCocoaErrorDomain_symbol: db '_NSCocoaErrorDomain',0
%endif
times 0x740-($-$$) db 0
unarchiver_export: db '_OBJC_CLASS_$_NSKeyedUnarchiver',0
foundation_class unarchiver, 24, unarchiver_methods, unarchiver_class_methods, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, 1
operation_queue_export: db '_OBJC_CLASS_$_NSOperationQueue',0
section .rodata
bundle_identifier_sel: db 'bundleIdentifier',0
bundle_info_sel: db 'objectForInfoDictionaryKey:',0
bundle_class_sel: db 'bundleForClass:',0
section .provider
zero_rect_name: db '_NSZeroRect',0
%ifdef SPACE_FOUNDATION_XML
times 0x7b4-($-$$) db 0
db 'FXW1'                        ; XML Foundation with the worker-capable parser
%endif
times 0x7b8-($-$$) db 0
foundation_class request, 56, request_methods, request_class_methods
request_name equ request_export + 14
log_name: db '_NSLog',0
times 0x810-($-$$) db 0
foundation_class array, 24, array_methods, array_class_methods
foundation_class mutable_request, 56, mutable_request_methods, 0, request_class, request_meta, 56
foundation_class script, 40, script_methods, 0, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, 1
signature_export: db '_OBJC_CLASS_$_NSMethodSignature',0
script_name equ script_export + 14
foundation_class json, 56, 0, json_class_methods, DARWIN_ROOT_CLASS, DARWIN_ROOT_META, 8, 1
times 0x920-($-$$) db 0
db 'FRC1'                        ; Foundation's instance category on NSObject
dd root_category_class_methods     ; optional pointer in previously reserved word
dq root_category_methods
times 0x930-($-$$) db 0
process_class: dq process_meta, DARWIN_ROOT_CLASS, 0, 0, process_ro
section .rodata
align 8, db 0
extern delay_perform, delay_cancel
root_category_class_methods: dd 24,1
    dq .sel,.type,delay_cancel
section .rodata.messages align=1
.sel: db 'cancelPreviousPerformRequestsWithTarget:selector:object:',0
.type: db 'v40@0:8@16:24@32',0
section .rodata
align 8, db 0
root_category_methods: dd 24,2
    dq .sel,.type,delay_perform
    dq .equal,path_bool_type,comparison_equal
section .rodata.messages align=1
.equal: db 'isEqualTo:',0
.sel: db 'performSelector:withObject:afterDelay:',0
.type: db 'v40@0:8:16@24d32',0
section .rodata
align 8, db 0
foundation_class owned_array, 272, owned_array_methods, 0, array_class, array_meta, 24
section .rodata
global small_array_class:data hidden
align 8, db 0
small_array_class: dq owned_array_meta, array_class, 0, 0, small_array_ro
small_array_ro: dd 0, 24, 24, 0
    dq 0, owned_array_name, owned_array_methods, 0, 0, 0, 0
section .rodata
global borrowed_array_class:data hidden
foundation_class borrowed_array, 24, borrowed_array_methods, 0, array_class, array_meta, 24
section .rodata.messages align=1
borrowed_array_name: db 'SpaceArrayView',0
section .rodata
align 8, db 0
borrowed_array_methods: dd 24, 2
    dq retain_sel, object_type, string_self
    dq release_sel, void_type, string_self
foundation_class array_enumerator, 32, array_enumerator_methods, 0
section .rodata.messages align=1
array_enumerator_name: db 'SpaceArrayEnumerator',0
enumerate_sel: db 'objectEnumerator',0
next_sel: db 'nextObject',0
next_batch_sel: db 'countByEnumeratingWithState:objects:count:',0
next_batch_type: db 'Q40@0:8^{?=Q^@^Q[5Q]}16^@24Q32',0
section .rodata
align 8, db 0
array_enumerator_methods: dd 24, 4
    dq next_sel, object_type, array_next
    dq next_batch_sel, next_batch_type, array_next_batch
    dq retain_sel, object_type, enumerator_retain
    dq release_sel, void_type, enumerator_release
section .rodata.messages align=1
owned_array_name: db 'SpaceImmutableArray',0
from_objects_sel: db 'arrayWithObjects:count:',0
from_objects_type: db '@32@0:8r^@16Q24',0
appending_sel: db 'arrayByAddingObject:',0
section .rodata
align 8, db 0
array_class_methods: dd 24, 1
    dq from_objects_sel, from_objects_type, array_from_objects
extern owned_array_batch, owned_array_at
owned_array_methods: dd 24, 1
    dq script_dealloc_sel, void_type, array_dealloc
extern array_visit, array_last, array_subrange
array_methods:
    dd 24, 12
    dq count_sel, length_type, array_count
    dq at_sel, at_type, owned_array_at
    dq indexed_sel, at_type, owned_array_at
    dq next_batch_sel, next_batch_type, owned_array_batch
    dq enumerate_sel, object_type, array_enumerate
    dq appending_sel, lookup_type, array_appending
    dq zone_copy_sel, zone_type, array_copy
    dq mutable_copy_sel, object_type, array_mutable_copy_default
    dq mutable_copy_zone_sel, zone_type, array_mutable_copy
    dq visit_sel, visit_type, array_visit
    dq .last_sel, object_type, array_last
    dq .range_sel, .range_type, array_subrange
section .rodata.messages align=1
.last_sel: db 'lastObject',0
.range_sel: db 'subarrayWithRange:',0
.range_type: db '@32@0:8{_NSRange=QQ}16',0
visit_sel: db 'enumerateObjectsUsingBlock:',0
visit_type: db 'v24@0:8@?16',0
count_sel: db 'count',0
at_sel: db 'objectAtIndex:',0
indexed_sel: db 'objectAtIndexedSubscript:',0
applications_path: db '/Applications',0
temp_path: db '/tmp/',0
home_path: db '/Users/guest',0
section .rodata
align 8, db 0
home_string: dq string_class, home_path
temp_string: dq string_class, temp_path
applications_string: dq string_class, applications_path
empty_paths: dq borrowed_array_class, 0, 0
local_paths: dq borrowed_array_class, 1, applications_string
section .text
array_mutable_copy_default:
    xor edx,edx
    jmp array_mutable_copy
array_count:
    mov rax,[rdi+8]
    ret

section .provider
selector_string_export: db '_NSStringFromSelector',0
assertion_export: db '_OBJC_CLASS_$_NSAssertionHandler',0
assertion_name equ assertion_export + 14
mutable_request_export: db '_OBJC_CLASS_$_NSMutableURLRequest',0
mutable_request_name equ mutable_request_export + 14
thread_export: db '_OBJC_CLASS_$_NSThread',0
task_name equ task_export + 14
times 0x9c8-($-$$) db 0
foundation_class assertion, 16, assertion_methods, assertion_class_methods
selector_export: db '_NSSelectorFromString',0
times 0xa30-($-$$) db 0
section .rodata
align 8, db 0
assertion_methods:
    dd 24, 2
    dq method_sel, method_type, foundation_assert_method_stub
    dq function_sel, function_type, foundation_assert_function_stub
assertion_class_methods:
    dd 24, 1
    dq current_sel, object_type, current_handler
current_sel: db 'currentHandler',0
method_sel: db 'handleFailureInMethod:object:file:lineNumber:description:',0
function_sel: db 'handleFailureInFunction:file:lineNumber:description:',0

; Export targets remain in the stable header page.
section .provider
%macro body_entry 1
%1_stub: jmp %1
%endmacro
body_entry foundation_log
body_entry foundation_search_paths
body_entry foundation_selector
body_entry foundation_string_from_class
body_entry foundation_string_from_selector
body_entry foundation_temporary_directory
%ifdef SPACE_FOUNDATION_XML
class_string_export: db '_NSStringFromClass',0
NSCocoaErrorDomain_symbol: db '_NSCocoaErrorDomain',0
%else
center_export: db '_OBJC_CLASS_$_NSNotificationCenter',0
%endif
center_name equ center_export + 14
request_export: db '_OBJC_CLASS_$_NSURLRequest',0
formatter_name equ formatter_export + 14
times 0xa90-($-$$) db 0
foundation_class formatter, 8, 0, 0
foundation_class timer, 64, timer_methods, timer_class_methods
count_name equ count_export + 14
foundation_class count, 48, count_methods, 0, formatter_class, formatter_meta
; These two 40-byte headers replace the formatter's 80-byte method list.
foundation_class mutable_array, 288, mutable_array_methods, mutable_array_class_methods, array_class, array_meta, 24
foundation_class mutable_dict, 56, mutable_dict_methods, 0, dict_class, dict_meta, 40
foundation_class download, 16, download_methods, download_class_methods
section .rodata
align 8, db 0
count_methods: dd 24, 3
    dq count_sel_bytes, count_type, byte_count_string_stub
    dq pad_sel, pad_type, read_padding
    dq set_pad_sel, set_pad_type, set_padding
count_sel_bytes: db 'stringFromByteCount:',0
alloc_sel: db 'alloc',0
pad_sel: db 'zeroPadsFractionDigits',0
set_pad_sel: db 'setZeroPadsFractionDigits:',0
count_pad_offset equ 18   ; LP64 NSByteCountFormatter::_zeroPadsFractionDigits
section .text
body_entry foundation_assert_function
body_entry foundation_assert_method
read_padding:
    movzx eax,byte [rdi+count_pad_offset]
    ret
set_padding:
    test dl,dl
    setnz byte [rdi+count_pad_offset]
    ret
byte_count_string_stub:
    movzx edi,byte [rdi+count_pad_offset]
    mov rsi,rdx
    jmp byte_count_string
section .provider
; The activation supplies this home independently of any files inside it.
home_directory:
    lea rax,[home_string]
    ret
times 0xc78-($-$$) db 0
foundation_class charset, 16, charset_methods, charset_class_methods
process_export: db '_OBJC_CLASS_$_NSProcessInfo',0
count_export: db '_OBJC_CLASS_$_NSByteCountFormatter',0
dict_name equ dict_export + 14
foundation_class dict, 40, dict_methods, dict_class_methods
error_export: db '_OBJC_CLASS_$_NSError',0
formatter_export: db '_OBJC_CLASS_$_NSFormatter',0
error_name equ error_export + 14
foundation_class error, 40, error_methods, error_class_methods
script_export: db '_OBJC_CLASS_$_NSAppleScript',0
download_export: db '_OBJC_CLASS_$_NSURLDownload',0
download_name equ download_export + 14
exception_name equ exception_export + 14
foundation_class exception, 40, exception_methods, exception_class_methods
handle_export: db '_OBJC_CLASS_$_NSFileHandle',0
paths_export: db '_NSSearchPathForDirectoriesInDomains',0
charset_name equ charset_export + 14
handle_name equ handle_export + 14
times 0xea0-($-$$) db 0
foundation_class handle, 32, handle_methods, handle_class_methods
manager_export: db '_OBJC_CLASS_$_NSFileManager',0
manager_name equ manager_export + 14
%ifdef SPACE_FOUNDATION_XML
center_export: db '_OBJC_CLASS_$_NSNotificationCenter',0
%else
charset_export: db '_OBJC_CLASS_$_NSCharacterSet',0
%endif
times 0xf30-($-$$) db 0
foundation_class manager, 8, manager_methods, manager_class_methods
invocation_export: db '_OBJC_CLASS_$_NSInvocation',0
invocation_name equ invocation_export + 14
mutable_array_export: db '_OBJC_CLASS_$_NSMutableArray',0
mutable_array_name equ mutable_array_export + 14
align 8, db 0
process_meta: dq DARWIN_ROOT_META, DARWIN_ROOT_META, 0, 0, process_meta_ro
bundle_export: db '_OBJC_CLASS_$_NSBundle',0
times 4088-($-$$) db 0
dd provider_image_size
db 'FND3'

section .rodata
align 8, db 0
global archiver_class:data hidden, unarchiver_class:data hidden
extern keyed_archive, keyed_unarchive, keyed_set_class, keyed_encode_object, keyed_encode_integer
extern keyed_decode_object, keyed_decode_integer
archiver_name equ archiver_export + 14
unarchiver_name equ unarchiver_export + 14
archiver_class_methods: dd 24,1
    dq archive_sel, lookup_type, keyed_archive
unarchiver_class_methods: dd 24,2
    dq unarchive_sel, lookup_type, keyed_unarchive
    dq alias_sel, alias_type, keyed_set_class
archiver_methods: dd 24,2
    dq encode_obj_sel, encode_obj_type, keyed_encode_object
    dq encode_int_sel, encode_int_type, keyed_encode_integer
unarchiver_methods: dd 24,2
    dq decode_obj_sel, lookup_type, keyed_decode_object
    dq decode_int_sel, decode_int_type, keyed_decode_integer
archive_sel: db 'archivedDataWithRootObject:',0
unarchive_sel: db 'unarchiveObjectWithData:',0
alias_sel: db 'setClass:forClassName:',0
encode_obj_sel: db 'encodeObject:forKey:',0
encode_int_sel: db 'encodeInteger:forKey:',0
decode_obj_sel: db 'decodeObjectForKey:',0
decode_int_sel: db 'decodeIntegerForKey:',0
alias_type: db 'v32@0:8#16@24',0
encode_obj_type equ set_key_type
encode_int_type: db 'v32@0:8q16@24',0
decode_int_type: db 'q24@0:8@16',0
extern json_read, json_write, json_string_bytes_count, json_string_units, json_string_retain, json_string_release, json_info
global sized_string_class:data hidden, json_class:data hidden, error_class:data hidden, json_error:data hidden
json_name equ json_export + 14
align 8, db 0
json_class_methods: dd 24, 2
    dq json_read_sel, json_data_type, json_read
    dq json_write_sel, json_data_type, json_write
json_read_sel: db 'JSONObjectWithData:options:error:',0
json_write_sel: db 'dataWithJSONObject:options:error:',0
json_data_type: db '@40@0:8@16Q24^@32',0
align 8, db 0
foundation_class sized_string, 40, sized_string_methods, 0, string_class, string_meta, 16
section .rodata.messages align=1
sized_string_name: db 'SpaceSizedString',0
section .rodata
align 8, db 0
sized_string_methods: dd 24, 5
    dq byte_length_sel, byte_length_type, json_string_bytes_count
    dq length_sel, length_type, json_string_units
    dq zone_copy_sel, zone_type, json_string_retain
    dq retain_sel, object_type, json_string_retain
    dq release_sel, void_type, json_string_release
foundation_class static_error, 40, static_error_methods, 0, error_class, error_meta, 40
section .rodata.messages align=1
static_error_name: db 'SpaceStaticError',0
section .rodata
align 8, db 0
static_error_methods: dd 24, 5
    dq message_sel, object_type, exception_get_name
    dq info_sel, object_type, json_info
    dq zone_copy_sel, zone_type, string_self
    dq retain_sel, object_type, string_self
    dq release_sel, void_type, string_self
; Keep NSError rows contiguous and pack the message bytes separately.
%macro static_failure 3-4 NSCocoaErrorDomain_object
global %1:data hidden
%1: dq static_error_class, %%description, %2, %4, 0
section .rodata.descriptions align=8
%%description: dq string_class, %%text
section .rodata.messages align=1
%%text: db %3,0
section .rodata
%endmacro
static_failure json_error, 3840, 'Cannot process JSON.'
static_failure file_read_error, 256, 'File read failed.'
static_failure file_missing_error, 260, 'File not found.'
static_failure file_encoding_error, 261, 'File decoding failed.'
static_failure file_capacity_error, 263, 'Not enough memory.'
global directory_capacity_error:data hidden
directory_capacity_error equ file_capacity_error
static_failure directory_missing_error, 4, 'Directory not found.'
static_failure directory_unsupported_error, 3328, 'Unsupported directory.'
align 8, db 0
script_methods: dd 24, 9
    dq script_source_init_sel, lookup_type, script_init
    dq script_url_init_sel, script_url_type, script_init_url
    dq script_source_sel, object_type, script_source
    dq script_compiled_sel, pad_type, script_compiled
    dq script_compile_sel, script_compile_type, script_run
    dq script_execute_sel, script_execute_type, script_run
    dq script_event_sel, script_url_type, script_event
    dq zone_copy_sel, zone_type, script_copy
    dq script_dealloc_sel, void_type, script_dealloc
script_source_init_sel: db 'initWithSource:',0
script_url_init_sel: db 'initWithContentsOfURL:error:',0
script_source_sel: db 'source',0
script_compiled_sel: db 'isCompiled',0
script_compile_sel: db 'compileAndReturnError:',0
script_execute_sel: db 'executeAndReturnError:',0
script_event_sel: db 'executeAppleEvent:error:',0
script_dealloc_sel: db 'dealloc',0
script_compile_type: db 'c24@0:8^@16',0
script_execute_type: db '@24@0:8^@16',0
script_url_type: db '@32@0:8@16^@24',0
section .text
script_source:
    mov rax,[rdi+8]
    ret
script_compiled:
    cmp dword [rdi+16],0        ; default kOSANullScript, no component installs an ID
    setne al
    ret
section .rodata
charset_meta_export: db '_OBJC_METACLASS_$_NSCharacterSet',0
error_meta_export: db '_OBJC_METACLASS_$_NSError',0
exception_meta_export: db '_OBJC_METACLASS_$_NSException',0
handle_meta_export: db '_OBJC_METACLASS_$_NSFileHandle',0
manager_meta_export: db '_OBJC_METACLASS_$_NSFileManager',0
download_meta_export: db '_OBJC_METACLASS_$_NSURLDownload',0
array_meta_export: db '_OBJC_METACLASS_$_NSArray',0
formatter_meta_export: db '_OBJC_METACLASS_$_NSFormatter',0
count_meta_export: db '_OBJC_METACLASS_$_NSByteCountFormatter',0
dict_meta_export: db '_OBJC_METACLASS_$_NSDictionary',0
timer_meta_export: db '_OBJC_METACLASS_$_NSTimer',0
signature_meta_export: db '_OBJC_METACLASS_$_NSMethodSignature',0
invocation_meta_export: db '_OBJC_METACLASS_$_NSInvocation',0
request_meta_export: db '_OBJC_METACLASS_$_NSURLRequest',0
mutable_request_meta_export: db '_OBJC_METACLASS_$_NSMutableURLRequest',0
mutable_array_meta_export: db '_OBJC_METACLASS_$_NSMutableArray',0
process_meta_export: db '_OBJC_METACLASS_$_NSProcessInfo',0
align 8, db 0
process_ro: dd 0, 8, 8, 0
    dq 0, process_name, process_methods, 0, 0, 0, 0
process_meta_ro: dd 1, 40, 40, 0
    dq 0, process_name, process_class_methods, 0, 0, 0, 0
process_object: dq process_class
process_class_methods: dd 24, 1
    dq process_sel, object_type, get_process_info
process_methods: dd 24, 3
    dq identifier_sel, fd_type, process_identifier
    dq retain_sel, object_type, string_self
    dq release_sel, void_type, string_self
process_sel: db 'processInfo',0
identifier_sel: db 'processIdentifier',0
section .text
get_process_info:
    lea rax,[process_object]
    ret
section .rodata
align 8, db 0
; Only the center class is statically exported. Both metaclasses and the
; concrete payload are real ObjC2 metadata reachable by ordinary dispatch.
center_meta: dq DARWIN_ROOT_META, DARWIN_ROOT_META, 0, 0, center_meta_ro
center_ro: dd 0, 8, 16, 0
    dq 0, center_name, center_methods, 0, 0, 0, 0
center_meta_ro: dd 1, 40, 40, 0
    dq 0, center_name, center_class_methods, 0, 0, 0, 0
foundation_class notification, 48, notification_methods, 0
section .rodata
align 8, db 0
center_class_methods: dd 24, 1
    dq default_center_sel, object_type, center_default
center_methods: dd 24, 8
    dq init_sel, object_type, center_init
    dq observe_sel, observe_type, center_add
    dq forget_sel, post_type, center_remove
    dq forget_all_sel, set_object_type, center_remove_all
    dq post_sel, post_type, center_post
    dq post_plain_sel, set_key_type, center_post_plain
    dq retain_sel, object_type, center_retain
    dq release_sel, void_type, center_release
notification_methods: dd 24, 6
    dq name_sel, object_type, array_count
    dq object_sel, object_type, error_code
    dq info_sel, object_type, error_domain
    dq retain_sel, object_type, notice_retain
    dq release_sel, void_type, notice_release
    dq zone_copy_sel, zone_type, notice_copy
section .rodata.messages align=1
notification_name: db 'NSNotification',0
default_center_sel: db 'defaultCenter',0
observe_sel: db 'addObserver:selector:name:object:',0
observe_type: db 'v48@0:8@16:24@32@40',0
forget_sel: db 'removeObserver:name:object:',0
forget_all_sel: db 'removeObserver:',0
post_sel: db 'postNotificationName:object:userInfo:',0
post_type: db 'v40@0:8@16@24@32',0
post_plain_sel: db 'postNotificationName:object:',0
object_sel: db 'object',0
section .rodata
align 8, db 0
request_class_methods: dd 24, 2
    dq request_sel, lookup_type, request_default
    dq request_policy_sel, request_policy_type, request_create
request_methods: dd 24, 13
    dq request_init_sel, lookup_type, request_init_default
    dq request_init_policy_sel, request_policy_type, request_init
    dq url_sel, object_type, request_get_url
    dq policy_sel, length_type, request_policy
    dq timeout_sel, double_type, request_timeout
    dq http_method_sel, object_type, request_http_method
    dq field_sel, lookup_type, request_field
    dq zone_copy_sel, zone_type, request_copy
    dq mutable_copy_zone_sel, zone_type, request_mutable_copy_zone
    dq mutable_copy_sel, object_type, request_mutable_copy
    dq retain_sel, object_type, request_retain
    dq release_sel, void_type, request_release
    dq init_sel, object_type, foundation_unsupported
mutable_request_methods: dd 24, 1
    dq set_field_sel, set_key_type, request_set_field
get_method_string: dq string_class, get_bytes
get_bytes: db 'GET',0
request_sel: db 'requestWithURL:',0
request_policy_sel: db 'requestWithURL:cachePolicy:timeoutInterval:',0
request_init_sel: db 'initWithURL:',0
request_init_policy_sel: db 'initWithURL:cachePolicy:timeoutInterval:',0
request_policy_type: db '@40@0:8@16Q24d32',0
init_sel: db 'init',0
url_sel: db 'URL',0
policy_sel: db 'cachePolicy',0
timeout_sel: db 'timeoutInterval',0
double_type: db 'd16@0:8',0
http_method_sel: db 'HTTPMethod',0
field_sel: db 'valueForHTTPHeaderField:',0
set_field_sel: db 'setValue:forHTTPHeaderField:',0
mutable_copy_zone_sel: db 'mutableCopyWithZone:',0
mutable_copy_sel: db 'mutableCopy',0
align 8, db 0
mutable_array_methods: dd 24, 4
    dq add_sel, set_object_type, mutable_array_add
    dq extend_sel, set_object_type, mutable_array_extend
    dq remove_sel, remove_type, mutable_array_remove
    dq script_dealloc_sel, void_type, array_dealloc
mutable_array_class_methods: dd 24, 1
    dq array_sel, object_type, mutable_array_create
array_sel: db 'array',0
add_sel: db 'addObject:',0
extend_sel: db 'addObjectsFromArray:',0
remove_sel: db 'removeObjectAtIndex:',0
remove_type: db 'v24@0:8Q16',0
align 8, db 0
signatures: dq signature_class, 2, signature_class, 3, signature_class, 4
signature_methods: dd 24, 3
    dq nargs_sel, length_type, array_count
    dq retain_sel, object_type, string_self
    dq release_sel, void_type, string_self
signature_class_methods: dd 24, 1
    dq signature_sel, encoding_type, signature_create
invocation_methods: dd 24, 6
    dq set_target_sel, set_object_type, invocation_set_target
    dq set_selector_sel, set_selector_type, invocation_set_selector
    dq set_arg_sel, set_arg_type, invocation_set_argument
    dq invoke_sel, void_type, invocation_invoke
    dq retain_sel, object_type, string_self
    dq release_sel, void_type, string_self
invocation_class_methods: dd 24, 1
    dq invocation_sel, lookup_type, invocation_create
signature_sel: db 'signatureWithObjCTypes:',0
encoding_type: db '@24@0:8r*16',0
nargs_sel: db 'numberOfArguments',0
invocation_sel: db 'invocationWithMethodSignature:',0
set_target_sel: db 'setTarget:',0
set_object_type: db 'v24@0:8@16',0
set_selector_sel: db 'setSelector:',0
set_selector_type: db 'v24@0:8:16',0
set_arg_sel: db 'setArgument:atIndex:',0
set_arg_type: db 'v32@0:8^v16q24',0
invoke_sel: db 'invoke',0
align 8, db 0
manager_object: dq manager_class
manager_class_methods: dd 24, 1
    dq default_manager_sel, object_type, default_manager
extern manager_display_name
manager_methods: dd 24, 8
    dq .display_name, lookup_type, manager_display_name
    dq exists_sel, path_bool_type, manager_exists
    dq writable_sel, path_bool_type, manager_writable
    dq directory_sel, directory_type, manager_directory
    dq directories_sel, directories_type, manager_directories
    dq .volumes, object_options_type, manager_volumes
    dq retain_sel, object_type, string_self
    dq release_sel, void_type, string_self
.display_name: db 'displayNameAtPath:',0
.volumes: db 'mountedVolumeURLsIncludingResourceValuesForKeys:options:',0
object_options_type: db '@32@0:8@16Q24',0
directories_sel: db 'URLsForDirectory:inDomains:',0
directories_type: db '@32@0:8Q16Q24',0
directory_sel: db 'URLForDirectory:inDomain:appropriateForURL:create:error:',0
directory_type: db '@52@0:8Q16Q24@32c40^@44',0
default_manager_sel: db 'defaultManager',0
exists_sel: db 'fileExistsAtPath:',0
writable_sel: db 'isWritableFileAtPath:',0
path_bool_type: db 'c24@0:8@16',0
align 8, db 0
pipe_class_methods: dd 24, 1
    dq pipe_sel, object_type, pipe_create
pipe_methods: dd 24, 5
    dq init_sel, object_type, pipe_init
    dq reader_sel, object_type, pipe_reader
    dq writer_sel, object_type, pipe_writer
    dq retain_sel, object_type, pipe_retain
    dq release_sel, void_type, pipe_release
pipe_sel: db 'pipe',0
reader_sel: db 'fileHandleForReading',0
writer_sel: db 'fileHandleForWriting',0
align 8, db 0
handle_methods: dd 24, 6
    dq fd_sel, fd_type, handle_fd
    dq close_sel, void_type, handle_close
    dq read_to_end_sel, object_type, handle_read_to_end
    dq write_data_sel, set_object_type, handle_write
    dq retain_sel, object_type, handle_retain
    dq release_sel, void_type, handle_release
handle_class_methods: dd 24, 5
    dq reading_sel, lookup_type, handle_open
    dq null_device_sel, object_type, handle_null
    dq stdout_sel, object_type, handle_stdout
    dq stderr_sel, object_type, handle_stderr
    dq stdin_sel, object_type, handle_stdin
stdin_object: dq handle_class, 0, 0, 0
stdout_object: dq handle_class, 1, 0, 0
stderr_object: dq handle_class, 2, 0, 0
section .rodata.messages align=1
fd_sel: db 'fileDescriptor',0
fd_type: db 'i16@0:8',0
close_sel: db 'closeFile',0
write_data_sel: db 'writeData:',0
read_to_end_sel: db 'readDataToEndOfFile',0
reading_sel: db 'fileHandleForReadingAtPath:',0
null_device_sel: db 'fileHandleWithNullDevice',0
stdin_sel: db 'fileHandleWithStandardInput',0
stdout_sel: db 'fileHandleWithStandardOutput',0
stderr_sel: db 'fileHandleWithStandardError',0
section .rodata
align 8, db 0
exception_methods: dd 24, 8
    dq exception_init_sel, exception_init_type, exception_init
    dq name_sel, object_type, exception_get_name
    dq reason_sel, object_type, exception_reason
    dq info_sel, object_type, exception_info
    dq raise_sel, void_type, exception_raise
    dq zone_copy_sel, zone_type, string_self
    dq retain_sel, object_type, string_self
    dq release_sel, void_type, string_self
exception_class_methods: dd 24, 2
    dq exception_make_sel, exception_init_type, exception_create
    dq raise_format_sel, raise_format_type, exception_raise_format
section .rodata.messages align=1
exception_init_sel: db 'initWithName:reason:userInfo:',0
exception_make_sel: db 'exceptionWithName:reason:userInfo:',0
exception_init_type: db '@40@0:8@16@24@32',0
name_sel: db 'name',0
reason_sel: db 'reason',0
raise_sel: db 'raise',0
raise_format_sel: db 'raise:format:',0
raise_format_type equ set_key_type
section .rodata
align 8, db 0
error_methods: dd 24, 8
    dq init_error_sel, make_error_type, error_init
    dq domain_sel, object_type, error_domain
    dq code_sel, code_type, error_code
    dq info_sel, object_type, error_info
    dq message_sel, object_type, error_description
    dq zone_copy_sel, zone_type, error_retain
    dq retain_sel, object_type, error_retain
    dq release_sel, void_type, error_release
error_class_methods: dd 24, 1
    dq make_error_sel, make_error_type, error_create
init_error_sel: db 'initWithDomain:code:userInfo:',0
make_error_sel: db 'errorWithDomain:code:userInfo:',0
make_error_type: db '@40@0:8@16q24@32',0
domain_sel: db 'domain',0
code_sel: db 'code',0
code_type: db 'q16@0:8',0
info_sel: db 'userInfo',0
message_sel: db 'localizedDescription',0
align 8, db 0
mutable_dict_methods: dd 24, 3
    dq set_key_sel, set_key_type, mutable_dict_set
    dq set_subscript_sel, set_key_type, mutable_dict_subscript
    dq remove_key_sel, set_object_type, mutable_dict_remove
extern dictionary_mutable_copy
dict_methods: dd 24, 13
    dq mutable_copy_sel, object_type, dictionary_mutable_copy
    dq next_batch_sel, next_batch_type, dictionary_batch
    dq count_sel, length_type, array_count
    dq all_keys_sel, object_type, dictionary_all_keys
    dq all_values_sel, object_type, dictionary_all_values
    dq lookup_sel, lookup_type, dictionary_lookup
    dq subscript_sel, lookup_type, dictionary_lookup
    dq init_dict_sel, lookup_type, dictionary_init_from
    dq init_file_sel, lookup_type, dictionary_init_file
    dq init_pairs_sel, make_dict_type, dictionary_init
    dq zone_copy_sel, zone_type, dictionary_copy
    dq retain_sel, object_type, dictionary_retain
    dq release_sel, void_type, dictionary_release
dict_class_methods: dd 24, 2
    dq dict_sel, object_type, dictionary_empty
    dq make_dict_sel, make_dict_type, dictionary_create
section .rodata.messages align=1
all_keys_sel: db 'allKeys',0
all_values_sel: db 'allValues',0
dict_sel: db 'dictionary',0
init_dict_sel: db 'initWithDictionary:',0
init_file_sel: db 'initWithContentsOfFile:',0
set_key_sel: db 'setObject:forKey:',0
set_key_type: db 'v32@0:8@16@24',0
set_subscript_sel: db 'setObject:forKeyedSubscript:',0
remove_key_sel: db 'removeObjectForKey:',0
make_dict_sel: db 'dictionaryWithObjects:forKeys:count:',0
init_pairs_sel: db 'initWithObjects:forKeys:count:',0
make_dict_type: db '@40@0:8^@16^@24Q32',0
lookup_sel: db 'objectForKey:',0
subscript_sel: db 'objectForKeyedSubscript:',0
lookup_type: db '@24@0:8@16',0
retain_sel: db 'retain',0
section .rodata
align 8, db 0
mutable_charset_methods: dd 24, 1
    dq union_sel, set_object_type, charset_union
charset_methods: dd 24, 5
    dq short_member_sel, short_member_type, charset_short_member
    dq long_member_sel, long_member_type, charset_member
    dq invert_sel, object_type, charset_invert
    dq retain_sel, object_type, string_self
    dq release_sel, void_type, string_self
charset_class_methods: dd 24, 5
    dq whitespace_sel, object_type, get_spaces
    dq newline_sel, object_type, get_newlines
    dq whitespace_newline_sel, object_type, get_spaces_newlines
    dq alphanumeric_sel, object_type, get_alphanumeric
    dq chars_sel, lookup_type, charset_from_string
; Immutable singletons need only the set_data prefix (no exceptions).
%macro builtin_set 2
align 8, db 0
%1: dq charset_class, %%data
%%data: dd %2, 0
section .text
get_ %+ %1:
    lea rdx,[%1]
    jmp charset_builtin
section .rodata
%endmacro
builtin_set spaces, 1
builtin_set newlines, 2
builtin_set spaces_newlines, 3
builtin_set alphanumeric, 4
alphanumeric_sel: db 'alphanumericCharacterSet',0
chars_sel: db 'characterSetWithCharactersInString:',0
union_sel: db 'formUnionWithCharacterSet:',0
invert_sel: db 'invertedSet',0
short_member_sel: db 'characterIsMember:',0
long_member_sel: db 'longCharacterIsMember:',0
short_member_type: db 'c20@0:8S16',0
long_member_type: db 'c20@0:8I16',0
whitespace_sel: db 'whitespaceCharacterSet',0
newline_sel: db 'newlineCharacterSet',0
whitespace_newline_sel: db 'whitespaceAndNewlineCharacterSet',0

section .text
default_manager:
    lea rax,[manager_object]
    ret
manager_exists:
    mov rdi,rdx
    xor esi,esi                 ; F_OK
    jmp manager_access
manager_writable:
    mov rdi,rdx
    mov esi,2                   ; W_OK
    jmp manager_access
handle_fd:
    mov eax,[rdi+8]
    test eax,eax
    jnz .done
    lea rcx,[stdin_object]       ; zero means closed on every other handle
    cmp rdi,rcx
    jne foundation_unsupported
.done:
    ret
handle_stdin:
    lea rax,[stdin_object]
    ret
handle_stdout:
    lea rax,[stdout_object]
    ret
handle_stderr:
    lea rax,[stderr_object]
    ret
exception_get_name:
    mov rax,[rdi+8]
    ret
exception_reason:
error_code:
    mov rax,[rdi+16]
    ret
exception_info:
error_domain:
    mov rax,[rdi+24]
    ret
error_info:
    mov rax,[rdi+32]
    ret
charset_short_member:
    movzx edx,dx
    jmp charset_member
foundation_send:
    mov r11d,0x50003ff0         ; libobjc's fixed guest dispatch trampoline
    jmp r11

; One SysV va_list for the integer-only %@, %d and %% formatter. Each
; entry identifies the first unnamed argument. Only the method assertion
; has a named argument (the format) beyond the six integer registers.
foundation_log:
    mov eax,8
    jmp format_args
string_with_format:
    lea rax,[string_class]
    cmp rdi,rax
    jne foundation_unsupported
    mov rdi,rdx
    mov eax,24
    jmp format_args
exception_raise_format:
    test rdx,rdx
    jz foundation_unsupported
    mov rdi,rcx
    mov eax,32
    jmp format_args
foundation_assert_function:
    mov rdi,r9
    mov eax,48
    jmp format_args
foundation_assert_method:
    mov rdi,[rsp+8]
    lea r10,[rsp+16]
    mov eax,48
    jmp format_save
format_args:
    lea r10,[rsp+8]
format_save:
    push r9
    push r8
    push rcx
    push rdx
    push rsi
    push rdi
    push rsp                    ; reg_save_area
    push r10                    ; overflow_arg_area
    push rax                    ; gp_offset, unused fp_offset
    mov rsi,rsp
    cmp eax,24
    je .string
    jb .log
    call write_description
    jmp foundation_unsupported   ; assertions and raises never resume
.log:
    call write_description
    jmp short .done
.string:
    call formatted_string
.done:
    add rsp,72
    ret
foundation_write_log:           ; one Darwin write(2, buffer, count)
    mov rdx,rsi
    mov rsi,rdi
    mov edi,2
    mov eax,0x2000004
    syscall
    jc foundation_unsupported
    cmp rax,rdx
    jne foundation_unsupported
    ret
launch_helper:
    mov eax,0x3000117
    syscall
    jc foundation_unsupported
    ret
foundation_unsupported:
    mov edi,127
    mov eax,0x2000001
    syscall
    ud2

section .rodata.messages align=1
empty_string: db 0
object_type: db '@16@0:8',0
bytes_type: db 'r*16@0:8',0
length_type: db 'Q16@0:8',0
byte_length_type: db 'Q24@0:8Q16',0
void_type: db 'v16@0:8',0
zone_type: db '@24@0:8^{_NSZone=}16',0
at_type: db '@24@0:8Q16',0
method_type: db 'v56@0:8:16@24@32q40@48',0
function_type: db 'v48@0:8@16@24q32@40',0
count_type: db '@24@0:8q16',0
pad_type: db 'c16@0:8',0
set_pad_type: db 'v20@0:8c16',0

mutable_charset_meta_export: db '_OBJC_METACLASS_$_NSMutableCharacterSet',0
mutable_dict_meta_export: db '_OBJC_METACLASS_$_NSMutableDictionary',0
assertion_meta_export: db '_OBJC_METACLASS_$_NSAssertionHandler',0
task_meta_export: db '_OBJC_METACLASS_$_NSTask',0
section .rodata
align 8, db 0
task_methods: dd 24, 15
    dq launch_sel, void_type, task_launch
    dq termination_status_sel, fd_type, task_status
    dq init_sel, object_type, task_init
    dq launch_path_sel, object_type, task_path
    dq set_launch_path_sel, set_object_type, task_set_path
    dq arguments_sel, object_type, task_args
    dq set_arguments_sel, set_object_type, task_set_args
    dq standard_input_sel, object_type, task_in
    dq set_standard_input_sel, set_object_type, task_set_in
    dq standard_output_sel, object_type, task_out
    dq set_standard_output_sel, set_object_type, task_set_out
    dq standard_error_sel, object_type, task_err
    dq set_standard_error_sel, set_object_type, task_set_err
    dq retain_sel, object_type, task_retain
    dq release_sel, void_type, task_release
launch_sel: db 'launch',0
termination_status_sel: db 'terminationStatus',0
launch_path_sel: db 'launchPath',0
set_launch_path_sel: db 'setLaunchPath:',0
arguments_sel: db 'arguments',0
set_arguments_sel: db 'setArguments:',0
standard_input_sel: db 'standardInput',0
set_standard_input_sel: db 'setStandardInput:',0
standard_output_sel: db 'standardOutput',0
set_standard_output_sel: db 'setStandardOutput:',0
standard_error_sel: db 'standardError',0
set_standard_error_sel: db 'setStandardError:',0

string_meta_export: db '_OBJC_METACLASS_$_NSString',0
bundle_meta_export: db '_OBJC_METACLASS_$_NSBundle',0
pipe_meta_export: db '_OBJC_METACLASS_$_NSPipe',0
thread_meta_export: db '_OBJC_METACLASS_$_NSThread',0
current_thread_sel: db 'currentThread',0
main_thread_sel: db 'mainThread',0
is_main_thread_sel: db 'isMainThread',0
thread_dictionary_sel: db 'threadDictionary',0
align 8, db 0
thread_class_methods: dd 24, 3
    dq current_thread_sel, object_type, thread_current
    dq main_thread_sel, object_type, thread_main
    dq is_main_thread_sel, pad_type, thread_current_is_main
thread_methods: dd 24, 4
    dq is_main_thread_sel, pad_type, thread_is_main
    dq thread_dictionary_sel, object_type, thread_dictionary
    dq retain_sel, object_type, thread_retain
    dq release_sel, void_type, thread_release

section .rodata.messages align=1
timer_create_sel: db 'timerWithTimeInterval:target:selector:userInfo:repeats:',0
timer_create_type: db '@52@0:8d16@24:32@40c48',0
fire_sel: db 'fire',0
invalidate_sel: db 'invalidate',0
valid_sel: db 'isValid',0
interval_sel: db 'timeInterval',0
section .rodata
align 8, db 0
timer_class_methods: dd 24, 1
    dq timer_create_sel, timer_create_type, timer_create_unscheduled
timer_methods: dd 24, 7
    dq fire_sel, void_type, timer_fire
    dq invalidate_sel, void_type, timer_invalidate
    dq valid_sel, pad_type, timer_valid
    dq interval_sel, double_type, timer_interval
    dq info_sel, object_type, timer_info
    dq retain_sel, object_type, timer_retain
    dq release_sel, void_type, timer_release

section .rodata.messages align=1
resume_mime_sel: db 'canResumeDownloadDecodedWithEncodingMIMEType:',0
download_init_sel: db 'initWithRequest:delegate:',0
resume_init_sel: db 'initWithResumeData:delegate:path:',0
section .rodata
align 8, db 0
download_class_methods: dd 24, 1
    dq resume_mime_sel, path_bool_type, download_can_resume
download_methods: dd 24, 2
    dq download_init_sel, resource_type, foundation_unsupported
    dq resume_init_sel, exception_init_type, foundation_unsupported

%ifdef SPACE_FOUNDATION_XML
extern xml_document_init, xml_document_query, xml_document_retain, xml_document_release
extern xml_document_init_string
extern xml_element_attribute
global xml_element_class:data hidden, xml_node_class:data hidden, xml_class:data hidden, xml_errors:data hidden
align 8, db 0
xml_node_methods: dd 24, 5
    dq name_sel, object_type, xml_attribute_name
    dq string_value_sel, object_type, xml_attribute_value
    dq retain_sel, object_type, string_self
    dq release_sel, void_type, string_self
    dq init_sel, object_type, foundation_unsupported
xml_methods: dd 24, 5
    dq xml_init_sel, xml_init_type, xml_document_init
    dq xml_string_init_sel, xml_init_type, xml_document_init_string
    dq xml_query_sel, xml_query_type, xml_document_query
    dq retain_sel, object_type, xml_document_retain
    dq release_sel, void_type, xml_document_release
section .rodata.messages align=1
xml_init_sel: db 'initWithContentsOfURL:options:error:',0
xml_string_init_sel: db 'initWithXMLString:options:error:',0
xml_query_sel: db 'nodesForXPath:error:',0
xml_init_type equ json_data_type
xml_query_type equ script_url_type

attributes_sel: db 'attributes',0
attribute_for_name_sel: db 'attributeForName:',0
string_value_sel: db 'stringValue',0
section .rodata
align 8, db 0
xml_element_methods: dd 24, 3
    dq name_sel, object_type, exception_get_name
    dq attributes_sel, object_type, xml_payload
    dq attribute_for_name_sel, lookup_type, xml_element_attribute
section .text
; Only concrete NSXMLNode views store an attribute pair. Subclasses use
; those words for the document tree or the element's attributes instead.
xml_attribute_name:
    lea rax,[xml_node_class]
    cmp [rdi],rax
    jne foundation_unsupported
    jmp exception_get_name
xml_attribute_value:
    lea rax,[xml_node_class]
    cmp [rdi],rax
    jne foundation_unsupported
xml_payload:
    mov rax,[rdi+16]
    ret
section .rodata

; Immutable failures can still report domain, code and a description when the
; object arena is full. The reserved pointer stores the description NSString.
xml_error_name: db 'SpaceXMLDocumentError',0
align 8, db 0
xml_error_domain: dq string_class, xml_error_name
xml_errors:
static_failure xml_options, 1, 'Unsupported XML URL or options.', xml_error_domain
static_failure xml_read, 2, 'XML read failed (4096 B limit).', xml_error_domain
static_failure xml_parse, 3, 'Invalid or unsupported XML.', xml_error_domain
static_failure xml_path, 4, 'Use an absolute child path.', xml_error_domain
static_failure xml_limit, 5, 'XML result too large.', xml_error_domain
%endif
