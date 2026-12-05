; Private slot ABI for ApplicationServices, CoreFoundation and Security.
; The pool is one initially zeroed, process-local RW/NX page.
; A reference is the address of a 64-byte slot. A zero count means free; the
; remaining bytes of a free slot are unspecified. A newly created value owns
; one reference. After the final release the address may be reused.
AX_PAGE       equ 0x50008000
AX_SLOT_SIZE  equ 64
AX_REFS       equ 0                 ; u64, synchronous single-thread guest
AX_TYPE       equ 8                 ; u32 AXValueType or one of the tags below
CF_DATA_LEN   equ 12                ; u32, unused for AXValue
AX_DATA       equ 16                ; inline bytes, owned by the slot
AX_TYPE_ID    equ 0x41585631        ; opaque process-local CFTypeID for AXValue
AX_LAST_TYPE  equ 5
CF_DATA_TYPE_ID equ 0x43464431      ; also the slot tag, disjoint from AXValueType 1..5
CF_DATA_CAP   equ 32
CF_ARRAY_TYPE_ID equ 0x43464131
CF_ARRAY_CAP  equ (AX_SLOT_SIZE-AX_DATA)/8
CF_URL_TYPE_ID equ 0x55524c31
SEC_DIGEST_TYPE_ID equ 0x53445431   ; Security digest transform owns inline state, no child refs

; Check the entire pointer and exact slot boundary *before* reading its header.
; Return a live, supported slot tag, or zero.
cf_slot_tag:
    cmp rdi,AX_PAGE
    jb .invalid
    cmp rdi,AX_PAGE+4096
    jae .invalid
    test dil,AX_SLOT_SIZE-1
    jnz .invalid
    cmp qword [rdi+AX_REFS],0
    je .invalid
    mov eax,[rdi+AX_TYPE]
    cmp eax,AX_LAST_TYPE
    jbe .done
    cmp eax,SEC_DIGEST_TYPE_ID
    je .done
    cmp eax,CF_URL_TYPE_ID
    jne .array
    cmp dword [rdi+CF_DATA_LEN],AX_SLOT_SIZE-AX_DATA
    jbe .done
    jmp .invalid
.array:
    cmp eax,CF_ARRAY_TYPE_ID
    jne .data
    cmp dword [rdi+CF_DATA_LEN],CF_ARRAY_CAP
    jbe .done
    jmp .invalid
.data:
    cmp eax,CF_DATA_TYPE_ID
    jne .invalid
    cmp dword [rdi+CF_DATA_LEN],CF_DATA_CAP
    jbe .done
.invalid:
    xor eax,eax
.done:
    ret

; ApplicationServices exports this as AXValueGetType. Never use a non-AX tag
; as an AXValueType or as an index into the AX payload size table.
ax_slot_type:
    call cf_slot_tag
    cmp eax,AX_LAST_TYPE
    jbe .done
    xor eax,eax
.done:
    ret
