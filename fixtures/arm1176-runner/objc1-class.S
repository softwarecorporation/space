.syntax unified
.arm
.text
#include "macho-macros.inc"
image:
.long 0xfeedface,12,6,2,11+foundation_cmd+uikit_cmd+gs_cmd+dep_cmd,cmd_end-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,3,0x1000,0x5000,0,0x5000,7,5
section __text,__TEXT,0x2400,text_end-entry,0x1400,0x80000400
#ifdef ARRAY_SDK
section __cstring,__TEXT,0x544c,strings_end-button_bytes,0x444c,2
#else
section __cstring,__TEXT,0x5500,strings_end-names,0x4500,2
#endif
#ifdef LAUNCH_CLIENT
section __picsymbolstub4,__TEXT,0x5db4,32,0x4db4,8,0,16
segment __DATA,1,0x6000,4096,0x5000,4096,7,3
section __nl_symbol_ptr,__DATA,0x6070,4*imports,0x5070,6,2
#else
section __picsymbolstub4,__TEXT,0x5dc4,16,0x4dc4,8,0,16
#ifdef SEAT_CLIENT
segment __DATA,1,0x6000,4096,0x5000,4096,7,3
section __nl_symbol_ptr,__DATA,0x6074,16,0x5074,6,1
#else
#ifdef ARRAY_SDK
segment __DATA,4,0x6000,4096,0x5000,4096,7,3
section __data,__DATA,0x6004,8,0x5004,0x200
#else
segment __DATA,(2+pool_deps),0x6000,4096,0x5000,4096,7,3
#ifdef THREAD_IMP
section __data,__DATA,0x6004,32,0x5004,0x200 // dependency followed by seven shared words
#elif defined(PLIST_SDK)
section __data,__DATA,0x6004,8,0x5004,0x200
#elif defined(POOL_SDK)
section __data,__DATA,0x6004,4,0x5004,0x200
#endif
#endif
section __la_symbol_ptr,__DATA,0x6074,4,0x5074,7,1
section __nl_symbol_ptr,__DATA,0x6078,4*(imports-1),0x5078,6,2
#ifdef ARRAY_SDK
section __const,__DATA,0x6150,64,0x5150,0x200
#endif
#endif
#endif
segment __OBJC,(7+local_methods),0x8000,4096,0x6000,4096,7,3
.macro obsec name, begin, end, typ=0
section \name,__OBJC,0x8000+\begin-refs,\end-\begin,0x6000+\begin-refs,0x10000000+\typ
.endm
obsec __cls_refs,refs,refs_end,5
obsec __message_refs,sels,sels_end,5
obsec __class,cls,meta
obsec __meta_class,meta,methods
#if defined(UIKIT_CLIENT) || defined(SHELL_SIZE)
#ifdef SEAT_CLIENT
.set local_methods,1
obsec __inst_meth,methods,ivars
#else
.set local_methods,2
obsec __inst_meth,methods,ivars
obsec __instance_vars,ivars,syms
#endif
#elif defined(LOUPE_OVERRIDE) || defined(THREAD_IMP)
.set local_methods,1
obsec __inst_meth,methods,syms
#elif !defined(FOUNDATION_CLIENT)
.set local_methods,1
obsec __cls_meth,methods,syms
#else
.set local_methods,0
#endif
obsec __symbols,syms,mods
obsec __module_info,mods,info
obsec __image_info,info,info_end
segment __LINKEDIT,0,0x9000,4096,0x7000,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
.macro library path, current=0x10000, compat=0x10000, stamp=0
1: .long 12,2f-1b,24,\stamp,\current,\compat
.asciz "\path"
.zero (1b-.) & 3
2:
.endm
library /usr/lib/libobjc.A.dylib
library /usr/lib/libSystem.B.dylib
#if defined(UIKIT_CLIENT) && !defined(ABSENT_UIKIT)
.set uikit_cmd,1
library /System/Library/Frameworks/UIKit.framework/UIKit,229<<16,1<<16
#else
.set uikit_cmd,0
#endif
#if defined(FOUNDATION_CLIENT) && !defined(ABSENT_FOUNDATION)
.set foundation_cmd,1
library /System/Library/Frameworks/Foundation.framework/Foundation,610<<16,300<<16
#else
.set foundation_cmd,0
#endif
#ifdef EVENT_CLIENT
.set gs_cmd,1
library /System/Library/Frameworks/GraphicsServices.framework/GraphicsServices,14<<16,1<<16
#else
.set gs_cmd,0
#endif
#ifdef QUEUE_SDK
// Preserve Chess's Celestial ordinal 8 without loading UIKit.
.set dep_cmd,5
library /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation,410<<16,150<<16,1192063256
library /System/Library/Frameworks/CoreGraphics.framework/CoreGraphics,257<<16,64<<16,1192063463
library /System/Library/Frameworks/GraphicsServices.framework/GraphicsServices,14<<16,1<<16,1192063591
library /usr/local/arm-apple-darwin/lib/libgcc_s.1.dylib,1<<16,1<<16,1197381907
library /System/Library/Frameworks/Celestial.framework/Celestial,1<<16,1<<16,1192063670
#elif defined(DEP_CLASS) && !defined(THREAD_IMP)
.set dep_cmd,1
#ifdef DEP_CF
library /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation,410<<16,150<<16
#else
library /System/Library/Frameworks/UIKit.framework/UIKit,229<<16,1<<16
#endif
#else
.set dep_cmd,0
#endif
#ifdef LAUNCH_CLIENT
#ifdef EVENT_CLIENT
.set imports,9
#else
.set imports,13
#endif
.set extra_stub,1
#elif defined(SEAT_CLIENT)
.set imports,4
#elif defined(PIPE_READER)
.set imports,10
#elif defined(PROGRESS_SDK)
.set imports,3
#else
.set imports,2
#endif
#ifndef LAUNCH_CLIENT
.set extra_stub,0
#endif
#ifdef POOL_SDK
.set pool_deps,1
.set reloc_off,pool_reloc-image
#else
.set pool_deps,0
.set reloc_off,0
#endif
#ifdef ARRAY_SDK
.set extra_names,2
.set extra_relocs,5
#elif defined(PLIST_SDK)
.set extra_names,1
.set extra_relocs,1
#else
.set extra_names,0
.set extra_relocs,0
#endif
.long 2,24,symbols-image,imports+pool_deps+extra_names,strings-image,end-strings
.long 11,80,0,0,0,0,0,imports+pool_deps+extra_names,0,0,0,0,0,0,indirect-image,imports+1+extra_stub,reloc_off,pool_deps+extra_relocs,0,0
.long 5,84,1,17
.zero 60
.long 0x2400,0
cmd_end:
.org 0x1400
entry:
#ifdef FOUNDATION_CLIENT
#ifdef UIKIT_CLIENT
    ldr r0,[sp]
    add r1,sp,#4
#endif
#ifdef LAUNCH_CLIENT
    bl prefix
    b done
#else
    b prefix
#endif
.org 0x1534
prefix: .incbin "pool-prefix.bin"
#else
    mov r7,sp
    sub sp,sp,#32
    b callsite
implementation:
.incbin "class-imp.text"
#endif
.org 0x1580
callsite:
    .incbin "send.bin"         // 0x2580..0x259b, through mov r2,r0
#ifdef UIKIT_CLIENT
    .incbin "argv-restore.bin" // through 0x25a3. Observer, not UIApplicationMain, receives r0..r2.
#endif
#ifdef LAUNCH_CLIENT
    .incbin "launch-call-return.bin"
#else
    b observe
#endif
#ifdef FOUNDATION_CLIENT
.org 0x15c8
.incbin "pool-literals.bin"
#endif
.org 0x15d4
.incbin "literals.bin"
observe:
#ifdef FOUNDATION_CLIENT
#ifndef UIKIT_CLIENT
    ldr r0,=0x8000+child-refs
    ldr r1,[r7,#-32]           // actual pool from the release's init send
#ifdef POOL_SDK
    ldr r2,=0x6004             // __data dependency; separate from __cls_refs
#ifdef DEP_CLASS
    ldr ip,=0x5500+depclass-names
#else
    ldr ip,=0x5500+rootname-names
#endif
    str ip,[sp,#4]             // expected name, independent of connected receiver
#endif
#endif
    ldr r3,=0x8000             // class-reference slots
    ldr ip,mode
    str ip,[sp]
    bl observer
#else
    ldr r3,=0x8000+child-refs
    cmp r2,r3                  // result is the class, not its name or metaclass
    movne r0,#1
    bne done
    ldr r4,[r2]
    ldr r5,[r4,#4]
    ldr r6,[r2,#4]
    ldr r1,[r6]
    cmp r5,r1                  // child's meta.super == root.isa
    ldreq r1,[r5]
    cmpeq r1,r5                // root metaclass is its own isa
    ldreq r1,[r5,#4]
    cmpeq r1,r6                // root metaclass.super == root class
    moveq r0,#93
    movne r0,#2
#endif
done:
    ldr ip,=0x6078
    ldr pc,[ip]
.ltorg
#ifdef FOUNDATION_CLIENT
#ifdef LOUPE_OVERRIDE
mode: .long 1
draw: .incbin "loupe-draw.bin"
#elif defined(SHELL_SIZE)
mode: .long 1
.org 0x1700
.incbin "shell-leaves.bin"
#else
mode: .long 0
#endif
#ifdef ARRAY_SDK
// Only the argument setup and send are original. Return before UIAlertSheet.
.org 0x1aa8
original_pair: push {r5,lr}
    sub sp,sp,#8
.incbin "array-pair.bin"
    add sp,sp,#8
    pop {r5,pc}
.org 0x1b58
original_one: push {r5,lr}
.incbin "array-one.bin"
    pop {r5,pc}
.org 0x1c0c
.incbin "array-pair-lit.bin"
.org 0x1c34
.incbin "array-one-lit.bin"
.org 0x2200
#elif defined(UIKIT_CLIENT)
.org 0x1d44
will_terminate: .incbin "will-terminate.bin"
save_probe:
    str r0,[r0,#4]             // fixture observer records the actual receiver
    bx lr
.org 0x2200
#else
#ifdef PROGRESS_SDK
.org 0x17f0
    ldr ip,[pc]               // objc_msgSend_stret: preserve r0 through r3
    ldr pc,[ip]
    .long 0x607c
#endif
.org 0x1800
#endif
observer: .incbin "observer.bin"
#endif
text_end:
#ifdef ARRAY_SDK
.org 0x444c
button_bytes: .incbin "array-strings.bin"
#endif
.org 0x4500
names:
#ifdef FOUNDATION_CLIENT
rootname: .asciz "NSObject"
#ifdef DEP_CLASS
depclass: .asciz DEP_CLASS
#ifdef LOUPE_OVERRIDE
drawname: .asciz "drawRect:"
drawtype: .asciz "v24@0:4{CGRect={CGPoint=ff}{CGSize=ff}}8"
#elif defined(THREAD_IMP)
workname: .asciz "work:"
worktype: .asciz "v12@0:4@8"
#endif
#ifdef ARRAY_SDK
mutablename: .asciz "NSMutableArray"
#elif defined(PLIST_SDK)
serializername: .asciz "NSPropertyListSerialization"
stringname: .asciz "NSString"
#elif defined(TEXT_VIEW)
mutablename: .asciz "NSMutableString"
#elif defined(KEYBOARD_VIEW)
implname: .asciz "UIKeyboardImpl"
#elif defined(ANIMATOR)
animatorname: .asciz "UIAnimator"
#elif defined(CONTROLLER_SDK)
itemname: .asciz "AVItem"
#elif defined(FILE_IMAGE) || defined(ITEM_SDK)
bundlename: .asciz "NSBundle"
stringname: .asciz "NSString"
#ifdef ITEM_SDK
queuename: .asciz "AVQueue"
#else
imagename: .asciz "UIImageView"
#endif
#endif
#endif
poolname: .asciz "NSAutoreleasePool"
allocname: .asciz "alloc"
initname: .asciz "init"
#ifdef UIKIT_CLIENT
appname: .asciz "UIApplication"
respondername: .asciz "UIResponder"
probename: .asciz "SaveProbe"
#ifdef SEAT_CLIENT
windowname: .asciz "UIWindow"
hardwarename: .asciz "UIHardware"
#ifdef LAUNCH_CLIENT
launchname: .asciz "applicationDidFinishLaunching:"
eventname: .asciz "handleEvent:"
argsname: .asciz "_initWithArgc:argv:"
argstype: .asciz "@16@0:4i8^^c12"
launchtype: .asciz "v12@0:4@8"
eventtype: .asciz "c12@0:4^v8"
#else
eventname: .asciz "spaceSeatFrame:"
eventtype: .asciz "i12@0:4^v8"
#endif
#endif
terminatename: .asciz "applicationWillTerminate"
savename: .asciz "save"
voidtype: .asciz "v8@0:4"
#endif
#else
rootname: .asciz "CheckRoot"
#endif
childname: .asciz "CheckChild"
selector: .asciz "class"
types: .asciz "#8@0:4"
external: .asciz "UnavailableParent"
empty: .byte 0
#ifdef UIKIT_CLIENT
.org 0x46f8
.incbin "ivar-strings.bin"
#endif
#ifdef POOL_SDK
.org 0x4600
.incbin "sdk-strings.bin"
#endif
#ifdef FILE_IMAGE
.org 0x4a00
.incbin "image-names.bin"
#endif
#ifdef PIPE_READER
.org 0x4a00
.incbin "reader-args.bin"
#endif
#ifdef ITEM_SDK
.org 0x4a00
.incbin "item-names.bin"
#endif
#ifdef PLIST_SDK
.org 0x4a00
.incbin "plist-names.bin"
#endif
#ifdef SHELL_SIZE
.org 0x4a00
.incbin "shell-strings.bin"
#endif
strings_end:
#ifdef LAUNCH_CLIENT
.org 0x4db4
.incbin "launch-stub.bin"
#endif
.org 0x4dc4
.incbin "stub.bin"
.org 0x5074
.long 0,0
#ifdef ARRAY_SDK
.org 0x5150
.incbin "array-descriptors.bin"
#endif
.org 0x6000
.macro str name
.long 0x5500+\name-names
.endm
#ifdef FOUNDATION_CLIENT
refs: str poolname
str childname
#ifdef DEP_CLASS
str depclass
#if defined(ARRAY_SDK) || defined(TEXT_VIEW)
str mutablename
#elif defined(PLIST_SDK)
str serializername
str stringname
#elif defined(KEYBOARD_VIEW)
str implname
#elif defined(ANIMATOR)
str animatorname
#elif defined(CONTROLLER_SDK)
str itemname
#elif defined(FILE_IMAGE) || defined(ITEM_SDK)
str bundlename
str stringname
#ifdef ITEM_SDK
str queuename
#else
str imagename
#endif
#endif
#else
str rootname
#endif
#ifdef UIKIT_CLIENT
str appname
str respondername
str probename
#ifdef SEAT_CLIENT
str windowname
str hardwarename
#endif
#endif
refs_end:
.org 0x6044
sels: str allocname
str initname
str selector
#ifdef UIKIT_CLIENT
.rept (0x80ac-0x8050)/4
str selector
.endr
str savename
#endif
#ifdef POOL_SDK
.incbin "sdk-selectors.bin"     // __message_refs generated by the SDK compiler
#endif
sels_end:
#ifdef SHIFT_CLASS
.space 48
#endif
#ifdef UIKIT_CLIENT
cls: child: .long 0x8000+meta-refs
str appname
str childname
#ifdef SEAT_CLIENT
#ifdef LAUNCH_CLIENT
.long 0,1,28,0,0x8000+methods-refs,0,0,0,0
#else
.long 0,1,12,0,0x8000+methods-refs,0,0,0,0
#endif
#else
.long 0,1,28,0x8000+ivars-refs,0x8000+methods-refs,0,0,0,0
#endif
probe: .long 0x8000+meta-refs+48
str rootname
str probename
.long 0,1,8,0,0x8000+probe_methods-refs,0,0,0,0
meta: str rootname
str appname
str childname
.long 0,2,48,0,0,0,0,0,0
str rootname
str rootname
str probename
.long 0,2,48,0,0,0,0,0,0
methods: .long 0,(probe_methods-methods-8)/12
#ifdef SEAT_CLIENT
#ifdef LAUNCH_CLIENT
str launchname
str launchtype
.long LAUNCH_IMP
str argsname
str argstype
.long ARGS_IMP
str terminatename
str voidtype
.long TERM_IMP
#endif
str eventname
str eventtype
.long SEAT_IMP
#else
str terminatename
str voidtype
.long 0x2400+will_terminate-entry
#endif
probe_methods: .long 0,1
str savename
str voidtype
.long 0x2400+save_probe-entry
ivars: .incbin "app-ivars.bin"
syms: .long 0,0,2,0x8000+child-refs,0x8000+probe-refs
#elif defined(SHELL_SIZE)
cls: child: .long 0x8000+meta-refs
str depclass
str childname
.long 0,1,SHELL_SIZE,0x8000+ivars-refs,0x8000+methods-refs,0,0,0,0
meta: str rootname
str depclass
str childname
.long 0,2,48,0,0,0,0,0,0
methods: .incbin "shell-methods.bin"
ivars: .incbin "shell-ivars.bin"
syms: .long 0,0,1,0x8000+child-refs
#elif defined(LOUPE_OVERRIDE)
// Isolate the original category IMP as a subclass override, not a category loader.
cls: child: .long 0x8000+meta-refs
str depclass
str childname
.long 0,1,300,0,0x8000+methods-refs,0,0,0,0
meta: str rootname
str depclass
str childname
.long 0,2,48,0,0,0,0,0,0
methods: .long 0,1
str drawname
str drawtype
.long 0x2400+draw-entry
syms: .long 0,0,1,0x8000+child-refs
#else
cls: child: .long 0x8000+meta-refs
str rootname
str childname
#ifdef THREAD_IMP
.long 0,1,8,0,0x8000+methods-refs,0,0,0,0
#else
.long 0,1,8,0,0,0,0,0,0
#endif
meta: str rootname
str rootname
str childname
.long 0,2,48,0,0,0,0,0,0
methods:
#ifdef THREAD_IMP
.long 0,1
str workname
str worktype
.long THREAD_IMP
#endif
syms: .long 0,0,1,0x8000+child-refs
#endif
#else
refs: str rootname
str childname
refs_end:
.org 0x604c
sels: str selector
sels_end:
cls: .long 0x8000+meta-refs,0
str rootname
.long 0,1,4,0,0,0,0,0,0
child: .long 0x8000+meta-refs+48
str rootname
str childname
.long 0,1,4,0,0,0,0,0,0
meta: str rootname
.long 0
str rootname
.long 0,2,48,0,0x8000+methods-refs,0,0,0,0
str rootname
str rootname
str childname
.long 0,2,48,0,0,0,0,0,0
methods: .long 0,1
str selector
str types
.long 0x2400+implementation-entry
syms: .long 0,0,2,0x8000+cls-refs,0x8000+child-refs
#endif
mods: .long 7,16
str empty
.long 0x8000+syms-refs
info: .long 0,0
info_end:
.org 0x7000
symbols: .long sendname-strings,0x01010001,0
.long exitname-strings,0x02000001,0
#ifdef POOL_SDK
pool_symbol: .long dependency_name-strings,((2+foundation_cmd+dep_cmd)<<24)|1,0
#ifdef PIPE_READER
.irp fn,pipe,fork,dup2,close,execve,read,write,waitpid
.long \fn\()name-strings,0x02000001,0
.endr
#endif
#ifdef PROGRESS_SDK
.long stretname-strings,0x01000001,0
#endif
#ifdef ARRAY_SDK
.long mutable_dep-strings,0x04000001,0,literal_dep-strings,0x04000001,0
#elif defined(PLIST_SDK)
.long serializer_dep-strings,0x03000001,0
#endif
pool_reloc: .long 0x6004,0x0c000002
#if defined(ARRAY_SDK) || defined(PLIST_SDK)
.long 0x6008,0x0c000003
#endif
#ifdef ARRAY_SDK
.long 0x6150,0x0c000004,0x6160,0x0c000004,0x6170,0x0c000004,0x6180,0x0c000004
#endif
#endif
#ifdef SEAT_CLIENT
.long stretname-strings,0x01000001,0, putname-strings,0x02000001,0
#endif
#ifdef LAUNCH_CLIENT
.long mainname-strings,0x03000001,0, globalname-strings,0x03000001,0
.long supername-strings,0x01000001,0, atname-strings,0x02000001,0
#ifdef EVENT_CLIENT
.long locationname-strings,0x05000001,0
#else
.irp fn,forkpty,read,write,close,wait
.long \fn\()name-strings,0x02000001,0
.endr
#endif
indirect: .long 4,0,4,0,1,2,3,5,6,7
#ifdef EVENT_CLIENT
.long 8
#else
.long 8,9,10,11,12
#endif
#else
indirect: .long 0,0,1
#ifdef SEAT_CLIENT
.long 2,3
#elif defined(PIPE_READER)
.long 3,4,5,6,7,8,9,10
#elif defined(PROGRESS_SDK)
.long 3
#endif
#endif
strings: .byte 0
sendname: .asciz "_objc_msgSend"
exitname: .asciz "__exit"
#ifdef ARRAY_SDK
mutable_dep: .asciz ".objc_class_name_NSMutableArray"
literal_dep: .asciz "___CFConstantStringClassReference"
#elif defined(PLIST_SDK)
serializer_dep: .asciz ".objc_class_name_NSPropertyListSerialization"
#endif
#ifdef POOL_SDK
#ifdef DEP_CLASS
dependency_name: .ascii ".objc_class_name_"
.asciz DEP_CLASS
#else
dependency_name: .asciz ".objc_class_name_NSAutoreleasePool"
#endif
#endif
#if defined(SEAT_CLIENT) || defined(PROGRESS_SDK)
stretname: .asciz "_objc_msgSend_stret"
#endif
#ifdef SEAT_CLIENT
putname: .asciz "_putchar"
#endif
#ifdef LAUNCH_CLIENT
mainname: .asciz "_UIApplicationMain"
globalname: .asciz "_UIApp"
supername: .asciz "_objc_msgSendSuper"
atname: .asciz "_atexit"
#endif
#ifdef EVENT_CLIENT
locationname: .asciz "_GSEventGetLocationInWindow"
#elif defined(PIPE_READER)
.irp fn,pipe,fork,dup2,close,execve,read,write,waitpid
\fn\()name: .asciz "_\fn"
.endr
#elif defined(LAUNCH_CLIENT)
.irp fn,forkpty,read,write,close,wait
\fn\()name: .asciz "_\fn"
.endr
#endif
end:
