#include <stddef.h>
#include <stdint.h>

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
