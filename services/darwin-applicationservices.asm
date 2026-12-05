; ApplicationServices' process-local AXValue operations only. No AXUIElement
; access or desktop authority. Header and enum: macOS 10.12 SDK, HIServices
; AXValue.h. Buffers for successful create/get must be valid guest pointers.
bits 64
org 0x50006000
default rel
db 'SPDYLIB1'
dd 0, 4
dd create_name-$$, create-$$, type_id_name-$$, type_id-$$
dd type_name-$$, ax_slot_type-$$, get_name-$$, get_value-$$
create_name:  db '_AXValueCreate',0
type_id_name: db '_AXValueGetTypeID',0
type_name:    db '_AXValueGetType',0
get_name:     db '_AXValueGetValue',0

%include "darwin-axvalue.inc"

; Indexed by UInt32 AXValueType: illegal, CGPoint, CGSize, CGRect, CFRange,
; AXError. CGFloat and CFIndex are 8 bytes in this ABI; AXError is SInt32.
sizes: db 0,16,16,32,16,4

; Never use a non-AX tag as an index into the AX payload size table.
ax_slot_type:
    call cf_slot_tag
    cmp eax,AX_LAST_TYPE
    jbe .done
    xor eax,eax
.done:
    ret

type_id:
    mov eax,AX_TYPE_ID
    ret

create:
    test rsi,rsi
    jz .fail
    mov edx,edi
    test edx,edx
    jz .fail
    cmp edx,AX_LAST_TYPE
    ja .fail
    mov eax,AX_PAGE
.scan:
    cmp qword [rax+AX_REFS],0
    je .found
    add rax,AX_SLOT_SIZE
    cmp rax,AX_PAGE+4096
    jb .scan
.fail:
    xor eax,eax
    ret
.found:
    lea rcx,[sizes]
    movzx ecx,byte [rcx+rdx]
    lea rdi,[rax+AX_DATA]
    rep movsb
    mov [rax+AX_TYPE],edx
    mov qword [rax+AX_REFS],1
    ret

get_value:
    call ax_slot_type
    test eax,eax
    jz .fail
    cmp eax,esi
    jne .fail
    test rdx,rdx
    jz .fail
    lea rcx,[sizes]
    movzx ecx,byte [rcx+rax]
    lea rsi,[rdi+AX_DATA]
    mov rdi,rdx
    rep movsb
    mov eax,1
    ret
.fail:
    xor eax,eax
    ret

times 4096-($-$$) db 0
