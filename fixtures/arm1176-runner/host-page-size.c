#include "../../services/darwin-armv6-macho.h"

/* Public libsyscall host_page_size is a local query, not a host-port RPC. */
int host_page_size(unsigned host, unsigned *out) {
    (void)host;
    *out = arm_vm_page_size;
    return 0;
}
