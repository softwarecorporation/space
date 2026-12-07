.section .provider,"ax",@progbits
.globl provider_header
provider_header:
    .ascii "SPDYLIB1"
    .long 0, (exports_end - exports) / 8
exports:
.macro export name, target
    .long name_\name - provider_header, entry_\name - provider_header
    .subsection 1
name_\name:
    .asciz "\name"
entry_\name:
    jmp \target
    .previous
.endm
    export __Unwind_RaiseException, _Unwind_RaiseException
    export __Unwind_Resume, _Unwind_Resume
    export __Unwind_GetIP, _Unwind_GetIP
    export __Unwind_SetIP, _Unwind_SetIP
    export __Unwind_SetGR, _Unwind_SetGR
    export __Unwind_GetRegionStart, _Unwind_GetRegionStart
    export __Unwind_GetLanguageSpecificData, _Unwind_GetLanguageSpecificData
    export ___objc_personality_v0, space_objc_personality
    export _objc_exception_throw, space_objc_throw
    export _objc_begin_catch, space_objc_begin_catch
    export _objc_end_catch, space_objc_end_catch
    export _objc_exception_rethrow, space_objc_rethrow
    export _objc_terminate, space_objc_terminate
exports_end:
    /* libobjc accepts selector strings in mapped provider headers. */
.globl eh_retain_sel, eh_release_sel
eh_retain_sel:  .asciz "retain"
eh_release_sel: .asciz "release"
.section .license,"a",@progbits
.incbin "LICENSE.TXT"
.byte 0
.section .note.GNU-stack,"",@progbits
