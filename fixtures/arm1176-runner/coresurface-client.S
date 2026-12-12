.syntax unified
.arm
.text
#include "macho-macros.inc"
#ifdef IMAGE_VIEW
.set ui,1
#else
.set ui,0
#endif
image: .long 0xfeedface,12,6,2,14+ui,endcmds-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,2,0x1000,0x4000,0,0x4000,7,5
section __text,__TEXT,0x2400,names-entry,0x1400,0x80000400
section __cstring,__TEXT,0x4000,endnames-names,0x3000,2
segment __DATA,1,0x6000,4096,0x4000,4096,7,3
section __nl_symbol_ptr,__DATA,0x6000,20*4,0x4000,6
.set sections,6+ui
segment __OBJC,sections,0x8000,4096,0x5000,4096,7,3
.macro ob name,va,n,type=0
section \name,__OBJC,\va,\n,\va-0x3000,0x10000000+\type
.endm
ob __cls_refs,0x8000,12+12*ui,5
ob __meta_class,0x8020,48
ob __class,0x8050,48
ob __symbols,0x8080,16
ob __module_info,0x8090,16
ob __image_info,0x80a0,8
#ifdef IMAGE_VIEW
ob __inst_meth,0x80a8,32
#endif
segment __LINKEDIT,0,0x9000,4096,0x6000,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
.macro library path,version,stamp=0
1: .long 12,2f-1b,24,\stamp,\version,\version
.asciz "\path"
.zero (1b-.) & 3
2:
.endm
library /usr/lib/libSystem.B.dylib,65536
library /usr/lib/libobjc.A.dylib,65536
library /System/Library/Frameworks/Foundation.framework/Foundation,300<<16
library /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation,150<<16
library /System/Library/Frameworks/CoreSurface.framework/CoreSurface,65536,1180212669
#ifdef IMAGE_VIEW
library /System/Library/Frameworks/UIKit.framework/UIKit,65536
#endif
.long 2,24,symbols-image,20,strings-image,end-strings
.long 11,80,0,0,0,0,0,20,0,0,0,0,0,0,indirect-image,20,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x2400,0
endcmds:
.org 0x1400
entry: ldr r0,[sp,#8]
    cmp r0,#0
    ldrbne r0,[r0]
    bl observer
    mov r1,#0x6000
    ldr pc,[r1]
#ifdef IMAGE_VIEW
// SurfaceProbe borrows the guest buffer and reports its SDK CGSize by value.
surface: ldr r0,[r0,#4]
    bx lr
size: ldr r2,[r1,#8]
    ldr r3,[r1,#12]
    stm r0,{r2,r3}
    bx lr
#endif
.org 0x1500
observer: .incbin "observer.bin"
.org 0x3000
names:
obj: .asciz "NSObject"
probe: .asciz "SurfaceProbe"
pool: .asciz "NSAutoreleasePool"
dict: .asciz "NSMutableDictionary"
num: .asciz "NSNumber"
#ifdef IMAGE_VIEW
view: .asciz "UIImageView"
control: .asciz "UIControl"
surface_name: .asciz "coreSurfaceBuffer"
surface_type: .asciz "^{__CoreSurfaceBuffer=}8@0:4"
size_name: .asciz "size"
size_type: .asciz "{CGSize=ff}8@0:4"
#endif
endnames:
.org 0x5000
.long pool+0x1000,dict+0x1000,num+0x1000
#ifdef IMAGE_VIEW
.long view+0x1000,control+0x1000,probe+0x1000
#endif
.org 0x5020
.long obj+0x1000,obj+0x1000,probe+0x1000,0,2,48,0,0,0,0,0,0
.long 0x8020,obj+0x1000,probe+0x1000,0,1,4+12*ui,0,0x80a8*ui,0,0,0,0
.long 0,0,1,0x8050,7,16,probe+0x1000,0x8080,0,0
#ifdef IMAGE_VIEW
.long 0,2,surface_name+0x1000,surface_type+0x1000,surface+0x1000
.long size_name+0x1000,size_type+0x1000,size+0x1000
#endif
.org 0x6000
symbols:
.macro table row
\row __exit,1
\row _objc_msgSend,2
.irp call,Create,GetWidth,GetHeight,GetBytesPerRow,GetPixelFormatType,GetAllocSize,GetBaseAddress,Lock,Unlock
\row _CoreSurfaceBuffer\call,5
.endr
.irp key,Width,Height,Pitch,PixelFormat,AllocSize,Global,MemoryRegion
\row _kCoreSurfaceBuffer\key,5
.endr
\row _CFRetain,4
\row _CFRelease,4
.endm
.macro nlist name,owner
.long \name-strings,(\owner<<24)+1,0
.endm
table nlist
indirect: .long 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19
strings: .byte 0
.macro string name,owner
\name: .asciz "\name"
.endm
table string
end:
