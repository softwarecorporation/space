#ifndef SPACE_DARWIN_PUBLIC_KEY_H
#define SPACE_DARWIN_PUBLIC_KEY_H

#include <stddef.h>
#include <stdint.h>

/* Decode one parameter-bearing id-dsa SubjectPublicKeyInfo, at most 8192
   input bytes. src and der are separate buffers. On success *used is the
   exact DER size, and *block_bytes is the unsigned byte width of p. On
   failure both sizes are zero and der must be ignored. This checks encoding
   and integer ranges, not primality, subgroup membership or trust. */
int decode_dsa_public(const uint8_t *src, size_t length, uint8_t *der,
                      size_t capacity, size_t *used, size_t *block_bytes);

#endif
