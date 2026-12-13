.syntax unified
.arm
.text
#include "macho-macros.inc"
image:
.long 0xfeedface,12,6,2,9,entry-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,1,0x1000,12288,0,12288,7,5
section __text,__TEXT,0x1000+entry-image,text_end-entry,entry-image,0x80000400
segment __DATA,2,0x4000,4096,12288,4096,7,3
section __nl_symbol_ptr,__DATA,0x4000,76,12288,6
section __data,__DATA,0x40a0,data_end-data_start,0x30a0,0
segment __LINKEDIT,0,0x5000,4096,16384,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
dylib:
.long 12,symcmd-dylib,24,1180124525,0x5e0000,0x10000
.asciz "/usr/lib/libSystem.B.dylib"
.balign 4
symcmd:
.long 2,24,symbols-image,19,strings-image,end-strings
.long 11,80,0,0,0,0,0,19,0,0,0,0,0,0,indirect-image,19,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x1000+entry-image,0
entry:
    ldr r0,[sp]
    add r1,sp,#4
    adr r2,entry
    adr r3,on_child
    bl check
    mov r1,#0x4000
    ldr pc,[r1]
on_child:
    push {r4,lr}
    mov r4,#0x4000
    str r0,[r4,#0xa0]
    add r0,r4,#0xa4
    ldr ip,[r4,#32]
    blx ip
    str r0,[r4,#0xa8]
    pop {r4,pc}
check:
.incbin "pipe-client.text"
text_end:
.org 12288
.org 0x30a0
data_start:
.zero 12
.ascii "echo   "
.ascii "\r\nfoo\nexit 43\n"
.ascii "\r\n$ foo: not found\r\n$ "
.ascii "stty size\n7 1024\r\n$ "
data_end:
.org 16384
symbols:
.irp name,raw,pipe,read,write,close,err,fcntl,fork,wait,signal,pty,ioctl,report,exec,stat,dup,waitpid,execve,kill
    .long \name-strings,0x01000001,0
.endr
indirect: .long 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18
strings: .byte 0
raw: .asciz "__exit"
pipe: .asciz "_pipe"
read: .asciz "_read"
write: .asciz "_write"
close: .asciz "_close"
err: .asciz "_errno"
fcntl: .asciz "_fcntl"
fork: .asciz "_fork"
wait: .asciz "_wait"
signal: .asciz "_signal"
pty: .asciz "_forkpty"
ioctl: .asciz "_ioctl"
report: .asciz "_perror"
exec: .asciz "_execlp"
stat: .asciz "_stat"
dup: .asciz "_dup2"
waitpid: .asciz "_waitpid"
execve: .asciz "_execve"
kill: .asciz "_kill"
end:
