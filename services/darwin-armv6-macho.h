#ifndef SPACE_DARWIN_ARMV6_MACHO_H
#define SPACE_DARWIN_ARMV6_MACHO_H
#include <stdint.h>

enum { arm_vm_page_shift = 12, arm_vm_page_size = 1 << arm_vm_page_shift, arm_vm_page_mask = arm_vm_page_size - 1 };
/* Successful inspection borrows file bytes, never grants execution. */
enum { arm_image_limit = 65536, arm_max_sections = 64, arm_max_refs = 256 };
enum arm_role { ordinary, instructions, cstrings, constant_strings, common_storage, objc_class, objc_meta, objc_refs, objc_sels,
                objc_imeth, objc_cmeth, objc_modules, objc_symbols, objc_image_info, objc_ivars,
                objc_cat_imeth, objc_protocol, objc_category, objc_unknown };
struct arm_section { uint32_t va, size, offset, flags, first, stride, prot; enum arm_role role; };
#define ARM_EXTERNAL_VANILLA UINT32_MAX
struct arm_reference { uint32_t va, kind, ordinal, addend; const char *name; int literal_isa; };
struct arm_image {
    uint32_t entry, segments, sections, libraries, imports, refs, indirect, relocations;
    uint32_t header_va, header_size, pagezero_bytes, dyld_section;
    const char *library[32];
    uint32_t compatibility[32],current[32],timestamp[32];
    struct arm_section section[arm_max_sections];
    struct arm_reference ref[arm_max_refs];
    int layout_supported; /* Image semantics; provider and import checks are separate. */
};
int arm_inspect(const unsigned char *file, uint32_t bytes, struct arm_image *out);
#endif
