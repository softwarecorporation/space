; Process-local AX values and application references. A reference identifies
; a pid; it carries no authority to inspect or change the target's windows.
bits 64
default rel
section .provider progbits alloc exec nowrite align=16
%include "darwin-objc-root-layout.inc"
db 'SPDYLIB1'
dd 0, (exports_end-exports)/8
exports:
dd create_name-$$, create-$$, type_id_name-$$, type_id-$$
dd type_name-$$, ax_slot_type-$$, get_name-$$, get_value-$$
dd element_create_name-$$, element_create-$$, element_type_name-$$, element_type-$$
dd element_pid_name-$$, element_pid-$$, trusted_name-$$, trusted-$$
dd attribute_copy_name-$$, attribute_copy-$$, attribute_set_name-$$, attribute_set-$$
dd process_name-$$, process-$$, copy_name-$$, copy_process-$$
exports_end:
times 0x71-($-$$) db 0
type_name:    db '_AXValueGetType',0
get_name:     db '_AXValueGetValue',0
element_create_name: db '_AXUIElementCreateApplication',0
element_type_name: db '_AXUIElementGetTypeID',0
element_pid_name: db '_AXUIElementGetPid',0
trusted_name: db '_AXIsProcessTrustedWithOptions',0

%include "darwin-axvalue.inc"

; Indexed by UInt32 AXValueType: illegal, CGPoint, CGSize, CGRect, CFRange,
; AXError. CGFloat and CFIndex are 8 bytes in this ABI; AXError is SInt32.
sizes: db 0,16,16,32,16,4

; Never use a non-AX tag as an index into the AX payload size table.
times 0x179-($-$$) db 0            ; retain the original export directory targets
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
    call reserve_slot
    test rax,rax
    jz .fail
    lea rcx,[sizes]
    movzx ecx,byte [rcx+rdx]
    lea rdi,[rax+AX_DATA]
    rep movsb
    mov [rax+AX_TYPE],edx
    mov dword [rax+AX_REFS],1       ; release publication (x86 TSO)
    ret
.fail:
    xor eax,eax
    ret

times 0x1df-($-$$) db 0
element_create:
    call reserve_slot
    test rax,rax
    jz .done
    mov [rax+AX_DATA],edi
    mov dword [rax+AX_TYPE],AX_ELEMENT_ID
    mov dword [rax+AX_REFS],1
.done:
    ret
times 0x1fb-($-$$) db 0
element_type:
    mov eax,AX_ELEMENT_ID
    ret
element_pid:
    test rsi,rsi
    jz .bad_argument
    mov dword [rsi],-1
    call cf_slot_tag
    cmp eax,AX_ELEMENT_ID
    jne .invalid
    mov eax,[rdi+AX_DATA]
    test eax,eax
    jle .invalid
    mov [rsi],eax
    xor eax,eax
    ret
.bad_argument:
    mov eax,-25201              ; kAXErrorIllegalArgument
    ret
.invalid:
    mov eax,-25202              ; kAXErrorInvalidUIElement
    ret

trusted:
    ; Darwin activations have no accessibility client grant. Supplying an
    ; options dictionary may request a system prompt; no such service is bound.
    test rdi,rdi
    jnz .options
    xor eax,eax
    ret
.options:
    mov edi,127
    mov eax,0x2000001
    syscall
    ud2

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

reserve_slot:
    mov ecx,1
    xchg ecx,[abs AX_PAGE+4]
    test ecx,ecx
    jz .locked
    pause
    jmp reserve_slot
.locked:
    mov eax,AX_PAGE
.scan:
    cmp dword [rax+AX_REFS],0
    je .found
    add rax,AX_SLOT_SIZE
    cmp rax,AX_PAGE+4096
    jb .scan
    xor eax,eax
    jmp .unlock
.found:
    mov dword [rax+AX_TYPE],0
    mov dword [rax+AX_REFS],-1
.unlock:
    mov dword [abs AX_PAGE+4],0
    ret

type_id_name: db '_AXValueGetTypeID',0
attribute_copy_name: db '_AXUIElementCopyAttributeValue',0
attribute_set_name: db '_AXUIElementSetAttributeValue',0
length_sel: db 'length',0

attribute_copy:
    mov ecx,1
    jmp attribute_request
attribute_set:
    xor ecx,ecx
attribute_request:
    test rdi,rdi
    jz element_pid.bad_argument
    test rsi,rsi
    jz element_pid.bad_argument
    test rdx,rdx
    jz element_pid.bad_argument
    test ecx,ecx
    jz .attribute
    mov qword [rdx],0            ; nonnull checks precede the Copy out-store
.attribute:
    ; HIServices accepts at most 1024 UTF-16 units (not UTF-8 bytes).
    mov rax,[rsi]
    cmp rax,0x500d0668           ; CoreFoundation's compiler literal class
    jne .not_literal
    cmp qword [rsi+24],1024
    ja element_pid.bad_argument
    jmp .element
.not_literal:
    cmp rax,DARWIN_STRING_CLASS
    je .foundation_string
    ; An owned CF ASCII string is a live slot with its isa at +16.
    lea rcx,[rsi-AX_PAGE-AX_DATA]
    cmp rcx,4096
    jae element_pid.bad_argument
    test cl,AX_SLOT_SIZE-1
    jnz element_pid.bad_argument
    cmp dword [rsi-AX_DATA+AX_REFS],0
    jle element_pid.bad_argument
    cmp dword [rsi-AX_DATA+AX_TYPE],0x53545231
    jne element_pid.bad_argument
    cmp dword [rsi-AX_DATA+CF_DATA_LEN],1024
    ja element_pid.bad_argument
    jmp .element
.foundation_string:
    mov eax,[abs 0x4ffffff8]     ; Only call through mapped Foundation + libobjc.
    and eax,12
    cmp eax,12
    jne element_pid.bad_argument
    push rdi
    mov rdi,rsi
    lea rsi,[length_sel]
    mov eax,0x50003ff0           ; guest objc_msgSend
    call rax
    pop rdi
    cmp rax,1024
    ja element_pid.bad_argument
.element:
    call cf_slot_tag
    cmp eax,AX_ELEMENT_ID
    jne element_pid.invalid
    cmp dword [rdi+AX_DATA],0
    jle element_pid.invalid
    ; No Darwin activation has an AX messaging grant. Do not resolve a pid,
    ; fetch window state, or send the caller's value to another process.
    mov eax,-25211               ; kAXErrorAPIDisabled
    ret

create_name: db '_AXValueCreate',0
process_name: db '_GetProcessForPID',0
copy_name: db '_CopyProcessName',0
extern GetProcessForPID, CopyProcessName
global as_call3
process: jmp GetProcessForPID
copy_process: jmp CopyProcessName
as_call3:
    mov rax, rdi
    mov rdi, rsi
    mov rsi, rdx
    mov rdx, rcx
    jmp rax

section .provider_tag progbits alloc noexec nowrite align=1
db 'AXW1'                       ; shared slot reservation and immutable AX payloads
