#ifndef SPACE_DARWIN_ARMV6_OBJC1_H
#define SPACE_DARWIN_ARMV6_OBJC1_H
#include "darwin-armv6-macho.h"

struct arm_objc1_links {
    unsigned count;
    struct { uint32_t slot, value; } patch[192];
    const char *owner, *missing; /* Bounded strings borrowed from file, for refusal. */
};
/* Input must be the exact bytes validated by arm_inspect. No mutation on inspection. */
int arm_objc1_links(const unsigned char *file, const struct arm_image *plan, struct arm_objc1_links *out);
#endif
