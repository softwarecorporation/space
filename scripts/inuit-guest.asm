; Standalone Multiboot probe. The renderer occupies one read-only large page.
bits 32
org 0x100000
dd 0x1badb002, 0x10000, -0x1baeb002
dd 0x100000, 0x100000, image_end, image_end, start
start:
    cli
    cld
    lgdt [gdtr]
    mov eax, cr4
    or eax, 0x620                 ; PAE, SSE
    mov cr4, eax
    mov eax, pml4
    mov cr3, eax
    mov ecx, 0xc0000080
    rdmsr
    or eax, 256
    wrmsr
    mov eax, cr0
    and eax, ~12
    or eax, 0x80010002            ; paging, supervisor write protection
    mov cr0, eax
    jmp 8:enter64
align 8
gdt: dq 0, 0x00af9a000000ffff, 0x00cf92000000ffff
gdtr: dw 23
      dd gdt

bits 64
default abs
%define SCRATCH 0x500000
%define CACHE 0xd00000
%define DIRECT 0x1200000
%define REPLAY 0x1300000
%define RETAINED 0x1400000

%macro invoke 3
    mov edi, %2
    mov esi, %3
    mov eax, 0x200000 + %1
    call rax
    test eax, eax
    jnz failed
%endmacro

%macro compare_frame 2
    mov esi, %1
    mov rdi, r15
    mov ecx, W * H
    repe cmpsd
    jne failed
    mov al, %2
    out 0xe9, al
%endmacro

enter64:
    mov ax, 16
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov rsp, 0x1010000            ; 64 KiB above an unmapped guard
    mov edi, CACHE
    mov ecx, 0x100000 / 4
    xor eax, eax
    rep stosd
    mov r15d, frame0
.state:
    ; Only the retained surface may depend on the preceding frame.
    xor eax, eax
    mov edi, DIRECT
    mov ecx, W * H
    rep stosd
    mov edi, REPLAY
    mov ecx, W * H
    rep stosd
    mov qword [request+72], DIRECT
    invoke inuit_render, request, report
    cmp dword [report+16], 0      ; warnings
    jne failed
    compare_frame DIRECT, 'D'

    invoke inuit_export_scene, request, scene
    cmp dword [scene], 68
    jne failed
    cmp dword [scene+4], 1        ; plain 64-byte records
    jne failed
    cmp dword [scene+40], 64
    jne failed
    cmp dword [scene+64], 0
    jne failed
    mov eax, [scene+32]
    test eax, eax
    jz failed
    cmp eax, [report+12]
    jne failed
    shl eax, 6
    mov [paint+8], eax
    mov eax, [scene+36]
    add eax, SCRATCH
    mov [paint], rax
    mov eax, [scene+52]
    add eax, SCRATCH
    mov [paint+16], rax
    mov rax, [scene+44]
    mov [paint+24], rax
    mov eax, [scene+60]
    mov [paint+40], eax
    invoke inuit_paint, paint, painted
    mov eax, [painted]
    cmp eax, [scene+32]
    jne failed
    compare_frame REPLAY, 'P'

    mov qword [request+72], RETAINED
    mov edx, cache
    invoke inuit_render_cached, request, report
    compare_frame RETAINED, 'R'
    mov edx, cache
    invoke inuit_render_cached, request, report
    cmp qword [cache+24], 0       ; identical input must repaint no pixels
    jne failed
    cmp dword [cache+32], 1
    jne failed
    compare_frame RETAINED, 'U'
    cmp r15, frame1
    je done
    mov r15d, frame1
    mov qword [request+16], context1
    mov dword [request+24], context_end-context1
    jmp .state
done:
    mov al, '!'
    out 0xe9, al
    xor eax, eax
    out 0xf4, eax
    hlt
failed:
    mov eax, 7
    out 0xf4, eax
    hlt

align 8
scene: times 17 dd 0
painted: dd 0
report: times 6 dd 0
cache: dq CACHE, 0x100000, 1, 0, 0, 0
paint: dq 0, 0, 0, 0, SCRATCH, 0, REPLAY
       dd W*4, W, H, 0
request: dq view, context0-view, context0
         dd context1-context0, __float32__(W %+ .0), __float32__(H %+ .0), 1.0
         dq font, frame0-font, SCRATCH, 0x800000, DIRECT, W*4
view: incbin 'view.json'
context0: incbin 'context-0.json'
context1: incbin 'context-1.json'
context_end:
font: incbin 'font.ttf'
frame0: incbin 'frame-0.bgra'
frame1: incbin 'frame-1.bgra'
align 4096, db 0
pml4: dq pdpt+3
times 511 dq 0
pdpt: dq pd+3
times 511 dq 0
pd: dq 0x83, 0x200081
%assign i 2
%rep 14
    dq (i != 7) * (i*0x200000+0x83)
    %assign i i+1
%endrep
times 0x100000-($-$$) db 0
incbin 'payload.bin'
image_end:
