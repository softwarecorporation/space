#ifndef SPACE_DARWIN_ARMV6_OBJC1_H
#define SPACE_DARWIN_ARMV6_OBJC1_H
#include "darwin-armv6-macho.h"

/* Immutable, already connected ARM records from a selected provider. */
struct arm_objc1_provider {
    const unsigned char *bytes;
    uint32_t base, size;
    const uint32_t *class_va;
    unsigned count;
};
struct arm_objc1_links {
    unsigned count;
    struct { uint32_t slot, value; } patch[192];
    const char *owner, *missing; /* Bounded strings borrowed from file, for refusal. */
    uint32_t unsupported_section;
};
/* Input must be the exact bytes validated by arm_inspect. No mutation on inspection. */
int arm_objc1_links(const unsigned char *file, const struct arm_image *plan,
                    const struct arm_objc1_provider *providers, unsigned count, struct arm_objc1_links *out);
#endif
