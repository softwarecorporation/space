; CoreFoundation's guest AXValue functions and constant string class.
bits 64
section .provider progbits alloc exec nowrite align=16
%include "darwin-objc-root-layout.inc"
extern literal_length, literal_unit, literal_utf8, literal_get_cstring, literal_byte_length
global literal_unsupported
db 'SPDYLIB1'
dd 0, 4
dd retain_name-$$, retain-$$, release_name-$$, release-$$
dd type_id_name-$$, type_id-$$
dd literal_export-$$, literal_class-$$
retain_name:  db '_CFRetain',0
release_name: db '_CFRelease',0
type_id_name: db '_CFGetTypeID',0
literal_export: db '___CFConstantStringClassReference',0

%include "darwin-axvalue.inc"

retain:
    call ax_slot_type
    test eax,eax
    jz .done
    cmp qword [rdi+AX_REFS],-1
    je .overflow
    inc qword [rdi+AX_REFS]
    mov rax,rdi
.done:
    ret
.overflow:
    xor eax,eax                     ; cannot acquire another reference
    ret

release:
    call ax_slot_type
    test eax,eax
    jz .done
    dec qword [rdi+AX_REFS]         ; zero also returns the slot to the pool
.done:
    ret

type_id:
    call ax_slot_type
    test eax,eax
    jz .done
    mov eax,AX_TYPE_ID
.done:
    ret

; Clang's __cfstring objects bind their isa directly to this class.
align 8, db 0
literal_class: dq literal_meta, DARWIN_STRING_CLASS, 0, 0, literal_ro
literal_meta: dq DARWIN_ROOT_META, DARWIN_STRING_META, 0, 0, literal_meta_ro
literal_ro: dd 0, 8, 32, 0
    dq 0, literal_name, methods, 0, 0, 0, 0
literal_meta_ro: dd 1, 40, 40, 0
    dq 0, literal_name, 0, 0, 0, 0, 0
methods: dd 24, 5
    dq length_sel, length_type, literal_length
    dq unit_sel, unit_type, literal_unit
    dq utf8_sel, utf8_type, literal_utf8
    dq cstring_sel, cstring_type, literal_get_cstring
    dq byte_length_sel, byte_length_type, literal_byte_length
literal_name: db '__NSCFConstantString',0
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

literal_unsupported:
    mov edi,127
    mov eax,0x2000001
    syscall
    ud2
