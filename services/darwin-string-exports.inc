; Read-only NSString pointer exports in the split provider body. Keep the
; object, its slot, the Mach-O symbol and the UTF-8 value together.
%macro string_exports_begin 0
section .string_exports progbits alloc nowrite align=8
    db 'STR1'
    dd string_exports_end - $$
%endmacro

%macro string_export 2
    align 8, db 0
    dq %%object
%%object: dq DARWIN_STRING_CLASS, %%value
    dw %%value - %%name - 1, %%end - %%value - 1
%%name: db '_', %1, 0
%%value: db %2, 0
%%end:
%endmacro

%macro string_exports_finish 0
    align 8, db 0
string_exports_end:
section .provider
    %unmacro string_export 2
%endmacro
