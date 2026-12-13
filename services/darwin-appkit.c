/* Share the provider lookup and launch-slot walks across callers. */
#pragma clang attribute push(__attribute__((minsize)), apply_to=function)
#pragma clang attribute push(__attribute__((noinline)), apply_to=function)
#include "darwin-libsystem-lookup.h"
#include "darwin-launch-slot.h"
#pragma clang attribute pop
#include "darwin-libobjc-observer.h"
#include "darwin-nib-plan.h"
#include "darwin-compiled-selector.h"

/* The immediate controller forwards to the selected current-application store.
 * Its accessor owns no values and doesn't acquire a preferences service. */
extern void appkit_unsupported(void) __attribute__((noreturn, visibility("hidden")));
extern __attribute__((visibility("hidden"))) const char init_window_sel[], init_nib_owner_sel[],
    init_item_sel[], init_title_sel[], font_factory_sel[];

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
extern __attribute__((visibility("hidden"))) void *appkit_send(const void *, const char *, ...);

static const char *action_types(const void *target, const char *selector)
{
    if (!target || !selector) return NULL;
    const char *objc = (const char *)0x50003000;
    if (!(*(const uint32_t *)(objc + 4092) & 128u)) appkit_unsupported();
    const void *(*object_class)(const void *) = provider_lookup(objc, "_object_getClass", sizeof "_object_getClass");
    if (!object_class) appkit_unsupported();
    const char *(*types)(const void *, const char *) = (void *)0x50003fe0;
    return types(object_class(target), selector);
}

static int same_type(const char *a, const char *b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

signed char app_send_action(const void *self, const char *cmd, const char *selector,
                            const void *target, const void *sender)
{
    (void)cmd;
    const char *types;
    if (target) {
        types = action_types(target, selector);
        if (!types) appkit_unsupported(); /* No forwarding/unrecognized-selector exception yet. */
    } else {
        /* No key or main window is installed in this provider yet. */
        target = self;
        types = action_types(target, selector);
        if (!types) {
            target = appkit_send(self, "delegate");
            types = action_types(target, selector);
        }
    }
    if (!types) return 0;
    if (same_type(types, "v24@0:8@16") || same_type(types, "v@:@"))
        appkit_send(target, selector, sender);
    else if (same_type(types, "v16@0:8") || same_type(types, "v@:"))
        appkit_send(target, selector);
    else appkit_unsupported();
    return 1;
}

extern __attribute__((visibility("hidden"))) const char workspace_class[];

extern struct darwin_launch_slot *workspace_shared(const void *cls);

const void *workspace_handler(struct darwin_launch_slot *workspace, const char *cmd, const void *url)
{
    (void)cmd;
    if (workspace != workspace_shared(workspace_class) || !url ||
        !(*(const uint32_t *)0x4ffffff8 & (1u << 11))) appkit_unsupported();
    const void *(*handlers)(const void *, uint32_t) = provider_lookup((const char *)0x5000b000,
        "_LSCopyApplicationURLsForURL", sizeof "_LSCopyApplicationURLsForURL");
    /* Only no-match is unambiguous. An ordered list is not a default binding. */
    if (!handlers || handlers(url, UINT32_MAX)) appkit_unsupported();
    return NULL;
}

const void *workspace_center(struct darwin_launch_slot *workspace)
{
    if (workspace != workspace_shared(workspace_class)) appkit_unsupported();
    const void *center = __atomic_load_n(&workspace->value, __ATOMIC_ACQUIRE);
    if (center) return center;
    if (!(*(const uint32_t *)0x4ffffff8 & (1 << 2)) || !(*(const uint32_t *)0x50003ffc & 128)) appkit_unsupported();
    static const char symbol[] = "_OBJC_CLASS_$_NSNotificationCenter";
    const void *cls = provider_lookup((const char *)0x50002000, symbol, sizeof symbol);
    if (!cls) appkit_unsupported();
    /* +new can reenter. Keep the first published center and its observers. */
    const void *candidate = appkit_send(cls, "new");
    if (candidate && __atomic_compare_exchange_n(&workspace->value, &center, candidate, 0,
                                                 __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return candidate;
    if (candidate) appkit_send(candidate, "release");
    else center = __atomic_load_n(&workspace->value, __ATOMIC_ACQUIRE);
    if (!center) appkit_unsupported();
    return center;
}

/* Detached NSWindowController: no window service or nib unarchiver. The
 * controller owns its copied nib name, but not the nib's file owner. */
struct window_controller { const void *isa, *name, *owner, *reserved; };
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
    return appkit_send(self, init_window_sel, NULL);
}

void *wc_init_name(struct window_controller *self, const void *cmd, const void *name)
{
    (void)cmd;
    return appkit_send(self, init_nib_owner_sel, name, self);
}

struct window_controller *wc_init_name_owner(struct window_controller *self, const void *cmd,
    const void *name, const void *owner)
{
    (void)cmd;
    if (!name || !owner) appkit_unsupported();
    self = appkit_send(self, init_window_sel, NULL);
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

/* NSObject's +alloc zeroes the instance and gives the caller the first reference. */
struct image { const void *isa, *tiff; size_t extra_refs; double w,h; signed char is_template; };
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

#define SPACE_MANIFEST_UTF8
#include "darwin-bundle-manifest.h"
struct nib_names { char *name; unsigned principal, nib; };

static int nib_field(void *ctx, struct text_span key, enum manifest_type type, struct text_span v)
{
    struct nib_names *names = ctx;
    if (text_equal(key, "NSPrincipalClass"))
        return !names->principal++ && type == manifest_string && text_equal(v, "NSApplication");
    if (!text_equal(key, "NSMainNibFile")) return 1;
    if (names->nib++ || type != manifest_string || !v.n || v.n > 251) return 0;
    for (unsigned i = 0; i < v.n; ++i) {
        unsigned char c = v.p[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_' || c == '-')) return 0;
        names->name[i] = c;
    }
    names->name[v.n] = 0;
    return 1;
}

static void main_nib_name(struct text_span s, char name[256])
{
    struct nib_names names = {.name=name};
    if (!manifest_fields(s, nib_field, &names) || !names.nib) appkit_unsupported();
}

static __attribute__((noinline)) unsigned path_add(char path[1024], unsigned at, const char *part)
{
    while (*part) {
        if (at >= 1023) appkit_unsupported();
        path[at++] = *part++;
    }
    path[at] = 0;
    return at;
}

static struct text_span launch_map(const char *path, unsigned limit)
{
    int (*open_file)(const char *, int) = LIBC(open);
    int (*close_file)(int) = LIBC(close);
    int *(*error)(void) = LIBC(__error);
    int64_t (*seek)(int, int64_t, int) = LIBC(lseek);
    void *(*map)(void *, size_t, int, int, int, int64_t) = LIBC(mmap);
    if (!open_file || !close_file || !seek || !map || !error) appkit_unsupported();
    int fd = open_file(path, 0);
    if (fd < 0 && *error() == 2) return (struct text_span){0};
    if (fd < 0) appkit_unsupported();
    int64_t n = seek(fd, 0, 2);
    /* PROT_READ | MAP_PRIVATE: the descriptor may close before decoding. */
    void *p = n > 0 && n <= limit ? map(NULL, n, 1, 2, fd, 0) : (void *)-1;
    if (close_file(fd) || p == (void *)-1) appkit_unsupported();
    return (struct text_span){p, (unsigned)n};
}

static void launch_unmap(struct text_span file)
{
    int (*unmap)(const void *, size_t) = LIBC(munmap);
    if (!unmap || unmap(file.p, file.n)) appkit_unsupported();
}

static const void *default_center(void)
{
    const void *cls=provider_lookup((const char *)0x50002000,
        "_OBJC_CLASS_$_NSNotificationCenter",sizeof "_OBJC_CLASS_$_NSNotificationCenter");
    const void *center=appkit_send(cls,"defaultCenter");
    if (!center) appkit_unsupported();
    return center;
}

static void observe_delegate(const void *sender,const void *delegate,const char *selector,const void *name)
{
    if (action_types(delegate,selector))
        appkit_send(default_center(),"addObserver:selector:name:object:",delegate,selector,name,sender);
}

static void post_application(const void *app,const void *delegate,const char *selector,const void *name)
{
    if (appkit_send(app,"delegate")!=delegate) appkit_unsupported();
    observe_delegate(app,delegate,selector,name);
    appkit_send(default_center(),"postNotificationName:object:",name,app);
}

extern __attribute__((visibility("hidden"))) const char app_class[];

const void *app_ownership(const void *self, const char *cmd)
{
    /* The shared application's fixed slot is not a +alloc-owned arena row.
     * NSNotification retains its sender; ordinary allocated instances still
     * use the runtime's checked NSObject ownership. */
    if (self == (const void *)0x50005000) return self;
    const void *super[] = {self, app_class};
    object_send send_super = provider_lookup((const char *)0x50003000,
        "_objc_msgSendSuper2", sizeof "_objc_msgSendSuper2");
    if (!send_super) appkit_unsupported();
    return send_super(super, cmd);
}

static unsigned main_bundle_length(char path[1024])
{
    int (*exe_path)(char *, uint32_t *) = LIBC(_NSGetExecutablePath);
    uint32_t cap = 1024;
    if (!exe_path || exe_path(path, &cap) || *path != '/') appkit_unsupported();
    unsigned slash = 0, i = 0;
    for (; i < 1024 && path[i]; ++i) if (path[i] == '/') slash = i;
    if (i == 1024 || i == slash + 1) appkit_unsupported();
    static const char suffix[] = "/Contents/MacOS";
    if (slash < sizeof suffix - 1 || !text_equal((struct text_span){(unsigned char *)path + slash -
        (sizeof suffix - 1), sizeof suffix - 1}, suffix)) appkit_unsupported();
    return slash - (sizeof suffix - 1);
}

static struct text_span map_main_archive(void)
{
    /* Menu values may need CoreFoundation even when the nib has no CF imports. */
    if (!(*(const uint32_t *)0x4ffffff8 & (1u<<7)) || *(const uint32_t *)0x500d0ff8<=4096 ||
        *(const uint32_t *)0x500d0ffc!=UINT32_C(0x32524643)) appkit_unsupported();
    char path[1024], nib[256];
    unsigned contents = main_bundle_length(path) + sizeof "/Contents/" - 1;
    path_add(path, contents, "Info.plist");
    struct text_span manifest = launch_map(path, 24576);
    main_nib_name(manifest, nib);
    launch_unmap(manifest);
    unsigned resources = path_add(path, contents, "Resources/");
    path_add(path, path_add(path, resources, nib), ".nib");
    enum { archive_limit = 1024 * 1024 };
    struct text_span archive = launch_map(path, archive_limit);
    if (!archive.p) {
        unsigned base = path_add(path, resources, "Base.lproj/");
        path_add(path, path_add(path, base, nib), ".nib");
        archive = launch_map(path, archive_limit);
    }
    if (!archive.p) appkit_unsupported();
    return archive;
}

struct projected_window;
struct projected_control;
enum window_mode { modal_dialog, open_dialog, startup_window, modal_alert, menu_tracking };
static const void *connect_main_nib(const void *app,struct projected_window **startup);
static long window_loop(const void *,struct projected_window *,struct projected_control *,enum window_mode);

int application_main(int argc, const char **argv)
{
    (void)argc; (void)argv; /* argv[0] is a shell alias, not a bundle path. */
    const unsigned deps = (1u << 0) | (1u << 2) | (1u << 3);
    /* Cold main-context entry only. Refuse a second startup even during delegate init. */
    if ((*(const uint32_t *)0x4ffffff8 & deps) != deps || libsystem_context() != 0 ||
        (*(const uint32_t *)0x50003ffc & 0xa2) != 0xa2 || *(const uintptr_t *)0x50005018) appkit_unsupported();
    const char *objc = (const char *)0x50003000;
    void *(*push)(void)=provider_lookup(objc,"_objc_autoreleasePoolPush",sizeof "_objc_autoreleasePoolPush");
    void (*pop)(void *)=provider_lookup(objc,"_objc_autoreleasePoolPop",sizeof "_objc_autoreleasePoolPop");
    if (!push || !pop) appkit_unsupported();
    void *pool=push();
    const void *app = appkit_send(app_class, "sharedApplication");
    if (!app || appkit_send(app, "delegate")) appkit_unsupported();
    struct projected_window *startup=NULL;
    const void *delegate = connect_main_nib(app,&startup);

    extern __attribute__((visibility("hidden"))) const char will_launch_string[], did_launch_string[];
    post_application(app, delegate, "applicationWillFinishLaunching:", will_launch_string);
    post_application(app, delegate, "applicationDidFinishLaunching:", did_launch_string);
    if (startup) {
        window_loop(app,startup,NULL,startup_window);
        appkit_unsupported(); /* No background event source after losing the seat. */
    }
    pop(pool);
    /* Startup has returned: the guest main FIFO may now run queued work.
     * This is not a window event loop or a wall-clock timer source. */
    void (*run)(void) = LIBC(dispatch_main);
    if (run && libsystem_has_worker_page()) run();
    appkit_unsupported();
}

#ifdef SPACE_APPKIT_CATALOG
#include "darwin-asset-catalog.h"
struct catalog_codec {
    __typeof__(space_car_decode) *decode;
    __typeof__(space_car_icon) *icon;
    __typeof__(space_car_compose_row) *compose;
    __typeof__(space_ic11_icon) *ic11;
};
static const struct catalog_codec *catalog_codec(void)
{
    if (!(*(const uint32_t *)0x4ffffff8 & (1u<<7)) ||
        *(const uint64_t *)0x500d0648!=UINT64_C(0x3245444f43524143)) return NULL;
    return *(const struct catalog_codec *const *)0x500d0650;
}
#endif

static int read_icon(const struct file *f, uint8_t *rgba)
{
    uint8_t chunk[8];
    uint8_t buf[8192];
#ifdef SPACE_APPKIT_CATALOG
    int64_t png=0;
    uint32_t length=0;
#endif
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
            if (rgb || size > 2*3*pixels || !read_exact(f, buf, size) || !decode_rgb(rgba, buf, size)) return 0;
            rgb = 1;
            break;
        case 0x73386d6b: /* s8mk */
            if (mask || size != pixels || !read_exact(f, buf, size)) return 0;
            for (unsigned i = 0; i < pixels; ++i) rgba[4*i+3] = buf[i];
            mask = 1;
            break;
#ifdef SPACE_APPKIT_CATALOG
        case 0x69633131: /* ic11: 16 points at 2x */
            if (png) return 0;
            png=off-size;
            length=size;
            __attribute__((fallthrough));
#endif
        default:
            if (f->seek(f->fd, off, 0) != off) return 0;
        }
    }
#ifdef SPACE_APPKIT_CATALOG
    if (!rgb && !mask && png && length<=sizeof buf) {
        const struct catalog_codec *codec=catalog_codec();
        return codec && f->seek(f->fd,png,0)==png && read_exact(f,buf,length) && codec->ic11(buf,length,rgba);
    }
#endif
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
    self->w=self->h=side;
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
    return self->tiff ? (struct image_size){self->w,self->h} : (struct image_size){0};
}

void image_set_size(struct image *self, const char *cmd, struct image_size size)
{
    (void)cmd;
    if (!self->tiff || !(size.width > 0 && size.height > 0) ||
        !__builtin_isfinite(size.width) || !__builtin_isfinite(size.height)) appkit_unsupported();
    self->w = size.width;
    self->h = size.height;
}

signed char image_template(const struct image *i) { return i->is_template; }
void image_set_template(struct image *i,const char *cmd,signed char v) { (void)cmd; i->is_template=v!=0; }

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
static int inherits(const void *cls, const void *base, class_query superclass)
{
    for (unsigned depth = 0; cls && depth < 64; ++depth) {
        if (cls == base) return 1;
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
    if (!object_class || !superclass || !inherits(object_class(first),view_class,superclass) ||
        (second && !inherits(object_class(second),view_class,superclass))) return NULL;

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

extern __attribute__((visibility("hidden"))) const char menu_class[], item_class[], popup_action_sel[];
struct menu_item {
    const void *isa, *title, *key;
    struct item_state *state;
};
/* Keep menu payload out of the small shared NSObject allocation arena.
 * The item owns this private record; its identity and reference count are
 * still those of the ordinary +alloc instance. */
struct item_state {
    struct menu *menu;
    const void *target;
    const char *action;
    long tag;
    struct menu *submenu;
    unsigned long key_mask;
    const void *tooltip, *represented, *defaults_key, *image;
    unsigned char enabled, separator;
    signed char check;
};
struct delegate_slot {
    unsigned char delegate_lock, subscribed;
    const void *delegate; /* OWR1 token when subscribed; otherwise nil, Class or explicit opt-out */
};
struct menu {
    const void *isa, *title;
    struct menu_item **items;
    unsigned long count;
    struct menu_item *parent_item; /* non-owning, even when the parent item is detached */
    unsigned char autoenables;
    struct delegate_slot slot;
};
_Static_assert(sizeof(struct menu) == 64 && sizeof(struct menu_item) == 32, "menu method ABI");
enum { menu_capacity = 64 };

static struct item_state *item_storage(struct menu_item *i)
{
    if (!i->state) {
        void *(*allocate)(size_t,size_t)=LIBC(calloc);
        if (!allocate || !(i->state=allocate(1,sizeof *i->state))) appkit_unsupported();
    }
    return i->state;
}
static const struct item_state *item_read(const struct menu_item *i)
{
    static const struct item_state zero={0};
    return i->state ? i->state : &zero;
}
static long bound_bool(const void *key)
{
    return (unsigned char)(uintptr_t)appkit_send(standard_defaults(),"boolForKey:",key);
}
static void toggle_default(const void *key)
{
    appkit_send(standard_defaults(),"setBool:forKey:",!bound_bool(key),key);
}
long item_check_state(const struct menu_item *i)
{
    const struct item_state *s=item_read(i);
    return s->defaults_key ? bound_bool(s->defaults_key) : s->check;
}
void item_set_state(struct menu_item *i,const char *cmd,long value)
{
    (void)cmd;
    struct item_state *s=item_storage(i);
    if (value < -1 || value > 1 || s->defaults_key || (s->separator && value)) appkit_unsupported();
    s->check=value;
}
struct menu *item_owner(const struct menu_item *i) { return item_read(i)->menu; }
const void *item_target(const struct menu_item *i) { return item_read(i)->target; }
const char *item_action(const struct menu_item *i) { return item_read(i)->action; }
long item_tag(const struct menu_item *i) { return item_read(i)->tag; }
unsigned long item_key_mask(const struct menu_item *i) { return item_read(i)->key_mask; }
void item_set_key_mask(struct menu_item *i,const char *cmd,unsigned long mask) { (void)cmd; item_storage(i)->key_mask=mask; }
struct menu *item_submenu(const struct menu_item *i) { return item_read(i)->submenu; }
signed char item_has_submenu(const struct menu_item *i) { return !!item_submenu(i); }
signed char item_enabled(const struct menu_item *i) { return item_read(i)->enabled; }
signed char item_is_separator(const struct menu_item *i) { return item_read(i)->separator; }
void item_set_target(struct menu_item *i,const char *cmd,const void *target) { (void)cmd; item_storage(i)->target=target; }
void item_set_action(struct menu_item *i,const char *cmd,const char *sel) { (void)cmd; item_storage(i)->action=sel; }
void item_set_tag(struct menu_item *i,const char *cmd,long tag) { (void)cmd; item_storage(i)->tag=tag; }
void item_set_enabled(struct menu_item *i,const char *cmd,signed char enabled)
{
    (void)cmd;
    struct item_state *s=item_storage(i);
    if (!s->menu || !s->menu->autoenables) s->enabled=!!enabled;
}

static observer_call *appkit_weak_runtime(void)
{
    const uint32_t *objc = (const uint32_t *)0x50003000;
    if (!(objc[4092/4] & (1u << 13)) || objc[4088/4] <= 8192 || objc[0xfd0/4] != UINT32_C(0x3152574f))
        appkit_unsupported();
    return (observer_call *)0x50003fd4;
}

static void lock_delegate(struct delegate_slot *m)
{
    while (__atomic_test_and_set(&m->delegate_lock, __ATOMIC_ACQUIRE)) __builtin_ia32_pause();
}

static const void *weak_token(const void *value)
{
    if (!value) return NULL;
    observer_call *runtime = appkit_weak_runtime();
    const char *abi = action_types(value, "allowsWeakReference");
    if (abi && !same_type(abi, "c16@0:8")) appkit_unsupported();
    typedef signed char (*bool_send)(const void *, const char *);
    return !abi || ((bool_send)(void *)appkit_send)(value, "allowsWeakReference") ? runtime(OBS_REGISTER, value) : NULL;
}

static void set_delegate(struct delegate_slot *m, const void *value)
{
    const void *token = weak_token(value);
    lock_delegate(m);
    const void *old = m->subscribed ? m->delegate : NULL;
    m->subscribed = token != NULL;
    m->delegate = token ? token : value;
    __atomic_clear(&m->delegate_lock, __ATOMIC_RELEASE);
    if (old) appkit_weak_runtime()(OBS_FORGET, old);
}

static const void *get_delegate(struct delegate_slot *m)
{
    lock_delegate(m);
    const void *value = m->delegate;
    int subscribed = m->subscribed;
    if (subscribed) value = appkit_weak_runtime()(OBS_LOAD_RETAINED, value);
    __atomic_clear(&m->delegate_lock, __ATOMIC_RELEASE);
    return subscribed && value ? appkit_send(value, "autorelease") : value;
}

void menu_set_delegate(struct menu *m, const char *cmd, const void *value)
{
    (void)cmd;
    set_delegate(&m->slot,value);
}

const void *menu_delegate(struct menu *m) { return get_delegate(&m->slot); }

struct menu *menu_init_title(struct menu *m, const char *cmd, const void *title)
{
    (void)cmd;
    if (m->isa != menu_class || m->items || !title || !(*(const uint32_t *)0x4ffffff8 & 1)) appkit_unsupported();
    void *(*allocate)(size_t, size_t) = LIBC(calloc);
    if (!allocate || !(m->items = allocate(menu_capacity, sizeof *m->items)) ||
        !(m->title = appkit_send(title, "copy"))) appkit_unsupported();
    m->autoenables = 1;
    return m;
}

struct menu_item *item_init_title(struct menu_item *i, const char *cmd, const void *title,
                                  const char *action, const void *key)
{
    (void)cmd;
    if (i->isa != item_class || i->title || !title || !key || !(i->title = appkit_send(title, "copy")) ||
        !(i->key = appkit_send(key, "copy"))) appkit_unsupported();
    struct item_state *s=item_storage(i);
    s->action = action;
    s->key_mask = 1UL << 20; /* NSEventModifierFlagCommand */
    s->enabled = 1;
    return i;
}

void *item_separator(const void *cls, const char *cmd)
{
    extern __attribute__((visibility("hidden"))) const char empty_text[];
    if (cls != item_class || !(*(const uint32_t *)0x4ffffff8 & 4)) appkit_unsupported();
    struct menu_item *i = appkit_send(cls, "alloc");
    if (!i) return NULL;
    item_init_title(i, cmd, empty_text, NULL, empty_text);
    i->state->enabled = 0;
    i->state->separator = 1;
    return appkit_send(i, "autorelease");
}

struct menu *menu_super(const struct menu *m, const char *cmd)
{
    (void)cmd;
    return m->parent_item ? item_owner(m->parent_item) : NULL;
}

struct menu_item *item_parent(const struct menu_item *i, const char *cmd)
{
    (void)cmd;
    struct menu *m=item_owner(i);
    return m ? m->parent_item : NULL;
}

static void reject_menu_cycle(struct menu *parent, struct menu *child)
{
    if (child) for (; parent; parent = menu_super(parent, NULL))
        if (parent == child) appkit_unsupported();
}

void item_set_submenu(struct menu_item *i, const char *cmd, struct menu *child)
{
    (void)cmd;
    struct menu *old = item_submenu(i);
    if (child == old) return;
    struct item_state *s=item_storage(i);
    if (child) {
        if (child->isa != menu_class || !child->items || child->parent_item || s->separator) appkit_unsupported();
        reject_menu_cycle(s->menu, child);
        if (appkit_send(child, "retain") != child) appkit_unsupported();
        child->parent_item = i;
    }
    s->submenu = child;
    if (old) {
        old->parent_item = NULL;
        if (s->target == old) { s->action = NULL; s->target = NULL; }
        appkit_send(old, "release");
    }
}

void menu_add(struct menu *m, const char *cmd, struct menu_item *i)
{
    (void)cmd;
    if (!m->items || !i || i->isa != item_class || !i->title || item_owner(i) || m->count >= menu_capacity) appkit_unsupported();
    reject_menu_cycle(m, item_submenu(i));
    if (appkit_send(i, "retain") != i) appkit_unsupported();
    m->items[m->count++] = i;
    item_storage(i)->menu = m;
}

void menu_remove(struct menu *m, const char *cmd, unsigned long index)
{
    (void)cmd;
    if (index >= m->count) appkit_unsupported();
    struct menu_item *i = m->items[index];
    --m->count;
    while (index < m->count) { m->items[index] = m->items[index+1]; ++index; }
    m->items[index] = NULL;
    i->state->menu = NULL;
    if (i->state->action==popup_action_sel) {
        i->state->action=NULL;
        i->state->target=NULL;
    }
    appkit_send(i, "release");
}

void menu_perform(struct menu *m, const char *cmd, unsigned long index)
{
    (void)cmd;
    if (index >= m->count) appkit_unsupported();
    struct menu_item *i = m->items[index];
    struct item_state *s=i->state;
    if (!s->enabled || s->separator || (!s->action && !s->defaults_key)) return;
    /* A preference observer or action can remove its sender from the menu. */
    if (appkit_send(i, "retain") != i) appkit_unsupported();
    if (s->defaults_key) toggle_default(s->defaults_key);
    if (s->action) appkit_send(appkit_send(app_class,"sharedApplication"), "sendAction:to:from:", s->action, s->target, i);
    appkit_send(i, "release");
}

static void appkit_super_dealloc(const void *self, const void *cls)
{
    const void *super[] = {self, cls};
    void (*send_super)(const void *, const char *) = provider_lookup((const char *)0x50003000,
        "_objc_msgSendSuper2", sizeof "_objc_msgSendSuper2");
    if (!send_super) appkit_unsupported();
    send_super(super, "dealloc");
}

/* Foundation umbrella class in the ACX1 directory. Preserve the SDK's two
 * array slots; the reserved slot owns the sole numeric address. */
extern __attribute__((visibility("hidden"))) const char host_class[];
struct numeric_host { const void *isa, *names, *addresses, *address; };
_Static_assert(sizeof(struct numeric_host) == 32, "10.12 NSHost layout");

static int ipv4_literal(const char *p, const char *end)
{
    for (int part = 0; part < 4; ++part) {
        if (part && (p == end || *p++ != '.')) return 0;
        const char *start = p;
        unsigned value = 0;
        while (p < end && *p >= '0' && *p <= '9') {
            value = value * 10 + (*p++ - '0');
            if (value > 255 || (p - start > 1 && *start == '0')) return 0;
        }
        if (start == p) return 0;
    }
    return p == end;
}

/* A single :: elides at least one word. A dotted tail occupies two words.
 * No scope identifiers, brackets, ports, names or implicit C-string end. */
static int numeric_address(const char *p, const char *end)
{
    unsigned words = 0, compressed = 0;
    if (*p == ':') {
        if (++p == end || *p++ != ':') return 0;
        compressed = 1;
    }
    while (p < end) {
        const char *start = p;
        while (p < end && *p != ':' && *p != '.') {
            unsigned c = (unsigned char)*p++;
            if (p - start > 4 || (c - '0' > 9 && (c | 32) - 'a' > 5)) return 0;
        }
        if (p == start) return 0;
        if (p < end && *p == '.') {
            if (!ipv4_literal(start, end)) return 0;
            if (!words && !compressed) return 1;
            words += 2;
            break;
        }
        ++words;
        if (p == end) break;
        if (++p == end) return 0;
        if (*p == ':') {
            if (compressed) return 0;
            compressed = 1;
            ++p;
        }
    }
    return compressed ? words < 8 : words == 8;
}

void *host_create(const void *cls, const char *cmd, const void *input)
{
    (void)cmd;
    if (cls != host_class) appkit_unsupported();
    if (!input) return NULL;
    const void *address = appkit_send(input, "copy");
    size_t n = (size_t)appkit_send(address, "lengthOfBytesUsingEncoding:", 4UL);
    if (n && n <= 45) {
        const char *bytes = appkit_send(address, "UTF8String");
        if (bytes && numeric_address(bytes, bytes + n)) {
            struct numeric_host *host = appkit_send(cls, "alloc");
            if (host) {
                host->address = address;
                return appkit_send(host, "autorelease");
            }
        }
    }
    appkit_send(address, "release");
    return NULL;
}

const void *host_address(const struct numeric_host *host) { return host->address; }
const void *host_name_unresolved(void) { return NULL; } /* No reverse resolver. */

void host_dealloc(struct numeric_host *host)
{
    appkit_send(host->address, "release");
    appkit_super_dealloc(host, host_class);
}

extern __attribute__((visibility("hidden"))) const char wc_class[];
void wc_dealloc(struct window_controller *self, const char *cmd)
{
    (void)cmd;
    const void *name = self->name;
    self->name = NULL;
    self->owner = NULL;
    appkit_send(name, "release");
    appkit_super_dealloc(self, wc_class);
}

extern __attribute__((visibility("hidden"))) const char fm_class[], font_class[];
struct fm_instance { const void *isa, *reserved[4], *selection; uint64_t multiple; const void *tail[2]; };
_Static_assert(sizeof(struct fm_instance) == 72, "10.12 x86_64 NSFontManager subclass boundary");
struct fm_launch { const void *factory, *shared; int initializing; };

static void require_instance_class(const void *obj, const void *expected)
{
    class_query cls = provider_lookup((const char *)0x50003000, "_object_getClass", sizeof "_object_getClass");
    if (!cls || cls(obj) != expected) appkit_unsupported();
}

static struct fm_launch *fm_state(void)
{
    if (libsystem_context() != 0 || !(*(const uint32_t *)0x50003ffc & 2)) appkit_unsupported();
    struct darwin_launch_slot *slot = darwin_launch_slot(fm_class, NULL);
    if (!slot) appkit_unsupported();
    if (!slot->value) {
        void *(*allocate)(size_t, size_t) = LIBC(calloc);
        if (!allocate || !(slot->value = allocate(1, sizeof(struct fm_launch)))) appkit_unsupported();
    }
    return (struct fm_launch *)slot->value;
}

void fm_factory(const void *self, const char *cmd, const void *factory)
{
    (void)self; (void)cmd;
    struct fm_launch *s = fm_state();
    if (s->initializing || s->shared) appkit_unsupported();
    if (factory && factory != fm_class) {
        const char *objc = (const char *)0x50003000;
        const char *(*name)(const void *) = provider_lookup(objc,"_class_getName",sizeof "_class_getName");
        const void *(*lookup)(const char *) = provider_lookup(objc,"_objc_lookUpClass",sizeof "_objc_lookUpClass");
        class_query super = provider_lookup(objc,"_class_getSuperclass",sizeof "_class_getSuperclass");
        if (!name || !lookup || !super || lookup(name(factory)) != factory) appkit_unsupported();
        if (!inherits(factory,fm_class,super)) appkit_unsupported();
    }
    s->factory = factory;
}

const void *fm_shared(void)
{
    struct fm_launch *s = fm_state();
    if (!s->shared) {
        if (s->initializing) appkit_unsupported();
        s->initializing = 1;
        const void *factory = s->factory ? s->factory : fm_class;
        const void *instance = appkit_send(appkit_send(factory,"alloc"),"init");
        require_instance_class(instance, factory);
        s->shared = instance;
        s->initializing = 0;
    }
    return s->shared;
}

/* Only the immutable regular tabular face has a realized NSFont here. */
struct fm_font { const void *isa; double size; };
static void fm_require_font(const struct fm_font *font)
{
    if (libsystem_context() != 0) appkit_unsupported();
    require_instance_class(font, font_class);
    if (!__builtin_isfinite(font->size) || font->size <= 0) appkit_unsupported();
}

const void *fm_selected(const struct fm_instance *self)
{
    if (libsystem_context() != 0) appkit_unsupported();
    return self->selection;
}

signed char fm_multiple(const struct fm_instance *self)
{
    if (libsystem_context() != 0) appkit_unsupported();
    return self->multiple != 0;
}

void fm_select(struct fm_instance *self, const char *cmd, const struct fm_font *font, signed char multiple)
{
    (void)cmd;
    fm_require_font(font);
    const void *old = self->selection;
    self->selection = appkit_send(font,"retain");
    self->multiple = multiple != 0;
    appkit_send(old,"release");
}

const void *fm_resize(const void *self, const char *cmd, const struct fm_font *font, double size)
{
    (void)self; (void)cmd;
    fm_require_font(font);
    if (size == font->size || !__builtin_isfinite(size) || size <= 0) return font;
    const void *(*send)(const void *,const char *,double,double) = (void *)appkit_send;
    const void *result = send(font_class,font_factory_sel,size,0.0);
    return result ? result : font;
}

void fm_dealloc(struct fm_instance *self, const char *cmd)
{
    (void)cmd;
    appkit_send(self->selection,"release");
    appkit_super_dealloc(self,fm_class);
}

void menu_remove_all(struct menu *m, const char *cmd)
{
    while (m->count) menu_remove(m, cmd, m->count-1);
}

void menu_dealloc(struct menu *m, const char *cmd)
{
    menu_set_delegate(m, cmd, NULL);
    menu_remove_all(m, cmd);
    if (m->items) {
        void (*deallocate)(void *) = LIBC(free);
        if (!deallocate) appkit_unsupported();
        deallocate(m->items);
    }
    appkit_send(m->title, "release");
    appkit_super_dealloc(m, menu_class);
}

void item_dealloc(struct menu_item *i, const char *cmd)
{
    if (item_owner(i)) appkit_unsupported();
    item_set_submenu(i, cmd, NULL);
    appkit_send(i->title, "release");
    appkit_send(i->key, "release");
    if (i->state) {
        appkit_send(i->state->tooltip,"release");
        appkit_send(i->state->defaults_key,"release");
        appkit_send(i->state->represented,"release");
        appkit_send(i->state->image,"release");
        void (*deallocate)(void *)=LIBC(free);
        if (!deallocate) appkit_unsupported();
        deallocate(i->state);
    }
    appkit_super_dealloc(i, item_class);
}

static int modal_prevents_termination(const void *app);

void app_terminate(const void *app, const char *cmd, const void *sender)
{
    extern __attribute__((visibility("hidden"))) const char terminate_string[];
    (void)cmd; (void)sender;
    /* Process teardown closes the display loan. Consult shutdown policy on main. */
    if (app != (const void *)0x50005000 ||
        (*(const uint32_t *)0x4ffffff8 & 5) != 5 || (*(const uint32_t *)0x50003ffc & 130) != 130 ||
        libsystem_context() != 0) appkit_unsupported();
    if (modal_prevents_termination(app)) return;
    struct darwin_launch_slot *termination = darwin_launch_slot(app_class, NULL);
    if (!termination) appkit_unsupported();
    if (termination->value) return; /* The delegate or an observer may request Quit again. */
    termination->value = app;
    const void *delegate = appkit_send(app, "delegate");
    const char *policy = "applicationShouldTerminate:";
    const char *types = action_types(delegate, policy);
    if (types) {
        if (!same_type(types, "Q24@0:8@16") && !same_type(types, "Q@:@")) appkit_unsupported();
        uintptr_t (*ask)(const void *, const char *, const void *) = (void *)appkit_send;
        uintptr_t reply = ask(delegate, policy, app);
        if (reply == 0) { termination->value = NULL; return; } /* NSTerminateCancel */
        if (reply != 1) appkit_unsupported(); /* No deferred reply loop yet. */
    }
    void (*finish)(int) = LIBC(exit);
    if (!finish) appkit_unsupported();
    delegate = appkit_send(app, "delegate"); /* The policy callback can replace it. */
    post_application(app,delegate,"applicationWillTerminate:",terminate_string);
    finish(0);
    appkit_unsupported();
}

extern __attribute__((visibility("hidden"))) const char win_class[], content_class[], control_class[],
    field_class[], button_class[], image_view_class[], acell_class[], bcell_class[], box_class[], progress_class[], search_class[];
struct view_rect { double x, y, w, h; };
struct projected_content { const void *isa; struct view_rect frame; const void *subviews; unsigned long uid; };
struct projected_window {
    const void *isa; struct view_rect frame; const void *title; struct projected_content *content;
    unsigned uid;
    signed char prevents_termination;
    struct delegate_slot slot;
    struct projected_control *initial;
    const void *represented_url;
    struct projected_button *document_icon;
};

signed char window_prevents(const struct projected_window *win) { return win->prevents_termination; }
void window_set_prevents(struct projected_window *win, const char *cmd, signed char value)
{
    (void)cmd;
    win->prevents_termination=!!value;
}

void window_set_delegate(struct projected_window *win, const char *cmd, const void *value)
{
    (void)cmd;
    set_delegate(&win->slot,value);
}

const void *window_delegate(struct projected_window *win) { return get_delegate(&win->slot); }

struct projected_control {
    const void *isa; struct view_rect frame; struct projected_content *parent;
    union { const void *value; unsigned long box_type, progress_style; };
    unsigned uid;
    union { unsigned char cell_chosen, animating; };
    unsigned char hidden;
    union { unsigned char disabled, threaded; };
    unsigned char autoresizing_mask;
    const void *tooltip;
};

struct projected_control *window_initial(struct projected_window *win) { return win->initial; }

void window_set_initial(struct projected_window *win,const char *cmd,struct projected_control *field)
{
    (void)cmd;
    if (field && (field->isa!=search_class || !win->content || field->parent!=win->content)) appkit_unsupported();
    win->initial=field;
}

struct projected_field { struct projected_control control; const struct text_run *run; };
_Static_assert(sizeof(struct projected_field)<=88,"NSTextField storage");
static uint32_t field_ink(const struct projected_field *field);
struct button_cell {
    const void *isa; struct projected_control *owner; const char *selector; const void *key;
    const void *action_name; unsigned long target_uid; const void *target; unsigned subscribed;
    unsigned char is_switch, checked, appearance;
};
struct projected_button {
    struct projected_control control;
    struct button_cell *cell;
    const void *defaults_key;
};
extern __attribute__((visibility("hidden"))) const char search_cell_class[], empty_text[];
extern __attribute__((visibility("hidden"))) const char popup_class[], popup_cell_class[];
struct projected_search {
    union { struct projected_field field; char base[88]; };
    struct button_cell *cell;
    const void *placeholder;
    signed char whole;
    struct delegate_slot slot;
    const void *menu_template;
};
_Static_assert(sizeof(struct projected_search)==136,"NSSearchField storage");
_Static_assert(sizeof(struct button_cell)==64 && sizeof(struct projected_button)<=88 &&
    sizeof(struct projected_control)==72 && sizeof(struct projected_window)==104 &&
    sizeof(struct projected_content)==56, "projected window method layout");

static struct view_rect projected_rect(struct nib_rect r) { return (struct view_rect){r.x,r.y,r.w,r.h}; }

static void *new_instance(const void *cls)
{
    void *object = appkit_send(cls,"new");
    if (!object) appkit_unsupported();
    return object;
}

static const void *button_cell_type(const struct projected_button *button)
{
    const void *cls=button->control.isa;
    if (cls==button_class) return bcell_class;
    class_query super=provider_lookup((const char *)0x50003000,"_class_getSuperclass",sizeof "_class_getSuperclass");
    if (!super) appkit_unsupported();
    return inherits(cls,popup_class,super) ? popup_cell_class : bcell_class;
}

struct button_cell *button_cell(struct projected_button *button)
{
    if (libsystem_context()!=0) appkit_unsupported();
    if (!button->control.cell_chosen) {
        button->cell=new_instance(button_cell_type(button));
        button->cell->owner=&button->control;
        button->control.cell_chosen=1;
    }
    return button->cell;
}

void cell_set_type(struct button_cell *cell,const char *cmd,unsigned long type)
{
    (void)cmd;
    enum { momentary_light=0, switch_button=3, momentary_push_in=7 };
    if (libsystem_context()!=0 || !cell || (type!=switch_button && type!=momentary_light && type!=momentary_push_in))
        appkit_unsupported();
    cell->is_switch=type==switch_button;
}

void button_set_type(struct projected_button *button,const char *cmd,unsigned long type)
{
    cell_set_type(button_cell(button),cmd,type);
}

static const void *switch_key(const struct button_cell *cell)
{
    return cell && cell->owner && cell->owner->isa==button_class ? ((struct projected_button *)cell->owner)->defaults_key : NULL;
}

long cell_state(const struct button_cell *cell)
{
    if (libsystem_context()!=0) appkit_unsupported();
    const void *key=switch_key(cell);
    if (key) return bound_bool(key);
    return cell ? cell->checked : 0;
}

long button_state(struct projected_button *button) { return cell_state(button_cell(button)); }

void cell_set_state(struct button_cell *cell,const char *cmd,long state)
{
    (void)cmd;
    if (libsystem_context()!=0 || !cell || (state!=0 && state!=1)) appkit_unsupported();
    cell->checked=state;
}

void button_set_state(struct projected_button *button,const char *cmd,long state)
{
    cell_set_state(button_cell(button),cmd,state);
}

void button_set_int(struct projected_button *button,const char *cmd,int value)
{
    button_set_state(button,cmd,value);
}

static void popup_retarget(struct projected_button *button,struct button_cell *next);
void button_set_cell(struct projected_button *button, const char *cmd, struct button_cell *cell)
{
    (void)cmd;
    if (libsystem_context()!=0) appkit_unsupported();
    if (cell) require_instance_class(cell,button_cell_type(button));
    if (cell && cell->owner && cell->owner!=&button->control) appkit_unsupported();
    if (cell && appkit_send(cell,"retain")!=cell) appkit_unsupported();
    struct button_cell *old=button->cell;
    if (old && old->isa==popup_cell_class) popup_retarget(button,cell);
    if (old) old->owner=NULL;
    button->control.cell_chosen=1; button->cell=cell;
    if (cell) cell->owner=&button->control;
    appkit_send(old,"release");
}

void cell_set_target(struct button_cell *cell, const char *cmd, const void *target)
{
    (void)cmd;
    if (libsystem_context()!=0) appkit_unsupported();
    /* The shared NSApplication is activation-owned, not a counted object. */
    const void *token = target==(const void *)0x50005000 ? NULL : weak_token(target);
    if (cell->subscribed) appkit_weak_runtime()(OBS_FORGET,cell->target);
    cell->target_uid=0; cell->target=token ? token : target; cell->subscribed=token!=NULL;
}

const void *cell_target(struct button_cell *cell)
{
    if (libsystem_context()!=0) appkit_unsupported();
    if (!cell) return NULL;
    if (cell->target_uid && !cell->target) appkit_unsupported(); /* unresolved archive target is not nil */
    if (!cell->subscribed) return cell->target;
    return appkit_send(appkit_weak_runtime()(OBS_LOAD_RETAINED,cell->target),"autorelease");
}

struct button_cell *search_cell(struct projected_search *search)
{
    if (libsystem_context()!=0) appkit_unsupported();
    if (!search->cell) {
        search->cell=new_instance(search_cell_class);
        search->cell->owner=&search->field.control;
    }
    return search->cell;
}

static struct button_cell *action_cell(struct projected_control *control)
{
    struct button_cell *cell=appkit_send(control,"cell");
    if (cell && (cell->owner!=control || (cell->isa!=bcell_class && cell->isa!=search_cell_class &&
        cell->isa!=popup_cell_class))) appkit_unsupported();
    return cell;
}

const void *control_target(struct projected_control *control) { return cell_target(action_cell(control)); }
unsigned long button_target_uid(struct projected_button *button)
{
    struct button_cell *cell=button_cell(button); return cell ? cell->target_uid : 0;
}

void button_dealloc(struct projected_button *button)
{
    button_set_cell(button,NULL,NULL);
    appkit_send(button->defaults_key,"release");
    appkit_super_dealloc(button,button_class);
}

void cell_dealloc(struct button_cell *cell)
{
    cell_set_target(cell,NULL,NULL); appkit_send(cell->action_name,"release");
    appkit_send(cell->key,"release");
    appkit_super_dealloc(cell,acell_class);
}

static void *foundation_export(const char *name, size_t n);
static const void *foundation_array(void)
{
    return foundation_export("_OBJC_CLASS_$_NSArray",sizeof "_OBJC_CLASS_$_NSArray");
}
static void *projected_array(const void *items,size_t count)
{
    void *array=appkit_send(foundation_array(),"arrayWithObjects:count:",items,count);
    if (!array) appkit_unsupported();
    return array;
}
static const void *foundation_string(void)
{
    return foundation_export("_OBJC_CLASS_$_NSString",sizeof "_OBJC_CLASS_$_NSString");
}
static const void *projected_string(const char *text)
{
    const void *object = appkit_send(foundation_string(),"stringWithUTF8String:",text);
    if (!object) appkit_unsupported();
    return object;
}

static __attribute__((noinline)) int read_projected_window(const char *outlet, struct nib_window *window)
{
    struct text_span archive = map_main_archive();
    int ok = darwin_nib_window(archive.p,archive.n,outlet,window);
    launch_unmap(archive);
    return ok;
}

/* This private entry projects one delegate outlet, without installing a
 * delegate, key window, pretending to connect that outlet, or launching. */
static struct projected_window *materialize_window(const void *app, const struct nib_window *source,
                                                    struct projected_control **decoded)
{
    struct projected_window *win = new_instance(win_class);
    struct projected_content *view = new_instance(content_class);
    win->frame = projected_rect(source->frame); win->uid = source->window;
    win->title = projected_string(source->title); win->content = view;
    view->frame = projected_rect(source->bounds); view->uid = source->content;
    struct projected_control *children[nib_window_children];
    for (unsigned i=0; i<source->count; ++i) {
        const struct nib_control *src = &source->controls[i];
        const void *cls;
        switch (src->kind) {
        case nib_button: case nib_lock_button: case nib_disclosure_button: cls=button_class; break;
        case nib_text_field: cls=field_class; break;
        case nib_search_field: cls=search_class; break;
        case nib_image_view: cls=image_view_class; break;
        case nib_box: cls=box_class; break;
        case nib_spinner: cls=progress_class; break;
        case nib_popup_button: cls=popup_class; break;
        case nib_scroll_view:
            if (!decoded || !decoded[i]) appkit_unsupported();
            children[i]=decoded[i];
            children[i]->parent=view;
            continue;
        default: appkit_unsupported();
        }
        struct projected_control *c = decoded && decoded[i] ? decoded[i] : new_instance(cls);
        c->frame = projected_rect(src->frame); c->uid = src->uid; c->parent = view;
        if (cls==box_class) c->box_type=2;
        else if (cls==progress_class) c->progress_style=1;
        else c->value = projected_string(src->value);
        if (src->target) {
            if (src->kind!=nib_button) appkit_unsupported();
            struct button_cell *cell=button_cell((struct projected_button *)c);
            cell->target_uid=src->target;
            if (src->target==source->owner) cell->target=app;
            cell->action_name=projected_string(src->action);
        }
        children[i] = c;
    }
    view->subviews = projected_array(children,source->count);
    for (unsigned i=0; i<source->count; ++i) appkit_send(children[i],"release");
    return win;
}

struct projected_window *app_new_projected_window(const void *app, const char *cmd, const void *outlet)
{
    (void)cmd;
    if (app != (const void *)0x50005000 || !outlet || (*(const uint32_t *)0x4ffffff8 & 13) != 13 ||
        (*(const uint32_t *)0x50003ffc & 0xa2) != 0xa2 || libsystem_context() != 0) appkit_unsupported();
    struct nib_window model;
    const char *key=appkit_send(outlet,"UTF8String");
    return key && read_projected_window(key,&model) ? materialize_window(app,&model,NULL) : NULL;
}

struct view_point { double x,y; };
static int inside(struct view_rect r, struct view_point p)
{
    return p.x >= r.x && p.y >= r.y && p.x < r.x+r.w && p.y < r.y+r.h;
}

/* Cocoa content coordinates, not device events. Clip to the parent before
 * considering children, and prefer the last (frontmost) overlapping sibling. */
void *projected_hit_test(struct projected_content *view, const char *cmd, struct view_point p)
{
    (void)cmd;
    if (!inside(view->frame,p)) return NULL;
    p.x -= view->frame.x; p.y -= view->frame.y;
    size_t n = (size_t)appkit_send(view->subviews,"count");
    while (n) {
        struct projected_control *c = appkit_send(view->subviews,"objectAtIndex:",--n);
        if (c->isa!=progress_class && !c->hidden && inside(c->frame,p)) return c;
    }
    return view;
}

const char *cell_action(struct button_cell *cell)
{
    if (libsystem_context()!=0) appkit_unsupported();
    if (cell && cell->selector) return cell->selector;
    if (!cell || !cell->action_name) return NULL;
    const char *(*from_string)(const void *) = provider_lookup((const char *)0x50002000,
        "_NSSelectorFromString",sizeof "_NSSelectorFromString");
    if (!from_string) appkit_unsupported();
    const char *sel=from_string(cell->action_name);
    if (!sel) appkit_unsupported();
    return sel;
}

const char *projected_action(struct projected_control *control) { return cell_action(action_cell(control)); }

void projected_click(struct projected_control *button)
{
    if (button->disabled) return;
    struct button_cell *cell=action_cell(button);
    const char *action=cell_action(cell);
    if (cell && cell->is_switch) {
        const void *key=switch_key(cell);
        if (key) toggle_default(key);
        else cell->checked^=1;
    }
    if (!action) return;
    const void *app = appkit_send(app_class,"sharedApplication");
    const char *objc=(const char *)0x50003000;
    void *(*push)(void)=provider_lookup(objc,"_objc_autoreleasePoolPush",sizeof "_objc_autoreleasePoolPush");
    void (*pop)(void *)=provider_lookup(objc,"_objc_autoreleasePoolPop",sizeof "_objc_autoreleasePoolPop");
    if (!push || !pop) appkit_unsupported();
    void *pool=push();
    if (appkit_send(button,"retain")!=button) appkit_unsupported();
    appkit_send(app,"sendAction:to:from:",action,cell_target(cell),button);
    pop(pool);
    appkit_send(button,"release");
}

void projected_window_dealloc(struct projected_window *win)
{
    set_delegate(&win->slot,NULL);
    appkit_send(win->document_icon,"release");
    appkit_send(win->represented_url,"release");
    appkit_send(win->content,"release"); appkit_send(win->title,"release");
    appkit_super_dealloc(win,win_class);
}

void projected_content_dealloc(struct projected_content *view)
{
    size_t n = (size_t)appkit_send(view->subviews,"count");
    for (size_t i=0; i<n; ++i) {
        struct projected_control *child = appkit_send(view->subviews,"objectAtIndex:",i);
        child->parent = NULL;
    }
    appkit_send(view->subviews,"release"); appkit_super_dealloc(view,content_class);
}

void projected_control_dealloc(struct projected_control *c)
{
    appkit_send(c->tooltip,"release");
    appkit_send(c->value,"release"); appkit_super_dealloc(c,control_class);
}

static void *appkit_borrow(void *p) {
    if (!p) return NULL;
    const char *objc = (const char *)0x50003000;
    if (!(*(const uint32_t *)(objc+4092) & (1u<<14)) || *(const uint32_t *)(objc+0xfc8) != UINT32_C(0x31565250))
        return appkit_send(p,"autorelease");
    void *(*defer)(void *) = (void *)(objc+0xfd9); /* PRV1: pool, or replace the unpooled borrow */
    appkit_send(defer(p),"release");
    return p;
}

static const char nib_delegate_sel[]="setDelegate:", nib_terminate_sel[]="terminate:";
extern __attribute__((visibility("hidden"))) const char submenu_action_sel[], about_panel_sel[];
static void appkit_replace(const void **slot,const void *v,const char *ownership);
#include "darwin-appkit-modal.inc"

extern __attribute__((visibility("hidden"))) const char current_running_app[];

const void *workspace_frontmost(struct darwin_launch_slot *workspace)
{
    if (workspace != workspace_shared(workspace_class)) appkit_unsupported();
    /* Only this activation's focused seat is observable. The query neither
     * attaches a surface nor consumes an event. Never cache its answer. */
    return modal_call(SPACE_SEAT_QUERY, 0) > 0 ? current_running_app : NULL;
}

const void *running_bundle_id(const void *self)
{
    if (self != current_running_app) appkit_unsupported();
    const void *cls = foundation_export("_OBJC_CLASS_$_NSBundle", sizeof "_OBJC_CLASS_$_NSBundle");
    return appkit_send(appkit_send(cls, "mainBundle"), "bundleIdentifier");
}

#include "darwin-defaults-observation.inc"
#include "darwin-popup.inc"
#include "darwin-appkit-nib.inc"
#pragma clang attribute pop
#pragma clang attribute push(__attribute__((noinline)), apply_to=function)
#include "darwin-bezier.inc"
#pragma clang attribute pop
#pragma clang attribute push(__attribute__((minsize)), apply_to=function)
#include "darwin-color.inc"
#include "darwin-event.inc"
#include "darwin-gradient.inc"
#include "darwin-text-style.inc"
#include "darwin-appkit-context.inc"
#include "darwin-screen.inc"

static void appkit_replace(const void **slot,const void *v,const char *ownership) {
    const void *next=appkit_send(v,ownership);
    if (v && !next) appkit_unsupported();
    const void *old=*slot; *slot=next; appkit_send(old,"release");
}

const void *window_url(const struct projected_window *win) { return win->represented_url; }
void window_set_url(struct projected_window *win,const char *cmd,const void *value)
{
    (void)cmd;
    if (value!=win->represented_url) {
        appkit_send(win->document_icon,"release");
        win->document_icon=NULL;
    }
    appkit_replace(&win->represented_url,value,"copy");
}

struct projected_button *window_standard_button(struct projected_window *win,const char *cmd,unsigned long kind)
{
    (void)cmd;
    if (kind!=4) appkit_unsupported();
    if (!(signed char)(uintptr_t)appkit_send(win->represented_url,"isFileURL")) return NULL;
    if (!win->document_icon) win->document_icon=new_instance(button_class);
    return win->document_icon;
}

/* NSButtonCell extends the 64-byte NSActionCell prefix. */
struct image_cell { struct button_cell base; const void *image; };
const void *button_image(struct projected_button *button)
{
    struct image_cell *cell=(struct image_cell *)button_cell(button);
    return cell ? cell->image : NULL;
}
void button_set_image(struct projected_button *button,const char *cmd,const void *image)
{
    (void)cmd;
    struct image_cell *cell=(struct image_cell *)button_cell(button);
    if (cell) appkit_replace(&cell->image,image,"retain");
}
void button_cell_dealloc(struct image_cell *cell)
{
    appkit_send(cell->image,"release");
    appkit_super_dealloc(cell,bcell_class);
}

const void *control_tooltip(const struct projected_control *control) { return control->tooltip; }
void control_set_tooltip(struct projected_control *control,const char *cmd,const void *value)
{
    (void)cmd;
    appkit_replace(&control->tooltip,value,"copy");
}

const void *item_tooltip(const struct menu_item *i) { return item_read(i)->tooltip; }
void item_set_tooltip(struct menu_item *i,const char *cmd,const void *value)
{
    (void)cmd;
    appkit_replace(&item_storage(i)->tooltip,value,"copy");
}

const void *item_represented(const struct menu_item *i) { return item_read(i)->represented; }
const void *item_image(const struct menu_item *i) { return item_read(i)->image; }
void item_set_image(struct menu_item *i,const char *cmd,const void *value)
{
    (void)cmd;
    appkit_replace(&item_storage(i)->image,value,"retain");
}
void item_set_represented(struct menu_item *i,const char *cmd,const void *value)
{
    (void)cmd;
    appkit_replace(&item_storage(i)->represented,value,"retain");
}

#include "darwin-status.inc"
#include "darwin-tracking.inc"
#include "darwin-open-panel.inc"
#include "darwin-pasteboard.inc"

/* Only ASCII byte offsets can be used directly as Cocoa UTF-16 positions. */
static const char *foundation_ascii(const void *value,size_t *length)
{
    *length=(size_t)appkit_send(value,"lengthOfBytesUsingEncoding:",4UL);
    const char *bytes=appkit_send(value,"UTF8String");
    if (!bytes) return NULL;
    for (size_t i=0;i<*length;i++) if (!bytes[i] || (unsigned char)bytes[i]>127) return NULL;
    return bytes;
}

#include "darwin-foundation-regex.inc"
#include "darwin-foundation-scanner.inc"
#include "darwin-sort-descriptor.inc"
#include "darwin-tree.inc"
#include "darwin-outline.inc"

/* Preserve the SDK's NSResponder slot and NSViewController subclass boundary.
 * Programmatic subclasses load their own view. Base loadView requires a nib. */
extern __attribute__((visibility("hidden"))) const char vc_class[];
struct view_controller {
    const void *isa, *next, *name, *bundle, *represented, *title, *view, *reserved[5];
    unsigned flags;
};
_Static_assert(sizeof(struct view_controller)==104, "10.12 NSViewController layout");
signed char vc_loaded(const struct view_controller *c) { return c->view!=NULL; }
void vc_set_view(struct view_controller *c,const char *cmd,const void *view)
{
    (void)cmd;
    appkit_replace(&c->view,view,"retain");
}
void vc_did_load(void) {}
const void *vc_view(struct view_controller *c)
{
    if (!c->view) {
        if (c->flags) appkit_unsupported();
        c->flags=1;
        appkit_send(c,"loadView");
        if (!c->view) appkit_unsupported();
        appkit_send(c,"viewDidLoad");
        c->flags=0;
    }
    return c->view;
}
void vc_dealloc(struct view_controller *c)
{
    appkit_send(c->view,"release");
    appkit_super_dealloc(c,vc_class);
}
#pragma clang attribute pop
