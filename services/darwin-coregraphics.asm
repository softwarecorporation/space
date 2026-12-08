; Space's x86_64 user-mode CoreGraphics value queries.
bits 64
default rel
db 'SPDYLIB1'
dd 0, (exports_end-exports)/8
exports:
dd min_x_name, min_x, mid_x_name, mid_x, max_x_name, max_x
dd min_y_name, min_y, mid_y_name, mid_y, max_y_name, max_y
dd contains_name, contains, equal_name, equal, intersection_name, intersection
dd null_name, null_rect, is_null_name, is_null
dd level_name, window_level
exports_end:
level_name: db '_CGWindowLevelForKey',0
min_x_name: db '_CGRectGetMinX',0
mid_x_name: db '_CGRectGetMidX',0
max_x_name: db '_CGRectGetMaxX',0
min_y_name: db '_CGRectGetMinY',0
mid_y_name: db '_CGRectGetMidY',0
max_y_name: db '_CGRectGetMaxY',0
contains_name: db '_CGRectContainsRect',0
equal_name: db '_CGRectEqualToRect',0
intersection_name: db '_CGRectIntersection',0
null_name: db '_CGRectNull',0
is_null_name: db '_CGRectIsNull',0

; int32_t key -> int32_t level. The public keys follow CGWindowLevel.h;
; signed levels were measured through the macOS CoreGraphics API. Reading
; a level does not select a window or change compositor ordering.
align 4
levels: dd 0x80000000, -2147483643, -2147483623, -20, 0, 3, 3, 20, 24, 25, 8
        dd 101, 500, 1000, 2147483631, 102, 200, 19, -2147483603, 2147483630, 1500
window_level:
    cmp edi,(window_level-levels)/4
    jae .unsupported
    mov eax,edi
    lea rcx,[levels]
    mov eax,[rcx+rax*4]
    ret
.unsupported:
    mov edi,127
    mov eax,0x2000001
    syscall
    ud2

align 16
null_rect: dq 0x7ff0000000000000,0x7ff0000000000000,0,0
abs_mask: times 2 dq 0x7fffffffffffffff
half: dq 0.5

; CGRect arrives by value after the return address: x, y, width, height.
; CGFloat returns in xmm0. Negative extents exchange the two edges.
%macro axis 3                   ; axis suffix, origin slot, extent slot
min_%1:
    movsd xmm0,[rsp+%2]
    movapd xmm1,xmm0
    addsd xmm1,[rsp+%3]
    minsd xmm0,xmm1
    ret
mid_%1:
    movsd xmm0,[rsp+%3]
    mulsd xmm0,[half]
    addsd xmm0,[rsp+%2]
    ret
max_%1:
    movsd xmm0,[rsp+%2]
    movapd xmm1,xmm0
    addsd xmm1,[rsp+%3]
    maxsd xmm0,xmm1
    ret
%endmacro

axis x, 8, 24
axis y, 16, 32

; One SSE lane per axis. A positive infinite origin on either axis denotes
; null; this is distinct from an empty finite rectangle on a shared edge.
%macro null_mask 2
    movapd %1,%2
    cmpeqpd %1,[null_rect]
%endmacro
is_null:
    movupd xmm0,[rsp+8]
    null_mask xmm1,xmm0
    movmskpd eax,xmm1
    test eax,eax
    setnz al
    ret

; Load both rects; EAX/ECX are their respective null flags. Standardize
; negative extents before comparing, but retain the actual size for equality:
; at a large origin two different widths can round to the same far edge.
%macro standardize 2
    movapd xmm4,%2
    cmpltpd xmm4,xmm5           ; negative extent lanes
    andpd xmm4,%2
    addpd %1,xmm4
    andpd %2,[abs_mask]
%endmacro
%macro load_pair 0
    movupd xmm0,[rsp+8]
    movupd xmm1,[rsp+24]
    movupd xmm2,[rsp+40]
    movupd xmm3,[rsp+56]
    null_mask xmm4,xmm0
    movmskpd eax,xmm4
    null_mask xmm4,xmm2
    movmskpd ecx,xmm4
    xorpd xmm5,xmm5
    standardize xmm0,xmm1
    standardize xmm2,xmm3
%endmacro
equal:
    load_pair
    test ecx,ecx
    jz .ordinary
    test eax,eax
    setnz al
    ret
.ordinary:
    test eax,eax
    jnz predicate_false
    cmpeqpd xmm0,xmm2
    cmpeqpd xmm1,xmm3
    jmp both_axes
contains:
    load_pair
    test ecx,ecx
    jnz predicate_true
    test eax,eax
    jnz predicate_false
    addpd xmm1,xmm0
    addpd xmm3,xmm2
    cmplepd xmm0,xmm2
    cmplepd xmm3,xmm1
    movapd xmm1,xmm3
both_axes:
    andpd xmm0,xmm1
    movmskpd eax,xmm0
    cmp eax,3
    sete al
    ret
predicate_true:
    mov eax,1
    ret
predicate_false:
    xor eax,eax
    ret

; fmin/fmax select the numeric operand when exactly one is NaN. SSE min/max
; alone always select the second operand on unordered comparisons.
%macro numeric_edge 3
    movapd xmm4,%2
    cmpunordpd xmm4,%2
    movapd xmm5,%1
    andpd xmm5,xmm4
    %3 %1,%2
    andnpd xmm4,%1
    movapd %1,xmm4
    orpd %1,xmm5
%endmacro
intersection:
    load_pair
    or eax,ecx
    jnz .null
    addpd xmm1,xmm0
    addpd xmm3,xmm2
    numeric_edge xmm0,xmm2,maxpd
    numeric_edge xmm1,xmm3,minpd
    movapd xmm4,xmm0
    cmplepd xmm4,xmm1
    movmskpd eax,xmm4
    cmp eax,3
    jne .null
    subpd xmm1,xmm0
    jmp .store
.null:
    movapd xmm0,[null_rect]
    xorpd xmm1,xmm1
.store:
    movupd [rdi],xmm0
    movupd [rdi+16],xmm1
    mov rax,rdi
    ret

; Value queries use only immutable tables, registers and caller-owned output.
times 4092-($-$$) db 0
db 'CGV1'
