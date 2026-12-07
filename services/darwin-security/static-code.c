#include "../darwin-cf-slot.h"
#include "../darwin-libsystem-lookup.h"
#include "designated.h"

enum { cs_unsupported = -67072, cs_invalid_ref = -67071, cs_invalid_flags = -67070,
       cs_required = -67069, cs_not_found = -67068, cs_unsigned = -67062,
       sec_io = -36, sec_allocate = -108 };
#define SYSTEM(name) libsystem_lookup("_" #name, sizeof("_" #name))

unsigned long SecStaticCodeGetTypeID(void) { return static_code_tag; }
unsigned long SecRequirementGetTypeID(void) { return requirement_tag; }

static int read_at(int fd, uint32_t off, void *out, uint32_t n)
{
    long (*seek)(int, long, int) = SYSTEM(lseek);
    long (*read_file)(int, void *, size_t) = SYSTEM(read);
    if (!seek || !read_file || seek(fd, off, 0) != off) return 0;
    uint8_t *p = out;
    while (n) {
        long got = read_file(fd, p, n);
        if (got <= 0 || (unsigned long)got > n) return 0;
        p += got;
        n -= (uint32_t)got;
    }
    return 1;
}

/* CoreFoundation owns final release, including for objects handed back to a
 * different guest library. Never publish slots an older CF cannot release. */
static int wrap(uint32_t tag, const void *child, const void **out)
{
    struct slot *s = take_slot(tag);
    if (!s) return sec_allocate;
    unsigned long (*type_id)(const void *) = CF(CFGetTypeID);
    s->values[0] = child;
    if (!type_id || type_id(s) != tag) {
        s->refs = 0;
        return cs_unsupported;
    }
    *out = s;
    return 0;
}

int SecStaticCodeCreateWithPath(const void *url, uint32_t flags, const void **out)
{
    if (flags) return cs_invalid_flags;
    if (!url || !out) return cs_required;
    if (!(*(const uint32_t *)0x4ffffff8 & 1)) return cs_unsupported;
    uint8_t (*get_path)(const void *, uint8_t, uint8_t *, long) = CF(CFURLGetFileSystemRepresentation);
    int (*open_file)(const char *, int) = SYSTEM(open);
    int (*close_file)(int) = SYSTEM(close);
    long (*seek)(int, long, int) = SYSTEM(lseek);
    if (!get_path || !open_file || !close_file || !seek || !SYSTEM(read)) return cs_unsupported;
    uint8_t path[1024];
    if (!get_path(url, 1, path, sizeof path) || path[0] != '/') return cs_unsupported;
    int fd = open_file((const char *)path, 0);
    if (fd < 0) return cs_not_found;
    uint8_t bytes[1024];
    uint32_t length = 0;
    long size = seek(fd, 0, 2);
    int rc = size < 0 ? sec_io : (unsigned long)size > UINT32_MAX ? cs_unsupported :
        designated_read(fd, (uint32_t)size, read_at, bytes, sizeof bytes, &length);
    if (close_file(fd)) return sec_io;
    if (rc == cs_unsigned) return wrap(static_code_tag, NULL, out);
    if (rc) return rc;

    const void *(*create_data)(const void *, const uint8_t *, long) = CF(CFDataCreate);
    void (*release)(const void *) = CF(CFRelease);
    if (!create_data || !release) return cs_unsupported;
    const void *data = create_data(NULL, bytes, length), *req;
    if (!data) return sec_allocate;
    rc = wrap(requirement_tag, data, &req);
    if (rc) { release(data); return rc; }
    rc = wrap(static_code_tag, req, out);
    if (rc) release(req);
    return rc;
}

static int copy_child(const struct slot *s, uint32_t tag, uint32_t flags, const void **out)
{
    if (flags) return cs_invalid_flags;
    if (!out || !s) return cs_required;
    if (!live_slot(s, tag)) return cs_invalid_ref;
    if (!s->values[0]) return cs_unsigned;
    const void *(*retain)(const void *) = CF(CFRetain);
    if (!retain) return cs_unsupported;
    const void *child = retain(s->values[0]);
    if (!child) return sec_allocate;
    *out = child;
    return 0;
}

int SecCodeCopyDesignatedRequirement(const struct slot *code, uint32_t flags, const void **out)
{
    return copy_child(code, static_code_tag, flags, out);
}

int SecRequirementCopyData(const struct slot *req, uint32_t flags, const void **out)
{
    return copy_child(req, requirement_tag, flags, out);
}
