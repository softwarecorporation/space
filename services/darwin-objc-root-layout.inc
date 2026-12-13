; The two ObjC2 class objects shared with linked user framework pages.
; Keep these addresses stable independently of method bodies and class_ro_t.
DARWIN_ROOT_CLASS equ 0x50003000 + 0x6e0
DARWIN_ROOT_META  equ DARWIN_ROOT_CLASS + 40
; RRC1: the runtime's own method_t list for a root-allocated immutable
; subclass whose parent overrides retain/release. Identity copy owns +1.
DARWIN_IMMUTABLE_METHODS equ 0x50003e08
; Pointer identity shared by ObjC exception descriptors, not an IMP or Class.
DARWIN_EH_ADDRESS_POINT equ 0x50003000 + 0xf70
DARWIN_EXCEPTION_CLASS equ 0x50002000 + 0xe10
; Superclass of CoreFoundation's compiler-emitted constant strings.
DARWIN_STRING_CLASS equ 0x50002000 + 0x1b8
DARWIN_STRING_META  equ DARWIN_STRING_CLASS + 40
; Six immutable 16-byte Foundation objects shared with CoreFoundation retain.
DARWIN_SC_STRINGS equ 0x500bef80
; AppKit's NSView class and initWithFrame: IMP, used by guest WebKit.
DARWIN_VIEW_CLASS equ 0x50004400
DARWIN_VIEW_META equ DARWIN_VIEW_CLASS + 40
DARWIN_VIEW_INIT_FRAME equ 0x50004800
; PID4: AppKit identities, Foundation process and workspace queries. Both start
; after their respective STR1 directories, outside the exported string rows.
DARWIN_RUNNING_APP equ 0x501829c0
DARWIN_RUNNING_LOOKUP equ 0x500e0624
DARWIN_RUNNING_PID equ DARWIN_RUNNING_LOOKUP + 5
DARWIN_RUNNING_CURRENT equ DARWIN_RUNNING_PID + 5
DARWIN_RUNNING_SELF equ DARWIN_RUNNING_CURRENT + 6
DARWIN_RUNNING_URL equ DARWIN_RUNNING_SELF + 4
DARWIN_WORKSPACE_SHARED equ DARWIN_RUNNING_URL + 5
DARWIN_WORKSPACE_ICON equ DARWIN_RUNNING_LOOKUP + 48
DARWIN_IMAGE_DEALLOC equ DARWIN_WORKSPACE_ICON + 5
DARWIN_WORKSPACE_TYPE equ DARWIN_IMAGE_DEALLOC + 5
DARWIN_WORKSPACE_CONFORMS equ DARWIN_WORKSPACE_TYPE + 4
