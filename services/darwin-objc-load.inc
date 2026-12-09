; CPL3 start for one inspected framework. RDI points into its read-only
; Mach header. The loader has checked the list's file extent and count.
framework_start:
    cmp dword [abs CATEGORY_SLOT],0
    je .classes
    call category_record        ; check the bound target before any guest hook
.classes:
    test rdi,rdi                ; a category need not declare a class +load
    jz .resume
    mov r9d,[abs DYLIB_HEADER]
    add r9,[rdi+32]              ; slid __objc_nlclslist
    mov rdx,[rdi+40]
    add rdx,r9
    sub rsp,256*24
    mov rbp,rsp                  ; launch-local (Class, IMP, SEL) rows
    xor r15d,r15d
    xor r8d,r8d                  ; ancestor depth
.collect:
    cmp r9,rdx
    je .ready
    mov rdi,[r9]
    call schedule_class
    add r9,8
    jmp .collect
.ready:
    mov rbx,rbp
.invoke:
    test r15d,r15d
    jz .main
    mov rax,[rbx+8]
    test rax,rax
    jz .next
    mov rdi,[rbx]
    mov rsi,[rbx+16]
    call rax                     ; void +load(Class self, SEL _cmd)
.next:
    add rbx,24
    dec r15d
    jmp .invoke
.main:
    add rsp,256*24
.resume:
    mov eax,[abs LIB_BASE+8]     ; resume ordinary libSystem start, original stack
    add eax,LIB_BASE
    jmp rax

section .text                   ; only framework_start is a header entry
schedule_class:
    mov rax,rbp
    mov ecx,r15d
.seen:
    test ecx,ecx
    jz .new
    cmp [rax],rdi
    je .done
    add rax,24
    dec ecx
    jmp .seen
.new:
    cmp r8d,64                  ; also terminates superclass cycles
    jae unsupported
    mov rax,rdi
    call class_ro_data
    test byte [rax],1
    jnz unsupported
    push rdi
    mov rdi,[rdi+8]
    test rdi,rdi
    jz .methods
    inc r8d
    call schedule_class
    dec r8d
.methods:
    pop rdi
    cmp r15d,256                ; includes ancestors without a +load
    jae unsupported
    mov r12,[rdi]
    mov rax,r12
    call class_ro_data
    test byte [rax],1
    jz unsupported
    lea rsi,[rel load_name]
    mov ebx,5
    call own_method
    imul rcx,r15,24
    mov [rbp+rcx],rdi
    mov [rbp+rcx+8],r11
    test r11,r11
    jz .recorded
    mov rax,[r13]               ; selector from the guest method record
    mov [rbp+rcx+16],rax
.recorded:
    inc r15d
.done:
    ret

load_name: db 'load',0
