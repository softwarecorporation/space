#include <stdint.h>
#include <string.h>
#include "mbedtls/sha1.h"

/* CommonDigest.h: caller-owned x86_64 CC_SHA1_CTX, including when copied. */
struct cc_sha1 {
    uint32_t h[5], low_bits, high_bits;
    unsigned char block[64];
    int num;
};
_Static_assert(sizeof(struct cc_sha1) == 96, "macOS CC_SHA1_CTX ABI");

static void unpack(mbedtls_sha1_context *m, const struct cc_sha1 *c)
{
    m->total[0] = (c->low_bits >> 3) | (c->high_bits << 29);
    m->total[1] = c->high_bits >> 3;
    memcpy(m->state, c->h, sizeof c->h);
    memcpy(m->buffer, c->block, sizeof c->block);
}

int CC_SHA1_Init(struct cc_sha1 *c)
{
    mbedtls_sha1_context m;
    mbedtls_sha1_starts_ret(&m);
    memset(c, 0, sizeof *c);
    memcpy(c->h, m.state, sizeof c->h);
    return 1;
}

int CC_SHA1_Update(struct cc_sha1 *c, const void *data, uint32_t n)
{
    mbedtls_sha1_context m;
    unpack(&m, c);
    mbedtls_sha1_update_ret(&m, data, n);
    c->low_bits = m.total[0] << 3;
    c->high_bits = (m.total[1] << 3) | (m.total[0] >> 29);
    c->num = m.total[0] & 63;
    memcpy(c->h, m.state, sizeof c->h);
    memcpy(c->block, m.buffer, sizeof c->block);
    return 1;
}

int CC_SHA1_Final(unsigned char out[20], struct cc_sha1 *c)
{
    mbedtls_sha1_context m;
    unpack(&m, c);
    mbedtls_sha1_finish_ret(&m, out);
    mbedtls_sha1_free(&m);
    memset(c, 0, sizeof *c);
    return 1;
}
