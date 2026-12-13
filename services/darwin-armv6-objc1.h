#ifndef SPACE_DARWIN_ARMV6_OBJC1_H
#define SPACE_DARWIN_ARMV6_OBJC1_H
#include "darwin-armv6-macho.h"

/* Activation-private RW/NX provider extents, checked against guest C layouts. */
enum { arm_foundation_bytes=59312, arm_uikit_bytes=448 };
enum { arm_initial_frame_offset=arm_foundation_bytes-4 };

/* Immutable, already connected ARM records from a selected provider. */
enum { arm_objc1_provider_capacity=53 };
struct arm_objc1_provider {
    const unsigned char *bytes;
    uint32_t base, size;
    const uint32_t *class_va;
    unsigned count;
    uint32_t protocol_isa; /* Provided only by the selected libobjc image. */
};
struct arm_objc1_links {
    unsigned count;
    struct { uint32_t slot, value; } patch[192];
    const char *owner, *missing; /* Bounded strings borrowed from file, for refusal. */
    const char *ivar, *ivar_type, *unregistered_protocol;
    uint32_t unsupported_section, registered_protocol;
    /* Instance categories prepend methods to an activation-local copy of
     * each target's list. Offsets below are bytes into the sealed page. */
    unsigned categories, list_bytes;
    struct { uint32_t cls, offset; } category[16];
    unsigned char lists[arm_vm_page_size];
};
enum arm_objc1_use { arm_objc1_execution, arm_objc1_inspection };
/* Input must be the exact bytes validated by arm_inspect. No mutation on inspection. */
int arm_objc1_links(const unsigned char *file, const struct arm_image *plan,
                    const struct arm_objc1_provider *providers, unsigned count,
                    enum arm_objc1_use use, struct arm_objc1_links *out);
#endif
