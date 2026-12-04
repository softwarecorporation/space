; Private contract between the two x86_64 guest providers. The loader maps one
; initially zeroed, process-local RW/NX page if either provider is present.
; A reference is the address of a 64-byte slot. A zero count means free; the
; remaining bytes of a free slot are unspecified. A newly created value owns
; one reference. After the final release the address may be reused.
AX_PAGE       equ 0x50008000
AX_SLOT_SIZE  equ 64
AX_REFS       equ 0                 ; u64, synchronous single-thread guest
AX_TYPE       equ 8                 ; AXValueType (u32), then 4 bytes padding
AX_DATA       equ 16                ; up to 32 bytes inline; rest unused
AX_TYPE_ID    equ 0x41585631        ; opaque process-local CFTypeID for AXValue
AX_LAST_TYPE  equ 5

; RDI = opaque CF/AX object. Return AXValueType in EAX, or zero (illegal).
; Check the entire pointer and exact slot boundary *before* reading its header.
; Not a general CF object validator: no isa chasing, class messages or syscalls.
ax_slot_type:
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
.invalid:
    xor eax,eax
.done:
    ret
