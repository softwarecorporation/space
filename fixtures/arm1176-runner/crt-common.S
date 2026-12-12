.syntax unified
.arm
.text
#include "macho-macros.inc"
#ifdef MACH_START_CLIENT
#define START_API(X) X(mach_task_self_) X(bootstrap_port) X(clock_port) X(clock_sem) X(thread_recycle_port) X(_atfork_child_routine) X(__locale_key) X(vm_page_size) X(vm_page_mask) X(vm_page_shift) X(mach_port_type) X(mig_get_reply_port) X(mach_host_self) X(mach_port_deallocate) X(semaphore_timedwait) X(semaphore_signal) X(semaphore_wait) X(clock_get_time) X(mach_ports_register) X(mach_ports_lookup) X(vm_deallocate) X(pthread_key_create) X(pthread_getspecific) X(pthread_setspecific) X(_cthread_init_routine) X(printf)
#define PLUS_ONE(name) +1
.set imports,2 START_API(PLUS_ONE)
#elif defined(CTHREAD_IMPORT)
#define PTHREAD_API(X) X(pthread_self) X(pthread_main_np) X(pthread_mach_thread_np) X(pthread_get_stackaddr_np) X(pthread_get_stacksize_np) X(mach_task_self_) X(mach_thread_self) X(mig_get_reply_port) X(mach_reply_port) X(mach_port_type) X(mach_port_deallocate)
#define PLUS_ONE(name) +1
.set imports,2 PTHREAD_API(PLUS_ONE)
#elif defined(HISTORICAL_MACH_HOOK)
.set imports,2
#else
.set imports,1
#endif
image:
#ifdef COMMON_POINTER
.long 0xfeedface,12,6,2,9,entry-commands,0x85
#else
.long 0xfeedface,12,6,2,10,entry-commands,0x85
#endif
commands:
segment __PAGEZERO,0,0,4096,0,0,0,0
segment __TEXT,1,0x1000,4096,0,4096,7,5
section __text,__TEXT,0x1000+entry-image,text_end-entry,entry-image,0x80000400
#ifdef COMMON_POINTER
segment __DATA,2,0x2000,0x6000,4096,4096,7,3
section __nl_symbol_ptr,__DATA,0x2000,8,4096,6
section __common,__DATA,0x7000,20,0,1
#else
segment __DATA,1,0x2000,4096,4096,4096,7,3
section __nl_symbol_ptr,__DATA,0x2000,4*imports,4096,6
segment __DATA__,1,0x7000,4096,0,0,7,3
section __common,__DATA__,0x7000,20,0,1
#endif
segment __LINKEDIT,0,0x8000,4096,8192,end-symbols,7,1
.long 14,28,12
.asciz "/usr/lib/dyld"
.balign 4
dylib:
.long 12,symcmd-dylib,24,0,0x10000,0x10000
.asciz "/usr/lib/libSystem.B.dylib"
.balign 4
symcmd:
.long 2,24,symbols-image,4+imports,strings-image,end-strings
.long 11,80,0,0,0,4,4,imports,0,0,0,0,0,0,indirect-image,(indirect_end-indirect)/4,0,0,0,0
.long 5,84,1,17
.zero 60
.long 0x1000+entry-image,0
entry:
#ifdef HISTORICAL_CRT
    // Public crt1.o: start, __start up to the first Mach hook, and basename.
    // Keep relative branches intact; link its five local VANILLA literals.
    .incbin "crt1.text",0,0x1c
    .space 0x44-(.-entry)
    .incbin "crt1.text",0x44,0x94
#ifdef CTHREAD_PROBE
    .incbin "crt1.text",0xd8,0x48  // original Mach and cthread calls, in order
    b hook_count
#else
#ifdef HISTORICAL_MACH_HOOK
#ifdef MACH_BOTH_HOOKS
    .incbin "crt1.text",0xd8,0x48  // both original double loads and indirect calls
#else
    .incbin "crt1.text",0xd8,0x24  // both cell loads, null test and conditional blx
#endif
#endif
    b published
#endif
    .space 0x180-(.-entry)
    .incbin "crt1.text",0x180,0x14
    .long 0x7000,0x7004,0x7008,0x7010,0x700c
#ifdef HISTORICAL_MACH_HOOK
    .long 0x2004                    // crt1.o's VANILLA relocation at 0x1a8
#ifdef MACH_BOTH_HOOKS
    .long 0x2000+4*(imports-2)      // __cthread_init_routine in START_API
#endif
#elif defined(CTHREAD_PROBE)
    .long 0x1000+local_mach_slot-image
#ifdef CTHREAD_IMPORT
    .long 0x2004                    // actual non-lazy libSystem data import
#else
    .long 0x1000+local_cthread_slot-image
#endif
#endif
    .space 0x1bc-(.-entry)
    .incbin "crt1.text",0x1bc,0x68
published:
#ifdef MACH_START_CLIENT
    mov r0,#0x2000
    ldr r1,[sp,#24]
    ldr r2,[sp,#20]
    adr r3,start_fmt
    bic sp,sp,#7
    bl start_observe
    mov ip,#0x2000
    ldr pc,[ip]
start_fmt: .asciz "startup task %u clock %u sem %u recycle %u key %u\n"
.balign 4
start_observe: .incbin "mach-start-client.text"
#endif
    ldr r0,[sp,#24]
    ldr r1,[sp,#20]
    ldr r2,[sp,#16]
    bic sp,sp,#7
#else
    ldr r0,[sp]
    add r1,sp,#4
    add r2,r1,r0,lsl #2
    add r2,r2,#4
    mov r3,#0x7000
    stmia r3,{r0-r2}
    ldr ip,[r1]
    mov r4,ip
1:  ldrb r5,[ip],#1
    cmp r5,#47
    moveq r4,ip
    cmp r5,#0
    bne 1b
    str r4,[r3,#12]
#endif
#ifdef COMMON_POINTER
    mov r3,#0x2000
    ldr r3,[r3,#4]  // observe the CRT globals through the main-image pointer slot
#else
    mov r3,#0x7000
#endif
    bl observe
    mov ip,#0x2000
    ldr pc,[ip]
observe:
.incbin "crt-common.text"
#ifdef CTHREAD_PROBE
// Test-owned data, not libSystem exports. Stop just before the keymgr call.
hook_count:
#ifdef CTHREAD_IMPORT
    mov r1,#1
    bic sp,sp,#7
    bl pthread_observe
#else
    mov r1,#0x7000
    ldr r0,[r1,#16]
    add r0,r0,#80
#endif
    mov ip,#0x2000
    ldr pc,[ip]
count_callback:
    mov r1,#0x7000
    ldr r0,[r1,#16]
    add r0,r0,#1
    str r0,[r1,#16]
    mov r0,#97                     // not the caller's exit status
    bx lr
#ifdef CTHREAD_IMPORT
// Test-owned Mach cell observes fallback state; it is not a Mach provider.
local_mach_slot: .long 0x1000+before_cell-image
before_cell: .long 0x1000+before_hook-image
before_hook:
    mov r1,#0
pthread_observe:
    mov r0,#0x2000
    mov r2,r9
    mov r3,#0x7000
    .incbin "pthread-client.text"
#else
local_mach_slot: .long 0x1000+null_cell-image
null_cell: .long 0
local_cthread_slot: .long 0x1000+test_cell-image
test_cell: .long CTHREAD_PROBE
#endif
#endif
text_end:
.org 4096
.zero 4*imports
#ifdef COMMON_POINTER
.long 0x7000
#endif
.org 8192
symbols:
.macro definition str, address
    .long \str-strings
    .byte 0x0f,3,0x10,0
    .long \address
.endm
definition argc_name,0x7000
definition argv_name,0x7004
definition env_name,0x7008
definition prog_name,0x700c
.long exit_name-strings
.byte 1,0,0,1
.long 0
#if defined(HISTORICAL_MACH_HOOK) || defined(CTHREAD_IMPORT)
.long import_hook-strings
.byte 1,0,0,1
.long 0
#endif
#ifdef CTHREAD_IMPORT
#define NLIST(name) .long str_##name-strings; .byte 1,0,0,1; .long 0;
PTHREAD_API(NLIST)
#endif
#ifdef MACH_START_CLIENT
#define NLIST(name) .long str_##name-strings; .byte 1,0,0,1; .long 0;
START_API(NLIST)
#endif
indirect: .long 4
#ifdef COMMON_POINTER
.long 0  // defined _NXArgc, not an import from libSystem
#endif
#if defined(HISTORICAL_MACH_HOOK) || defined(CTHREAD_IMPORT)
.long 5
#endif
#if defined(CTHREAD_IMPORT) || defined(MACH_START_CLIENT)
.set index,6
.rept imports-2
.long index
.set index,index+1
.endr
#endif
indirect_end:
strings: .byte 0
argc_name: .asciz "_NXArgc"
argv_name: .asciz "_NXArgv"
env_name: .asciz "_environ"
prog_name: .asciz "___progname"
exit_name: .asciz "__exit"
#ifdef HISTORICAL_MACH_HOOK
import_hook: .asciz "_mach_init_routine"
#ifdef MACH_START_CLIENT
#define STRING(name) str_##name: .ascii "_"; .asciz #name;
START_API(STRING)
#endif
#elif defined(CTHREAD_IMPORT)
import_hook: .asciz "__cthread_init_routine"
#define STRING(name) str_##name: .ascii "_"; .asciz #name;
PTHREAD_API(STRING)
#endif
end:
