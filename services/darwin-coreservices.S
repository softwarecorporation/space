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
    .long insert_name - header, LSSharedFileListInsertItemURL - header
    .long remove_name - header, LSSharedFileListItemRemove - header
    .long resolve_name - header, LSSharedFileListItemResolve - header
    .long last_name - header, last_ref - header
    .long handlers_name - header, LSCopyApplicationURLsForURL - header
    .long kind_name - header, LSCopyKindStringForURL - header
    .long md_create_name - header, MDItemCreateWithURL - header
    .long md_copy_name - header, MDItemCopyAttributes - header
    .long md_type_name - header, MDItemGetTypeID - header
    .long content_name - header, content_ref - header
    .long app_bundle_name - header, app_bundle_ref - header
exports_end:
    .ascii "CSV6"   /* CSV5 plus selected bundle metadata. */
.balign 8
application_ref: .quad application_string
bundle_ref:      .quad bundle_string
session_ref:     .quad session_string
last_ref:        .quad last_position
last_position:   .byte 1   /* Borrowed virtual insertion position, never a list member. */

/* UTI1 pins the first pair; LSL1 recognizes the third, MDI1 the last pair. */
.org 0x100
application_string: .quad 0x500d0668, 0x7c8, application_text, application_end - application_text - 1
bundle_string:      .quad 0x500d0668, 0x7c8, bundle_text, bundle_end - bundle_text - 1
.global session_string
session_string:     .quad 0x500d0668, 0x7c8, session_text, session_end - session_text - 1
.global content_string, app_bundle_string
content_string:     .quad 0x500d0668, 0x7c8, content_text, content_end - content_text - 1
app_bundle_string:  .quad 0x500d0668, 0x7c8, app_bundle_text, app_bundle_end - app_bundle_text - 1
content_ref:        .quad content_string
app_bundle_ref:     .quad app_bundle_string
content_text:       .asciz "kMDItemContentType"
content_end:
app_bundle_text:    .asciz "com.apple.application-bundle"
app_bundle_end:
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
insert_name:   .asciz "_LSSharedFileListInsertItemURL"
remove_name:   .asciz "_LSSharedFileListItemRemove"
resolve_name:  .asciz "_LSSharedFileListItemResolve"
last_name:     .asciz "_kLSSharedFileListItemLast"
handlers_name: .asciz "_LSCopyApplicationURLsForURL"
kind_name:     .asciz "_LSCopyKindStringForURL"
md_create_name: .asciz "_MDItemCreateWithURL"
md_copy_name:   .asciz "_MDItemCopyAttributes"
md_type_name:   .asciz "_MDItemGetTypeID"
content_name:   .asciz "_kMDItemContentType"
app_bundle_name: .asciz "_kUTTypeApplicationBundle"
.section .note.GNU-stack,"",@progbits
