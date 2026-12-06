#include "darwin-libsystem-lookup.h"

/* NSObject's +alloc zeroes the instance and gives the caller the first reference. */
struct image { const void *isa, *tiff; size_t extra_refs; };
struct image_size { double width, height; };
_Static_assert(sizeof(struct image) == 24, "guest NSImage layout");

#define LIBC(name) libsystem_lookup("_" #name, sizeof("_" #name))

enum { side = 16, pixels = side * side };

/* TIFF 6.0, little-endian x86_64. One top-down chunky strip, straight alpha. */
struct __attribute__((packed)) tiff_header {
    uint16_t order, magic;
    uint32_t ifd;
    uint16_t entries;
    struct { uint16_t tag, type; uint32_t count, value; } entry[14];
    uint32_t next;
    uint16_t bits[4];
    uint32_t dpi[2];
};
struct tiff { struct tiff_header header; uint8_t rgba[4 * pixels]; };
static const struct tiff_header header = {
    .order = 0x4949, .magic = 42, .ifd = offsetof(struct tiff_header, entries), .entries = 14,
    .entry = {
        {256, 3, 1, side}, {257, 3, 1, side},
        {258, 3, 4, offsetof(struct tiff_header, bits)}, {259, 3, 1, 1}, {262, 3, 1, 2},
        {273, 4, 1, offsetof(struct tiff, rgba)}, {277, 3, 1, 4}, {278, 4, 1, side},
        {279, 4, 1, 4 * pixels}, {282, 5, 1, offsetof(struct tiff_header, dpi)},
        {283, 5, 1, offsetof(struct tiff_header, dpi)}, {284, 3, 1, 1},
        {296, 3, 1, 2}, {338, 3, 1, 2},
    },
    .bits = {8, 8, 8, 8}, .dpi = {72, 1},
};

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static int decode_rgb(uint8_t *rgba, const uint8_t *src, size_t length)
{
    /* Classic uncompressed is32 is interleaved xRGB, with alpha in s8mk. */
    if (length == 4 * pixels) {
        for (unsigned i = 0; i < pixels; ++i)
            for (unsigned c = 0; c < 3; ++c) rgba[4*i+c] = src[4*i+c+1];
        return 1;
    }
    /* Each compressed plane must end exactly on a packet boundary. */
    size_t pos = 0;
    for (unsigned c = 0; c < 3; ++c) {
        for (unsigned i = 0; i < pixels;) {
            if (pos == length) return 0;
            unsigned code = src[pos++];
            unsigned run = code < 128 ? code + 1 : code - 125;
            unsigned bytes = code < 128 ? run : 1;
            if (run > pixels - i || bytes > length - pos) return 0;
            for (unsigned j = 0; j < run; ++j)
                rgba[4 * (i + j) + c] = src[pos + (code < 128 ? j : 0)];
            i += run;
            pos += bytes;
        }
    }
    return pos == length;
}

struct file {
    int fd;
    intptr_t (*read)(int, void *, size_t);
    int64_t (*seek)(int, int64_t, int);
};

static int read_exact(const struct file *f, uint8_t *p, size_t n)
{
    while (n) {
        intptr_t got = f->read(f->fd, p, n);
        if (got <= 0 || (size_t)got > n) return 0;
        p += got;
        n -= got;
    }
    return 1;
}

static int read_icon(const struct file *f, uint8_t *rgba)
{
    uint8_t chunk[8];
    uint8_t buf[2 * 3 * pixels]; /* worst case: a one-byte literal packet per sample */
    int64_t end = f->seek(f->fd, 0, 2);
    if (end < 8 || end > UINT32_MAX || f->seek(f->fd, 0, 0) != 0 ||
        !read_exact(f, chunk, 8) || be32(chunk) != 0x69636e73 || be32(chunk + 4) != end) return 0;
    int rgb = 0, mask = 0;
    for (int64_t off = 8; off < end;) {
        if (end - off < 8 || !read_exact(f, chunk, 8)) return 0;
        uint32_t size = be32(chunk + 4);
        if (size < 8 || size > end - off) return 0;
        off += size;
        size -= 8;
        switch (be32(chunk)) {
        case 0x69733332: /* is32 */
            if (rgb || size > sizeof buf || !read_exact(f, buf, size) || !decode_rgb(rgba, buf, size)) return 0;
            rgb = 1;
            break;
        case 0x73386d6b: /* s8mk */
            if (mask || size != pixels || !read_exact(f, buf, size)) return 0;
            for (unsigned i = 0; i < pixels; ++i) rgba[4*i+3] = buf[i];
            mask = 1;
            break;
        default:
            if (f->seek(f->fd, off, 0) != off) return 0;
        }
    }
    return rgb && mask;
}

struct image *image_init_file(struct image *self, const void *cmd, const void *path)
{
    (void)cmd;
    /* libSystem, Foundation NSString, libobjc with bridged NSData, CoreFoundation. */
    const unsigned needed = (1 << 0) | (1 << 2) | (1 << 3) | (1 << 7);
    const unsigned objc = (1 << 3) | (1 << 5); /* bridged NSData and AppKit body selectors */
    if (!self || !path || (*(const uint32_t *)0x4ffffff8 & needed) != needed ||
        (*(const uint32_t *)0x50003ffc & objc) != objc) return NULL;
    uintptr_t (*send)(const void *, const char *, ...) = (void *)0x50003ff0;
    size_t len = send(path, "lengthOfBytesUsingEncoding:", 4UL);
    if (!len || len >= 1024) return NULL; /* Darwin MAXPATHLEN includes the terminator. */
    const char *name = (const char *)send(path, "UTF8String");
    if (!name) return NULL;
    for (size_t i = 0; i < len; ++i) if (!name[i]) return NULL;
    if (name[len]) return NULL;

    int (*open_file)(const char *, int) = LIBC(open);
    int (*close_file)(int) = LIBC(close);
    struct file f = {.read = LIBC(read), .seek = LIBC(lseek)};
    const void *(*create)(const void *, const uint8_t *, long) = CF(CFDataCreate);
    void (*release)(const void *) = CF(CFRelease);
    if (!open_file || !close_file || !f.read || !f.seek || !create || !release) return NULL;
    f.fd = open_file(name, 0);
    if (f.fd < 0) return NULL;
    struct tiff t;
    int ok = read_icon(&f, t.rgba);
    if (close_file(f.fd) < 0 || !ok) return NULL;
    for (size_t i = 0; i < sizeof header; ++i)
        ((uint8_t *)&t.header)[i] = ((const uint8_t *)&header)[i];
    const void *data = create(NULL, (const uint8_t *)&t, sizeof t);
    if (!data) return NULL;
    if (self->tiff) release(self->tiff);
    self->tiff = data;
    return self;
}

const void *image_tiff(const struct image *self, const void *cmd)
{
    (void)cmd;
    return self->tiff;
}

struct image_size image_size(const struct image *self, const void *cmd)
{
    (void)cmd;
    double size = self->tiff ? side : 0;
    return (struct image_size){size, size};
}

struct image *image_retain(struct image *self, const void *cmd)
{
    (void)cmd;
    if (self->extra_refs == SIZE_MAX) return NULL;
    ++self->extra_refs;
    return self;
}

void image_release(struct image *self, const void *cmd)
{
    (void)cmd;
    if (self->extra_refs) --self->extra_refs;
    else if (self->tiff) {
        /* Both exports were verified before publishing the owned CFData. */
        void (*release)(const void *) = CF(CFRelease);
        release(self->tiff);
        self->tiff = NULL;
    }
}
