; Legacy WebView geometry and assign delegates only; no WebFrame or loading.
bits 64
org 0x500bf000
default rel
%include "darwin-objc-root-layout.inc"

FRAME_LOAD_DELEGATE equ 40       ; first byte after the NSView instance
POLICY_DELEGATE equ FRAME_LOAD_DELEGATE + 8
WEBVIEW_SIZE equ POLICY_DELEGATE + 8

db 'SPDYLIB1'
dd 0, (exports_end-exports)/8
exports:
    dd class_export-$$, webview_class-$$, meta_export-$$, webview_meta-$$
exports_end:
class_export: db '_OBJC_CLASS_$_WebView',0
meta_export:  db '_OBJC_METACLASS_$_WebView',0
webview_name: db 'WebView',0

align 8, db 0
webview_class: dq webview_meta, DARWIN_VIEW_CLASS, 0, 0, webview_ro
webview_meta:  dq DARWIN_ROOT_META, DARWIN_VIEW_META, 0, 0, webview_meta_ro
webview_ro:
    dd 0, FRAME_LOAD_DELEGATE, WEBVIEW_SIZE, 0
    dq 0, webview_name, methods, 0, 0, 0, 0
webview_meta_ro:
    dd 1, 40, 40, 0
    dq 0, webview_name, 0, 0, 0, 0, 0   ; inherit NSObject's arena +alloc

methods:
    dd 24, 5
    dq init_sel, init_type, init
    dq frame_load_sel, object_type, frame_load_delegate
    dq set_frame_load_sel, setter_type, set_frame_load_delegate
    dq policy_sel, object_type, policy_delegate
    dq set_policy_sel, setter_type, set_policy_delegate
init_sel:           db 'initWithFrame:frameName:groupName:',0
super_init_sel:     db 'initWithFrame:',0
frame_load_sel:     db 'frameLoadDelegate',0
set_frame_load_sel: db 'setFrameLoadDelegate:',0
policy_sel:         db 'policyDelegate',0
set_policy_sel:     db 'setPolicyDelegate:',0
init_type:   db '@64@0:8{CGRect={CGPoint=dd}{CGSize=dd}}16@48@56',0
object_type: db '@16@0:8',0
setter_type: db 'v24@0:8@16',0

init:
    ; NSRect is passed on the stack; the two names use the next integer
    ; registers after self and _cmd. A tail call preserves the by-value rect.
    or rdx,rcx
    jnz .unsupported_names
    lea rsi,[super_init_sel]
    jmp DARWIN_VIEW_INIT_FRAME
.unsupported_names:
    xor eax,eax
    ret

frame_load_delegate:
    mov rax,[rdi+FRAME_LOAD_DELEGATE]
    ret
set_frame_load_delegate:
    mov [rdi+FRAME_LOAD_DELEGATE],rdx
    ret
policy_delegate:
    mov rax,[rdi+POLICY_DELEGATE]
    ret
set_policy_delegate:
    mov [rdi+POLICY_DELEGATE],rdx
    ret

times 4092-($-$$) db 0
db 'MUI1'                       ; WebView code shares AppKit's main-context restriction
