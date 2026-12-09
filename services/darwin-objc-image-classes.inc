/* Included by darwin-libobjc.c after Class and ClassRO. The loader already
 * checked these immutable Mach commands, section extents and the sole runpath.
 * No dlopen, catalog of filesystem entries, or provider-export enumeration. */
#include "darwin-macho64.h"

static int image_prefix(const char *s, const char *prefix, size_t n) {
    for (size_t i = 0; i < n; ++i) if (s[i] != prefix[i]) return 0;
    return 1;
}

static uintptr_t image_for_path(const char *path) {
    const char *main = (const char *)0x4ffff010; /* executable_path= value */
    if (!path || *path != '/' || *main != '/') return 0;
    size_t n = length(main, 1024);
    if (image_prefix(path, main, n + 1)) return UINT64_C(0x100000000);

    uintptr_t framework = *(const uint32_t *)0x4fffffec;
    if (!framework) return 0;
    while (n && main[n-1] != '/') --n;
    static const char macos[] = "/Contents/MacOS/", frameworks[] = "/Contents/Frameworks/";
    if (n < sizeof macos - 1 || !image_prefix(main + n - (sizeof macos - 1), macos, sizeof macos - 1)) return 0;
    n -= sizeof macos - 1;
    if (!image_prefix(path, main, n) || !image_prefix(path + n, frameworks, sizeof frameworks - 1)) return 0;
    path += n + sizeof frameworks - 1;

    const char *p = (const char *)(framework + 32);
    for (unsigned i = 0; i < ((const uint32_t *)framework)[4]; ++i) {
        const uint32_t *cmd = (const void *)p;
        if (cmd[0] == 13) { /* LC_ID_DYLIB, checked identical to the selected dependency */
            const char *id = p + cmd[2];
            if (!image_prefix(id, "@rpath/", 7)) return 0;
            size_t suffix = length(id + 7, cmd[1] - cmd[2] - 7);
            return image_prefix(path, id + 7, suffix + 1) ? framework : 0;
        }
        p += cmd[1];
    }
    return 0;
}

struct objc_image_range { uintptr_t start; size_t size; };

static size_t remaining_in(struct objc_image_range r, const void *ptr) {
    uintptr_t off = (uintptr_t)ptr - r.start;
    return off < r.size ? r.size - off : 0;
}

const char **guest_copy_image_classes(const char *path, unsigned *count) {
    if (count) *count = 0;
    uintptr_t header = image_for_path(path);
    if (!header) return NULL;
    uintptr_t slide = header == UINT64_C(0x100000000) ? 0 : header;
    struct objc_image_range list = {0}, data = {0}, rodata = {0}, names = {0}, cstrings = {0};
    const char *p = (const char *)(header + 32);
    for (unsigned i = 0; i < ((const uint32_t *)header)[4]; ++i) {
        const struct segment_command64 *seg = (const void *)p;
        p += seg->size;
        if (seg->cmd != 0x19) continue;
        const struct section64 *s = (const void *)(seg + 1);
        for (unsigned j = 0; j < seg->sections; ++j, ++s) {
            struct objc_image_range *r;
            if (image_prefix(s->name, "__objc_classlist", 16)) {
                if (seg->initprot != 3 || (s->flags & 255)) unsupported();
                r = &list;
            } else if (seg->initprot == 3 && !(s->flags & 255)) {
                if (image_prefix(s->name, "__objc_data", sizeof "__objc_data")) r = &data;
                else if (image_prefix(s->name, "__objc_const", sizeof "__objc_const")) r = &rodata;
                else continue;
            } else if (seg->initprot == 5 && s->flags == 2) {
                if (image_prefix(s->name, "__objc_classname", 16)) r = &names;
                else if (image_prefix(s->name, "__cstring", sizeof "__cstring")) r = &cstrings;
                else continue;
            } else continue;
            if (r->start) unsupported();
            *r = (struct objc_image_range){slide + s->va, s->size};
        }
    }
    if (!list.start) return NULL;
    if ((list.start | list.size) % 8 || list.size > 256 * 8) unsupported();
    unsigned n = list.size / 8;
    void *(*allocate)(size_t) = libsystem_lookup("_malloc", sizeof "_malloc");
    if (!allocate || !libsystem_lookup("_free", sizeof "_free")) unsupported();
    const char **result = allocate((n + 1) * sizeof(*result));
    if (!result) return NULL;
    for (unsigned i = 0; i < n; ++i) {
        const Class *cls = ((const Class *const *)list.start)[i];
        if ((uintptr_t)cls % 8 || remaining_in(data, cls) < sizeof *cls) unsupported();
        const ClassRO *ro = cls->ro;
        if ((uintptr_t)ro % 8 || remaining_in(rodata, ro) < sizeof *ro || (ro->flags & 0xc0000001)) unsupported();
        const char *name = ro->name;
        size_t span = remaining_in(names, name);
        if (!span) span = remaining_in(cstrings, name);
        size_t len = length(name, span < 256 ? span : 256);
        if (!len) unsupported();
        result[i] = name;
    }
    result[n] = NULL;
    if (count) *count = n;
    return result;
}
