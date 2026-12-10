/* Real fragile ZBCell layout and accessors; optional release NSCoding metadata. */
.syntax unified
.arm
.text
#include "macho-macros.inc"
image:
.long 0xfeedface,12,6,2,12+lookup_cmd,end_cmds-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,2,0x1000,0x5000,0,0x5000,7,5
section __text,__TEXT,0x2400,text_end-entry,0x1400,0x80000400
section __cstring,__TEXT,0x53ac,names_end-names,0x43ac,2
#ifdef PROTOCOL_SDK
.set lookup_cmd,1
segment __DATA,2,0x6000,4096,0x5000,4096,7,3
section __data,__DATA,0x6000,28,0x5000,0x200
section __const,__DATA,0x6100,32,0x5100,0x200
#else
.set lookup_cmd,0
segment __DATA,1,0x6000,4096,0x5000,4096,7,3
section __nl_symbol_ptr,__DATA,0x6000,12,0x5000,6
#endif
#ifdef ADOPTS_PROTOCOL
.set adoption,0x8688
.set extra,3
#else
.set adoption,0
.set extra,0
#endif
segment __OBJC,(8+extra+lookup_cmd),0x8000,4096,0x6000,4096,7,3
.macro obsec name,va,len,type=0
section \name,__OBJC,\va,\len,\va-0x2000,0x10000000+\type
.endm
obsec __cls_refs,0x8000,(4+12*lookup_cmd),5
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
#ifdef PROTOCOL_SDK
obsec __message_refs,0x8700,sels_end-sels,5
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
#ifdef PROTOCOL_SDK
library /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation,410<<16,150<<16
.long 2,24,symbols-image,7,strings-image,end-strings
.long 11,80,0,0,0,0,0,7,0,0,0,0,0,0,0,0,relocs-image,8,0,0
#else
.long 2,24,symbols-image,3,strings-image,end-strings
.long 11,80,0,0,0,0,0,3,0,0,0,0,0,0,indirect-image,3,0,0,0,0
#endif
.long 5,84,1,17
.zero 60
.long 0x2400,0
end_cmds:
.org 0x1400
entry:
#ifdef PROTOCOL_SDK
    mov r4,#0x6000
    mov r0,#0x8000
    ldr r1,[r4,#24]
    bl sdk_observer
    ldr pc,[r4]
.org 0x1480
    ldr ip,=0x6004
    ldr pc,[ip]
    ldr ip,=0x6008
    ldr pc,[ip]
    ldr ip,=0x600c
    ldr pc,[ip]
.ltorg
.org 0x1500
sdk_observer: .incbin "protocol-sdk.text"
#else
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
#endif
.org 0x28ec
.incbin "cell-rect.bin"
.org 0x2a0c
.incbin "cell-fields.bin"
text_end:
.org 0x43ac
names: .incbin "cell-strings.bin"
#ifdef PROTOCOL_SDK
protocol_class: .asciz "Protocol"
query_name: .asciz "NSCoding"
.org 0x4b00
.incbin "protocol-sdk.strings"
.org 0x4d00
.incbin "protocol-sdk.rodata"
#endif
names_end:
.org 0x5000
.long 0,0,0
#ifdef PROTOCOL_SDK
.long 0,0,0
probe_mode: .long 0
.org 0x5100
.long 0,0x7c8,query_name+0x1000,8,0,0x7c8,0x59a4,6
#endif
.org 0x6000
.long 0x59a4
#ifdef PROTOCOL_SDK
.long protocol_class+0x1000,0x598c,0x5400
#endif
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
#ifdef PROTOCOL_SDK
.org 0x6700
sels: .incbin "protocol-sdk.selectors"
sels_end:
#endif
.org 0x7000
symbols:
#ifdef PROTOCOL_SDK
.long raw-strings,0x02000001,0,send-strings,0x01000001,0,conf-strings,0x01000001,0,lookup-strings,0x03000001,0
.long dep-strings,0x01000001,0,number-strings,0x03000001,0,lit-strings,0x04000001,0
relocs: .irp i,0,1,2,3,4,5
.long 0x6000+4*\i,0x0c000000+\i
.endr
.long 0x6100,0x0c000006,0x6110,0x0c000006
#else
.long raw-strings,0x02000001,0,send-strings,0x01000001,0,stret-strings,0x01000001,0
indirect: .long 0,1,2
#endif
strings: .byte 0
raw: .asciz "__exit"
send: .asciz "_objc_msgSend"
stret: .asciz "_objc_msgSend_stret"
#ifdef PROTOCOL_SDK
conf: .asciz "_class_conformsToProtocol"
lookup: .asciz "_NSProtocolFromString"
dep: .asciz ".objc_class_name_Protocol"
number: .asciz ".objc_class_name_NSNumber"
lit: .asciz "___CFConstantStringClassReference"
#endif
end:
