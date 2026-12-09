.section .provider,"a",@progbits
header:
    .ascii "SPDYLIB1"
    .long 0, (exports_end - exports) / 8
exports:
    .long name - header, UCKeyTranslate - header
    .long path_ref - header, FSPathMakeRef - header
    .long path_options - header, FSPathMakeRefWithOptions - header
    .long copy_object - header, FSCopyObjectSync - header
    .long find_folder - header, FSFindFolder - header
    .long catalog_info - header, FSGetCatalogInfo - header
    .long application_name - header, application_ref - header
    .long bundle_name - header, bundle_ref - header
    .long create_name - header, LSSharedFileListCreate - header
    .long snapshot_name - header, LSSharedFileListCopySnapshot - header
    .long type_name - header, LSSharedFileListGetTypeID - header
    .long seed_name - header, LSSharedFileListGetSeedValue - header
    .long session_name - header, session_ref - header
exports_end:
    .ascii "CSV3"   /* CSV2 plus the read-only session list. */
.balign 8
application_ref: .quad application_string
bundle_ref:      .quad bundle_string
session_ref:     .quad session_string

/* UTI1 pins the first two string addresses; LSL1 also recognizes the third. */
.org 0x100
application_string: .quad 0x500d0668, 0x7c8, application_text, application_end - application_text - 1
bundle_string:      .quad 0x500d0668, 0x7c8, bundle_text, bundle_end - bundle_text - 1
.global session_string
session_string:     .quad 0x500d0668, 0x7c8, session_text, session_end - session_text - 1
application_text:   .asciz "com.apple.application"
application_end:
bundle_text:        .asciz "com.apple.bundle"
bundle_end:
session_text:       .asciz "com.apple.LSSharedFileList.SessionLoginItems"
session_end:
name:
    .asciz "_UCKeyTranslate"
path_ref:
    .asciz "_FSPathMakeRef"
path_options:
    .asciz "_FSPathMakeRefWithOptions"
copy_object:
    .asciz "_FSCopyObjectSync"
find_folder:
    .asciz "_FSFindFolder"
catalog_info:
    .asciz "_FSGetCatalogInfo"
application_name:
    .asciz "_kUTTypeApplication"
bundle_name:
    .asciz "_kUTTypeBundle"
create_name:   .asciz "_LSSharedFileListCreate"
snapshot_name: .asciz "_LSSharedFileListCopySnapshot"
type_name:     .asciz "_LSSharedFileListGetTypeID"
seed_name:     .asciz "_LSSharedFileListGetSeedValue"
session_name:  .asciz "_kLSSharedFileListSessionLoginItems"
.section .note.GNU-stack,"",@progbits
