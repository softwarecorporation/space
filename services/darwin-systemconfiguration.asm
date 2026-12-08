; Dynamic store key names only. No store session, reads or notifications.
bits 64
%define SC_PAGE 0x500be000
org SC_PAGE
default rel
%include "darwin-objc-root-layout.inc"

db 'SPDYLIB1'
dd 0, (exports_end-exports)/8
exports:
dd computer_name-$$, create_computer-$$
dd console_name-$$, create_console-$$
dd hosts_name-$$, create_hosts-$$
dd proxies_name-$$, create_proxies-$$
dd state_name-$$, state_slot-$$
dd setup_name-$$, setup_slot-$$
exports_end:

; kCFAllocatorDefault is NULL. Other allocators cannot own these RX objects.
%macro create_key 2
%1:
    test rdi,rdi
    jnz unsupported_allocator
    lea rax,[%2]
    ret
%endmacro
create_key create_computer, computer_string
create_key create_console, console_string
create_key create_hosts, hosts_string
create_key create_proxies, proxies_string
unsupported_allocator:
    xor eax,eax
    ret

; The exported domain variables contain pointers; they aren't the objects.
times 0xf0-($-$$) db 0
state_slot: dq state_string
setup_slot: dq setup_string

computer_bytes: db 'Setup:/System',0
console_bytes:  db 'State:/Users/ConsoleUser',0
hosts_bytes:    db 'Setup:/Network/HostNames',0
proxies_bytes:  db 'State:/Network/Global/Proxies',0
state_bytes:    db 'State:',0
setup_bytes:    db 'Setup:',0

computer_name: db '_SCDynamicStoreKeyCreateComputerName',0
console_name:  db '_SCDynamicStoreKeyCreateConsoleUser',0
hosts_name:    db '_SCDynamicStoreKeyCreateHostNames',0
proxies_name:  db '_SCDynamicStoreKeyCreateProxies',0
state_name:    db '_kSCDynamicStoreDomainState',0
setup_name:    db '_kSCDynamicStoreDomainSetup',0

; Fixed +0xf80..+0xfdf: six immortal 16-byte Foundation NSString objects.
; CF can recognize their exact addresses without inspecting caller memory.
times (DARWIN_SC_STRINGS-SC_PAGE)-($-$$) db 0
computer_string: dq DARWIN_STRING_CLASS, computer_bytes
console_string:  dq DARWIN_STRING_CLASS, console_bytes
hosts_string:    dq DARWIN_STRING_CLASS, hosts_bytes
proxies_string:  dq DARWIN_STRING_CLASS, proxies_bytes
state_string:    dq DARWIN_STRING_CLASS, state_bytes
setup_string:    dq DARWIN_STRING_CLASS, setup_bytes

times 4092-($-$$) db 0
db 'SCK1'                       ; ordinal-only key API; no implicit initialization
