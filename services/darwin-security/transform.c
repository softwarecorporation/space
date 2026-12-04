#include <stddef.h>
#include <stdint.h>
#include "mbedtls/sha1.h"

extern const void *const kSecDigestSHA1, *const kSecTransformInputAttributeName;

enum { slot_base = 0x50008000, digest_tag = 0x53445431, max_input = 32 };
struct slot {
    uint64_t refs;
    uint32_t tag;
    int32_t length; /* -1: unset, 0..32: ready, -2: executed */
    uint8_t input[max_input], reserved[16];
};
_Static_assert(sizeof(struct slot) == 64 && offsetof(struct slot, tag) == 8, "shared CF slot ABI");

static int live_transform(const struct slot *t)
{
    uintptr_t addr = (uintptr_t)t;
    return addr - slot_base < 4096 && !(addr % sizeof *t) && t->refs && t->tag == digest_tag;
}

/* Bind by exact name (including NUL), only within the immutable CF provider page. */
static void *cf_export(const char *name, size_t size)
{
    const char *page = (const char *)0x50007000;
    const uint32_t *words = (const uint32_t *)page;
    for (size_t i = 0; i < 8; i++) if (page[i] != "SPDYLIB1"[i]) return NULL;
    uint32_t count = words[3];
    if (words[2] || count > (4096 - 16) / 8) return NULL;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t key = words[4 + 2*i], entry = words[5 + 2*i];
        if (key > 4096 - size || entry >= 4096) continue;
        size_t j = 0;
        while (j < size && page[key + j] == name[j]) ++j;
        if (j == size) return (void *)(page + entry);
    }
    return NULL;
}
#define CF(name) cf_export("_" #name, sizeof("_" #name))

unsigned long SecDigestTransformGetTypeID(void) { return digest_tag; }

struct slot *SecDigestTransformCreate(const void *algorithm, long length, void **error)
{
    if (error || algorithm != kSecDigestSHA1 || (length != 0 && length != 20)) return NULL;
    for (unsigned i = 0; i < 64; i++) {
        struct slot *t = (struct slot *)slot_base + i;
        if (!t->refs) {
            t->length = -1;
            t->tag = digest_tag;
            t->refs = 1;
            return t;
        }
    }
    return NULL;
}

uint8_t SecTransformSetAttribute(struct slot *t, const void *key, const void *value, void **error)
{
    if (error || key != kSecTransformInputAttributeName || !live_transform(t) || t->length < -1)
        return 0;
    unsigned long (*data_type)(void) = CF(CFDataGetTypeID);
    unsigned long (*type)(const void *) = CF(CFGetTypeID);
    long (*length)(const void *) = CF(CFDataGetLength);
    const uint8_t *(*bytes)(const void *) = CF(CFDataGetBytePtr);
    if (!value || !data_type || !type || !length || !bytes) return 0;
    unsigned long expected = data_type();
    if (!expected || type(value) != expected) return 0;
    long n = length(value);
    if (n < 0 || n > max_input) return 0;
    const uint8_t *p = bytes(value);
    if (n && !p) return 0;
    for (long i = 0; i < n; i++) t->input[i] = p[i];
    t->length = (int32_t)n;
    return 1;
}

void *SecTransformExecute(struct slot *t, void **error)
{
    if (error || !live_transform(t) || t->length < 0 || t->length > max_input) return NULL;
    void *(*data_create)(const void *, const uint8_t *, long) = CF(CFDataCreate);
    if (!data_create) return NULL;
    uint8_t digest[20];
    size_t length = (size_t)t->length;
    t->length = -2;
    if (mbedtls_sha1_ret(t->input, length, digest)) return NULL;
    return data_create(NULL, digest, sizeof digest);
}

/* Freestanding dependencies of Mbed TLS; no allocator or libc imports. */
void *memcpy(void *dst, const void *src, size_t n)
{
    for (size_t i = 0; i < n; i++) ((uint8_t *)dst)[i] = ((const uint8_t *)src)[i];
    return dst;
}
void *memset(void *dst, int c, size_t n)
{
    for (size_t i = 0; i < n; i++) ((uint8_t *)dst)[i] = (uint8_t)c;
    return dst;
}
void mbedtls_platform_zeroize(void *dst, size_t n)
{
    volatile uint8_t *p = dst;
    while (n--) *p++ = 0;
}
