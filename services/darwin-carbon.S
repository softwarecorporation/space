/* SPDYLIB1 contains page-relative offsets, not ELF or Mach-O pointers. */
.section .provider,"a",@progbits
header:
    .ascii "SPDYLIB1"
    .long 0, (exports_end - exports) / 8
exports:
.macro export name
    .long label_\name - header, stub_\name - header
    .subsection 1
label_\name:
    .asciz "_\name"
stub_\name: jmp \name
    .subsection 0
.endm
    export CreateEvent
    export RetainEvent
    export ReleaseEvent
    export GetEventClass
    export GetEventKind
    export SetEventParameter
    export GetEventParameter
    export CopySymbolicHotKeys
    export GetApplicationEventTarget
    export GetEventDispatcherTarget
    export InstallEventHandler
    export RemoveEventHandler
    export SendEventToEventTarget
    export CallNextEventHandler
    export LMGetKbdType
    export PushSymbolicHotKeyMode
    export PopSymbolicHotKeyMode
    export GetSymbolicHotKeyMode
    export TISCopyCurrentKeyboardLayoutInputSource
    export TISCopyCurrentASCIICapableKeyboardLayoutInputSource
    export TISGetInputSourceProperty
    .long tis_export_name - header, kTISPropertyUnicodeKeyLayoutData - header
exports_end:
    .ascii "EVT5"
.balign 8
kTISPropertyUnicodeKeyLayoutData: .quad tis_key
/* Fixed EVT5 identities recognized by CoreFoundation's TIS1 contract. */
.org 0xd0
.global tis_source, tis_key
tis_source: .quad 0
tis_key: .quad 0x500d0668, 0x7c8, tis_text, tis_text_end - tis_text - 1
.org 0xf8
.quad tis_data
/* The key's value is the export name without the Darwin "_k" prefix. */
tis_export_name: .ascii "_k"
tis_text: .asciz "TISPropertyUnicodeKeyLayoutData"
tis_text_end:
/* Keep the full EVT5/TIS1 prefix, including its 22-row worker directory.
 * The two-page image continues the directory after the immutable CF objects. */
.org 0x128
    .ascii "HOT1"
    export RegisterEventHotKey
    export UnregisterEventHotKey
.section .note.GNU-stack,"",@progbits
