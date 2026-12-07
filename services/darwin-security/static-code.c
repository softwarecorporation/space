#include "../darwin-cf-slot.h"
#include "../darwin-fsref.h"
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

/* Static references retain the URL, not an open descriptor. The executable and
 * selected bundle files served by this personality are immutable. */
static int read_metadata(const void *url, int identity, uint8_t *bytes, uint32_t capacity, uint32_t *length)
{
    if (!(*(const uint32_t *)0x4ffffff8 & 1)) return cs_unsupported;
    uint8_t (*get_path)(const void *, uint8_t, uint8_t *, long) = CF(CFURLGetFileSystemRepresentation);
    int (*open_file)(const char *, int) = SYSTEM(open);
    int (*close_file)(int) = SYSTEM(close);
    long (*seek)(int, long, int) = SYSTEM(lseek);
    if (!get_path || !open_file || !close_file || !seek || !SYSTEM(read)) return cs_unsupported;
    uint8_t path[1024];
    if (!get_path(url, 1, path, sizeof path) || path[0] != '/') return cs_unsupported;
    uint8_t directory;
    int kind = bundle_kind(path, &directory);
    if (kind == -43) return cs_not_found;
    if (kind || directory) return cs_unsupported; /* a scratch name can be replaced */
    int fd = open_file((const char *)path, 0);
    if (fd < 0) return cs_not_found;
    long size = seek(fd, 0, 2);
    int rc = size < 0 ? sec_io : (unsigned long)size > UINT32_MAX ? cs_unsupported :
        identity ? signing_identity_read(fd, (uint32_t)size, read_at, (char *)bytes, capacity) :
        designated_read(fd, (uint32_t)size, read_at, bytes, capacity, length);
    return close_file(fd) ? sec_io : rc;
}

int SecStaticCodeCreateWithPath(const void *url, uint32_t flags, const void **out)
{
    if (flags) return cs_invalid_flags;
    if (!url || !out) return cs_required;
    uint8_t identifier[1024];
    int rc = read_metadata(url, 1, identifier, sizeof identifier, NULL);
    if (rc && rc != cs_unsigned) return rc;
    const void *(*retain)(const void *) = CF(CFRetain);
    void (*release)(const void *) = CF(CFRelease);
    if (!retain || !release || !retain(url)) return cs_unsupported;
    rc = wrap(static_code_tag, url, out);
    if (rc) release(url);
    return rc;
}

int SecCodeCopyDesignatedRequirement(const struct slot *code, uint32_t flags, const void **out)
{
    if (flags) return cs_invalid_flags;
    if (!out || !code) return cs_required;
    if (!live_slot(code, static_code_tag)) return cs_invalid_ref;
    uint8_t bytes[1024];
    uint32_t length;
    int rc = read_metadata(code->values[0], 0, bytes, sizeof bytes, &length);
    if (rc) return rc;

    const void *(*create_data)(const void *, const uint8_t *, long) = CF(CFDataCreate);
    void (*release)(const void *) = CF(CFRelease);
    if (!create_data || !release) return cs_unsupported;
    const void *data = create_data(NULL, bytes, length);
    if (!data) return sec_allocate;
    rc = wrap(requirement_tag, data, out);
    if (rc) release(data);
    return rc;
}

int SecRequirementCopyData(const struct slot *s, uint32_t flags, const void **out)
{
    if (flags) return cs_invalid_flags;
    if (!out || !s) return cs_required;
    if (!live_slot(s, requirement_tag)) return cs_invalid_ref;
    const void *(*retain)(const void *) = CF(CFRetain);
    if (!retain) return cs_unsupported;
    const void *child = retain(s->values[0]);
    if (!child) return sec_allocate;
    *out = child;
    return 0;
}

int SecRequirementCopyString(const struct slot *s, uint32_t flags, const void **out)
{
    if (flags) return cs_invalid_flags;
    if (!out || !s) return cs_required;
    if (!live_slot(s, requirement_tag)) return cs_invalid_ref;
    long (*size)(const void *) = CF(CFDataGetLength);
    const uint8_t *(*bytes)(const void *) = CF(CFDataGetBytePtr);
    const void *(*string)(const void *, const char *, uint32_t) = CF(CFStringCreateWithCString);
    if (!size || !bytes || !string) return cs_unsupported;
    const void *data = s->values[0];
    long n = size(data);
    if (n <= 0 || n > 1024) return cs_invalid_ref;
    char text[1024];
    int rc = designated_text(bytes(data), (uint32_t)n, text, sizeof text);
    if (rc) return rc;
    const void *result = string(NULL, text, 0x08000100);
    if (!result) return sec_allocate;
    *out = result;
    return 0;
}

extern const void *const kSecCodeInfoIdentifier, *const kSecCodeInfoMainExecutable;
extern const char alloc_sel[], init_pairs_sel[];

int SecCodeCopySigningInformation(const struct slot *code, uint32_t flags, const void **out)
{
    if (!code || !out) return cs_required;
    if (!live_slot(code, static_code_tag)) return cs_invalid_ref;
    if (flags & ~0x1fu) return cs_invalid_flags;
    if (flags) return cs_unsupported; /* No CMS, certificates or dynamic validity. */
    unsigned needed = (1u << 2) | (1u << 3); /* Foundation and libobjc */
    if ((*(const uint32_t *)0x4ffffff8 & needed) != needed ||
        (*(const uint32_t *)0x50003ffc & 384) != 384 || !CF(CFDictionaryGetValue)) return cs_unsupported;
    const void *cls = provider_lookup((const char *)0x50002000, "_OBJC_CLASS_$_NSDictionary", sizeof "_OBJC_CLASS_$_NSDictionary");
    const void *(*string)(const void *, const char *, uint32_t) = CF(CFStringCreateWithCString);
    void (*release)(const void *) = CF(CFRelease);
    const void *url = code->values[0];
    if (!cls || !string || !release || !live_slot((const void *)((uintptr_t)url - offsetof(struct slot, url)), objc_url_tag)) return cs_unsupported;
    const char *(*method_types)(const void *, const char *) = (void *)0x50003fe0;
    if (!method_types(cls, init_pairs_sel)) return cs_unsupported;
    uint8_t identifier[1024];
    int rc = read_metadata(url, 1, identifier, sizeof identifier, NULL);
    if (rc && rc != cs_unsigned) return rc;
    const void *keys[] = {kSecCodeInfoMainExecutable, kSecCodeInfoIdentifier};
    const void *values[] = {url, NULL};
    if (!rc && !(values[1] = string(NULL, (const char *)identifier, 0x08000100))) return cs_unsupported;
    const void *(*send)(const void *, const char *, ...) = (void *)0x50003ff0;
    const void *dict = send(send(cls, alloc_sel), init_pairs_sel, values, keys, rc ? 1ul : 2ul);
    if (values[1]) release(values[1]);
    if (!dict) return sec_allocate;
    *out = dict;
    return 0;
}
