/* The resource codec consumes the loaded libz. A checksum-only page, or a missing
 * mapping, refuses decompression before any row can be presented. */
#include "darwin-libsystem-lookup.h"
#include <zlib.h>

static void *lookup(const char *symbol, size_t size)
{
    if (!(*(const uint32_t *)0x4ffffff8 & (1u << 17))) return NULL;
    return provider_lookup((const char *)0x5009e000, symbol, size);
}

int inflateInit2_(z_streamp stream, int bits, const char *version, int size)
{
    int (*fn)(z_streamp,int,const char *,int) = lookup("_inflateInit2_", sizeof "_inflateInit2_");
    return fn ? fn(stream,bits,version,size) : Z_VERSION_ERROR;
}

int inflate(z_streamp stream, int flush)
{
    int (*fn)(z_streamp,int) = lookup("_inflate", sizeof "_inflate");
    return fn ? fn(stream,flush) : Z_STREAM_ERROR;
}

int inflateEnd(z_streamp stream)
{
    int (*fn)(z_streamp) = lookup("_inflateEnd", sizeof "_inflateEnd");
    return fn ? fn(stream) : Z_STREAM_ERROR;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *x = a, *y = b;
    while (n--) { int d = *x++ - *y++; if (d) return d; }
    return 0;
}

/* Another freestanding archive codec may supply the shared memory routine. */
__attribute__((weak)) void *memcpy(void *dest, const void *src, size_t n)
{
    unsigned char *d = dest;
    const unsigned char *s = src;
    while (n--) *d++ = *s++;
    return dest;
}
