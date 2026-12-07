#ifndef SPACE_DARWIN_DESIGNATED_H
#define SPACE_DARWIN_DESIGNATED_H

#include <stdint.h>

/* read_at returns 1 for a full read from a stable file. On success out holds
   the complete serialized Requirement, including magic, length and kind.
   On failure *n is zero and out must be ignored. No signature is verified. */
int designated_read(int fd, uint32_t size,
                    int (*read_at)(int fd, uint32_t off, void *out, uint32_t n),
                    uint8_t *out, uint32_t cap, uint32_t *n);

#endif
