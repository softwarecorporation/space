; CoreFoundation's guest object ABI and constant string class.
bits 64
section .provider progbits alloc exec nowrite align=16
%include "darwin-objc-root-layout.inc"
extern literal_length, literal_unit, literal_utf8, literal_get_cstring, literal_byte_length
extern data_create, array_create, retain_cf_slot, release_cf_slot
extern new_data, mutable_bytes, mutable_copy, mutable_append
extern get_data_bytes, get_data_length
extern date_create, date_seconds, date_interval
extern number_with_bool, number_with_int, number_with_ulong, number_with_double
extern number_bool, number_int, number_ulong, number_double, cf_number_get_value
extern number_equal, number_hash
extern box_object, unbox_object, box_equal, box_retain, box_release
global value_class, nonretained_class
extern prefs_copy, prefs_set
extern defaults_get, defaults_data, defaults_string, defaults_set, defaults_remove, defaults_bool, defaults_set_bool, defaults_register
extern foundation_array_count, foundation_array_at
global array_count, array_at
extern dictionary_get, create_cstring, retain_non_slot, release_non_slot, type_non_slot
extern tis_constant_type
global immortal_type, dictionary_type
extern error_create, error_code, error_domain
global error_type, osstatus_string
global current_app_string
extern cf_cstring_ptr, cf_copy_cstring
extern url_from_ref, url_get_path, url_copy_property
extern string_url_create, url_absolute_string
extern file_url_create, file_url_create_dir, file_url_path, url_is_file
extern uuid_create, uuid_string
extern stream_create, stream_open, stream_read, stream_close, stream_status, stream_available, stream_destroy
extern stream_get_error
extern provider_image_size
global input_stream_class, url_class, number_class
global literal_unsupported, literal_class, owned_class, retain, release, bool_true, bool_false
global data_class, mutable_data_class, data_ptr, date_class, type_id
global alias_string, directory_string, volume_string
db 'SPDYLIB1'
dd 0, (exports_end-exports)/8
exports:
dd retain_name-$$, retain-$$, release_name-$$, release-$$
dd type_id_name-$$, type_id-$$
dd literal_export-$$, literal_class-$$
dd data_create_name-$$, data_create_stub-$$, data_ptr_name-$$, data_ptr-$$
dd data_len_name-$$, data_len-$$, data_type_id_name-$$, data_type_id-$$
dd array_create_name-$$, array_create_stub-$$, array_count_name-$$, array_count-$$
dd array_at_name-$$, array_at-$$, array_type_name-$$, array_type-$$
dd bool_type_name-$$, bool_type-$$, bool_get_name-$$, bool_get-$$
dd true_name-$$, true_ref-$$, false_name-$$, false_ref-$$
dd prefs_copy_name-$$, prefs_copy_stub-$$, prefs_set_name-$$, prefs_set_scoped-$$
dd prefs_sync_name-$$, prefs_sync-$$
dd cstring_ptr_name-$$, cf_cstring_ptr_stub-$$, copy_cstring_name-$$, cf_copy_cstring_stub-$$
dd user_name-$$, user_ref-$$, host_name-$$, host_ref-$$
dd url_create_name-$$, url_from_ref_stub-$$, url_path_name-$$, url_get_path_stub-$$, url_type_name-$$, url_type-$$
dd property_name-$$, url_copy_property_stub-$$
dd alias_name-$$, alias_ref-$$, cf_alias_name-$$, alias_ref-$$
dd directory_name-$$, directory_ref-$$, cf_directory_name-$$, directory_ref-$$
dd uuid_create_name-$$, uuid_create_stub-$$, uuid_bytes_name-$$, uuid_bytes-$$, uuid_type_name-$$, uuid_type-$$
dd uuid_string_name-$$, uuid_string_stub-$$
dd data_export-$$, data_class-$$, data_meta_export-$$, data_meta-$$
dd date_export-$$, date_class-$$, date_meta_export-$$, date_meta-$$
dd date_create_name-$$, date_create_stub-$$, date_seconds_name-$$, date_seconds_stub-$$
dd date_type_name-$$, date_type-$$
dd stream_export-$$, stream_class-$$, stream_meta_export-$$, stream_meta-$$
dd input_stream_export-$$, input_stream_class-$$, mutable_string_export-$$, mutable_string_class-$$
dd stream_open_name-$$, stream_open_stub-$$, stream_read_name-$$, stream_read_stub-$$
dd stream_close_name-$$, stream_close_stub-$$, stream_status_name-$$, stream_status_stub-$$
dd stream_available_name-$$, stream_available_stub-$$, stream_type_name-$$, stream_type-$$
dd stream_error_name-$$, stream_get_error_stub-$$
dd mutable_data_export-$$, mutable_data_class-$$, mutable_data_meta_export-$$, mutable_data_meta-$$
dd url_export-$$, url_class-$$, url_meta_export-$$, url_meta-$$
dd null_export-$$, null_class-$$, null_meta_export-$$, null_meta-$$
dd null_type_name-$$, null_type-$$, null_constant_name-$$, null_ref-$$
dd number_export-$$, number_class-$$, number_meta_export-$$, number_meta-$$
dd number_type_name-$$, number_type-$$
dd defaults_export-$$, defaults_class-$$, defaults_meta_export-$$, defaults_meta-$$
dd app_scope_name-$$, app_scope_ref-$$
dd value_export-$$, value_class-$$, value_meta_export-$$, value_meta-$$
dd exception_type_export-$$, exception_type-$$
dd dictionary_get_name-$$, dictionary_get_stub-$$, create_cstring_name-$$, create_cstring_stub-$$
dd dictionary_type_name-$$, dictionary_type-$$
dd error_create_name-$$, error_create_stub-$$, error_code_name-$$, error_code_stub-$$
dd error_domain_name-$$, error_domain_stub-$$, error_type_name-$$, error_type-$$
dd osstatus_name-$$, osstatus_ref-$$
dd number_get_name-$$, number_get_stub-$$
dd allocator_name-$$, allocator_ref-$$
dd identifier_name-$$, identifier_ref-$$, bundle_name-$$, bundle_ref-$$, version_name-$$, version_ref-$$
dd cf_version_name-$$, 0x10000 + cf_version_initial-$$
dd set_export-$$, set_class-$$, mutable_set_export-$$, mutable_set_class-$$
dd bundle_copy_name-$$, bundle_copy_stub-$$
dd volume_name-$$, volume_ref-$$, cf_volume_name-$$, volume_ref-$$
exports_end:
; Export names must fit the first page. Pack them around the fixed class,
; constant and protocol addresses; private singletons live in the RX body.
cf_alias_name: db '_kCFURLIsAliasFileKey',0
cf_directory_name: db '_kCFURLIsDirectoryKey',0
alias_name: db '_NSURLIsAliasFileKey',0
alias_end:
directory_name: db '_NSURLIsDirectoryKey',0
directory_end:
stream_read_name: db '_CFReadStreamRead',0
extern bundle_copy_info
bundle_copy_stub: jmp bundle_copy_info
data_ptr_name: db '_CFDataGetBytePtr',0
data_len_name: db '_CFDataGetLength',0
data_type_id_name: db '_CFDataGetTypeID',0
array_create_name: db '_CFArrayCreate',0
array_count_name: db '_CFArrayGetCount',0
array_at_name: db '_CFArrayGetValueAtIndex',0
array_type_name: db '_CFArrayGetTypeID',0
bool_type_name: db '_CFBooleanGetTypeID',0
bool_get_name: db '_CFBooleanGetValue',0
true_name: db '_kCFBooleanTrue',0
false_name: db '_kCFBooleanFalse',0
prefs_copy_name: db '_CFPreferencesCopyAppValue',0
prefs_set_name: db '_CFPreferencesSetValue',0
prefs_sync_name: db '_CFPreferencesSynchronize',0
cstring_ptr_name: db '_CFStringGetCStringPtr',0
copy_cstring_name: db '_CFStringGetCString',0
; The ASCII payload is the export name without Darwin's leading underscore.
user_name: db '_kCFPreferencesCurrentUser',0
user_end:
host_name: db '_kCFPreferencesAnyHost',0
host_end:
allocator_name: db '_kCFAllocatorDefault',0
dictionary_type_name: db '_CFDictionaryGetTypeID',0
bundle_name: db '_kCFBundleNameKey',0
version_name: db '_kCFBundleVersionKey',0

align 8, db 0
user_ref: dq user_string
host_ref: dq host_string
alias_ref: dq alias_string
directory_ref: dq directory_string
allocator_ref: dq 0                ; NULL selects CF's default allocator
identifier_ref: dq identifier_string
bundle_ref: dq bundle_string
version_ref: dq version_string
section .rodata
align 8, db 0
user_string: dq literal_class, 0x7c8, user_name+1, user_end-user_name-2
host_string: dq literal_class, 0x7c8, host_name+1, host_end-host_name-2
alias_string: dq literal_class, 0x7c8, alias_name+1, alias_end-alias_name-2
directory_string: dq literal_class, 0x7c8, directory_name+1, directory_end-directory_name-2
identifier_string: dq literal_class, 0x7c8, identifier_text, 18
bundle_string: dq literal_class, 0x7c8, bundle_text, 12
version_string: dq literal_class, 0x7c8, version_text, 15
volume_string: dq literal_class, 0x7c8, volume_name+1, volume_end-volume_name-2
immortal_strings_end:
defaults_object: dq defaults_class
null_object: dq null_class
past: dq date_class, -63114076800.0
future: dq date_class, 63113904000.0
identifier_text: db 'CFBundleIdentifier',0
bundle_text: db 'CFBundleName',0
version_text: db 'CFBundleVersion',0

section .provider
prefs_set_scoped:
    jmp prefs_set_body
; Keep the existing entry points fixed. Only the name-resolved OSStatus
; pointer slot moves out of the expanded export directory.
number_get_name: db '_CFNumberGetValue',0
align 8, db 0
osstatus_ref: dq osstatus_string
number_get_stub: jmp cf_number_get_value
section .text
prefs_set_body:
    lea rax,[rel user_string]
    cmp rcx,rax
    jne literal_unsupported
    lea rax,[rel host_string]
    cmp r8,rax
    jne literal_unsupported
    jmp prefs_set

section .provider
; No writable preferences store is bound to this activation. Fail the flush
; without dropping pending values or letting a caller believe they are durable.
prefs_sync:
    xor eax,eax
    ret

; CF-only callers never dereference the isa or need a mapped libobjc.
align 8, db 0
true_ref: dq bool_true
false_ref: dq bool_false
section .rodata
align 8, db 0
bool_true: dq number_class
bool_false: dq number_class

section .provider
bool_type:
    mov eax,0x43464231              ; process-local CFBoolean type ID
    ret

bool_get:
    jmp bool_value
section .text
bool_value:
    lea rcx,[rel bool_true]
    cmp rdi,rcx
    je .true
    lea rcx,[rel bool_false]
    cmp rdi,rcx
    jne literal_unsupported          ; no Boolean value for an unknown object
    xor eax,eax
    ret
.true:
    mov eax,1
    ret

%define CF_TRANSFORM_OWNERSHIP
%include "darwin-axvalue.inc"
CF_DATE_TYPE_ID equ 0x44415431
CF_READ_STREAM_TYPE_ID equ 0x52445331
OBJC_URL_TAG equ 0x48555231         ; HTTP and file NSURL references point to isa, unlike FSRef URLs
CF_NUMBER_TYPE_ID equ 0x4e554d31
CF_ERROR_TYPE_ID equ 0x45525231

; Compare identities without following caller pointers. SC's six strings
; exist only when its provider is mapped; the Booleans belong to this page.
immortal_type:
    lea rcx,[rel empty_array]
    cmp rdi,rcx
    je array_type
    lea rcx,[rel osstatus_string]
    cmp rdi,rcx
    je .string
    lea rcx,[rel current_app_string]
    cmp rdi,rcx
    je .string
    lea rcx,[rel null_object]
    cmp rdi,rcx
    je null_type
    lea rcx,[rel past]
    cmp rdi,rcx
    je date_type
    lea rcx,[rel future]
    cmp rdi,rcx
    je date_type
    lea rcx,[rel bool_true]
    cmp rdi,rcx
    je bool_type
    lea rcx,[rel bool_false]
    cmp rdi,rcx
    je bool_type
    lea rcx,[rel user_string]
    mov rax,rdi
    sub rax,rcx
    cmp rax,immortal_strings_end-user_string
    jae .sc
    test al,31                  ; exact start of a 32-byte constant string
    jz .string
.sc:
    xor eax,eax
    lea rcx,[rdi-DARWIN_SC_STRINGS]
    cmp rcx,6*16
    jae .uti
    test cl,15
    jnz .done
    bt qword [abs 0x4ffffff8],19
    jc .string
    ret
.uti:
    cmp rdi,0x5000b100          ; CoreServices' __NSCFConstantString objects
    je .uti_page
    cmp rdi,0x5000b120
    je .uti_page
    cmp rdi,0x5000b140          ; CSV3 session list identifier
    je .uti_page
    cmp rdi,0x5000b160          ; CSV6 content-type key and application bundle UTI
    je .uti_page
    cmp rdi,0x5000b180
    jne tis_constant_type
.uti_page:
    bt dword [abs 0x4ffffff8],11
    jnc .done
    lea rcx,[rel literal_class]
    cmp [rdi],rcx              ; older CoreServices pages have no UTI objects
    jne .done
.string:
    mov eax,0x53545231              ; opaque guest string type ID
.done:
    ret

; Bridged objects expose the isa inside a CF slot, not its retain count.
; Return its count address in RDX; ordinary CF references start at the count.
ref_tag:
    mov rdx,rdi
    ; MDI1 references point to the count, not a bridged isa. Both payloads
    ; are immutable and contain no owned children.
    lea rax,[rdi-AX_PAGE]
    cmp rax,4096
    jae cf_slot_tag
    test al,AX_SLOT_SIZE-1
    jnz .bridged
    cmp dword [rdi+AX_REFS],0
    jle .invalid
    mov eax,[rdi+AX_TYPE]
    cmp eax,0x4d444931          ; MDItem
    je .done
    cmp eax,0x43464d31          ; CFDictionary of immortal strings
    je .done
    jmp cf_slot_tag
.bridged:
    sub al,AX_DATA
    test al,AX_SLOT_SIZE-1
    jnz .invalid
    sub rdx,AX_DATA
    xor eax,eax
    cmp dword [rdx+AX_REFS],0
    jle .done
    mov eax,[rdx+AX_TYPE]
    cmp eax,0x53545231
    je .done
    cmp eax,CF_DATE_TYPE_ID
    je .done
    cmp eax,CF_READ_STREAM_TYPE_ID
    je .done
    cmp eax,OBJC_URL_TAG
    je .done
    cmp eax,CF_NUMBER_TYPE_ID
    je .done
    cmp eax,CF_DATA_TYPE_ID
    jne .invalid
    cmp dword [rdx+CF_DATA_LEN],4096 ; max_slot_bytes
    jbe .done
.invalid:
    xor eax,eax
.done:
    ret

section .provider
retain:
    jmp retain_object
dictionary_get_name: db '_CFDictionaryGetValue',0
url_type_name: db '_CFURLGetTypeID',0
section .text
retain_object:
    call ref_tag
    test eax,eax
    jnz .slot
    jmp retain_non_slot
.slot:
    mov rsi,rdx
    jmp retain_cf_slot

section .provider
release:
    jmp release_slot
section .text
release_slot:
    push rdi
    call ref_tag
    pop rdi
    test eax,eax
    jz release_non_slot
    mov rdi,rdx
    jmp release_cf_slot

section .provider
type_id:
    jmp object_type_id
uuid_type_name: db '_CFUUIDGetTypeID',0
section .text
object_type_id:
    call ref_tag
    test eax,eax
    jz type_non_slot
    cmp eax,SEC_VERIFY_GROUP_TAG
    jne .ordinary
    mov eax,SEC_TRANSFORM_GROUP_ID
    ret
.ordinary:
    cmp eax,OBJC_URL_TAG
    je url_type
    cmp eax,AX_LAST_TYPE
    ja .done                        ; non-AX tags are already CFTypeIDs
    mov eax,AX_TYPE_ID
.done:
    ret

section .provider
array_type:
    mov eax,CF_ARRAY_TYPE_ID
    ret

url_type:
    mov eax,CF_URL_TYPE_ID
    ret

uuid_type:
    mov eax,CF_UUID_TYPE_ID
    ret

; Darwin x86_64 returns the two eightbytes of CFUUIDBytes in rax and rdx.
uuid_bytes:
    jmp get_uuid_bytes
create_cstring_name: db '_CFStringCreateWithCString',0
section .text
get_uuid_bytes:
    call cf_slot_tag
    cmp eax,CF_UUID_TYPE_ID
    jne literal_unsupported
    mov rax,[rdi+AX_DATA]
    mov rdx,[rdi+AX_DATA+8]
    ret

section .provider
array_at:
    jmp get_array_value
exception_type_export: db '_OBJC_EHTYPE_$_'
exception_type_name: db 'NSException',0
section .text
get_array_value:
    lea rax,[rel empty_array]
    cmp rdi,rax
    je data_invalid                ; all indices are out of range
    call cf_slot_tag
    cmp eax,CF_ARRAY_TYPE_ID
    jne foundation_array_at
    mov eax,[rdi+CF_DATA_LEN]
    cmp rsi,rax
    jae data_invalid
    mov rax,[rdi+AX_DATA+rsi*8]
    ret

section .provider
data_ptr:
    jmp get_data_bytes
dictionary_type:
    mov eax,0x43464d31              ; CFDictionary type ID
    ret
data_len:
    jmp get_data_length
array_count:
    jmp get_array_count
section .text
get_array_count:
    lea rax,[rel empty_array]
    cmp rdi,rax
    je empty_array_count
    call cf_slot_tag
    cmp eax,CF_ARRAY_TYPE_ID
    jne foundation_array_count
    mov eax,[rdi+CF_DATA_LEN]
    ret

data_invalid:
    xor eax,eax
    ret

section .provider
data_type_id:
    mov eax,CF_DATA_TYPE_ID
    ret

; Private projection of one optional constant pair onto requested CFArray keys.
times 0x63e-($-$$) db 0
db 'MDI1'
extern copy_requested_pair
jmp copy_requested_pair

%ifdef SPACE_CF_CATALOG
; Private archive-codec directory. No file handles, storage or display state.
times 0x648-($-$$) db 0
db 'CARCODE2'
dq catalog_codec
section .rodata
align 8, db 0
extern space_car_decode, space_car_icon, space_car_compose_row, space_ic11_icon
catalog_codec: dq space_car_decode,space_car_icon,space_car_compose_row,space_ic11_icon
section .provider
%endif
times 0x658-($-$$) db 0
extern prefs_listen
dq prefs_listen
db 'PCH1'
; Clang's __cfstring objects bind their isa directly to this class.
times 0x664-($-$$) db 0
db 'UTI1'                       ; recognizes CoreServices' immutable string pair
align 8, db 0
literal_class: dq literal_meta, DARWIN_STRING_CLASS, 0, 0, literal_ro
global set_class:data hidden, mutable_set_class:data hidden
set_class: dq set_meta, DARWIN_ROOT_CLASS, 0, 0, set_ro
mutable_set_class: dq mutable_set_meta, set_class, 0, 0, mutable_set_ro
set_export: db '_OBJC_CLASS_$_NSSet',0
mutable_set_export: db '_OBJC_CLASS_$_NSMutableSet',0
retain_name:  db '_CFRetain',0
release_name: db '_CFRelease',0
type_id_name: db '_CFGetTypeID',0
section .rodata
align 8, db 0
literal_meta: dq DARWIN_ROOT_META, DARWIN_STRING_META, 0, 0, literal_meta_ro
owned_class: dq owned_meta, DARWIN_STRING_CLASS, 0, 0, owned_ro
owned_meta: dq DARWIN_ROOT_META, DARWIN_STRING_META, 0, 0, owned_meta_ro
section .rodata
align 8, db 0
literal_ro: dd 0, 8, 32, 0
    dq 0, literal_name, methods, 0, 0, 0, 0
literal_meta_ro: dd 1, 40, 40, 0
    dq 0, literal_name, 0, 0, 0, 0, 0
owned_ro: dd 0, 8, 48, 0
    dq 0, owned_name, owned_methods, 0, 0, 0, 0
owned_meta_ro: dd 1, 40, 40, 0
    dq 0, owned_name, 0, 0, 0, 0, 0
%macro string_methods 0
    dq length_sel, length_type, literal_length_stub
    dq unit_sel, unit_type, literal_unit_stub
    dq utf8_sel, utf8_type, literal_utf8_stub
    dq cstring_sel, cstring_type, literal_get_cstring_stub
    dq byte_length_sel, byte_length_type, literal_byte_length_stub
%endmacro
methods: dd 24, 8
    string_methods
    dq zone_copy_sel, zone_type, literal_self
    dq retain_sel, retain_type, literal_self
    dq release_sel, release_type, literal_self
owned_methods: dd 24, 8
    string_methods
    dq zone_copy_sel, zone_type, retain
    dq retain_sel, retain_type, retain
    dq release_sel, release_type, release
owned_name: db '__NSCFString',0
zone_copy_sel: db 'copyWithZone:',0
zone_type: db '@24@0:8^{_NSZone=}16',0
retain_sel: db 'retain',0
retain_type: db '@16@0:8',0
release_sel: db 'release',0
release_type: db 'v16@0:8',0
literal_name: db '__NSCFConstantString',0
global length_sel:data hidden, unit_sel:data hidden
length_sel: db 'length',0
length_type: db 'Q16@0:8',0
unit_sel: db 'characterAtIndex:',0
unit_type: db 'S24@0:8Q16',0
utf8_sel: db 'UTF8String',0
utf8_type: db 'r*16@0:8',0
cstring_sel: db 'getCString:maxLength:encoding:',0
cstring_type: db 'c40@0:8*16Q24Q32',0
byte_length_sel: db 'lengthOfBytesUsingEncoding:',0
byte_length_type: db 'Q24@0:8Q16',0

section .text
literal_self:
    mov rax,rdi                 ; a compiler literal lives for the whole launch
    ret
literal_unsupported:
    mov edi,127
    mov eax,0x2000001
    syscall
    ud2

; Imported C symbols resolve within the provider header page.
section .provider
%macro header_entry 1
%1_stub: jmp %1
%endmacro
header_entry data_create
header_entry array_create
header_entry prefs_copy
header_entry cf_cstring_ptr
header_entry cf_copy_cstring
header_entry url_from_ref
header_entry url_get_path
header_entry url_copy_property
header_entry uuid_create
header_entry uuid_string
literal_length_stub equ literal_length
literal_unit_stub equ literal_unit
literal_utf8_stub equ literal_utf8
literal_get_cstring_stub equ literal_get_cstring
literal_byte_length_stub equ literal_byte_length

; NSData and CFData share the same instance, bytes and retain count.
times 0x764-($-$$) db 0
db 'CFS2'                         ; body metaclasses: sets, input stream and mutable string
times 0x768-($-$$) db 0            ; TIS1: Carbon's immutable CFData binds this isa
data_class: dq data_meta, DARWIN_ROOT_CLASS, 0, 0, data_ro
data_meta: dq DARWIN_ROOT_META, DARWIN_ROOT_META, 0, 0, data_meta_ro
; SDK CFBase.h bridges CFNullRef to NSNull and defines kCFNull as its sole
; instance. The exported constant is a pointer slot, not the object itself.
null_class: dq null_meta, DARWIN_ROOT_CLASS, 0, 0, null_ro
null_meta: dq DARWIN_ROOT_META, DARWIN_ROOT_META, 0, 0, null_meta_ro
null_ref: dq null_object
null_type:
    mov eax,0x43464e31              ; process-local CFNull type ID, not CFBoolean
    ret
uuid_string_name: db '_CFUUIDCreateString',0
url_create_name: db '_CFURLCreateFromFSRef',0
section .rodata
align 8, db 0
data_ro: dd 0, 8, 40, 0
    dq 0, data_name, data_methods, 0, 0, 0, 0
data_meta_ro: dd 1, 40, 40, 0
    dq 0, data_name, data_class_methods, 0, 0, 0, 0
data_methods: dd 24, 5
    dq length_sel, length_type, data_len
    dq bytes_sel, bytes_type, data_ptr
    dq zone_copy_sel, zone_type, retain
    dq retain_sel, retain_type, retain
    dq release_sel, release_type, release
data_class_methods: dd 24, 3
    dq data_sel, retain_type, empty_data
    dq alloc_sel, retain_type, empty_data
    dq with_bytes_sel, with_bytes_type, copied_data
section .provider
align 8, db 0
number_class: dq number_meta, value_class, 0, 0, number_ro
number_meta: dq DARWIN_ROOT_META, value_meta, 0, 0, number_meta_ro
number_type:
    mov eax,CF_NUMBER_TYPE_ID
    ret
number_export: db '_OBJC_CLASS_$_'
number_name: db 'NSNumber',0
number_meta_export: db '_OBJC_METACLASS_$_NSNumber',0
number_type_name: db '_CFNumberGetTypeID',0
uuid_bytes_name: db '_CFUUIDGetUUIDBytes',0
value_meta_export: db '_OBJC_METACLASS_$_NSValue',0
header_entry dictionary_get
header_entry create_cstring
times 0x914-($-$$) db 0
db 'FBR1'                       ; classify private NSArray subclasses across all 16 Foundation body pages
times 0x918-($-$$) db 0            ; original NSData export names and following ABI
data_export: db '_OBJC_CLASS_$_'
data_name: db 'NSData',0
data_meta_export: db '_OBJC_METACLASS_$_NSData',0
literal_export: db '___CFConstantStringClassReference',0
align 8, db 0
cf_version_initial: dq 1348.28      ; CoreFoundation.tbd current-version in the 10.12 SDK
section .rodata
bytes_sel: db 'bytes',0
bytes_type: db 'r^v16@0:8',0
data_sel: db 'data',0
alloc_sel: db 'alloc',0
with_bytes_sel: db 'dataWithBytes:length:',0
with_bytes_type: db '@32@0:8r^v16Q24',0
section .text
empty_data:
    xor edx,edx
    xor ecx,ecx
copied_data:
    mov rsi,rdx
    mov rdx,rcx
    jmp new_data                ; inherited factories preserve the receiver class

section .provider
error_code_name: db '_CFErrorGetCode',0
times 0x980-($-$$) db 0
db 'GHP1'                       ; dictionary pairs may live in the graphical heap
db 'INS1'                       ; recognizes Foundation objects in the split instance arena
db 'TIS1'                       ; EVT5 Carbon constant string, source and NSData
db 'LSL1'                       ; CF owns list slots and the immutable empty snapshot
dq empty_array
times 0x998-($-$$) db 0            ; keep the published NSDate class address
align 8, db 0
date_class: dq date_meta, DARWIN_ROOT_CLASS, 0, 0, date_ro
date_meta: dq DARWIN_ROOT_META, DARWIN_ROOT_META, 0, 0, date_meta_ro
defaults_class: dq defaults_meta, DARWIN_ROOT_CLASS, 0, 0, defaults_ro
defaults_meta: dq DARWIN_ROOT_META, DARWIN_ROOT_META, 0, 0, defaults_meta_ro
volume_ref: dq volume_string
app_scope_ref: dq current_app_string
app_scope_name: db '_kCFPreferencesCurrentApplication',0
app_scope_end:
defaults_export: db '_OBJC_CLASS_$_'
defaults_name: db 'NSUserDefaults',0
defaults_meta_export: db '_OBJC_METACLASS_$_NSUserDefaults',0
identifier_name: db '_kCFBundleIdentifierKey',0
section .rodata
align 8, db 0
current_app_string: dq literal_class, 0x7c8, app_scope_name+1, app_scope_end-app_scope_name-2
defaults_ro: dd 0, 8, 8, 0
    dq 0, defaults_name, defaults_methods, 0, 0, 0, 0
defaults_meta_ro: dd 1, 40, 40, 0
    dq 0, defaults_name, defaults_class_methods, 0, 0, 0, 0
defaults_class_methods: dd 24, 3
    dq standard_sel, retain_type, standard_defaults
    dq alloc_sel, retain_type, literal_unsupported
    dq alloc_zone_sel, zone_type, literal_unsupported
defaults_methods: dd 24, 11
    dq object_key_sel, stream_factory_type, defaults_get
    dq .data_sel, stream_factory_type, defaults_data
    dq .string_sel, stream_factory_type, defaults_string
    dq set_key_sel, set_key_type, defaults_set
    dq .set_bool, .set_bool_type, defaults_set_bool
    dq remove_key_sel, object_void_type, defaults_remove
    dq register_sel, object_void_type, defaults_register
    dq bool_key_sel, bool_key_type, defaults_bool
    dq retain_sel, retain_type, literal_self
    dq release_sel, release_type, literal_self
    dq autorelease_sel, retain_type, literal_self
.data_sel: db 'dataForKey:',0
.string_sel: db 'stringForKey:',0
.set_bool: db 'setBool:forKey:',0
.set_bool_type: db 'v28@0:8c16@20',0
standard_sel: db 'standardUserDefaults',0
object_key_sel: db 'objectForKey:',0
set_key_sel: db 'setObject:forKey:',0
remove_key_sel: db 'removeObjectForKey:',0
bool_key_sel: db 'boolForKey:',0
register_sel: db 'registerDefaults:',0
set_key_type: db 'v32@0:8@16@24',0
object_void_type: db 'v24@0:8@16',0
bool_key_type: db 'c24@0:8@16',0
align 8, db 0
date_ro: dd 0, 8, 16, 0
    dq 0, date_name, date_methods, 0, 0, 0, 0
date_meta_ro: dd 1, 40, 40, 0
    dq 0, date_name, date_class_methods, 0, 0, 0, 0
date_methods: dd 24, 5
    dq since_ref_sel, since_ref_type, date_seconds_stub
    dq since_date_sel, since_date_type, date_interval
    dq zone_copy_sel, zone_type, retain
    dq retain_sel, retain_type, retain
    dq release_sel, release_type, release
date_class_methods: dd 24, 4
    dq past_sel, retain_type, get_past
    dq future_sel, retain_type, get_future
    dq at_ref_sel, at_ref_type, date_at_ref
    dq alloc_sel, retain_type, literal_unsupported ; -init would need the current time
section .text
standard_defaults:
    lea rax,[rel defaults_object]
    ret
section .provider
align 8, db 0
value_class: dq value_meta, DARWIN_ROOT_CLASS, 0, 0, value_ro
value_meta: dq DARWIN_ROOT_META, DARWIN_ROOT_META, 0, 0, value_meta_ro
value_export: db '_OBJC_CLASS_$_'
value_name: db 'NSValue',0
url_path_name: db '_CFURLGetFileSystemRepresentation',0
align 8, db 0
exception_type: dq DARWIN_EH_ADDRESS_POINT, exception_type_name, DARWIN_EXCEPTION_CLASS
times 0xb60-($-$$) db 0
volume_name: db '_NSURLVolumeNameKey',0
volume_end:
mutable_data_export: db '_OBJC_CLASS_$_'
mutable_data_name: db 'NSMutableData',0
date_export: db '_OBJC_CLASS_$_'
date_name: db 'NSDate',0
date_meta_export: db '_OBJC_METACLASS_$_NSDate',0
date_create_name: db '_CFDateCreate',0
date_seconds_name: db '_CFDateGetAbsoluteTime',0
date_type_name: db '_CFDateGetTypeID',0
; The directory grows at the start of page one. Use former private selector
; space for its displaced names/trampolines; keep class and constant identities.
property_name: db '_CFURLCopyResourcePropertyForKey',0
error_create_name: db '_CFErrorCreate',0
error_domain_name: db '_CFErrorGetDomain',0
error_type_name: db '_CFErrorGetTypeID',0
osstatus_name: db '_kCFErrorDomainOSStatus',0
header_entry error_create
header_entry error_code
header_entry error_domain
error_type:
    mov eax,CF_ERROR_TYPE_ID
    ret
section .rodata
align 8, db 0
osstatus_string: dq literal_class, 0x7c8, osstatus_text, osstatus_end-osstatus_text-1
osstatus_text: db 'NSOSStatusErrorDomain',0
osstatus_end:
past_sel: db 'distantPast',0
future_sel: db 'distantFuture',0
at_ref_sel: db 'dateWithTimeIntervalSinceReferenceDate:',0
since_ref_sel: db 'timeIntervalSinceReferenceDate',0
since_date_sel: db 'timeIntervalSinceDate:',0
since_ref_type: db 'd16@0:8',0
since_date_type: db 'd24@0:8@16',0
at_ref_type: db '@24@0:8d16',0
section .provider
times 0xc76-($-$$) db 0
db 'INS2'                       ; honors the loader-published instance end
date_type:
    mov eax,CF_DATE_TYPE_ID
    ret
section .text
get_past:
    lea rax,[rel past]
    ret
get_future:
    lea rax,[rel future]
    ret
date_at_ref:
    lea rax,[rel date_class]
    cmp rdi,rax
    jne literal_unsupported
    xor edi,edi                 ; CFDateCreate(NULL, seconds in XMM0)
    jmp date_create
section .provider
header_entry date_create
header_entry date_seconds
bundle_copy_name: db '_CFBundleCopyInfoDictionaryInDirectory',0

stream_export: db '_OBJC_CLASS_$_'
stream_name: db 'NSStream',0
stream_meta_export: db '_OBJC_METACLASS_$_NSStream',0
input_stream_export: db '_OBJC_CLASS_$_'
input_stream_name: db 'NSInputStream',0
mutable_string_export: db '_OBJC_CLASS_$_NSMutableString',0
stream_open_name: db '_CFReadStreamOpen',0
stream_close_name: db '_CFReadStreamClose',0
cf_volume_name: db '_kCFURLVolumeNameKey',0
stream_status_name: db '_CFReadStreamGetStatus',0
stream_available_name: db '_CFReadStreamHasBytesAvailable',0
stream_error_name: db '_CFReadStreamGetError',0
stream_type_name: db '_CFReadStreamGetTypeID',0
stream_type:
    mov eax,CF_READ_STREAM_TYPE_ID
    ret
header_entry stream_open
header_entry stream_read
header_entry stream_close
header_entry stream_status
header_entry stream_available
header_entry stream_get_error
align 8, db 0
stream_class: dq stream_meta, DARWIN_ROOT_CLASS, 0, 0, stream_ro
stream_meta: dq DARWIN_ROOT_META, DARWIN_ROOT_META, 0, 0, stream_meta_ro
input_stream_class: dq input_stream_meta, stream_class, 0, 0, input_stream_ro
global mutable_string_class:data hidden
mutable_string_class: dq mutable_string_meta, DARWIN_STRING_CLASS, 0, 0, mutable_string_ro
mutable_data_class: dq mutable_data_meta, data_class, 0, 0, mutable_data_ro
mutable_data_meta: dq DARWIN_ROOT_META, data_meta, 0, 0, mutable_data_meta_ro
cf_version_name: db '_kCFCoreFoundationVersionNumber',0
mutable_data_meta_export: db '_OBJC_METACLASS_$_NSMutableData',0
align 8, db 0
url_class: dq url_meta, DARWIN_ROOT_CLASS, 0, 0, url_ro
url_meta: dq DARWIN_ROOT_META, DARWIN_ROOT_META, 0, 0, url_meta_ro
url_export: db '_OBJC_CLASS_$_'
url_name: db 'NSURL',0
url_meta_export: db '_OBJC_METACLASS_$_NSURL',0
null_export: db '_OBJC_CLASS_$_'
null_name: db 'NSNull',0
null_meta_export: db '_OBJC_METACLASS_$_NSNull',0
null_type_name: db '_CFNullGetTypeID',0
null_constant_name: db '_kCFNull',0
data_create_name: db '_CFDataCreate',0
uuid_create_name: db '_CFUUIDCreate',0
times 4080-($-$$) db 0
db 'CFW1'                       ; XML Foundation worker, requires PRV1 libobjc
db 'AXE1'                       ; retain/release recognize AX application references
dd provider_image_size
db 'CFR2'

section .string_exports progbits alloc noexec nowrite align=8
extern icon_init_file, bundle_icon, file_type, type_conforms, bundle_at_path
db 'WKSP0001'
dq workspace_api, 0
extern manifest_identifier
db 'BNDLID01'
dq manifest_identifier
extern manifest_lookup
db 'BNDLKV01'
dq manifest_lookup
db 'IDCLASS1'
; Body offset 64: NSString's ordinary byte-pointer layout, but instances are
; +allocated and counted by libobjc. The launch cache owns the initial +1.
identifier_class: dq identifier_meta,DARWIN_STRING_CLASS,0,0,identifier_ro
extern plist_dictionary_init
db 'PLDICT01'
dq plist_dictionary_init
extern bundle_paths_copy
db 'BNDLRS01'
dq bundle_paths_copy
extern create_boxed_number
db 'NUMBOX01'
dq create_boxed_number           ; JSON owns its decoded children until collection insertion
extern bundle_dictionary_copy
db 'BNDLDI01'
dq bundle_dictionary_copy

section .rodata
align 8, db 0
workspace_api: dq icon_init_file, bundle_icon, file_type, type_conforms, bundle_at_path
identifier_meta: dq DARWIN_ROOT_META,DARWIN_STRING_META,0,0,identifier_meta_ro
identifier_ro: dd 0,16,16,0
    dq 0,identifier_class_name,DARWIN_IMMUTABLE_METHODS,0,0,0,0
identifier_meta_ro: dd 1,40,40,0
    dq 0,identifier_class_name,0,0,0,0,0
identifier_class_name: db 'SpaceBundleIdentifierString',0
align 8, db 0
input_stream_meta: dq DARWIN_ROOT_META, stream_meta, 0, 0, input_stream_meta_ro
mutable_string_meta: dq DARWIN_ROOT_META, DARWIN_STRING_META, 0, 0, mutable_string_meta_ro
mutable_string_ro: dd 0,16,24,0
    dq 0,mutable_string_export+14,mutable_string_methods,0,0,0,0
mutable_string_meta_ro: dd 1,40,40,0
    dq 0,mutable_string_export+14,mutable_string_factories,0,0,0,0
extern mutable_string_create, mutable_string_append, mutable_string_copy, mutable_string_unit
extern mutable_string_length, mutable_string_bytes, mutable_string_root, mutable_string_dealloc
mutable_string_factories: dd 24,1
    dq .string,retain_type,mutable_string_create
.string: db 'string',0
align 8, db 0
mutable_string_methods: dd 24,8
    dq .append,object_void_type,mutable_string_append
    dq zone_copy_sel,zone_type,mutable_string_copy
    dq unit_sel,unit_type,mutable_string_unit
    dq length_sel,length_type,mutable_string_length
    dq byte_length_sel,byte_length_type,mutable_string_bytes
    dq retain_sel,retain_type,mutable_string_root
    dq release_sel,release_type,mutable_string_root
    dq set_dealloc_sel,release_type,mutable_string_dealloc
.append: db 'appendString:',0
align 8, db 0
extern set_create, set_contains, set_add, set_remove, set_all, set_count, set_dealloc, set_init
set_meta: dq DARWIN_ROOT_META, DARWIN_ROOT_META, 0, 0, set_meta_ro
mutable_set_meta: dq DARWIN_ROOT_META, set_meta, 0, 0, mutable_set_meta_ro
set_ro: dd 0,8,24,0
    dq 0,set_export+14,set_methods,0,0,0,0
mutable_set_ro: dd 0,24,24,0
    dq 0,mutable_set_export+14,mutable_set_methods,0,0,0,0
set_meta_ro: dd 1,40,40,0
    dq 0,set_export+14,set_factories,0,0,0,0
mutable_set_meta_ro: dd 1,40,40,0
    dq 0,mutable_set_export+14,0,0,0,0,0
set_factories: dd 24,1
    dq set_array_sel,stream_factory_type,set_create
set_methods: dd 24,5
    dq set_contains_sel,bool_key_type,set_contains
    dq set_all_sel,retain_type,set_all
    dq set_count_sel,length_type,set_count
    dq set_dealloc_sel,release_type,set_dealloc
    dq set_init_sel,retain_type,set_init
mutable_set_methods: dd 24,2
    dq set_add_sel,object_void_type,set_add_imp
    dq set_remove_sel,object_void_type,set_remove_imp
set_array_sel: db 'setWithArray:',0
set_contains_sel: db 'containsObject:',0
set_all_sel: db 'allObjects',0
set_count_sel: db 'count',0
set_dealloc_sel: db 'dealloc',0
set_init_sel: db 'init',0
set_add_sel: db 'addObject:',0
set_remove_sel: db 'removeObject:',0
section .text
extern set_invalid_argument
set_add_imp:
    test rdx,rdx
    jnz set_add
    jmp set_throw_nil
set_remove_imp:
    test rdx,rdx
    jnz set_remove
set_throw_nil:
    sub rsp,8
    call set_invalid_argument
    add rsp,8
    mov rdi,rax
    jmp rdx
section .rodata
align 8, db 0
value_ro: dd 0, 8, 8, 0
    dq 0, value_name, 0, 0, 0, 0, 0
value_meta_ro: dd 1, 40, 40, 0
    dq 0, value_name, value_factories, 0, 0, 0, 0
value_factories: dd 24, 2
    dq nonretained_factory_sel, stream_factory_type, box_object
    dq alloc_sel, retain_type, literal_unsupported
; NSNumber inherits NSValue's class identity, not the pointer box's methods.
nonretained_class: dq nonretained_meta, value_class, 0, 0, nonretained_ro
nonretained_meta: dq DARWIN_ROOT_META, value_meta, 0, 0, nonretained_meta_ro
nonretained_ro: dd 0, 8, 16, 0
    dq 0, nonretained_name, box_methods, 0, 0, 0, 0
nonretained_meta_ro: dd 1, 40, 40, 0
    dq 0, nonretained_name, 0, 0, 0, 0, 0
box_methods: dd 24, 7
    dq nonretained_sel, retain_type, unbox_object
    dq equal_sel, bool_key_type, box_equal
    dq equal_value_sel, bool_key_type, box_equal
    dq hash_sel, length_type, unbox_object
    dq zone_copy_sel, zone_type, box_retain
    dq retain_sel, retain_type, box_retain
    dq release_sel, release_type, box_release
nonretained_name: db 'SpaceNonretainedValue',0
nonretained_sel: db 'nonretainedObjectValue',0
nonretained_factory_sel: db 'valueWithNonretainedObject:',0
equal_sel: db 'isEqual:',0
equal_value_sel: db 'isEqualToValue:',0
hash_sel: db 'hash',0
align 8, db 0
global arena_box_class, arena_box_super
arena_box_super: dq arena_box_class, value_meta
arena_box_class: dq arena_box_meta, nonretained_class, 0, 0, arena_box_ro
arena_box_meta: dq DARWIN_ROOT_META, nonretained_meta, 0, 0, arena_box_meta_ro
arena_box_ro: dd 0, 16, 16, 0
    dq 0,arena_box_name,DARWIN_IMMUTABLE_METHODS,0,0,0,0
arena_box_meta_ro: dd 1, 40, 40, 0
    dq 0,arena_box_name,0,0,0,0,0
arena_box_name: db 'SpaceArenaNonretainedValue',0
align 8, db 0
global arena_number_class, arena_number_super
arena_number_super: dq arena_number_class, value_meta
arena_number_class: dq arena_number_meta, number_class, 0, 0, arena_number_ro
arena_number_meta: dq DARWIN_ROOT_META, number_meta, 0, 0, arena_number_meta_ro
arena_number_ro: dd 0, 8, 24, 0
    dq 0,arena_number_name,DARWIN_IMMUTABLE_METHODS,0,0,0,0
arena_number_meta_ro: dd 1, 40, 40, 0
    dq 0,arena_number_name,0,0,0,0,0
arena_number_name: db 'SpaceArenaNumber',0
align 8, db 0
number_ro: dd 0, 8, 8, 0
    dq 0, number_name, number_methods, 0, 0, 0, 0
number_meta_ro: dd 1, 40, 40, 0
    dq 0, number_name, number_class_methods, 0, 0, 0, 0
extern number_with_integer, number_integer
number_class_methods: dd 24, 6
    dq boxed_bool_sel, boxed_bool_type, number_with_bool
    dq boxed_int_sel, boxed_int_type, number_with_int
    dq boxed_ulong_sel, boxed_ulong_type, number_with_ulong
    dq boxed_integer_sel, boxed_integer_type, number_with_integer
    dq boxed_double_sel, at_ref_type, number_with_double
    dq alloc_sel, retain_type, literal_unsupported
number_methods: dd 24, 12
    dq equal_sel, bool_key_type, number_equal
    dq equal_number_sel, bool_key_type, number_equal
    dq hash_sel, length_type, number_hash
    dq bool_sel, stream_available_type, number_bool
    dq int_sel, int_type, number_int
    dq ulong_sel, length_type, number_ulong
    dq uinteger_sel, length_type, number_ulong
    dq integer_sel, integer_type, number_integer
    dq double_sel, since_ref_type, number_double
    dq zone_copy_sel, zone_type, retain
    dq retain_sel, retain_type, retain
    dq release_sel, release_type, release
equal_number_sel: db 'isEqualToNumber:',0
boxed_integer_sel: db 'numberWithInteger:',0
boxed_integer_type: db '@24@0:8q16',0
integer_sel: db 'integerValue',0
integer_type: db 'q16@0:8',0
boxed_bool_sel: db 'numberWithBool:',0
boxed_int_sel: db 'numberWithInt:',0
boxed_ulong_sel: db 'numberWithUnsignedLong:',0
boxed_double_sel: db 'numberWithDouble:',0
boxed_bool_type: db '@20@0:8c16',0
boxed_int_type: db '@20@0:8i16',0
boxed_ulong_type: db '@24@0:8Q16',0
bool_sel: db 'boolValue',0
int_sel: db 'intValue',0
ulong_sel: db 'unsignedLongValue',0
uinteger_sel: db 'unsignedIntegerValue',0
double_sel: db 'doubleValue',0
int_type: db 'i16@0:8',0
align 8, db 0
null_ro: dd 0, 8, 8, 0
    dq 0, null_name, null_methods, 0, 0, 0, 0
null_meta_ro: dd 1, 40, 40, 0
    dq 0, null_name, null_class_methods, 0, 0, 0, 0
null_class_methods: dd 24, 3
    dq null_sel, retain_type, get_null
    dq alloc_sel, retain_type, get_null
    dq alloc_zone_sel, zone_type, get_null
null_methods: dd 24, 4
    dq zone_copy_sel, zone_type, retain
    dq retain_sel, retain_type, retain
    dq release_sel, release_type, release
    dq autorelease_sel, retain_type, literal_self  ; immortal: no pool entry needed
null_sel: db 'null',0
alloc_zone_sel: db 'allocWithZone:',0
autorelease_sel: db 'autorelease',0
align 8, db 0
url_ro: dd 0, 8, 24, 0
    dq 0, url_name, url_methods, 0, 0, 0, 0
url_meta_ro: dd 1, 40, 40, 0
    dq 0, url_name, url_class_methods, 0, 0, 0, 0
extern url_resource_value
url_methods: dd 24, 7
    dq absolute_sel, retain_type, url_absolute_string
    dq is_file_url_sel, stream_available_type, url_is_file
    dq path_sel, retain_type, file_url_path
    dq .resource, .resource_type, url_resource_value
    dq zone_copy_sel, zone_type, retain
    dq retain_sel, retain_type, retain
    dq release_sel, release_type, release
.resource: db 'getResourceValue:forKey:error:',0
.resource_type: db 'c40@0:8o^@16@24o^@32',0
align 8, db 0
url_class_methods: dd 24, 4
    dq url_factory_sel, stream_factory_type, string_url_create
    dq file_url_sel, stream_factory_type, file_url_create
    dq file_url_dir_sel, file_url_dir_type, file_url_create_dir
    dq alloc_sel, retain_type, literal_unsupported ; no ordinary NSObject allocation
absolute_sel: db 'absoluteString',0
url_factory_sel: db 'URLWithString:',0
is_file_url_sel: db 'isFileURL',0
path_sel: db 'path',0
file_url_sel: db 'fileURLWithPath:',0
file_url_dir_sel: db 'fileURLWithPath:isDirectory:',0
file_url_dir_type: db '@28@0:8@16c24',0
align 8, db 0
mutable_data_ro: dd 0, 40, 40, 0
    dq 0, mutable_data_name, mutable_data_methods, 0, 0, 0, 0
mutable_data_meta_ro: dd 1, 40, 40, 0
    dq 0, mutable_data_name, 0, 0, 0, 0, 0
mutable_data_methods: dd 24, 3
    dq mutable_bytes_sel, mutable_bytes_type, mutable_bytes
    dq append_sel, append_type, mutable_append
    dq zone_copy_sel, zone_type, mutable_copy
mutable_bytes_sel: db 'mutableBytes',0
mutable_bytes_type: db '^v16@0:8',0
append_sel: db 'appendBytes:length:',0
append_type: db 'v32@0:8r^v16Q24',0
align 8, db 0
stream_ro: dd 0, 8, 8, 0
    dq 0, stream_name, 0, 0, 0, 0, 0
stream_meta_ro: dd 1, 40, 40, 0
    dq 0, stream_name, stream_class_methods, 0, 0, 0, 0
input_stream_ro: dd 0, 8, 48, 0
    dq 0, input_stream_name, input_methods, 0, 0, 0, 0
input_stream_meta_ro: dd 1, 40, 40, 0
    dq 0, input_stream_name, input_class_methods, 0, 0, 0, 0
stream_class_methods: dd 24, 1
    dq alloc_sel, retain_type, literal_unsupported ; no generic allocation of CF slot objects
input_class_methods: dd 24, 1
    dq stream_factory_sel, stream_factory_type, stream_create
input_methods: dd 24, 7
    dq stream_open_sel, release_type, stream_open
    dq stream_close_sel, release_type, stream_close
    dq stream_status_sel, length_type, stream_status
    dq stream_read_sel, stream_read_type, objc_stream_read
    dq stream_available_sel, stream_available_type, stream_available
    dq retain_sel, retain_type, retain
    dq release_sel, release_type, release
stream_factory_sel: db 'inputStreamWithFileAtPath:',0
stream_factory_type: db '@24@0:8@16',0
stream_open_sel: db 'open',0
stream_close_sel: db 'close',0
stream_status_sel: db 'streamStatus',0
stream_available_sel: db 'hasBytesAvailable',0
stream_available_type: db 'c16@0:8',0
stream_read_sel: db 'read:maxLength:',0
stream_read_type: db 'q32@0:8^C16Q24',0

; One frozen NSArray for the empty revision. It has the ordinary Foundation
; array prefix (isa, count, first element) and never needs a writable slot.
align 8, db 0
global empty_array:data hidden
empty_array: dq empty_array_class, 0, 0
empty_array_class: dq empty_array_meta, 0x50002810, 0, 0, empty_array_ro
empty_array_meta: dq DARWIN_ROOT_META, 0x50002838, 0, 0, empty_array_meta_ro
empty_array_ro: dd 0, 24, 24, 0
    dq 0, empty_array_name, empty_array_methods, 0, 0, 0, 0
empty_array_meta_ro: dd 1, 40, 40, 0
    dq 0, empty_array_name, empty_array_class_methods, 0, 0, 0, 0
empty_array_class_methods: dd 24, 2
    dq alloc_sel, retain_type, literal_unsupported
    dq alloc_zone_sel, zone_type, literal_unsupported
empty_array_methods: dd 24, 5
    dq enumerate_sel, enumerate_type, empty_array_count
    dq retain_sel, retain_type, literal_self
    dq release_sel, release_type, literal_self
    dq autorelease_sel, retain_type, literal_self
    dq zone_copy_sel, zone_type, literal_self
empty_array_name: db 'SpaceEmptyCFArray',0
enumerate_sel: db 'countByEnumeratingWithState:objects:count:',0
enumerate_type: db 'Q40@0:8^{?=Q^@^Q[5Q]}16^@24Q32',0
section .text
empty_array_count:
    mov rax,[rdi+8]                ; no batch or mutation pointer when count is zero
    ret
get_null:
    lea rax,[rel null_class]
    cmp rdi,rax
    jne literal_unsupported       ; subclass allocation isn't modeled
    lea rax,[rel null_object]
    ret
objc_stream_read:
    mov rsi,rdx
    mov rdx,rcx
    jmp stream_read
