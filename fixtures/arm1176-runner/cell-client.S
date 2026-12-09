/* Same SDK client in both images. Only the protocol-free class may run. */
.syntax unified
.arm
.text
#include "macho-macros.inc"
image:
.long 0xfeedface,12,6,2,12,end_cmds-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,2,0x1000,0x5000,0,0x5000,7,5
section __text,__TEXT,0x2400,text_end-entry,0x1400,0x80000400
section __cstring,__TEXT,0x53ac,names_end-names,0x43ac,2
segment __DATA,1,0x6000,4096,0x5000,4096,7,3
section __nl_symbol_ptr,__DATA,0x6000,12,0x5000,6
#ifdef ADOPTS_PROTOCOL
.set adoption,0x8688
.set extra,3
#else
.set adoption,0
.set extra,0
#endif
segment __OBJC,(8+extra),0x8000,4096,0x6000,4096,7,3
.macro obsec name,va,len,type=0
section \name,__OBJC,\va,\len,\va-0x2000,0x10000000+\type
.endm
obsec __cls_refs,0x8000,4,5
obsec __instance_vars,0x8298,40
obsec __inst_meth,0x83c8,68
obsec __meta_class,0x8568,48
obsec __class,0x8628,48
obsec __symbols,0x8658,16
obsec __module_info,0x8668,16
obsec __image_info,0x8678,8
#ifdef ADOPTS_PROTOCOL
obsec __cls_meth,0x8688,16
obsec __cat_inst_meth,0x8698,20
obsec __protocol,0x86ac,20
#endif
segment __LINKEDIT,0,0x9000,4096,0x7000,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
.macro library path,current,compat
1: .long 12,2f-1b,24,0,\current,\compat
.asciz "\path"
.zero (1b-.) & 3
2:
.endm
library /usr/lib/libobjc.A.dylib,65536,65536
library /usr/lib/libSystem.B.dylib,65536,65536
library /System/Library/Frameworks/Foundation.framework/Foundation,610<<16,300<<16
.long 2,24,symbols-image,3,strings-image,end-strings
.long 11,80,0,0,0,0,0,3,0,0,0,0,0,0,indirect-image,3,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x2400,0
end_cmds:
.org 0x1400
entry:
    mov r4,#0x6000
    mov r0,#0x8000
    ldr r0,[r0]
    ldr r1,[r4,#4]
    ldr r2,[r4,#8]
    adr r3,selectors
    bl observer
    ldr pc,[r4]
selectors: .long 0x5414,0x57e8,0x5a14,0x5808,0x5a20,0x5810,0x5654
observer: .incbin "cell-client.text"
.org 0x28ec
.incbin "cell-rect.bin"
.org 0x2a0c
.incbin "cell-fields.bin"
text_end:
.org 0x43ac
names: .incbin "cell-strings.bin"
names_end:
.org 0x5000
.long 0,0,0
.org 0x6000
.long 0x59a4
.org 0x6298
.incbin "cell-ivars.bin"
.org 0x63c8
.long 0,5
.incbin "cell-methods.bin",0,48
.incbin "cell-methods.bin",60,12
.org 0x6568
.incbin "cell-meta.bin",0,36
.long adoption,0,0
.org 0x6628
.incbin "cell-class.bin",0,36
.long adoption,0,0
.long 0,0,1,0x8628
.long 7,16,0x59a4,0x8658
.long 0,0
#ifdef ADOPTS_PROTOCOL
.org 0x6688
.incbin "cell-adoption.bin"
#endif
.org 0x7000
symbols:
.long raw-strings,0x02000001,0,send-strings,0x01000001,0,stret-strings,0x01000001,0
indirect: .long 0,1,2
strings: .byte 0
raw: .asciz "__exit"
send: .asciz "_objc_msgSend"
stret: .asciz "_objc_msgSend_stret"
end:
