.syntax unified
.arm
.text
#include "macho-macros.inc"
#ifdef PORT_CLIENT
.set count,19
#elif defined(SEM_CLIENT)
.set count,15
#elif defined(CLOCK_CLIENT)
.set count,13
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
#ifdef CLOCK_CLIENT
    adr r1,clock_format
#elif defined(SEM_CLIENT)
    adr r1,sem_format
#else
    mov r1,#0x3000
#endif
    ldr r2,[sp]
    add r3,sp,#4
    bl check
    mov ip,#0x2000
    ldr pc,[ip]
#ifdef CLOCK_CLIENT
clock_format: .asciz "clock %u: %u %u -> %u %u\n"
.balign 4
#elif defined(SEM_CLIENT)
sem_format: .asciz "semaphore %u recycle %u\n"
.balign 4
#endif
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
#if defined(CLOCK_CLIENT) || defined(SEM_CLIENT)
undef task_cache
undef host
undef cached
undef right_type
undef drop
undef get_clock
#ifdef SEM_CLIENT
undef create
undef destroy
undef signal
undef wait
undef timed
undef allocate
undef print
undef get_special
#else
undef clock_time
undef print
undef sleep_fn
undef terminal_fn
undef wait_fn
undef close_fn
#endif
#else
undef query
undef size_name
undef mask
undef shift
#endif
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
#ifdef CLOCK_CLIENT
.long 5,6,7,8,9,10,11,12
#elif defined(SEM_CLIENT)
.long 5,6,7,8,9,10,11,12,13,14
#endif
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
#if defined(PORT_CLIENT) || defined(CLOCK_CLIENT) || defined(SEM_CLIENT)
task_cache: .asciz "_mach_task_self_"
host: .asciz "_mach_host_self"
cached: .asciz "_mig_get_reply_port"
right_type: .asciz "_mach_port_type"
drop: .asciz "_mach_port_deallocate"
#endif
#if defined(CLOCK_CLIENT) || defined(SEM_CLIENT)
get_clock: .asciz "_host_get_clock_service"
clock_time: .asciz "_clock_get_time"
print: .asciz "_printf"
#ifdef CLOCK_CLIENT
sleep_fn: .asciz "_sleep"
terminal_fn: .asciz "_forkpty"
wait_fn: .asciz "_wait"
close_fn: .asciz "_close"
#endif
#endif
#ifdef SEM_CLIENT
create: .asciz "_semaphore_create"
destroy: .asciz "_semaphore_destroy"
signal: .asciz "_semaphore_signal"
wait: .asciz "_semaphore_wait"
timed: .asciz "_semaphore_timedwait"
allocate: .asciz "_mach_port_allocate"
#endif
#ifdef PORT_CLIENT
task_trap: .asciz "_task_self_trap"
host_trap: .asciz "_host_self_trap"
reply: .asciz "_mach_reply_port"
pid: .asciz "_pid_for_task"
rpc_page: .asciz "__host_page_size"
thread: .asciz "_mach_thread_self"
thread_trap: .asciz "_thread_self_trap"
set_special: .asciz "_task_set_special_port"
#endif
#if defined(PORT_CLIENT) || defined(SEM_CLIENT)
get_special: .asciz "_task_get_special_port"
#endif
#ifdef REQUIRE_MACH_INIT
init: .asciz "_mach_init_routine"
#endif
end:
