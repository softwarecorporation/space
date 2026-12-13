.syntax unified
.arm
.text
#include "macho-macros.inc"
image:
.long 0xfeedface,12,6,2,9,entry-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,1,0x1000,4096,0,4096,7,5
section __text,__TEXT,0x1000+entry-image,text_end-entry,entry-image,0x80000400
segment __DATA,1,0x2000,4096,4096,4096,7,3
section __nl_symbol_ptr,__DATA,0x2000,72,4096,6
segment __LINKEDIT,0,0x3000,4096,8192,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
dylib:
.long 12,symcmd-dylib,24,1180124525,0x5e0000,0x10000
.asciz "/usr/lib/libSystem.B.dylib"
.balign 4
symcmd:
.long 2,24,symbols-image,18,strings-image,end-strings
.long 11,80,0,0,0,0,0,18,0,0,0,0,0,0,indirect-image,18,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x1000+entry-image,0
entry:
    ldr r0,[sp]
    add r1,sp,#4
    bl check
    mov r1,#0x2000
    ldr pc,[r1]
check:
.incbin "stdio-client.text"
text_end:
.org 4096
.zero 72
.org 8192
symbols:
.irp name,raw,open,read,close,err,put,report,stat,fork,wait,print,files,format,flush,describe,abort,write,errptr
    .long \name-strings,0x01000001,0
.endr
indirect: .long 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17
strings: .byte 0
raw: .asciz "__exit"
open: .asciz "_fopen"
read: .asciz "_fread"
close: .asciz "_fclose"
err: .asciz "_errno"
put: .asciz "_putchar"
report: .asciz "_perror"
stat: .asciz "_stat"
fork: .asciz "_fork"
wait: .asciz "_wait"
print: .asciz "_printf"
files: .asciz "___sF"
format: .asciz "_fprintf"
flush: .asciz "_fflush"
describe: .asciz "_strerror"
abort: .asciz "_abort"
write: .asciz "_fwrite"
errptr: .asciz "___stderrp"
end:
