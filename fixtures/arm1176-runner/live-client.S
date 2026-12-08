.syntax unified
.arm
.text
#include "macho-macros.inc"
image:
.long 0xfeedface,12,6,2,9,code-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
#ifdef EH_FRAME
segment __TEXT,2,0x1000,4096,0,4096,7,5
#else
segment __TEXT,1,0x1000,4096,0,4096,7,5
#endif
section __text,__TEXT,0x1000+code-image,text_end-code,code-image,0x80000400
#ifdef EH_FRAME
section __eh_frame,__TEXT,0x1000+cie-image,eh_end-cie,cie-image,0
#endif
segment __DATA,2,0x2000,4096,4096,4096,7,3
section __nl_symbol_ptr,__DATA,0x2000,36,4096,6
section __data,__DATA,0x2100,40,4352,0
segment __LINKEDIT,0,0x3000,4096,8192,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.zero (image-.) & 3
dylib:
.long 12,symcmd-dylib,24,0,0x10000,0x10000
.asciz "/usr/lib/libSystem.B.dylib"
.zero (image-.) & 3
symcmd:
.long 2,24,symbols-image,9,strings-image,end-strings
.long 11,80,0,0,0,0,0,9,0,0,0,0,0,0,indirect-image,9,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x1000+code-image,0
code:
    ldr r0,[sp]
    mov r1,#0x2000
    adr r2,callback
    mov r3,#0x2100
    bl check
    mov ip,#0x2000
    ldr pc,[ip]
callback:
    mov r2,#0x2100
    ldr r3,[r2]
    add r3,r3,#1
    str r3,[r2]
    str r0,[r2,#4]
    str r1,[r2,#8]
    bx lr
callback_end:
check:
.incbin "live-client.text"
text_end:
#ifdef EH_FRAME
/* DWARF CIE + FDE for the leaf callback: absolute initial PC, SP+0 CFA. */
cie:
.long fde-cie-4,0
.byte 1,0,1,0x7c,14,0x0c,13,0
fde:
.long terminator-fde-4
.long .-cie,0x1000+callback-image,callback_end-callback
terminator: .long 0
eh_end:
#endif
.org 4096
.zero 36
.org 4352
.long 0,0,0
#ifdef EH_FRAME
.long eh_end-cie,0x1000+cie-image
#else
.long 0,0
#endif
.asciz "__TEXT"
.zero 1
.asciz "__eh_frame"
.zero 1
.org 8192
symbols:
.macro undef label
    .long \label-strings
    .byte 1,0,0,1
    .long 0
.endm
undef sexit
undef sreg
undef slock
undef sunlock
undef scount
undef sheader
undef sslide
undef sadd
undef ssection
indirect: .long 0,1,2,3,4,5,6,7,8
strings: .byte 0
sexit: .asciz "__exit"
sreg: .asciz "___keymgr_dwarf2_register_sections"
slock: .asciz "__keymgr_get_and_lock_processwide_ptr"
sunlock: .asciz "__keymgr_unlock_processwide_ptr"
scount: .asciz "__dyld_image_count"
sheader: .asciz "__dyld_get_image_header"
sslide: .asciz "__dyld_get_image_vmaddr_slide"
#ifdef REMOVE_HOOK
sadd: .asciz "__dyld_register_func_for_remove_image"
#else
sadd: .asciz "__dyld_register_func_for_add_image"
#endif
ssection: .asciz "_getsectdatafromheader"
end:
