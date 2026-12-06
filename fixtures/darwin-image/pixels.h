// Read baseline TIFF strip data directly, independently of the image provider.
#include <stddef.h>
#include <stdint.h>

struct tiff {
    const uint8_t *bytes;
    size_t size;
    int le;
    uint32_t directory;
    unsigned entries;
};

static uint16_t u16(struct tiff t, const uint8_t *p) {
    return t.le ? p[0] | (p[1] << 8) : (p[0] << 8) | p[1];
}

static uint32_t u32(struct tiff t, const uint8_t *p) {
    uint32_t a = u16(t, p), b = u16(t, p + 2);
    return t.le ? a | (b << 16) : (a << 16) | b;
}

static int header(const uint8_t *p, size_t n) {
    return p && n >= 8 && ((p[0] == 'I' && p[1] == 'I' && p[2] == 42 && p[3] == 0) ||
                           (p[0] == 'M' && p[1] == 'M' && p[2] == 0 && p[3] == 42));
}

// Fetch one SHORT or LONG (including vector elements). Use the supplied TIFF
// default only when the tag is absent, not when the value has an invalid shape.
static int64_t field(struct tiff t, unsigned tag, unsigned count, unsigned i, int fallback) {
    const uint8_t *e = t.bytes + t.directory + 2;
    for (unsigned j = 0; j < t.entries; ++j, e += 12) {
        if (u16(t, e) != tag) continue;
        unsigned type = u16(t, e + 2), width = type == 3 ? 2 : 4;
        if ((type != 3 && type != 4) || u32(t, e + 4) != count) return -1;
        const uint8_t *p = e + 8;
        if (count * width > 4) {
            uint32_t offset = u32(t, p);
            if (offset > t.size || count * width > t.size - offset) return -1;
            p = t.bytes + offset;
        }
        return type == 3 ? u16(t, p + i * width) : u32(t, p + i * width);
    }
    return fallback;
}

static int pixels(const uint8_t *p, size_t n, unsigned k) {
    if (!header(p, n)) return 0;
    struct tiff t = {p, n, p[0] == 'I', 0, 0};
    t.directory = u32(t, p + 4);
    if (t.directory < 8 || t.directory > n - 6) return 0;
    t.entries = u16(t, p + t.directory);
    if (t.entries > (n - t.directory - 6) / 12) return 0;
    if (field(t, 256, 1, 0, -1) != 16 || field(t, 257, 1, 0, -1) != 16 ||
        field(t, 259, 1, 0, 1) != 1 || field(t, 262, 1, 0, -1) != 2 ||
        field(t, 274, 1, 0, 1) != 1 || field(t, 277, 1, 0, 1) != 4 ||
        field(t, 284, 1, 0, 1) != 1 || field(t, 338, 1, 0, -1) != 2) return 0;
    for (unsigned c = 0; c < 4; ++c)
        if (field(t, 258, 4, c, -1) != 8) return 0;

    int64_t rows = field(t, 278, 1, 0, 16);
    if (rows <= 0) return 0;
    unsigned height = rows < 16 ? (unsigned)rows : 16;
    unsigned strips = (16 + height - 1) / height;
    for (unsigned s = 0; s < strips; ++s) {
        unsigned y0 = s * height, y1 = y0 + height > 16 ? 16 : y0 + height;
        unsigned bytes = (y1 - y0) * 16 * 4;
        int64_t offset = field(t, 273, strips, s, -1);
        if (offset < 0 || (size_t)offset > n || bytes > n - (size_t)offset ||
            field(t, 279, strips, s, -1) != bytes) return 0;
        const uint8_t *pixel = p + offset;
        for (unsigned y = y0; y < y1; ++y) {
            for (unsigned x = 0; x < 16; ++x, pixel += 4) {
                if (pixel[0] != (uint8_t)(31 + 9*y + 71*k) ||
                    pixel[1] != (uint8_t)(7*x + 3*y + 29*k) ||
                    pixel[2] != (uint8_t)(189 - 3*x - 5*y + 23*k) ||
                    pixel[3] != (uint8_t)(17*x + 37*y + 43*k)) return 0;
            }
        }
    }
    return 1;
}
