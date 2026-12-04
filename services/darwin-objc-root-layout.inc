; The two ObjC2 class objects shared with linked user framework pages.
; Keep these addresses stable independently of method bodies and class_ro_t.
DARWIN_ROOT_CLASS equ 0x50003000 + 0x6e0
DARWIN_ROOT_META  equ DARWIN_ROOT_CLASS + 40
; Superclass of CoreFoundation's compiler-emitted constant strings.
DARWIN_STRING_CLASS equ 0x50002000 + 0x1b8
DARWIN_STRING_META  equ DARWIN_STRING_CLASS + 40
; Six immutable 16-byte Foundation objects shared with CoreFoundation retain.
DARWIN_SC_STRINGS equ 0x500bef80
