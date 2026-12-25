; Standalone Multiboot probe. The renderer occupies one read-only large page.
bits 32
org 0x100000
dd 0x1badb002, 0x10000, -0x1baeb002
dd 0x100000, 0x100000, image_end, image_end, start
start:
    cli
    cld
    lgdt [gdtr]
    mov dword [low_pages + ((user_call-$$+0x100000)/4096)*8], user_call+5
    mov dword [low_pages + ((scene-$$+0x100000)/4096)*8], scene+7
    mov dword [low_pages + ((scene-$$+0x100000)/4096)*8+4], 0x80000000
    mov edi, low_pages + ((view-$$+0x100000)/4096)*8
    mov eax, view+5
.inputs:
    mov [edi], eax
    mov dword [edi+4], 0x80000000
    add edi, 8
    add eax, 4096
    cmp eax, pml4
    jb .inputs
    mov eax, cr4
    or eax, 0x620                 ; PAE, SSE
    mov cr4, eax
    mov eax, pml4
    mov cr3, eax
    mov ecx, 0xc0000080
    rdmsr
    or eax, 0x901                 ; long mode, NX and SYSCALL
    wrmsr
    mov eax, cr0
    and eax, ~12
    or eax, 0x80010002            ; paging, supervisor write protection
    mov cr0, eax
    jmp 8:enter64
align 8
gdt: dq 0, 0x00af9a000000ffff, 0x00cf92000000ffff
     dq 0x00cff2000000ffff, 0x00affa000000ffff
gdtr: dw 39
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
    push r15
    push %%resume
    push 0x1b
    push 0x1010000
    push 2
    push 0x23
    push user_call
    iretq
%%resume:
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
    mov rsp, 0x90000
    mov ecx, 0xc0000081           ; STAR: kernel CS/SS = 8/16
    mov edx, 8
    xor eax, eax
    wrmsr
    inc ecx                       ; LSTAR
    mov eax, returned
    xor edx, edx
    wrmsr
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
%ifdef CONTROL
    ; Find the first focusable control, then ask for its focused record.
    xor edx, edx
    xor ecx, ecx
    xor r8d, r8d
    invoke inuit_focus_next, request, focus
    cmp dword [focus+12], 1
    jne failed
    mov edx, [focus+16]
    test edx, edx
    jz failed
    invoke inuit_controls, request, controls
    cmp dword [controls+20], 1
    jne failed
    cmp dword [controls+28], 64
    jne failed
    mov esi, [controls+24]
    cmp esi, 0x800000-64
    ja failed
    add esi, SCRATCH
    mov eax, [focus+16]
    cmp [rsi+4], eax
    jne failed
    cmp dword [rsi+36], 9         ; focused, visible and enabled
    jne failed
    mov eax, [rsi+24]
    cmp eax, 2
    ja failed
    out 0xe9, al
    mov ecx, [rsi+60]
    cmp ecx, 64
    ja failed
    mov edi, [controls+32]
    mov esi, [rsi+56]
    lea rax, [rsi+rcx]
    mov edx, [controls+36]
    cmp rax, rdx
    ja failed
    add rdx, rdi
    cmp rdx, 0x800000
    ja failed
    add esi, edi
    add esi, SCRATCH
    mov dx, 0xe9
    rep outsb
%endif
    cmp r15, frame1
    je restore
    mov r15d, frame1
    mov qword [request+16], context1
    mov dword [request+24], context_end-context1
    jmp .state
restore:
    ; Only the cache and retained pixels survive a client scratch reset.
    mov edi, SCRATCH
    mov ecx, 0x800000 / 4
    mov eax, 0xa5a5a5a5
    rep stosd
    mov r15d, frame0
    mov qword [request+16], context0
    mov dword [request+24], context1-context0
    mov edx, cache
    invoke inuit_render_cached, request, report
    compare_frame RETAINED, 'A'
    mov al, '!'
    out 0xe9, al
    xor eax, eax
    out 0xf4, eax
    hlt
failed:
    mov eax, 7
    out 0xf4, eax
    hlt

returned:
    mov rsp, 0x90000-16
    cmp rcx, user_exit
    jne failed
    cld
    pop r14
    pop r15
    jmp r14

frame0: incbin 'frame-0.bgra'
frame1: incbin 'frame-1.bgra'
align 4096, db 0
user_call:
    mov r11w, cs
    cmp r11w, 0x23
    jne user_exit
%ifdef DENY_SUPERVISOR
    mov al, [0x100000]
%elifdef DENY_CODE_WRITE
    mov byte [0x200000], 0
%elifdef DENY_SCRATCH_EXEC
    mov eax, SCRATCH
    jmp rax
%elifdef DENY_GUARD
    mov al, [0xffffff]
%endif
    call rax
    syscall
user_exit: ud2

align 4096, db 0
scene: times 17 dd 0
painted: dd 0
focus: times 5 dd 0
controls: times 11 dd 0
report: times 6 dd 0
cache: dq CACHE, 0x100000, 1, 0, 0, 0
paint: dq 0, 0, 0, 0, SCRATCH, 0, REPLAY
       dd W*4, W, H, 0
request: dq view, context0-view, context0
         dd context1-context0, __float32__(W %+ .0), __float32__(H %+ .0), 1.0
         dq font, font_end-font, SCRATCH, 0x800000, DIRECT, W*4
align 4096, db 0
view: incbin 'view.json'
context0: incbin 'context-0.json'
context1: incbin 'context-1.json'
context_end:
font: incbin 'font.ttf'
font_end:
align 4096, db 0
pml4: dq pdpt+7
times 511 dq 0
pdpt: dq pd+7
times 511 dq 0
pd: dq low_pages+7, 0x200085     ; user RX payload
%assign i 2
%rep 14
    %if i == 7 || i > 10
        dq 0
    %else
        dq 0x8000000000000087 + i*0x200000  ; user RW/NX buffers and stack
    %endif
    %assign i i+1
%endrep
align 4096, db 0
low_pages:
%assign i 0
%rep 512
    dq i*4096 + 3                 ; supervisor only unless granted at entry
    %assign i i+1
%endrep
times 0x100000-($-$$) db 0
incbin 'payload.bin'
image_end:
