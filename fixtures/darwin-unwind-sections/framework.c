#include "unwind-site.h"

void *framework_pc(const struct mach_header_64 **header) {
    *header = &_mh_dylib_header;
    return (void *)&framework_pc;
}
