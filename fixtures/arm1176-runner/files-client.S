/* Original controller save-file predicate and path construction, placed at
 * their preferred addresses. The SDK driver is a separate executable. */
.syntax unified
.arm
.text
#include "macho-macros.inc"
image: .long 0xfeedface,12,6,2,13,commands_end-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,3,0x1000,0x5000,0,0x5000,7,5
section __text,__TEXT,0x1800,0x53ac-0x1800,0x800,0x80000400
section __cstring,__TEXT,0x53ac,0x5d90-0x53ac,0x43ac,2
section __picsymbolstub4,__TEXT,0x5dc4,16,0x4dc4,8,0,16
segment __DATA,2,0x6000,4096,0x5000,4096,7,3
section __data,__DATA,0x6000,0x78,0x5000,0x200
section __const,__DATA,0x61f0,48,0x51f0,0x200
segment __OBJC,8,0x8000,4096,0x6000,4096,7,3
.macro obs name,va,n,type=0
section \name,__OBJC,\va,\n,\va-0x2000,0x10000000+\type
.endm
obs __cls_refs,0x8028,60,5
obs __message_refs,0x8124,sels_end-(image+0x6124),5
obs __inst_meth,0x8400,32
obs __meta_class,0x8500,48
obs __class,0x8530,48
obs __symbols,0x8560,16
obs __module_info,0x8570,16
obs __image_info,0x8580,8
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
library /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation,410<<16,150<<16
.long 2,24,symbols-image,20,strings-image,end-strings
.long 11,80,0,0,0,0,0,20,0,0,0,0,0,0,indirect-image,1,relocs-image,22,0,0
.long 5,84,1,17
.zero 60
.long 0x1800,0
commands_end:
.org 0x800
    ldr r0,[sp,#8]
    cmp r0,#0
    ldrbne r0,[r0]
    bl observer
    mov r4,#0x6000
    ldr pc,[r4]
.org 0x818
    ldr ip,[pc]               // objc_msgSend_stret: preserve r0 through r3
    ldr pc,[ip]
    .long 0x6034
.org 0x824
    ldr ip,[pc]               // NSStringFromSelector
    ldr pc,[ip]
    .long 0x6038
.org 0x840
observer: .incbin "files.text"
.org 0x427c
.incbin "files-methods.bin"
.org 0x43ac
root: .asciz "NSObject"
probe: .asciz "FilesProbe"
pool: .asciz "NSAutoreleasePool"
objtype: .asciz "@8@0:4"
booltype: .asciz "c8@0:4"
string: .asciz "NSString"
mutable: .asciz "NSMutableString"
.org 0x4400
.incbin "files.selectornames"
.org 0x4880
.incbin "files.rodata"
mutable_array: .asciz "NSMutableArray"
dictionary: .asciz "NSDictionary"
charset: .asciz "NSCharacterSet"
data_class: .asciz "NSData"
handle: .asciz "NSFileHandle"
process: .asciz "NSProcessInfo"
.org 0x4ae8
.incbin "files-strings.bin"
.org 0x4dc4
.incbin "files-stub.bin"
.org 0x5000
.long 0,0,0,0,0,0,0,0
.org 0x5074
.long 0
.org 0x51f0
.incbin "files-literals.bin"
.org 0x6028
.long pool+0x1000,probe+0x1000
.incbin "files-refs.bin"
.long string+0x1000,mutable+0x1000,charset+0x1000
.long data_class+0x1000,handle+0x1000,process+0x1000
.long mutable_array+0x1000,dictionary+0x1000
.org 0x6124
.incbin "files-sels.bin"
.incbin "files.selectors"
sels_end:
.org 0x6400
.long 0,2,0x5d10,booltype+0x1000,0x527c,0x5d20,objtype+0x1000,0x5318
.org 0x6500
.long root+0x1000,root+0x1000,probe+0x1000,0,2,48,0,0,0,0,0,0
.long 0x8500,root+0x1000,probe+0x1000,0,1,4,0,0x8400,0,0,0,0
.long 0,0,1,0x8530,7,16,probe+0x1000,0x8560,0,0
.org 0x7000
symbols:
.macro sym str,owner
.long \str-strings,(\owner<<24)+1,0
.endm
sym raw,2
sym send,1
sym bundle,3
sym manager,3
sym unarch,3
sym dict,4
sym arch,3
sym string_dep,3
sym mutable_dep,3
sym charset_dep,3
sym data_dep,3
sym handle_dep,3
sym literal,4
sym fork_fn,2
sym wait_fn,2
sym stret,1
sym selector_string,3
sym process_dep,3
sym array_dep,4
sym dict_dep,4
relocs: .long 0x6000,0x0c000000,0x6074,0x0c000001
.irp i,2,3,4,5,6,7,8,9,10,11
.long 0x6000+4*(\i-1),0x0c000000+\i
.endr
.long 0x61f0,0x0c00000c,0x6200,0x0c00000c,0x6210,0x0c00000c
.long 0x602c,0x0c00000d,0x6030,0x0c00000e,0x6034,0x0c00000f
.long 0x6038,0x0c000010,0x603c,0x0c000011
.long 0x6040,0x0c000012,0x6044,0x0c000013
indirect: .long 1
strings: .byte 0
raw: .asciz "__exit"
fork_fn: .asciz "_fork"
wait_fn: .asciz "_wait"
send: .asciz "_objc_msgSend"
stret: .asciz "_objc_msgSend_stret"
selector_string: .asciz "_NSStringFromSelector"
bundle: .asciz ".objc_class_name_NSBundle"
manager: .asciz ".objc_class_name_NSFileManager"
unarch: .asciz ".objc_class_name_NSKeyedUnarchiver"
dict: .asciz ".objc_class_name_NSMutableDictionary"
arch: .asciz ".objc_class_name_NSKeyedArchiver"
string_dep: .asciz ".objc_class_name_NSString"
mutable_dep: .asciz ".objc_class_name_NSMutableString"
charset_dep: .asciz ".objc_class_name_NSCharacterSet"
data_dep: .asciz ".objc_class_name_NSData"
handle_dep: .asciz ".objc_class_name_NSFileHandle"
process_dep: .asciz ".objc_class_name_NSProcessInfo"
array_dep: .asciz ".objc_class_name_NSMutableArray"
dict_dep: .asciz ".objc_class_name_NSDictionary"
literal: .asciz "___CFConstantStringClassReference"
end:
