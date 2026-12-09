.syntax unified
.arm
.text
#include "macho-macros.inc"
#ifdef PORT_CLIENT
.set count,19
#elif defined(REQUIRE_MACH_INIT)
.set count,6
#else
.set count,5
#endif
image:
.long 0xfeedface,12,6,2,9,entry-commands,0x85
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,1,0x1000,4096,0,4096,7,5
section __text,__TEXT,0x1000+entry-image,text_end-entry,entry-image,0x80000400
segment __DATA,2,0x2000,8192,4096,4096,7,3
section __nl_symbol_ptr,__DATA,0x2000,count*4,4096,6
section __bss,__DATA,0x3000,4096,0,1
segment __LINKEDIT,0,0x4000,4096,8192,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
dylib:
.long 12,symcmd-dylib,24,0,0x10000,0x10000
.asciz "/usr/lib/libSystem.B.dylib"
.balign 4
symcmd:
.long 2,24,symbols-image,count,strings-image,end-strings
.long 11,80,0,0,0,0,0,count,0,0,0,0,0,0,indirect-image,count,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x1000+entry-image,0
entry:
    mov r0,#0x2000
    mov r1,#0x3000
    ldr r2,[sp]
    add r3,sp,#4
    bl check
    mov ip,#0x2000
    ldr pc,[ip]
check:
.incbin "mach-page-client.text"
text_end:
.org 4096
.zero 4*count
.org 8192
symbols:
.macro undef str
    .long \str-strings
    .byte 1,0,0,1
    .long 0
.endm
undef raw
undef query
undef size_name
undef mask
undef shift
#ifdef PORT_CLIENT
undef task_cache
undef task_trap
undef host
undef host_trap
undef reply
undef cached
undef pid
undef rpc_page
undef drop
undef thread
undef thread_trap
undef right_type
undef get_special
undef set_special
#endif
#ifdef REQUIRE_MACH_INIT
undef init
#endif
indirect: .long 0,1,2,3,4
#ifdef PORT_CLIENT
.long 5,6,7,8,9,10,11,12,13,14,15,16,17,18
#endif
#ifdef REQUIRE_MACH_INIT
.long 5
#endif
strings: .byte 0
raw: .asciz "__exit"
query: .asciz "_host_page_size"
size_name: .asciz "_vm_page_size"
mask: .asciz "_vm_page_mask"
shift: .asciz "_vm_page_shift"
#ifdef PORT_CLIENT
task_cache: .asciz "_mach_task_self_"
task_trap: .asciz "_task_self_trap"
host: .asciz "_mach_host_self"
host_trap: .asciz "_host_self_trap"
reply: .asciz "_mach_reply_port"
cached: .asciz "_mig_get_reply_port"
pid: .asciz "_pid_for_task"
rpc_page: .asciz "__host_page_size"
drop: .asciz "_mach_port_deallocate"
thread: .asciz "_mach_thread_self"
thread_trap: .asciz "_thread_self_trap"
right_type: .asciz "_mach_port_type"
get_special: .asciz "_task_get_special_port"
set_special: .asciz "_task_set_special_port"
#endif
#ifdef REQUIRE_MACH_INIT
init: .asciz "_mach_init_routine"
#endif
end:
