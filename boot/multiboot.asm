; Space nanokernel boot trampoline.
;
; This is the irreducible CPU bring-up shim that AGENTS.md permits to live
; outside `.in`: QEMU's multiboot loader hands control to us in 32-bit
; protected mode with paging off, and this code establishes x86_64 long mode
; before calling the `.in`-compiled kernel_entry.
;
; Assembled as a flat binary (`nasm -f bin`) and embedded by the Inauguration
; compiler at the front of the boot image. It is padded to exactly 0x1000 bytes
; so that the first compiled `.in` function (kernel_entry) lands at KCODE_BASE.

BITS 32
org 0x100000
default abs  ; explicit (NASM 2.16+ requires this, default rel not safe in 32-bit)

MB_MAGIC     equ 0x1BADB002
MB_FLAGS     equ 0x00010800          ; AOUT_KLUDGE | BIT11 (VBE info)
MB_CHECKSUM  equ -(MB_MAGIC + MB_FLAGS)

KIMAGE_BASE  equ 0x100000
KCODE_BASE   equ 0x101000            ; KIMAGE_BASE + 0x1000 (TRAMPOLINE_RESERVE)
KERNEL_ENTRY equ 0x101100            ; KCODE_BASE + 0x100 (SCI header size)

; Page-table scratch in low memory (free in QEMU after boot).
PML4 equ 0x1000
PDPT equ 0x2000
PD   equ 0x3000
; Extra page directories for 1-4 GiB identity mapping (framebuffer MMIO).
; Use addresses above 0x10000 to avoid QEMU multiboot info/mmap in low memory.
PD2  equ 0x10000   ; 1-2 GiB
PD3  equ 0x11000   ; 2-3 GiB
PD4  equ 0x12000   ; 3-4 GiB

mb_header:
    dd MB_MAGIC
    dd MB_FLAGS
    dd MB_CHECKSUM
    dd mb_header                     ; header_addr
    dd KIMAGE_BASE                   ; load_addr
    dd 0                             ; load_end_addr (0 => load whole file)
    dd 0                             ; bss_end_addr  (0 => no extra bss)
    dd entry32                       ; entry_addr

entry32:
    cli
    mov esp, 0x90000                 ; temporary stack in low memory
    mov [mb_info], ebx               ; preserve the multiboot info pointer

    ; Zero PML4/PDPT/PD (3 pages at 0x1000..0x4000).
    mov edi, PML4
    mov ecx, 0x3000 / 4
    xor eax, eax
    rep stosd

    ; Zero PD2/PD3/PD4 (3 pages at 0x5000..0x8000).
    mov edi, PD2
    mov ecx, 0x3000 / 4
    xor eax, eax
    rep stosd

    ; PML4[0] -> PDPT, PDPT[0..3] -> PD/PD2/PD3/PD4 (present + writable).
    mov dword [PML4], PDPT | 0x3
    mov dword [PDPT], PD   | 0x3       ; 0-1 GiB
    mov dword [PDPT + 8], PD2 | 0x3    ; 1-2 GiB
    mov dword [PDPT + 16], PD3 | 0x3   ; 2-3 GiB
    mov dword [PDPT + 24], PD4 | 0x3   ; 3-4 GiB

    ; Fill all page directories: identity-map the first 4 GiB with 2 MiB pages.
    mov edi, PD
    mov eax, 0x83                     ; present | writable | page-size(2MiB)
    mov ecx, 512
.fill_pd1:
    mov [edi], eax
    add eax, 0x200000
    add edi, 8
    loop .fill_pd1

    mov edi, PD2
    mov eax, 0x40000083               ; 1 GiB base + flags
    mov ecx, 512
.fill_pd2:
    mov [edi], eax
    add eax, 0x200000
    add edi, 8
    loop .fill_pd2

    mov edi, PD3
    mov eax, 0x80000083               ; 2 GiB base + flags
    mov ecx, 512
.fill_pd3:
    mov [edi], eax
    add eax, 0x200000
    add edi, 8
    loop .fill_pd3

    mov edi, PD4
    mov eax, 0xC0000083               ; 3 GiB base + flags
    mov ecx, 512
.fill_pd4:
    mov [edi], eax
    add eax, 0x200000
    add edi, 8
    loop .fill_pd4

    mov eax, PML4
    mov cr3, eax

    mov eax, cr4
    or eax, 1 << 5                    ; CR4.PAE
    mov cr4, eax

    mov ecx, 0xC0000080              ; IA32_EFER
    rdmsr
    or eax, (1 << 8) | 1              ; EFER.LME + SCE (64-bit SYSCALL)
    or eax, 1 << 11
    wrmsr

    mov eax, cr0
    or eax, 0x80000001              ; CR0.PG | CR0.PE
    mov cr0, eax

    lgdt [gdt_desc]
    jmp 0x08:long_mode               ; far jump into the 64-bit code segment

BITS 64
long_mode:
    cld
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov fs, ax
    mov gs, ax
    mov rsp, 0x90000

    ; Foreign-fixture stubs live at 0x4110+: 0x40E0..0x4108 and 0x4118 are the
    ; native user-mode publications. SYSCALL MSRs (STAR/LSTAR/FMASK) are
    ; programmed in `.in` by cpu-init-syscall-msrs() via Inauguration wrmsr intrinsics.
    mov qword [0x4110], foreign_syscall_entry
    mov qword [0x4120], foreign_run
    mov qword [0x4128], foreign_writefile
    mov qword [0x4130], foreign_exitprocess
    mov qword [0x4138], foreign_createfilea
    mov qword [0x4140], foreign_readfile
    mov qword [0x4148], foreign_closehandle
    mov qword [0x4150], enter_syscall_user
    mov qword [0x4158], cpu_random_word
    mov qword [0x4168], enter_nested_user

    ; Publish the ISR stub addresses so the `.in` kernel can install them in
    ; its IDT. The kernel publishes its dispatcher at [0x4000]; the stubs read
    ; it back at interrupt time.
    mov rbx, 0x4008
    mov rax, isr_timer
    mov [rbx], rax
    mov rbx, 0x4010
    mov rax, isr_default
    mov [rbx], rax
    mov rbx, 0x4018
    mov rax, context_switch
    mov [rbx], rax
    mov rbx, 0x4020
    mov rax, isr_timer_preempt
    mov [rbx], rax
    ; Publish exception stub addresses: divide(0), invalid-opcode(6),
    ; general-protection(13), page-fault(14).
    mov rbx, 0x4030
    mov rax, exc_0
    mov [rbx], rax
    mov rbx, 0x4038
    mov rax, exc_6
    mov [rbx], rax
    mov rbx, 0x4040
    mov rax, exc_13
    mov [rbx], rax
    mov rbx, 0x4048
    mov rax, exc_14
    mov [rbx], rax
    mov rbx, 0x4058
    mov rax, cr3_read
    mov [rbx], rax
    mov rbx, 0x4060
    mov rax, cr3_write
    mov [rbx], rax
    mov rbx, 0x4068
    mov rax, isr_syscall
    mov [rbx], rax
    mov rbx, 0x4078
    mov rax, syscall_write_demo
    mov [rbx], rax
    mov rbx, 0x4080
    mov rax, comp_invoke_stub
    mov [rbx], rax
    mov rbx, 0x40D0
    mov rax, [boot_image_table]
    mov [rbx], rax
    mov rbx, 0x40E0
    mov rax, enter_user
    mov [rbx], rax
    mov rbx, 0x40E8
    mov rax, leave_user
    mov [rbx], rax
    mov rbx, 0x40F8
    mov rax, kernel_cr3
    mov [rbx], rax
    mov rbx, 0x4100
    mov rax, tss
    mov [rbx], rax
    mov rbx, 0x4118
    mov rax, guest_active
    mov [rbx], rax

    xor rdi, rdi
    mov edi, [mb_info]               ; arg0 = multiboot info pointer
    mov rax, KERNEL_ENTRY
    call rax

.hang:
    cli
    hlt
    jmp .hang

; --- interrupt service stubs (64-bit) --------------------------------------
; Default gate: ignore and return.
isr_default:
    iretq

; Timer gate (IRQ0 -> vector 32). Saves caller-clobbered registers, calls the
; `.in` dispatcher published at [0x4000] with the vector in rdi, then returns.
isr_timer:
    test byte [rsp + 8], 3
    jz .ordinary
    cmp qword [user_syscall_handler], 0
    jne user_timer_tick
.ordinary:
    push rax
    push rcx
    push rdx
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    mov rax, cr3
    mov [timer_saved_cr3], rax
    mov rax, [kernel_cr3]
    test rax, rax
    jz .dispatch
    mov cr3, rax
.dispatch:
    mov rdi, 32
    mov rax, [0x4000]
    call rax
    mov rax, [timer_saved_cr3]
    mov cr3, rax
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rax
    iretq

; --- CPU exception stubs ---------------------------------------------------
; Each stub normalizes the stack to [vector][error_code][RIP][CS][RFLAGS]...
; then calls the `.in` handler published at [0x4050] with
; (vector, error_code, faulting_rip). The handler reports and halts.
exc_0:
    push 0          ; no CPU error code; push a placeholder
    push 0          ; vector 0 (divide error)
    jmp exc_common
exc_6:
    push 0
    push 6          ; invalid opcode
    jmp exc_common
exc_13:
    push 13         ; #GP: CPU already pushed an error code
    jmp exc_common
exc_14:
    push 14         ; #PF: CPU already pushed an error code
    jmp exc_common
exc_common:
    cmp qword [user_syscall_handler], 0
    je .kernel
    test byte [rsp + 24], 3        ; contain only faults originating at CPL3
    jnz abort_syscall_user
.kernel:
    mov rax, [kernel_cr3]
    test rax, rax
    jz .handler
    mov cr3, rax
.handler:
    mov rdi, [rsp]       ; vector
    mov rsi, [rsp + 8]   ; error code
    mov rdx, [rsp + 16]  ; faulting RIP
    mov rax, [0x4050]
    call rax
.hang:
    cli
    hlt
    jmp .hang

; --- preemptive timer gate -------------------------------------------------
; Saves the full interrupted register state, hands a pointer to it to the `.in`
; scheduler published at [0x4028], and resumes whatever task the scheduler
; selects (possibly a different one) via its returned stack pointer + iretq.
%macro push_context 0
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
%endmacro

; User IRQ0 arrives on TSS.RSP0. No guest pointers or callbacks run at CPL0.
; Copy the selected frame back to that stack before restoring the user CR3.
user_timer_tick:
    push_context
    mov esi, 1                     ; IRQ0 must be acknowledged once
user_select_context:
    mov rax, [kernel_cr3]
    mov cr3, rax
    mov rax, [active_fx]
    mov rcx, [rax - 8]
    fxsave64 [rcx]
    fxrstor64 [rax]
    mov rdi, rsp
    mov rsp, [enter_saved_rsp]
    and rsp, -16
    push rdi
    sub rsp, 72
    cld
    call [0x4160]
    add rsp, 72
    pop rdi
    mov rsp, rdi
    mov rsi, rax
    mov ecx, 20
    rep movsq
    mov rax, [active_fx]
    mov rcx, [rax - 8]
    fxrstor64 [rcx]
    mov rax, [user_cr3]
    mov cr3, rax
    jmp restore_context

isr_timer_preempt:
    push_context
    mov rdi, rsp                 ; arg0 = pointer to the saved context
    mov rax, [0x4028]            ; schedule_tick, published by the .in kernel
    call rax
    mov rsp, rax                 ; switch to the selected task's saved context
restore_context:
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax
    iretq

; --- syscall gate (int 0x80) -------------------------------------------------
; Saves all GP registers into a frame on the stack, passes a pointer to that
; frame to the `.in` syscall_dispatch function published at [0x4070], then
; restores all registers and returns via iretq. The dispatch function reads
; the syscall number from RAX in the frame (offset 112) and the arguments from
; RDI (72), RSI (80), RDX (88), then writes the return value back into the RAX
; slot so iretq delivers it to the caller.
isr_syscall:
    cmp qword [user_syscall_handler], 0
    jne abort_syscall_user         ; no native int 80 services in a foreign task
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    mov rax, [kernel_cr3]
    test rax, rax
    jz .dispatch
    mov cr3, rax
.dispatch:
    mov rdi, rsp                 ; arg0 = pointer to saved register frame
    mov rax, [0x4070]            ; syscall_dispatch, published by the .in kernel
    call rax
    cmp qword [guest_active], 0
    je .restore
    mov rdi, [rsp + 112]
    jmp leave_user
.restore:
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax                      ; picks up return value written by dispatch
    iretq

; syscall_write_demo(buf, len) -> Int
; rdi = buf address, rsi = length (passed via invoke2 from .in code).
; Rearranges registers into the syscall convention (RAX=num, RDI=fd, RSI=buf,
; RDX=len) and triggers sys_write(1, buf, len) via int 0x80. Returns the
; syscall result in RAX.
syscall_write_demo:
    mov rdx, rsi                 ; rdx = len (arg2)
    mov rsi, rdi                 ; rsi = buf (arg1)
    mov rdi, 1                   ; rdi = fd stdout (arg0)
    mov rax, 0                   ; rax = sys_write syscall number
    int 0x80
    ret                          ; rax has the return value

; --- component invocation stub ----------------------------------------------
; Used by the preemptive scheduler to start a runtime-loaded component in its
; isolated domain. On entry RDI holds the task index. The kernel publishes the
; bases of preempt_entry at [0x40A0], preempt_cap_info at [0x40A8],
; preempt_pml4 at [0x40B0], and the kernel PML4 at [0x40C0]. The stub looks up
; the component entry, argument, and PML4 for that index, switches CR3, calls the
; entry, then returns to the kernel domain and loops. It runs from low
; identity-mapped memory so it is available in every domain.
comp_invoke_stub:
    cli
    push rbx
    push r11
    push r12
    mov r12, rdi
    shl r12, 3
    mov rbx, [0x40A0]
    mov r11, [rbx + r12]
    mov rbx, [0x40A8]
    mov rdi, [rbx + r12]
    mov rbx, [0x40B0]
    mov rbx, [rbx + r12]
    mov cr3, rbx
    call r11
    mov rbx, [0x40C0]
    mov cr3, rbx
    pop r12
    pop r11
    pop rbx
    ; The component entry returned: park this task. Interrupts stay enabled
    ; so the timer keeps scheduling other tasks; this task's context is
    ; resumed here on each future tick and never re-enters the component.
.park:
    sti
    hlt
    jmp .park

; A single synchronous trusted fixture owns this saved continuation. Interrupts
; stay disabled; exit abandons the payload stack and restores the kernel caller.
foreign_run:
    cmp qword [foreign_saved_rsp], 0
    jne foreign_run_busy
    pushfq
    cli
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15
    mov [foreign_saved_rsp], rsp
    sub rsp, 32                     ; entry shadow space for Microsoft x64
    call rdi
foreign_finish:
    mov rsp, [foreign_saved_rsp]
    mov qword [foreign_saved_rsp], 0
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    popfq
    ret
foreign_run_busy:
    mov rax, -16
    ret

foreign_syscall_entry:
    cmp qword [guest_active], 0
    jne user_syscall_entry
    cmp qword [foreign_saved_rsp], 0
    je .inactive
    lea rsp, [rsp - 128]             ; skip the SysV red zone: leaf payloads may
                                     ; keep live data in the 128 bytes below RSP
    push rax
    push rbx
    push rcx
    push rdx
    push rsi
    push rdi
    push rbp
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    mov rdi, rsp                     ; same GP frame layout as int 0x80
    sub rsp, 64                      ; reserve .in callee parameter scratch
    cld
    call [0x40D8]                    ; returns 1 for exit, 0 for syscall return
    add rsp, 64
    cmp rax, 1
    je .exit
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop rbp
    pop rdi
    pop rsi
    pop rdx
    pop rcx
    pop rbx
    pop rax
    push r11
    popfq
    lea rsp, [rsp + 128]             ; hand back the payload RSP above the red zone
    jmp rcx                         ; CPL0 only; SYSRET would require CPL3
.exit:
    mov rax, [rsp + 112]
    jmp foreign_finish
.inactive:
    mov rax, -38
    push r11
    popfq
    jmp rcx

align 8
foreign_saved_rsp: dq 0

; SYSCALL does not switch stacks or schedule another context. Save only
; into supervisor memory until the kernel CR3 and saved kernel stack are live.
; The callback sees the nine words {nr, args 1..6, user rsp, return flags};
; it replaces nr with the result and returns nonzero to finish the activation.
user_syscall_entry:
    cmp qword [user_syscall_handler], 0
    je abort_syscall_user
    mov [user_iret + 24], rsp
    mov [user_iret], rcx
    mov rcx, cr3
    mov [user_cr3], rcx
    mov rcx, [kernel_cr3]
    mov cr3, rcx
    mov rcx, [active_fx]
    mov rcx, [rcx - 8]
    fxsave64 [rcx]
    mov rcx, [active_fx]
    fxrstor64 [rcx]
    mov rsp, [enter_saved_rsp]
    and rsp, -16
    push rbp
    push rbx
    push r12
    push r13
    push r14
    push r15
    push r11
    push qword [user_iret + 24]
    push r9
    push r8
    push r10
    push rdx
    push rsi
    push rdi
    push rax
    mov rdi, rsp
    sub rsp, 72                    ; .in parameter spill area and call alignment
    cld
    call [user_syscall_handler]
    add rsp, 72
    test rax, rax
    pop rax
    jnz .finish
    pop rdi
    pop rsi
    pop rdx
    pop r10
    pop r8
    pop r9
    add rsp, 8
    pop r11
    and r11d, 0x8d5                ; only user arithmetic flags survive
    or r11d, 2
    mov rcx, [active_fx]
    cmp qword [rcx + 1928 - 48], 0 ; DOMAIN-CONTEXT.started, relative to kernel FX
    jne .timer
    cmp qword [rcx + 1936 - 48], 0 ; DOMAIN-TIMER-IRQ: tick, no worker switch
    je .flags
.timer:
    or r11d, 0x200
.flags:
    mov [user_iret + 16], r11
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    pop rbp
    mov rsp, user_iret
    mov rcx, [active_fx]
    mov rcx, [rcx - 8]
    fxrstor64 [rcx]
    mov rcx, [active_fx]
    cmp qword [rcx + 1904 - 48], 1 ; only a parked worker yields at syscall return
    jne .resume
    cmp qword [rcx + 1912 - 48], 0
    je .park
.resume:
    mov rcx, [user_cr3]
    mov cr3, rcx
    mov rcx, [rsp]
    iretq
.park:
    mov rsp, [tss + 4]
    and rsp, -16
    push qword 0x23
    push qword [user_iret + 24]
    push r11
    push qword 0x1b
    mov rcx, [user_iret]
    push rcx
    push_context
    xor esi, esi                   ; voluntary handoff, no PIC acknowledgement
    jmp user_select_context
.finish:
    mov rdi, rax
    jmp leave_user

abort_syscall_user:
    cld
    mov rdi, -1
    jmp leave_user

; Microsoft x64 imports reuse the trusted dispatcher frame. Preserve RDI/RSI;
; the dispatcher uses integer operations only and leaves XMM6-XMM15 untouched.
foreign_writefile:
    mov eax, 1
    jmp foreign_fileio_import
foreign_readfile:
    xor eax, eax
foreign_fileio_import:
    mov r10, [rsp + 40]              ; fifth argument: OVERLAPPED
    push rdi
    push rsi
    mov rdi, rcx
    mov rsi, rdx
    mov edx, r8d
    pushfq
    pop r11
    lea rcx, [rel .done]
    jmp foreign_syscall_entry
.done:
    pop rsi
    pop rdi
    ret
foreign_createfilea:
    lea r10, [rsp]                   ; caller RSP for 5th..7th Win64 args validated in .in
    push rdi
    push rsi
    mov rdi, rcx
    mov rsi, rdx
    mov eax, 2
    pushfq
    pop r11
    lea rcx, [rel .done]
    jmp foreign_syscall_entry
.done:
    pop rsi
    pop rdi
    ret
foreign_closehandle:
    push rdi
    push rsi
    mov rdi, rcx
    mov eax, 3
    pushfq
    pop r11
    lea rcx, [rel .done]
    jmp foreign_syscall_entry
.done:
    pop rsi
    pop rdi
    ret
foreign_exitprocess:
    mov edi, ecx
    mov eax, 60
    pushfq
    pop r11
    jmp foreign_syscall_entry

; --- cooperative context switch --------------------------------------------
; context_switch(rdi = pointer to the outgoing task's saved-RSP slot,
;                rsi = the incoming task's saved RSP).
; Saves callee-saved registers, stores RSP into [rdi], loads RSP from rsi, and
; restores the incoming task's callee-saved registers before returning into it.
context_switch:
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15
    mov [rdi], rsp
    mov rsp, rsi
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    ret

; --- CR3 read/write stubs for domain subsystem -----------------------------
; cr3_read() -> Int: returns the current CR3 in rax.
; Published at [0x4058] for the `.in` kernel's domain operations.
cr3_read:
    mov rax, cr3
    ret

; cr3_write(cr3: Int) -> void: sets CR3. Called via invoke1(stub, value).
; Published at [0x4060] so invoke1 passes the PML4 phys addr in rdi.
cr3_write:
    mov cr3, rdi
    ret

; A synchronous call from a syscall handler keeps the outer continuation on
; its supervisor stack. The child has its own domain and aligned FX records.
enter_nested_user:
    cli
    cld
    mov rdx, rdi
    sub rsp, continuation_size
    mov rdi, rsp
    mov esi, enter_saved_rsp
    mov ecx, continuation_size / 8
    rep movsq
    mov rdi, rdx
    call enter_syscall_user
.returned:
    mov rsi, rsp
    mov edi, enter_saved_rsp
    mov ecx, continuation_size / 8
    rep movsq
    add rsp, continuation_size
    ret

; enter_user(args): rdi -> {rip, arg, user_rsp, user_cr3}. IRETQ to CPL3.
enter_syscall_user:
    cli
    mov rax, cr4
    mov [prior_cr4], rax
    or eax, 1 << 9                 ; OSFXSR for this synchronous activation
    mov cr4, rax
    mov rax, cr0
    mov [prior_cr0], rax
    and rax, ~12                   ; clear TS and EM
    mov cr0, rax
    lea rax, [rdi + 48]            ; supervisor-owned, aligned activation records
    mov [active_fx], rax
    fxsave64 [rax]
    push rdi
    cld
    lea rdi, [rax + 512]
    mov rdx, rdi
    xor eax, eax
    mov ecx, 64
    rep stosq
    mov word [rdx], 0x37f
    mov dword [rdx + 24], 0x1f80
    fxrstor64 [rdx]
    pop rdi
    mov rax, [rdi + 32]
    mov [user_syscall_handler], rax
enter_user:
    pop qword [enter_saved_rip]
    mov [enter_saved_rbx], rbx
    mov [enter_saved_rbp], rbp
    mov [enter_saved_r12], r12
    mov [enter_saved_r13], r13
    mov [enter_saved_r14], r14
    mov [enter_saved_r15], r15
    mov [enter_saved_rsp], rsp
    mov qword [guest_active], 1
    mov r8, [rdi]
    mov r9, [rdi + 8]
    mov rdx, [rdi + 16]
    mov rcx, [rdi + 24]
    cli
    mov rax, [tss + 4]
    test rax, rax
    jz .segs
    mov rsp, rax
.segs:
    mov ax, 0x23
    mov ds, ax
    mov es, ax
    push qword 0x23
    push rdx
    cmp qword [user_syscall_handler], 0
    jne .unprivileged_flags
    push qword 0x3002
    jmp .cs
.unprivileged_flags:
    push qword 2                   ; IF=0, IOPL=0 for synchronous syscall guests
.cs:
    push qword 0x1B
    push r8
    mov rdi, r9
    test rcx, rcx
    jz .iret
    mov cr3, rcx
.iret:
    cmp qword [user_syscall_handler], 0
    je .enter
    xor eax, eax
    xor ebx, ebx
    xor ecx, ecx
    xor edx, edx
    xor esi, esi
    xor ebp, ebp
    xor r8d, r8d
    xor r9d, r9d
    xor r10d, r10d
    xor r11d, r11d
    xor r12d, r12d
    xor r13d, r13d
    xor r14d, r14d
    xor r15d, r15d
.enter:
    iretq

leave_user:
    cli
    mov rax, rdi
    mov qword [guest_active], 0
    mov rcx, [kernel_cr3]          ; fault/abort may still use the guest CR3
    test rcx, rcx
    jz .stack
    mov cr3, rcx
.stack:
    cmp qword [user_syscall_handler], 0
    je .no_fx
    mov rcx, [active_fx]
    fxrstor64 [rcx]
    mov rcx, [prior_cr0]
    mov cr0, rcx
    mov rcx, [prior_cr4]
    mov cr4, rcx
.no_fx:
    mov qword [user_syscall_handler], 0
    mov rsp, [enter_saved_rsp]
    mov bx, 0x10
    mov ds, bx
    mov es, bx
    mov ss, bx
    mov r15, [enter_saved_r15]
    mov r14, [enter_saved_r14]
    mov r13, [enter_saved_r13]
    mov r12, [enter_saved_r12]
    mov rbp, [enter_saved_rbp]
    mov rbx, [enter_saved_rbx]
    cmp qword [enter_saved_rip], enter_nested_user.returned
    je enter_nested_user.returned  ; still in the outer masked syscall
    sti
    jmp qword [enter_saved_rip]

; Native ABI: fill one word on success. Do not substitute a timer or counter
; when the CPU cannot supply randomness.
cpu_random_word:
    push rbx
    mov eax,1
    cpuid
    pop rbx
    bt ecx,30
    jnc .unavailable
    mov ecx,10
.try:
    rdrand rax
    jnc .retry
    test rax,rax
    jz .retry
    mov [rdi],rax
    mov eax,1
    ret
.retry:
    loop .try
.unavailable:
    xor eax,eax
    ret

align 4
mb_info: dd 0

align 8
kernel_cr3: dq 0
timer_saved_cr3: dq 0
enter_saved_rsp: dq 0
enter_saved_rbx: dq 0
enter_saved_rbp: dq 0
enter_saved_r12: dq 0
enter_saved_r13: dq 0
enter_saved_r14: dq 0
enter_saved_r15: dq 0
enter_saved_rip: dq 0
guest_active: dq 0
prior_cr0: dq 0
prior_cr4: dq 0
active_fx: dq 0
user_cr3: dq 0
user_syscall_handler: dq 0
user_iret: dq 0, 0x1b, 2, 0, 0x23
continuation_size equ $ - enter_saved_rsp

align 16
tss:
    dd 0
    dq 0
    times 102 - 12 db 0
    dw 104                        ; no user I/O permission bitmap in this TSS

align 8
gdt:
    dq 0x0000000000000000           ; null
    dq 0x00AF9A000000FFFF           ; 0x08 kernel CS DPL0
    dq 0x00CF92000000FFFF           ; 0x10 kernel DS DPL0
    dq 0x00AFFA000000FFFF           ; 0x18 user CS DPL3
    dq 0x00CFF2000000FFFF           ; 0x20 user DS DPL3
tss_desc:
    dw 103
    dw tss
    db 0x10
    db 0x89
    db 0
    db 0
    dd 0
    dd 0
gdt_end:
gdt_desc:
    dw gdt_end - gdt - 1
    dd gdt

times 0xF00 - ($ - $$) db 0
boot_image_table: dq 0
    db 'SPBOOTX1'                    ; packer may set Multiboot load_end_addr
times 0x1000 - ($ - $$) db 0        ; pad to TRAMPOLINE_RESERVE
