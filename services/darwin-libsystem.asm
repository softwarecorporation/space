; Space's x86_64 user ABI veneers. No kernel addresses or Apple code.
bits 64
default rel
section .provider progbits alloc exec nowrite align=16
extern guest_malloc,guest_calloc,guest_free,block_copy,block_release,block_assign,block_dispose
extern guest_fopen,guest_fread,guest_ferror,guest_feof,guest_fclose
extern guest_fwrite,guest_fputc,guest_fileno,guest_fseek,guest_ftell,guest_fprintf
extern guest_printf
extern guest_init_diagnostics,guest_perror,guest_warn,guest_warnx
extern guest_mkstemp, guest_mkdtemp
global file_mkdir
extern guest_statfs
extern guest_fts_open,guest_fts_read,guest_fts_close
extern guest_strtoull,guest_find_unwind_sections,guest_register_add_image,guest_sprintf_chk
extern guest_snprintf_chk
extern guest_sysctlbyname
extern guest_asprintf,guest_dispatch_async,guest_dispatch_main,guest_dispatch_once
extern guest_dispatch_get_global_queue
extern guest_hash_create,guest_hash_search,guest_mutex_lock,guest_mutex_unlock
extern provider_image_size
global global_block_class,stack_block_class,heap_block_class,copy,fill,fatal,errno_slot
global main_queue,global_queue,current_context,worker_wake,worker_park
global file_open,file_read,file_write,file_close,file_seek,string_compare
global bundle_path_at,bundle_volume
global stderr_initial,length
provider_header:
db 'SPDYLIB1'
dd start, (exports_end-exports)/8
exports:
dd rune_name, provider_image_size
dd unwind_name, find_unwind_sections
dd add_image_name, register_add_image
dd dlsym_name, lookup_symbol
dd isatty_name, terminal_check
dd exit_name, exit, getchar_name, getchar, putchar_name, putchar
dd puts_name, puts, binder_name, unbound
dd path_name, executable_path
dd open_name, file_open, read_name, file_read, close_name, file_close
dd mkstemp_name, make_temp_file
dd mkdtemp_name, make_temp_dir, mkdir_name, file_mkdir, rmdir_name, file_rmdir
dd write_name, file_write, unlink_name, file_unlink
dd chmod_name, file_chmod, lchmod_name, file_chmod ; neither guest namespace contains symlinks
dd fchown_name, file_fchown
dd seek_name, file_seek, pipe_name, file_pipe
dd waitpid_name, process_wait
dd pid_name, process_id
dd sysctlbyname_name, query_sysctl
dd fopen_name, open_stream, fread_name, read_items, ferror_name, stream_error
dd feof_name, stream_eof, fclose_name, close_stream
dd fseek_name, seek_stream, fseeko_name, seek_stream, ftell_name, tell_stream
dd rewind_name, rewind_stream
dd sscanf_name, scan_string
dd stderr_name, 0x10000 + stderr_initial, fwrite_name, write_items, fputc_name, write_char, fileno_name, stream_fd
dd fprintf_name, stream_format, printf_name, stdout_format
dd error_name, errno_slot
dd memcpy_name, copy, memmove_name, move, memset_name, fill
dd memcmp_name, compare, strlen_name, length
dd strcmp_name, string_compare, strncmp_name, bounded_string_compare
dd strcoll_name, string_compare ; C is the only supported LC_COLLATE
dd strtoull_name, parse_unsigned
dd floor_name, floor_double
dd bzero_name, zero, compiler_bzero_name, zero
dd pattern16_name, pattern16, checked_fill_name, checked_fill
dd checked_format_name, checked_format, asprintf_name, allocating_format
dd assert_name, fatal, abort_name, fatal, stack_fail_name, fatal
dd stack_guard_name, -16, setjmp_name, save_context, longjmp_name, resume_context
dd global_block_name, global_block_class, stack_block_name, stack_block_class
dd heap_block_name, heap_block_class, block_copy_name, copy_block
dd block_release_name, release_block, assign_name, assign_block, dispose_name, dispose_block
dd malloc_name, allocate, calloc_name, allocate_zeroed, free_name, deallocate
dd main_queue_name, main_queue, dispatch_async_name, queue_submit, dispatch_main_name, queue_run
dd dispatch_once_name, run_once, global_queue_name, get_global_queue
dd once_f_name, run_once_f, serial_name, serial_create, sync_name, serial_sync, release_name, serial_release
dd hash_create_name, hash_create, hash_search_name, hash_search
dd mutex_lock_name, mutex_lock, mutex_unlock_name, mutex_unlock
dd fts_open_name, tree_open, fts_read_name, tree_read, fts_close_name, tree_close
dd futimes_name, file_times, fstat_name, file_stat
dd stat_name, path_stat
dd getxattr_name, file_getxattr, removexattr_name, file_removexattr
dd mmap_name, file_map, munmap_name, file_unmap
dd perror_name, print_error, warn_name, warning, warnx_name, warning_text
dd readlink_name, file_readlink
dd statfs_name, file_statfs
dd task_name, main_task
dd asl_open_name, asl_open, asl_new_name, asl_new, asl_set_name, asl_set, asl_get_name, asl_get
dd asl_send_name, asl_send, asl_release_name, asl_release, asl_close_name, asl_release, asl_free_name, asl_release
dd os_log_create_name, os_log_create, os_log_internal_name, os_log_internal, os_release_name, os_release
dd checked_bounded_format_name, checked_bounded_format
dd chdir_name, file_chdir
dd fcntl_name, file_fcntl
dd getcwd_name, getcwd_entry
dd getfsstat_name, getfsstat_entry
%macro lookup_export 1
    dd %1_name, %1_entry
%endmacro
lookup_export getpwuid
lookup_export getuid
lookup_export user_from_uid
lookup_export group_from_gid
lookup_export getservbyname
lookup_export getservbyport
lookup_export kill
lookup_export proc_name
lookup_export proc_pidpath
lookup_export sysctl
exports_end:
%macro lookup_function 1
    extern guest_%1
    %defstr %%name %1
    %1_name: db '_',%%name,0
    %1_entry: jmp guest_%1
%endmacro
lookup_function getpwuid
lookup_function getuid
lookup_function user_from_uid
lookup_function group_from_gid
lookup_function getservbyname
lookup_function getservbyport
lookup_function kill
lookup_function proc_name
lookup_function proc_pidpath
lookup_function sysctl
getfsstat_name: db '_getfsstat$INODE64',0
getcwd_name: db '_getcwd',0
fcntl_name: db '_fcntl',0
chdir_name: db '_chdir',0
task_name: db '_space_main_task_v1',0
rune_name: db '__DefaultRuneLocale',0
unwind_name: db '__dyld_find_unwind_sections',0
add_image_name: db '__dyld_register_func_for_add_image',0
dlsym_name: db '_dlsym',0
isatty_name: db '_isatty',0
exit_name: db '_exit',0
getchar_name: db '_getchar',0
putchar_name: db '_putchar',0
puts_name: db '_puts',0
binder_name: db 'dyld_stub_binder',0
path_name: db '__NSGetExecutablePath',0
open_name equ asl_open_name+4
mkstemp_name: db '_mkstemp',0
mkdtemp_name: db '_mkdtemp',0
mkdir_name: db '_mkdir',0
rmdir_name: db '_rmdir',0
read_name: db '_read',0
write_name: db '_write',0
unlink_name: db '_unlink',0
chmod_name: db '_chmod',0
lchmod_name: db '_lchmod',0
fchown_name: db '_fchown',0
close_name equ asl_close_name+4
seek_name: db '_lseek',0
pipe_name: db '_pipe',0
waitpid_name: db '_waitpid',0
pid_name: db '_getpid',0
sysctlbyname_name: db '_sysctlbyname',0
fopen_name: db '_fopen',0
fread_name: db '_fread',0
ferror_name: db '_ferror',0
feof_name: db '_feof',0
fclose_name: db '_fclose',0
fseek_name: db '_fseek',0
rewind_name: db '_rewind',0
sscanf_name: db '_sscanf',0
fseeko_name: db '_fseeko',0
ftell_name: db '_ftell',0
stderr_name: db '___stderrp',0
fwrite_name: db '_fwrite',0
fputc_name: db '_fputc',0
fileno_name: db '_fileno',0
fprintf_name: db '_fprintf',0
printf_name: db '_printf',0
error_name: db '___error',0
memcpy_name: db '_memcpy',0
memmove_name: db '_memmove',0
memset_name: db '_memset',0
memcmp_name: db '_memcmp',0
strlen_name: db '_strlen',0
strcmp_name: db '_strcmp',0
strncmp_name: db '_strncmp',0
strcoll_name: db '_strcoll',0
strtoull_name: db '_strtoull',0
floor_name: db '_floor',0
bzero_name equ compiler_bzero_name+2
compiler_bzero_name: db '___bzero',0
pattern16_name: db '_memset_pattern16',0
checked_fill_name: db '___memset_chk',0
checked_format_name: db '___sprintf_chk',0
checked_bounded_format_name: db '___snprintf_chk',0
asprintf_name: db '_asprintf',0
assert_name: db '___assert_rtn',0
abort_name: db '_abort',0
stack_fail_name: db '___stack_chk_fail',0
stack_guard_name: db '___stack_chk_guard',0
setjmp_name: db '_setjmp',0
longjmp_name: db '_longjmp',0
global_block_name: db '__NSConcreteGlobalBlock',0
stack_block_name: db '__NSConcreteStackBlock',0
heap_block_name: db '__NSConcreteMallocBlock',0
block_copy_name: db '__Block_copy',0
block_release_name: db '__Block_release',0
assign_name: db '__Block_object_assign',0
dispose_name: db '__Block_object_dispose',0
malloc_name: db '_malloc',0
calloc_name: db '_calloc',0
free_name equ asl_free_name+4
main_queue_name: db '__dispatch_main_q',0
dispatch_async_name: db '_dispatch_async',0
dispatch_main_name: db '_dispatch_main',0
dispatch_once_name: db '_dispatch_once',0
global_queue_name: db '_dispatch_get_global_queue',0
once_f_name: db '_dispatch_once_f',0
serial_name: db '_dispatch_queue_create',0
sync_name: db '_dispatch_sync',0
release_name: db '_dispatch_release',0
hash_create_name: db '_hash_create',0
hash_search_name: db '_hash_search',0
mutex_lock_name: db '_pthread_mutex_lock',0
mutex_unlock_name: db '_pthread_mutex_unlock',0
fts_open_name: db '_fts_open$INODE64',0
fts_read_name: db '_fts_read$INODE64',0
fts_close_name: db '_fts_close$INODE64',0
futimes_name: db '_futimes',0
fstat_name: db '_fstat$INODE64',0
stat_name: db '_stat$INODE64',0
getxattr_name: db '_getxattr',0
removexattr_name: db '_removexattr',0
mmap_name: db '_mmap',0
munmap_name: db '_munmap',0
perror_name: db '_perror',0
warn_name: db '_warn',0
warnx_name: db '_warnx',0
readlink_name: db '_readlink',0
statfs_name: db '_statfs$INODE64',0
asl_open_name: db '_asl_open',0
asl_new_name: db '_asl_new',0
asl_set_name: db '_asl_set',0
asl_get_name: db '_asl_get',0
asl_send_name: db '_asl_send',0
asl_release_name: db '_asl_release',0
asl_close_name: db '_asl_close',0
asl_free_name: db '_asl_free',0
os_log_create_name: db '__os_log_create',0
os_log_internal_name: db '__os_log_internal',0
os_release_name: db '_os_release',0
; libobjc accepts selector names in mapped provider headers.
global log_description, log_utf8
log_description: db 'description',0
log_utf8: db 'UTF8String',0

; Opaque ABI identities, not Objective-C classes with message dispatch.
align 8, db 0
main_queue: dq 0
global_queue: dq 0
global_block_class: times 32 dq 0
stack_block_class: times 32 dq 0
heap_block_class: times 32 dq 0

; Initial bytes copied into cleared RW/NX storage above the argument strings.
; FILE's unbuffered write flags and fd follow its buffer cursor and counters.
align 8, db 0
stderr_initial: dq 0x6000ff08, 0, 0
                dw 0x000a, 2
                dd 0
allocate: jmp guest_malloc
allocate_zeroed: jmp guest_calloc
deallocate: jmp guest_free
extern guest_asl_open, guest_asl_new, guest_asl_set, guest_asl_get, guest_asl_send, guest_asl_release
asl_open: jmp guest_asl_open
asl_new: jmp guest_asl_new
asl_set: jmp guest_asl_set
asl_get: jmp guest_asl_get
asl_send: jmp guest_asl_send
asl_release: jmp guest_asl_release
extern guest_os_log_create, guest_os_log_internal, guest_os_release
os_log_create: jmp guest_os_log_create
os_log_internal: jmp guest_os_log_internal
os_release: jmp guest_os_release
copy_block: jmp block_copy
release_block: jmp block_release
assign_block: jmp block_assign
dispose_block: jmp block_dispose
open_stream: jmp guest_fopen
make_temp_file: jmp guest_mkstemp
make_temp_dir: jmp guest_mkdtemp
read_items: jmp guest_fread
stream_error: jmp guest_ferror
stream_eof: jmp guest_feof
close_stream: jmp guest_fclose
seek_stream: jmp guest_fseek
extern guest_rewind
rewind_stream: jmp guest_rewind
extern guest_sscanf
scan_string: jmp guest_sscanf
tell_stream: jmp guest_ftell
stream_fd: jmp guest_fileno
write_items: jmp guest_fwrite
write_char: jmp guest_fputc
stream_format: jmp guest_fprintf
stdout_format: jmp guest_printf
print_error: jmp guest_perror
warning: jmp guest_warn
warning_text: jmp guest_warnx
find_unwind_sections: jmp guest_find_unwind_sections ; export offsets stay in the header
extern guest_dlsym
lookup_symbol: jmp guest_dlsym
extern guest_isatty
terminal_check: jmp guest_isatty
register_add_image: jmp guest_register_add_image
checked_format: jmp guest_sprintf_chk
checked_bounded_format: jmp guest_snprintf_chk
allocating_format: jmp guest_asprintf
parse_unsigned: jmp guest_strtoull
queue_submit: jmp guest_dispatch_async
queue_run: jmp guest_dispatch_main
extern guest_main_task
main_task: jmp guest_main_task
run_once: jmp guest_dispatch_once
extern guest_dispatch_once_f, guest_serial_create, guest_serial_sync, guest_serial_release
run_once_f: jmp guest_dispatch_once_f
serial_create: jmp guest_serial_create
serial_sync: jmp guest_serial_sync
serial_release: jmp guest_serial_release
get_global_queue: jmp guest_dispatch_get_global_queue
hash_create: jmp guest_hash_create
hash_search: jmp guest_hash_search
mutex_lock: jmp guest_mutex_lock
mutex_unlock: jmp guest_mutex_unlock
tree_open: jmp guest_fts_open
tree_read: jmp guest_fts_read
tree_close: jmp guest_fts_close

start: jmp start_body
section .text
start_body:
    mov edi,[rsp+8]
    lea rsi,[rsp+16]
    call guest_init_diagnostics
    mov rax,[rsp]
    mov edi,[rsp+8]
    lea rsi,[rsp+16]
    lea rdx,[rsi+rdi*8+8]
    lea rcx,[rdx+8]
    call rax
    mov edi,eax
    jmp exit
section .provider
global process_id, guest_exit
guest_exit:
exit:
    mov eax,0x2000001
    syscall
unbound:
    ud2                         ; eager binding must have replaced every slot

; A read-only launch parameter page precedes this library. The loader has
; checked the path terminator. bufsize is an in/out uint32_t, not a size_t.
executable_path: jmp path_body
errno_slot: jmp context_errno
section .text
path_body:
    lea r8,[rel provider_header-4096+16]     ; skip "executable_path="
    cmp byte [r8],'/'
    jne failed                  ; older package without path metadata
    xor ecx,ecx
.length:
    inc ecx
    cmp byte [r8+rcx-1],0
    jne .length
    cmp [rsi],ecx
    jb .too_small
    mov rsi,r8
    cld
    rep movsb
    xor eax,eax
    ret
.too_small:
    mov [rsi],ecx
    mov eax,-1
    ret

; A legacy activation has no context selector (CF set) and keeps its errno
; at the original launch-stack address. The GCD2 worker has its own slot.
current_context:
    mov eax,0x3000102
    syscall
    jc .main
    cmp eax,1
    je .return
.main:
    xor eax,eax
.return:
    ret
context_errno:
    call current_context
    test eax,eax
    mov eax,0x6000fffc
    jz .return
    mov eax,0x61010000
.return:
    ret
worker_wake:
    mov eax,0x3000100
    jmp worker_call
worker_park:
    mov eax,0x3000101
worker_call:
    syscall
    jc fatal
    ret
section .provider
process_wait: jmp waitpid_body
query_sysctl: jmp guest_sysctlbyname
file_pipe: jmp pipe_body
section .text
pipe_body:
    mov eax,0x200002a
    syscall
    jc file_call.error
    mov [rdi],eax               ; only CPL3 touches the caller's int[2]
    mov [rdi+4],edx
    xor eax,eax
    ret
section .provider
extern guest_getcwd
getcwd_entry: jmp guest_getcwd
extern guest_getfsstat
getfsstat_entry: jmp guest_getfsstat
file_readlink: jmp readlink_body
file_statfs: jmp guest_statfs
; Only the entry jump belongs in the export page. BSD argument 4 uses r10.
%macro bsd_call 2
    section .provider
    %1: jmp %%body
    section .text
%%body:
    mov r10,rcx
    mov eax,0x2000000 + %2
    jmp file_call
%endmacro
bsd_call process_id, 20
bsd_call file_chdir, 12
bsd_call file_fcntl, 92
bsd_call file_mkdir, 136
bsd_call file_rmdir, 137
bsd_call file_open, 5
bsd_call file_close, 6
bsd_call file_seek, 199
bsd_call file_write, 4
bsd_call file_read, 3
bsd_call file_unlink, 10
bsd_call file_chmod, 15
bsd_call file_fchown, 123
bsd_call file_times, 139
bsd_call path_stat, 338
bsd_call file_stat, 339
bsd_call file_getxattr, 234
bsd_call file_removexattr, 238
bsd_call file_map, 197
bsd_call file_unmap, 73
bundle_path_at:
    mov eax,0x3000104
file_call:
    syscall
    jnc .return
.error:
    push rax
    call errno_slot
    pop rdx
    mov [rax],edx
    mov rax,-1
.return:
    ret

section .provider
getchar: jmp getchar_body
section .text
waitpid_body:
    test edx,~(0x10 | 2 | 1)    ; Darwin WCONTINUED | WUNTRACED | WNOHANG
    mov eax,22                  ; EINVAL precedes the search for children
    jnz file_call.error
    mov eax,10                  ; ECHILD: no fork/spawn; a worker shares this PID
    jmp file_call.error

getchar_body:
    push rax
    mov eax,0x2000003
    xor edi,edi
    mov rsi,rsp
    mov edx,1
    syscall
    jc .failed
    cmp eax,1
    jne .failed
    movzx eax,byte [rsp]
    add rsp,8
    ret
.failed:
    add rsp,8
    mov eax,-1
    ret

section .provider
putchar: jmp putchar_body
puts: jmp puts_body
section .text
putchar_body:
    push rdi
    mov rsi,rsp
    mov edx,1
    mov edi,1
    mov eax,0x2000004
    syscall
    pop rdi
    jc failed
    cmp eax,1
    jne failed
    movzx eax,dil
    ret

puts_body:
    mov rsi,rdi
    call length
    mov rdx,rax
    mov edi,1
    mov eax,0x2000004
    syscall
    jc failed
    cmp rax,rdx
    jne failed
    mov edi,10
    jmp putchar_body
failed:
    mov eax,-1
    ret

; Ordinary Darwin AMD64 calls: all addresses are interpreted by the guest
; CPU under the caller's own page tables. No syscall or host pointer mapping.
section .provider
length: jmp length_body
move: jmp move_body
copy: jmp copy_body
zero: jmp zero_body
checked_fill: jmp checked_fill_body
fatal: jmp fatal_body
fill: jmp fill_body
compare: jmp compare_body
section .text
length_body:
    xor eax,eax
.scan:
    cmp byte [rdi+rax],0
    je .done
    inc rax
    jmp .scan
.done:
    ret

move_body:
    mov rcx,rdi
    sub rcx,rsi
    cmp rcx,rdx
    jae copy_body               ; destination not inside source, or length zero
    mov rax,rdi
.back:
    dec rdx
    mov cl,[rsi+rdx]
    mov [rdi+rdx],cl
    test rdx,rdx
    jnz .back
    ret
copy_body:
    mov rax,rdi
    mov rcx,rdx
    rep movsb
    ret

zero_body:
    mov rdx,rsi
    xor esi,esi
    jmp fill_body
checked_fill_body:
    cmp rdx,rcx                 ; requested byte count vs compiler's object size
    jbe fill_body
fatal_body:
    mov edi,127
    jmp exit                    ; terminate this activation before any write
fill_body:
    mov r8,rdi
    mov eax,esi
    mov rcx,rdx
    rep stosb
    mov rax,r8
    ret

global file_getcwd
file_getcwd:
    mov eax,0x20000c0
    jmp file_call
compare_body:
    xor eax,eax
    mov rcx,rdx
    repe cmpsb                  ; zero count leaves ZF set from xor
    je .equal
    movzx eax,byte [rdi-1]
    movzx ecx,byte [rsi-1]
    sub eax,ecx
.equal:
    ret

section .provider
string_compare: jmp string_body
bounded_string_compare: jmp bounded_string_body
section .text
string_body:
    mov rdx,-1
bounded_string_body:
    xor eax,eax
    test rdx,rdx
    jz .done
.byte:
    movzx eax,byte [rdi]
    movzx ecx,byte [rsi]
    sub eax,ecx
    jne .done
    test ecx,ecx
    jz .done
    inc rdi
    inc rsi
    dec rdx
    jnz .byte
.done:
    ret

; Clear fractional significand bits without assuming SSE4.1 or changing the
; caller's rounding mode. Increment a negative magnitude before truncation.
section .provider
floor_double:
    jmp floor_body

section .text
readlink_body:
    ; SPBFILE1 entries and /tmp rows have no symlink type. F_OK identifies
    ; an existing nonlink without opening it, consuming a descriptor, or
    ; requiring permission to read its bytes. There is no target to copy.
    xor esi,esi
    mov eax,0x2000021           ; SYS_access(path, F_OK)
    syscall
    jc file_call.error
    mov eax,22                  ; EINVAL: known nonlink
    jmp file_call.error

floor_body:
    movq rax,xmm0
    mov rcx,rax
    shr rcx,52
    and ecx,0x7ff
    cmp ecx,0x7ff
    je .nonfinite
    sub ecx,1023
    js .fraction
    cmp ecx,52
    jge .done
    neg ecx
    add ecx,52
    mov edx,1
    shl rdx,cl
    dec rdx
    test rax,rdx
    jz .done
    test rax,rax
    jns .truncate
    add rax,rdx
.truncate:
    not rdx
    and rax,rdx
    movq xmm0,rax
.done:
    ret
.fraction:
    add rax,rax
    jz .done                    ; preserve +0 and -0
    mov eax,0
    jnc .store
    mov rax,0xbff0000000000000  ; -1 even for a negative subnormal
.store:
    movq xmm0,rax
    ret
.nonfinite:
    addsd xmm0,xmm0             ; preserve infinities, quiet a signaling NaN
    ret

section .provider
pattern16:
    jmp pattern16_body

section .text
bundle_volume:
    mov eax,0x3000105
    jmp file_call
pattern16_body:
    test rdx,rdx
    jz .done
    movdqu xmm0,[rsi]
.blocks:
    cmp rdx,16
    jb .tail
    movdqu [rdi],xmm0
    add rdi,16
    sub rdx,16
    jmp .blocks
.tail:
    test edx,edx
    jz .done
    movd eax,xmm0
    mov [rdi],al
    psrldq xmm0,1
    inc rdi
    dec edx
    jmp .tail
.done:
    ret

section .provider
; There are no signals. The opaque SDK jmp_buf stays
; entirely in user space, as do the restored stack and continuation.
save_context:
    jmp save_registers
resume_context:
    jmp resume_registers

; Private nonblocking main-queue turn for the AppKit event loop.
times 0xfd8-($-$$) db 0
db 'TRN1'
extern guest_main_turn
    jmp guest_main_turn

; Private Unicode scalar membership, independent of the C rune locale.
times 0xfe4-($-$$) db 0
db 'ALN1'
extern guest_alphanumeric
    jmp guest_alphanumeric

section .text
save_registers:
    mov [rdi],rbx
    mov [rdi+8],rbp
    lea rax,[rsp+8]
    mov [rdi+16],rax
    mov [rdi+24],r12
    mov [rdi+32],r13
    mov [rdi+40],r14
    mov [rdi+48],r15
    mov rax,[rsp]
    mov [rdi+56],rax
    stmxcsr [rdi+72]
    fnstcw [rdi+76]
    xor eax,eax
    ret
resume_registers:
    mov eax,1
    test esi,esi
    cmovnz eax,esi
    fninit
    fldcw [rdi+76]
    ldmxcsr [rdi+72]
    mov rbx,[rdi]
    mov rbp,[rdi+8]
    mov rsp,[rdi+16]
    mov r12,[rdi+24]
    mov r13,[rdi+32]
    mov r14,[rdi+40]
    mov r15,[rdi+48]
    cld
    jmp [rdi+56]

section .gcd_tag progbits alloc noexec nowrite align=1
db 'GHP1', 'HEP1', 'SYS2', 'GCD2'

section .text
global task_host_right, task_reply_right, task_message
task_host_right:
    mov eax,0x100001d
    syscall
    ret
task_reply_right:
    mov eax,0x100001a
    syscall
    ret
task_message:
    mov r10,rcx
    mov eax,0x100001f
    syscall
    ret
