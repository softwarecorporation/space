#ifndef SPACE_DARWIN_ASSET_CATALOG_H
#define SPACE_DARWIN_ASSET_CATALOG_H
#include <stdint.h>

/* All memory and I/O belong to the caller. read_at returns the actual byte
 * count (short reads are errors). Offsets are relative to Assets.car. */
typedef struct {
    void *ctx;
    int (*read_at)(void *ctx, uint32_t offset, void *dst, uint32_t bytes);
    uint32_t size;
} SpaceCarFile;
typedef union { uint64_t align; unsigned char bytes[65536]; } SpaceCarScratch;

/* Rows are top-down, tightly packed premultiplied BGRA, valid only during
 * the call. Return 1 to continue. Publish the result ONLY after successful
 * return: the final gzip trailer may invalidate rows already delivered. */
typedef int (*SpaceCarRow)(void *ctx, unsigned y, unsigned width,
                           unsigned height, const unsigned char *bgra);
int space_car_decode(const SpaceCarFile *file, const char *asset, unsigned scale,
                     SpaceCarScratch *scratch, SpaceCarRow row, void *ctx);

/* Small, standalone 1x representations. No loan, streaming window or
 * display scratch needed. Returns dimensions only after gzip validation. */
int space_car_icon(const SpaceCarFile *file,const char *asset,unsigned char *bgra,
                   unsigned capacity,unsigned *width,unsigned *height);

/* Destructively compact a 32x32 PNG and emit 16x16 straight RGBA8. */
int space_ic11_icon(unsigned char *png,uint32_t size,unsigned char *rgba);

/* Optional SpaceCarRow sink. Top-left image origin relative to destination;
 * set dst to a subrectangle to impose a smaller clip. Stride/size in bytes.
 * Destination XRGB8888 (little endian); source-over an opaque background. */
typedef struct {
    unsigned char *dst;
    uint32_t size, stride, width, height;
    int x, y;
} SpaceCarClip;
int space_car_compose_row(void *clip, unsigned y, unsigned width,
                          unsigned height, const unsigned char *bgra);
#endif
