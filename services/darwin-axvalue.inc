; Private slot ABI for ApplicationServices, CoreFoundation and Security.
; The pool is one initially zeroed, process-local RW/NX page.
; Opaque references point to a 64-byte slot; bridged references point to the
; isa at +16. refs is positive only after publication. -1 reserves the slot
; during construction or last-release cleanup; only zero permits reuse.
AX_PAGE       equ 0x50008000
AX_SLOT_SIZE  equ 64
AX_REFS       equ 0                 ; i32; +4 in slot zero locks allocation/table scans
AX_TYPE       equ 8                 ; u32 AXValueType or one of the tags below
CF_DATA_LEN   equ 12                ; u32, unused for AXValue
AX_DATA       equ 16                ; inline bytes, owned by the slot
AX_TYPE_ID    equ 0x41585631        ; opaque process-local CFTypeID for AXValue
AX_ELEMENT_ID equ 0x41584531        ; AX application reference; payload starts with pid_t
AX_LAST_TYPE  equ 5
CF_DATA_TYPE_ID equ 0x43464431      ; also the slot tag, disjoint from AXValueType 1..5
CF_DATA_CAP   equ 32
CF_ARRAY_TYPE_ID equ 0x43464131
CF_OWNED_ARRAY_TAG equ 0x43464132  ; same public type, owns a retain on each element
SEC_KEY_TYPE_ID equ 0x534b5931     ; owns immutable public-key DER; length is the block size
CF_ARRAY_CAP  equ (AX_SLOT_SIZE-AX_DATA)/8
CF_URL_TYPE_ID equ 0x55524c31
CF_UUID_TYPE_ID equ 0x55554931
SEC_DIGEST_TYPE_ID equ 0x53445431   ; Security digest transform owns inline state, no child refs
SEC_TRANSFORM_GROUP_ID equ 0x53544731 ; owns the two connected transforms, if any
SEC_READ_TRANSFORM_ID equ 0x53525431  ; owns the read stream
SEC_VERIFY_ID equ 0x53565431          ; owns the key and signature
SEC_VERIFY_GROUP_TAG equ 0x53544732   ; same group type, owns three transforms
SEC_STATIC_CODE_ID equ 0x53435331   ; owns the URL of its immutable guest file
SEC_REQUIREMENT_ID equ 0x53525131   ; owns the immutable requirement data

; Check the entire pointer and exact slot boundary *before* reading its header.
; Return a live, supported slot tag, or zero.
cf_slot_tag:
    cmp rdi,AX_PAGE
    jb .invalid
    cmp rdi,AX_PAGE+4096
    jae .invalid
    test dil,AX_SLOT_SIZE-1
    jnz .invalid
    cmp dword [rdi+AX_REFS],0
    jle .invalid
    mov eax,[rdi+AX_TYPE]
    cmp eax,AX_LAST_TYPE
    jbe .done
    cmp eax,SEC_DIGEST_TYPE_ID
    je .done
    cmp eax,AX_ELEMENT_ID
    je .done
%ifdef CF_TRANSFORM_OWNERSHIP       ; keep ApplicationServices' public entry offsets unchanged
    cmp eax,0x4c534c31              ; CoreServices session list (LSL1)
    je .done
    cmp eax,SEC_TRANSFORM_GROUP_ID
    je .done
    cmp eax,SEC_READ_TRANSFORM_ID
    je .done
    cmp eax,SEC_VERIFY_ID
    je .done
    cmp eax,SEC_VERIFY_GROUP_TAG
    je .done
%endif
    cmp eax,SEC_STATIC_CODE_ID
    je .done
    cmp eax,SEC_REQUIREMENT_ID
    je .done
    cmp eax,SEC_KEY_TYPE_ID
    je .done
    cmp eax,CF_UUID_TYPE_ID
    je .done
    cmp eax,CF_URL_TYPE_ID
    jne .array
    cmp dword [rdi+CF_DATA_LEN],AX_SLOT_SIZE-AX_DATA
    jbe .done
    jmp .invalid
.array:
    cmp eax,CF_OWNED_ARRAY_TAG
    jne .array_type
    mov eax,CF_ARRAY_TYPE_ID
.array_type:
    cmp eax,CF_ARRAY_TYPE_ID
    jne .invalid
    cmp dword [rdi+CF_DATA_LEN],CF_ARRAY_CAP
    jbe .done
.invalid:
    xor eax,eax
.done:
    ret
