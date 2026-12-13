/* NSObject's +alloc zeroes the instance and gives the caller the first reference. */
struct image { const void *isa, *tiff; size_t reserved; double w,h; signed char is_template; };
struct image_size { double width, height; };
_Static_assert(sizeof(struct image) == 48, "guest NSImage layout");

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

struct file {
    int fd;
    intptr_t (*read)(int, void *, size_t);
    int64_t (*seek)(int, int64_t, int);
};

static __attribute__((noinline)) int read_exact(const struct file *f, uint8_t *p, size_t n)
{
    while (n) {
        intptr_t got = f->read(f->fd, p, n);
        if (got <= 0 || (size_t)got > n) return 0;
        p += got;
        n -= got;
    }
    return 1;
}
