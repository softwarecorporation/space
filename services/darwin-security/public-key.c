#include "public-key.h"

#include <mbedtls/asn1.h>
#include <mbedtls/base64.h>

struct span { uint8_t *p, *end; };

static int equal(const uint8_t *a, const uint8_t *b, size_t n)
{
    for (size_t i = 0; i < n; i++) if (a[i] != b[i]) return 0;
    return 1;
}

static int take(struct span *in, int tag, struct span *value)
{
    uint8_t *start = in->p, *p = start;
    size_t n;
    if (mbedtls_asn1_get_tag(&p, in->end, &n, tag) != 0) return 0;
    /* The upstream length reader also accepts non-minimal long forms. */
    if (start[1] >= 128 && (start[2] == 0 || n < 128)) return 0;
    *value = (struct span){p, p + n};
    in->p = value->end;
    return 1;
}

static int integer(struct span *in, struct span *magnitude)
{
    if (!take(in, MBEDTLS_ASN1_INTEGER, magnitude)) return 0;
    uint8_t *p = magnitude->p;
    if (p == magnitude->end || (*p & 0x80)) return 0;
    if (*p == 0) {
        /* Zero is not a DSA parameter; only strip a required sign octet. */
        if (++p == magnitude->end || !(*p & 0x80)) return 0;
        magnitude->p = p;
    }
    return magnitude->end - p > 1 || *p > 1;
}

static int smaller(struct span a, struct span b)
{
    if (a.end - a.p != b.end - b.p) return a.end - a.p < b.end - b.p;
    while (a.p != a.end) {
        if (*a.p != *b.p) return *a.p < *b.p;
        a.p++; b.p++;
    }
    return 0;
}

static size_t modulus_bytes(uint8_t *der, size_t n)
{
    static const uint8_t id_dsa[] = {0x2a, 0x86, 0x48, 0xce, 0x38, 0x04, 0x01};
    const int seq = MBEDTLS_ASN1_CONSTRUCTED | MBEDTLS_ASN1_SEQUENCE;
    struct span input = {der, der + n}, key, alg, oid, params, bits, p, q, g, y;
    if (!take(&input, seq, &key) || input.p != input.end ||
        !take(&key, seq, &alg) || !take(&alg, MBEDTLS_ASN1_OID, &oid) ||
        oid.end - oid.p != sizeof(id_dsa) || !equal(oid.p, id_dsa, sizeof(id_dsa)) ||
        !take(&alg, seq, &params) || alg.p != alg.end ||
        !integer(&params, &p) || !integer(&params, &q) || !integer(&params, &g) ||
        params.p != params.end || !take(&key, MBEDTLS_ASN1_BIT_STRING, &bits) ||
        key.p != key.end || bits.p == bits.end || *bits.p++ != 0 ||
        !integer(&bits, &y) || bits.p != bits.end ||
        !(p.end[-1] & 1) || !(q.end[-1] & 1) ||
        !smaller(q, p) || !smaller(g, p) || !smaller(y, p)) return 0;
    return (size_t)(p.end - p.p);
}

static size_t decode_pem(const uint8_t *src, size_t n, uint8_t *der, size_t capacity)
{
    static const uint8_t begin[] = "-----BEGIN PUBLIC KEY-----";
    static const uint8_t end[] = "-----END PUBLIC KEY-----";
    size_t off = sizeof(begin) - 1;
    if (n < off + 2 + sizeof(end) || !equal(src, begin, off)) return 0;
    if (src[off] == '\r') off++;
    if (src[off++] != '\n') return 0;
    if (src[n-1] == '\n') {
        n--;
        if (src[n-1] == '\r') n--;
    }
    n -= sizeof(end) - 1;
    if (n <= off || !equal(src + n, end, sizeof(end) - 1) || src[n-1] != '\n') return 0;

    /* The pinned decoder skips incomplete final quanta and ignores unused
       pad bits. Check the quartet count and round-trip the last quartet. */
    size_t digits = 0, written, encoded;
    uint8_t last[4], canonical[5];
    for (size_t i = off; i < n; i++) {
        if (src[i] == '\r' || src[i] == '\n') continue;
        if (src[i] == ' ') return 0;
        last[digits++ % 4] = src[i];
    }
    if (!digits || digits % 4 ||
        mbedtls_base64_decode(der, capacity, &written, src + off, n - off) || !written) return 0;
    size_t tail = 1 + (written - 1) % 3;
    if (mbedtls_base64_encode(canonical, sizeof(canonical), &encoded, der + written - tail, tail) ||
        encoded != 4 || !equal(last, canonical, 4)) return 0;
    return written;
}

int decode_dsa_public(const uint8_t *src, size_t length, uint8_t *der,
                      size_t capacity, size_t *used, size_t *block_bytes)
{
    if (!used || !block_bytes) return 0;
    *used = *block_bytes = 0;
    if (!src || !der || !length || length > 8192) return 0;
    if (src[0] == '-') {
        length = decode_pem(src, length, der, capacity);
        if (!length) return 0;
    } else {
        if (length > capacity) return 0;
        for (size_t i = 0; i < length; i++) der[i] = src[i];
    }
    size_t block = modulus_bytes(der, length);
    if (!block) return 0;
    *used = length;
    *block_bytes = block;
    return 1;
}
