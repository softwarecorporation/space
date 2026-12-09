bits 64
%include "darwin-objc-root-layout.inc"
section .provider progbits alloc exec nowrite align=16
global provider_header
provider_header: db 'SPDYLIB1'
dd 0, (exports_end-exports)/8
exports:
%macro entry 1
    dd %1_name-$$, %1_entry-$$
%endmacro
    entry SecDigestTransformCreate
    entry SecDigestTransformGetTypeID
    entry SecTransformSetAttribute
    entry SecTransformExecute
    entry kSecDigestSHA1
    entry kSecTransformInputAttributeName
    entry AuthorizationCreate
    entry AuthorizationCopyRights
    entry AuthorizationFreeItemSet
    entry AuthorizationFree
    entry AuthorizationExecuteWithPrivileges
    entry SecStaticCodeCreateWithPath
    entry SecStaticCodeGetTypeID
    entry SecCodeCopyDesignatedRequirement
    entry SecRequirementGetTypeID
    entry SecRequirementCopyData
    entry SecRequirementCopyString
    entry SecCodeCopySigningInformation
    entry kSecCodeInfoIdentifier
    entry kSecCodeInfoMainExecutable
    entry kSecCodeInfoUnique
    entry SecItemImport
    entry SecItemExport
    entry SecKeyGetTypeID
    entry SecKeyGetBlockSize
    entry SecStaticCodeCheckValidityWithErrors
    entry SecTransformCreateGroupTransform
    entry SecTransformCreateReadTransformWithReadStream
    entry SecTransformConnectTransforms
    entry kSecTransformOutputAttributeName
    entry SecVerifyTransformCreate
exports_end:

%macro function 1
    extern %1
    %1_name: db '_', %str(%1), 0
    %1_entry: jmp %1
%endmacro
function SecDigestTransformCreate
function SecDigestTransformGetTypeID
function SecTransformSetAttribute
function SecTransformExecute
function AuthorizationCreate
function AuthorizationCopyRights
function AuthorizationFreeItemSet
function AuthorizationFree
function AuthorizationExecuteWithPrivileges
function SecStaticCodeCreateWithPath
function SecStaticCodeGetTypeID
function SecCodeCopyDesignatedRequirement
function SecRequirementGetTypeID
function SecRequirementCopyData
function SecRequirementCopyString
function SecCodeCopySigningInformation
function SecItemImport
function SecItemExport
function SecKeyGetTypeID
function SecKeyGetBlockSize
function SecStaticCodeCheckValidityWithErrors
function SecTransformCreateGroupTransform
function SecTransformCreateReadTransformWithReadStream
function SecTransformConnectTransforms
function SecVerifyTransformCreate

; Darwin imports the address of a CFStringRef variable, not its value.
%macro string_constant 2
    %1_name: db '_', %str(%1), 0
    align 8, db 0
    global %1
    %1_entry:
    %1: dq %1_object
    %1_object: dq DARWIN_STRING_CLASS, %1_bytes
    %1_bytes: db %2, 0
%endmacro
string_constant kSecDigestSHA1, 'SHA1 Digest'
string_constant kSecTransformInputAttributeName, 'INPUT'
string_constant kSecTransformOutputAttributeName, 'OUTPUT'
string_constant kSecCodeInfoIdentifier, 'identifier'
string_constant kSecCodeInfoMainExecutable, 'main-executable'
string_constant kSecCodeInfoUnique, 'unique'

; libobjc accepts selectors in the mapped provider header, not the Security body.
global alloc_sel, init_pairs_sel
alloc_sel: db 'alloc',0
init_pairs_sel: db 'initWithObjects:forKeys:count:',0

extern provider_image_size
times 4088-($-$$) db 0
dd provider_image_size
db 'SCW1'                       ; serialized transform state and unique handle release

section .license progbits alloc noexec nowrite
db 'Copyright The Mbed TLS Contributors; used under Apache-2.0.', 0
incbin 'mbedtls/LICENSE.Apache-2.0'
db 0
section .note.GNU-stack noalloc noexec nowrite progbits
