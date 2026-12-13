/* Separate guest. The UIKit class references and initApplication IMP are
 * original. The application, board and delegate are probes; the two titles
 * have the release's bytes and import their class from CoreFoundation. */
.syntax unified
.arm
.text
#include "macho-macros.inc"
image: .long 0xfeedface,12,6,2,14,cmd_end-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,3,0x1000,0x5000,0,0x5000,7,5
section __text,__TEXT,0x2400,text_end-entry,0x1400,0x80000400
section __cstring,__TEXT,0x53ac,names_end-names,0x43ac,2
section __picsymbolstub4,__TEXT,0x5db4,48,0x4db4,8,0,16
segment __DATA,2,0x6000,4096,0x5000,4096,7,3
section __nl_symbol_ptr,__DATA,0x6070,16,0x5070,6,3
section __const,__DATA,0x6100,144,0x5100,0x200
segment __OBJC,8,0x8000,4096,0x6000,4096,7,3
.macro ob name,begin,end,type=0
section \name,__OBJC,\begin+0x2000,\end-\begin,\begin,0x10000000+\type
.endm
ob __cls_refs,refs,refs_end,5
ob __message_refs,sels,sels_end,5
ob __class,cls,meta
ob __meta_class,meta,methods
ob __inst_meth,methods,syms
ob __symbols,syms,mods
ob __module_info,mods,info
ob __image_info,info,info_end
segment __LINKEDIT,0,0x9000,4096,0x7000,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
.macro library path,compat
1: .long 12,2f-1b,24,0,\compat,\compat
.asciz "\path"
.zero (1b-.) & 3
2:
.endm
library /usr/lib/libobjc.A.dylib,65536
library /usr/lib/libSystem.B.dylib,65536
library /System/Library/Frameworks/UIKit.framework/UIKit,65536
library /System/Library/Frameworks/Foundation.framework/Foundation,300<<16
library /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation,150<<16
.long 2,24,symbols-image,5,strings-image,end-strings
.long 11,80,0,0,0,0,0,5,0,0,0,0,0,0,indirect-image,7,relocs-image,9,0,0
.long 5,84,1,17
.zero 60
.long 0x2400,0
cmd_end:
.org 0x1400
entry: ldr r0,[sp]
add r1,sp,#4
ldr r2,=0x8004
ldr r2,[r2]
bl 1f
udf #0
1: ldr ip,=0x6070
ldr pc,[ip]
.ltorg
.org 0x15dc
.incbin "navigation-method.bin"
.org 0x1a48
.incbin "alert-methods.bin"
.org 0x2200
.incbin "observer.bin"
text_end:
.org 0x43ac
names: .incbin "board-strings.bin"
principal: .asciz "NavProbe"
board: .asciz "ContentProbe"
app: .asciz "UIApplication"
view: .asciz "UIView"
gear: .asciz "UIProgressIndicator"
item: .asciz "UINavigationItem"
column: .asciz "UITableColumn"
cell: .asciz "UISimpleTableCell"
table: .asciz "UITable"
field: .asciz "UITextField"
count_rows: .asciz "numberOfRowsInTable:"
provide: .asciz "table:cellForRow:column:"
rt: .asciz "i12@0:4@8"
ct: .asciz "@20@0:4@8i12i16"
root: .asciz "NSObject"
launch: .asciz "applicationDidFinishLaunching:"
action: .asciz "navigationBar:buttonClicked:"
draw: .asciz "drawRect:"
event: .asciz "handleEvent:"
callback: .asciz "alertSheet:buttonClicked:"
vt: .asciz "v8@0:4"
lt: .asciz "v12@0:4@8"
at: .asciz "v16@0:4@8i12"
dt: .asciz "v24@0:4{CGRect={CGPoint=ff}{CGSize=ff}}8"
et: .asciz "c12@0:4^v8"
names_end:
.org 0x4db4
.incbin "launch-stub.bin"
.incbin "stub.bin"
.incbin "work-area-stub.bin"
.org 0x5100
.incbin "navigation-titles.bin"
.org 0x6000
refs: .incbin "navigation-pool.bin"
.long principal+0x1000
.incbin "navigation-classes.bin"
.long board+0x1000
.incbin "alert-classes.bin"
.long gear+0x1000
.long item+0x1000
.long column+0x1000,cell+0x1000,table+0x1000
.long field+0x1000
refs_end:
.org 0x6044
sels: .incbin "navigation-sels.bin"
.incbin "alert-sels.bin"
sels_end:
.macro instance m,s,n,size,imp
.long \m+0x2000,\s+0x1000,\n+0x1000,0,1,\size,0,\imp+0x2000,0,0,0,0
.endm
.macro metaclass s,n
.long root+0x1000,\s+0x1000,\n+0x1000,0,2,48,0,0,0,0,0,0
.endm
cls: instance meta,app,principal,40,methods
bl: instance bm,view,board,28,bmethods
meta: metaclass app,principal
bm: metaclass view,board
methods: .long 0,7,launch+0x1000,lt+0x1000,LAUNCHED,action+0x1000,at+0x1000,CLICK,event+0x1000,et+0x1000,KEY
.long 0x5694,lt+0x1000,0x2a48,callback+0x1000,at+0x1000,0x2c44
.long count_rows+0x1000,rt+0x1000,ROWS,provide+0x1000,ct+0x1000,PROVIDE
bmethods: .long 0,3,draw+0x1000,dt+0x1000,DRAW,0x5644,vt+0x1000,NEW_GAME,callback+0x1000,at+0x1000,CHOSEN
syms: .long 0,0,2,cls+0x2000,bl+0x2000
mods: .long 7,16,principal+0x1000,syms+0x2000
info: .long 0,0
info_end:
.org 0x7000
symbols: .long a-strings,0x03000001,0,b-strings,0x01000001,0,c-strings,0x01000001,0,d-strings,0x02000001,0
.long lit-strings,0x05000001,0
relocs: .irp index,0,1,2,3,4,5,6,7,8
.long 0x6100+16*\index,0x0c000004
.endr
indirect: .long 0,1,2,0,1,2,3
strings: .byte 0
a: .asciz "_UIApplicationMain"
b: .asciz "_objc_msgSend"
c: .asciz "_objc_msgSend_stret"
d: .asciz "_putchar"
lit: .asciz "___CFConstantStringClassReference"
end:
