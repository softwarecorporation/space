/* Share the checked symbol-table walk across all three provider headers;
 * inlining a copy at each lookup would spill the AppKit body into a new page. */
#pragma clang attribute push(__attribute__((noinline)), apply_to=function)
#include "darwin-libsystem-lookup.h"
#pragma clang attribute pop
#include "darwin-launch-slot.h"

/* The immediate controller forwards to the selected current-application store.
 * Its accessor owns no values and doesn't acquire a preferences service. */
extern void appkit_unsupported(void) __attribute__((noreturn, visibility("hidden")));

const void *standard_defaults(void)
{
    if (!(*(const uint64_t *)0x4ffffff8 & (1u << 7))) appkit_unsupported();
    const void *cls = CF(OBJC_CLASS_$_NSUserDefaults);
    if (!cls) appkit_unsupported();
    const void *(*send)(const void *, const char *) = (void *)0x50003ff0;
    return send(cls, "standardUserDefaults");
}

const void *defaults_proxy_get(const void *self, const void *cmd, const void *key)
{
    (void)self; (void)cmd;
    const void *(*send)(const void *, const char *, const void *) = (void *)0x50003ff0;
    return send(standard_defaults(), "objectForKey:", key);
}

void defaults_proxy_set(const void *self, const void *cmd, const void *value, const void *key)
{
    (void)self; (void)cmd;
    void (*send)(const void *, const char *, const void *, const void *) = (void *)0x50003ff0;
    send(standard_defaults(), "setObject:forKey:", value, key);
}

typedef void *(*object_send)(const void *, const char *, ...);
static object_send const appkit_send = (object_send)0x50003ff0;

extern __attribute__((visibility("hidden"))) const char workspace_class[];

struct darwin_launch_slot *workspace_shared(const void *cls)
{
    if (cls != workspace_class || !(*(const uint32_t *)0x50003ffc & 2)) appkit_unsupported();
    struct darwin_launch_slot *workspace = darwin_launch_slot(cls, NULL);
    if (!workspace) appkit_unsupported();
    return workspace;
}

const void *workspace_center(struct darwin_launch_slot *workspace)
{
    if (workspace != workspace_shared(workspace_class)) appkit_unsupported();
    if (!workspace->value) {
        if (!(*(const uint32_t *)0x4ffffff8 & (1 << 2)) || !(*(const uint32_t *)0x50003ffc & 128)) appkit_unsupported();
        static const char symbol[] = "_OBJC_CLASS_$_NSNotificationCenter";
        const void *cls = provider_lookup((const char *)0x50002000, symbol, sizeof symbol);
        if (!cls) appkit_unsupported();
        /* The workspace owns a center, not observers in Foundation's default center. */
        workspace->value = appkit_send(cls, "new");
        if (!workspace->value) appkit_unsupported();
    }
    return workspace->value;
}

/* Detached NSWindowController: no window service or nib unarchiver. The
 * controller owns its copied nib name, but not the nib's file owner. */
struct window_controller { const void *isa, *name, *owner; size_t extra_refs; };
_Static_assert(sizeof(struct window_controller) == 32, "guest NSWindowController layout");

struct window_controller *wc_init_window(struct window_controller *self, const void *cmd, const void *window)
{
    (void)cmd;
    if (window) appkit_unsupported(); /* Can't attach a controller to a live NSWindow. */
    self->owner = self;
    return self;
}

void *wc_init(struct window_controller *self, const void *cmd)
{
    (void)cmd;
    return appkit_send(self, "initWithWindow:", NULL);
}

void *wc_init_name(struct window_controller *self, const void *cmd, const void *name)
{
    (void)cmd;
    return appkit_send(self, "initWithWindowNibName:owner:", name, self);
}

struct window_controller *wc_init_name_owner(struct window_controller *self, const void *cmd,
    const void *name, const void *owner)
{
    (void)cmd;
    if (!name || !owner) appkit_unsupported();
    self = appkit_send(self, "initWithWindow:", NULL);
    if (self) {
        self->name = appkit_send(name, "copy");
        if (!self->name) appkit_unsupported();
        self->owner = owner;
    }
    return self;
}

const void *wc_nib_name(const struct window_controller *self, const void *cmd) { (void)cmd; return self->name; }
const void *wc_owner(const struct window_controller *self, const void *cmd) { (void)cmd; return self->owner; }

signed char wc_loaded(const struct window_controller *self, const void *cmd)
{
    (void)cmd;
    return appkit_send(self, "windowNibName") == NULL; /* no nib to load is YES, even without a window */
}

void *wc_window(const struct window_controller *self, const void *cmd)
{
    (void)cmd;
    if (appkit_send(self, "windowNibName")) appkit_unsupported();
    return NULL;
}

struct window_controller *wc_retain(struct window_controller *self, const void *cmd)
{
    (void)cmd;
    if (self->extra_refs == SIZE_MAX) appkit_unsupported();
    ++self->extra_refs;
    return self;
}

void wc_release(struct window_controller *self, const void *cmd)
{
    (void)cmd;
    if (self->extra_refs) --self->extra_refs;
    else {
        const void *name = self->name;
        self->name = NULL;
        self->owner = NULL;
        ((void (*)(const void *, const char *))0x50003ff0)(name, "release");
    }
}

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

/* Detached equalities: assign item pointers, no installation or solver state. */
struct constraint {
    const void *isa, *first, *second;
    double constant;
    float priority;
    int first_attr, second_attr;
};
_Static_assert(sizeof(struct constraint) == 48, "guest NSLayoutConstraint layout");
/* Local symbols in the flat image: take the class address, not a GOT load. */
extern __attribute__((visibility("hidden"))) const char view_class[], constraint_class[];

typedef const void *(*class_query)(const void *);
static __attribute__((noinline)) int is_view(const void *item, class_query object_class, class_query superclass)
{
    const void *cls = object_class(item);
    for (unsigned depth = 0; cls && depth < 64; ++depth) {
        if (cls == view_class) return 1;
        cls = superclass(cls);
    }
    return 0;
}

enum { no_attribute = 0, top = 3, bottom = 4, width = 7, height = 8 };
struct constraint *constraint_create(const void *self, const void *cmd, const void *first,
    long a, long relation, const void *second, long b, double multiplier, double constant)
{
    (void)cmd;
    if (self != constraint_class || !first || relation != 0 ||
        __builtin_bit_cast(uint64_t, multiplier) != UINT64_C(0x3ff0000000000000) ||
        !__builtin_isfinite(constant)) return NULL;
    if (a == top || a == bottom) {
        if (!second || (b != top && b != bottom)) return NULL;
    } else if (a == width || a == height) {
        if (second ? (b != width && b != height) : b != no_attribute) return NULL;
    } else return NULL;

    const char *objc = (const char *)0x50003000;
    class_query object_class = provider_lookup(objc, "_object_getClass", sizeof "_object_getClass");
    class_query superclass = provider_lookup(objc, "_class_getSuperclass", sizeof "_class_getSuperclass");
    if (!object_class || !superclass || !is_view(first, object_class, superclass) ||
        (second && !is_view(second, object_class, superclass))) return NULL;

    struct constraint *(*send)(const void *, const char *) = (void *)0x50003ff0;
    struct constraint *c = send(self, "alloc");
    if (c) {
        c->first = first;
        c->second = second;
        c->first_attr = (int)a;
        c->second_attr = (int)b;
        c->constant = constant;
        c->priority = 1000;
    }
    return c;
}

const void *constraint_first(const struct constraint *c, const void *cmd) { (void)cmd; return c->first; }
const void *constraint_second(const struct constraint *c, const void *cmd) { (void)cmd; return c->second; }
long constraint_attr1(const struct constraint *c, const void *cmd) { (void)cmd; return c->first_attr; }
long constraint_attr2(const struct constraint *c, const void *cmd) { (void)cmd; return c->second_attr; }
long constraint_zero(const struct constraint *c, const void *cmd) { (void)c; (void)cmd; return 0; }
double constraint_multiplier(const struct constraint *c, const void *cmd) { (void)c; (void)cmd; return 1; }
double constraint_constant(const struct constraint *c, const void *cmd) { (void)cmd; return c->constant; }
float constraint_priority(const struct constraint *c, const void *cmd) { (void)cmd; return c->priority; }

void constraint_set_constant(struct constraint *c, const void *cmd, double value)
{
    (void)cmd;
    if (__builtin_isfinite(value)) c->constant = value;
}

void constraint_set_priority(struct constraint *c, const void *cmd, float value)
{
    (void)cmd;
    uint32_t bits = __builtin_bit_cast(uint32_t, value);
    if (bits > 0 && bits <= __builtin_bit_cast(uint32_t, 1000.0f)) c->priority = value;
}
