.section .provider,"a",@progbits
header:
    .ascii "SPDYLIB1"
    .long 0, 6
    .long name - header, UCKeyTranslate - header
    .long path_ref - header, FSPathMakeRef - header
    .long path_options - header, FSPathMakeRefWithOptions - header
    .long copy_object - header, FSCopyObjectSync - header
    .long find_folder - header, FSFindFolder - header
    .long catalog_info - header, FSGetCatalogInfo - header
    .ascii "CSV1"   /* Stateless layout and package-reference operations. */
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
.section .note.GNU-stack,"",@progbits
