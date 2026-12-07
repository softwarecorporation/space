#ifndef SPACE_DARWIN_DESIGNATED_H
#define SPACE_DARWIN_DESIGNATED_H

#include <stdint.h>

/* read_at returns 1 for a full read from a stable file. On success out holds
   the complete serialized Requirement, including magic, length and kind.
   On failure *n is zero and out must be ignored. No signature is verified. */
int designated_read(int fd, uint32_t size,
                    int (*read_at)(int fd, uint32_t off, void *out, uint32_t n),
                    uint8_t *out, uint32_t cap, uint32_t *n);

/* Renders one serialized expression Requirement without evaluating it. Input
   and output must not overlap. On success out holds NUL-terminated text; on
   failure out is empty if capacity permits. Unknown renderings are refused. */
int designated_text(const uint8_t *blob, uint32_t size, char *out, uint32_t capacity);

/* Copies the primary CodeDirectory identifier (1..255 bytes plus NUL), or
   leaves identifier unchanged on error. Same stable-file callback as above.
   The identifier is unverified metadata, not evidence of signer or trust. */
int signing_identity_read(int fd, uint32_t size,
                          int (*read_at)(int fd, uint32_t off, void *out, uint32_t n),
                          char *identifier, uint32_t capacity);

/* Absolute offsets into the same immutable thin file. A zero page shift means
   one slot for the whole signed range. Selection alone does not verify it. */
struct signing_directory {
    uint32_t offset, length, hashes, limit, signature_start;
    uint8_t type, width, page_shift;
};
int signing_directory_read(int fd, uint32_t size,
                           int (*read_at)(int fd, uint32_t off, void *out, uint32_t n),
                           struct signing_directory *out);

#endif
