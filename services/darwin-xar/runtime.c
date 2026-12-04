#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "mbedtls/sha1.h"

void *memset(void *dst, int c, size_t n) {
    unsigned char *d = dst;
    while (n--) *d++ = (unsigned char)c;
    return dst;
}
void *memcpy(void *dst, const void *src, size_t n) {
    unsigned char *d = dst;
    const unsigned char *s = src;
    while (n--) *d++ = *s++;
    return dst;
}
void *memmove(void *dst, const void *src, size_t n) {
    unsigned char *d = dst;
    const unsigned char *s = src;
    if ((uintptr_t)d < (uintptr_t)s) {
        while (n--) *d++ = *s++;
    } else {
        while (n) { --n; d[n] = s[n]; }
    }
    return dst;
}
int memcmp(const void *a, const void *b, size_t n) {
    const unsigned char *x = a, *y = b;
    while (n--) { int d = *x++ - *y++; if (d) return d; }
    return 0;
}
size_t strlen(const char *s) {
    size_t len = 0;
    while (s[len]) len++;
    return len;
}
int strncmp(const char *a, const char *b, size_t n) {
    while (n--) {
        unsigned char c = *a++, d = *b++;
        if (c != d || !c) return c - d;
    }
    return 0;
}
int strcmp(const char *a, const char *b) { return strncmp(a, b, SIZE_MAX); }

/* All blocks belong to the private linker-bounded heap. Merge adjacent free
 * blocks during the next allocation search; no guest path is allocated here. */
struct block { size_t len, busy; };
extern unsigned char heap_start[], heap_end[];
_Static_assert(sizeof(struct block) == 16, "heap alignment");

void *malloc(size_t size) {
    size_t capacity = (uintptr_t)heap_end - (uintptr_t)heap_start;
    if (size > capacity - sizeof(struct block)) return NULL;
    size_t want = ((size ? size : 1) + 15) & ~(size_t)15;
    struct block *b = (void *)heap_start;
    if (!b->len) b->len = capacity - sizeof *b;
    while ((uintptr_t)b < (uintptr_t)heap_end) {
        unsigned char *data = (void *)(b + 1);
        struct block *next = (void *)(data + b->len);
        if (!b->busy) {
            while ((uintptr_t)next < (uintptr_t)heap_end && !next->busy) {
                b->len += sizeof *next + next->len;
                next = (void *)(data + b->len);
            }
            if (b->len >= want) {
                if (b->len - want >= sizeof *b + 16) {
                    struct block *rest = (void *)(data + want);
                    *rest = (struct block){b->len - want - sizeof *rest, 0};
                    b->len = want;
                }
                b->busy = 1;
                return data;
            }
        }
        b = next;
    }
    return NULL;
}
void free(void *ptr) {
    if (ptr) ((struct block *)ptr)[-1].busy = 0;
}
void *calloc(size_t count, size_t size) {
    if (size && count > SIZE_MAX / size) return NULL;
    size_t n = count * size;
    void *p = malloc(n);
    return p ? memset(p, 0, n) : NULL;
}
void *realloc(void *ptr, size_t n) {
    if (!ptr) return malloc(n);
    if (!n) { free(ptr); return NULL; }
    size_t old = ((struct block *)ptr)[-1].len;
    if (old >= n) return ptr;
    void *p = malloc(n);
    if (p) { memcpy(p, ptr, old); free(ptr); }
    return p;
}

void mbedtls_platform_zeroize(void *buf, size_t n) {
    volatile unsigned char *p = buf;
    while (n--) *p++ = 0;
}
int xar_sha1_equal(const void *bytes, size_t n, const unsigned char expected[20]) {
    unsigned char digest[20];
    return !mbedtls_sha1_ret(bytes, n, digest) && !memcmp(expected, digest, sizeof digest);
}
