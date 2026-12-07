#include <stddef.h>
#include <string.h>
#include "mbedtls/sha1.h"

void mbedtls_platform_zeroize(void *buf, size_t n) {
    volatile unsigned char *p = buf;
    while (n--) *p++ = 0;
}
int xar_sha1_equal(const void *bytes, size_t n, const unsigned char expected[20]) {
    unsigned char digest[20];
    return !mbedtls_sha1_ret(bytes, n, digest) && !memcmp(expected, digest, sizeof digest);
}
