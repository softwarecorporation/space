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

/* Verify a DER DSA signature over an already-computed SHA-1 digest. Each
   DER input is bounded to 2048 bytes. Accepts 1024-, 2048- or 4096-bit p
   and 160-bit q. Returns 1 on match, 0 on mismatch (including a positive
   scalar >= q), negative for malformed or unsupported inputs. */
int verify_dsa_sha1(const uint8_t *der, size_t der_n, const uint8_t *sig,
                    size_t sig_n, const uint8_t hash[20]);

/* Internal DER-to-arithmetic boundary: positive, canonical magnitudes. */
struct dsa_span { const uint8_t *p, *end; };
struct dsa_public { struct dsa_span p, q, g, y; };
int dsa_verify_numbers(const struct dsa_public *key, struct dsa_span r,
                       struct dsa_span s, const uint8_t hash[20]);

#endif
