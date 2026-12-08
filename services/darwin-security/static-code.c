#include "../darwin-cf-slot.h"
#include "../darwin-fsref.h"
#include "../darwin-libsystem-lookup.h"
#include "designated.h"
#include <mbedtls/sha1.h>
#include <mbedtls/sha256.h>

enum { cs_unsupported = -67072, cs_invalid_ref = -67071, cs_invalid_flags = -67070,
       cs_required = -67069, cs_not_found = -67068, cs_unsigned = -67062, cs_failed = -67061,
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
    struct slot *s = reserve_slot();
    if (!s) return sec_allocate;
    unsigned long (*type_id)(const void *) = CF(CFGetTypeID);
    s->values[0] = child;
    publish_slot(s, tag);
    if (!type_id || type_id(s) != tag) {
        recycle_slot(s);
        return cs_unsupported;
    }
    *out = s;
    return 0;
}

struct code_digest { uint8_t bytes[32]; unsigned length; };

static int hash_range(int fd, uint32_t off, uint32_t left, uint8_t type, uint8_t bytes[32])
{
    int rc;
    union { mbedtls_sha1_context sha1; mbedtls_sha256_context sha256; } ctx;
    if (type == 1) rc = mbedtls_sha1_starts_ret(&ctx.sha1);
    else if (type == 2 || type == 3) rc = mbedtls_sha256_starts_ret(&ctx.sha256, 0);
    else return cs_unsupported;
    uint8_t chunk[256];
    while (!rc && left) {
        uint32_t n = left < sizeof chunk ? left : sizeof chunk;
        if (!read_at(fd, off, chunk, n)) return sec_io;
        rc = type == 1 ? mbedtls_sha1_update_ret(&ctx.sha1, chunk, n) : mbedtls_sha256_update_ret(&ctx.sha256, chunk, n);
        off += n;
        left -= n;
    }
    if (!rc) rc = type == 1 ? mbedtls_sha1_finish_ret(&ctx.sha1, bytes) : mbedtls_sha256_finish_ret(&ctx.sha256, bytes);
    return rc ? cs_unsupported : 0;
}

static int read_cdhash(int fd, uint32_t size, struct code_digest *digest)
{
    struct signing_directory cd;
    int rc = signing_directory_read(fd, size, read_at, &cd);
    if (rc == cs_unsupported) return 0; /* Omit metadata rather than using a weaker hash. */
    if (!rc) rc = hash_range(fd, cd.offset, cd.length, cd.type, digest->bytes);
    if (!rc) digest->length = 20;
    return rc;
}

static int check_validity(int fd, uint32_t size)
{
    struct signing_directory cd;
    int rc = signing_directory_read(fd, size, read_at, &cd);
    if (rc) return rc;
    if (!cd.limit || cd.limit != cd.signature_start || cd.limit > 16 * 1024 * 1024) return cs_unsupported;
    uint32_t page = cd.page_shift ? 1u << cd.page_shift : cd.limit;
    for (uint32_t pos = 0; pos < cd.limit; cd.hashes += cd.width) {
        uint32_t n = cd.limit - pos < page ? cd.limit - pos : page;
        uint8_t actual[32], expected[32];
        rc = hash_range(fd, pos, n, cd.type, actual);
        if (rc) return rc;
        if (!read_at(fd, cd.hashes, expected, cd.width)) return sec_io;
        for (unsigned i = 0; i < cd.width; ++i) if (actual[i] != expected[i]) return cs_failed;
        pos += n;
    }
    /* Intact code slots are necessary, not sufficient: CMS, special slots,
       sealed resources and the caller's requirement have not been verified. */
    return cs_unsupported;
}

/* Static references retain the URL, not an open descriptor. The executable and
 * selected bundle files served by this personality are immutable. */
static int open_code(const void *url, uint32_t *file_size)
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
    if (size < 0 || (unsigned long)size > UINT32_MAX) {
        close_file(fd);
        return size < 0 ? sec_io : cs_unsupported;
    }
    *file_size = (uint32_t)size;
    return fd;
}

static int close_code(int fd, int rc)
{
    int (*close_file)(int) = SYSTEM(close);
    return close_file(fd) ? sec_io : rc;
}

static int read_metadata(const void *url, uint8_t *bytes, uint32_t capacity, uint32_t *requirement_length,
                         struct code_digest *digest)
{
    uint32_t size;
    int fd = open_code(url, &size);
    if (fd < 0) return fd;
    int rc = requirement_length ? designated_read(fd, size, read_at, bytes, capacity, requirement_length) :
        signing_identity_read(fd, size, read_at, (char *)bytes, capacity);
    if (!rc && digest) rc = read_cdhash(fd, size, digest);
    return close_code(fd, rc);
}

int SecStaticCodeCheckValidityWithErrors(const struct slot *code, uint32_t flags,
                                         const struct slot *requirement, const void **errors)
{
    int rc;
    if (!code) rc = cs_required;
    else if (!live_slot(code, static_code_tag) || (requirement && !live_slot(requirement, requirement_tag))) rc = cs_invalid_ref;
    else if (flags & ~1u) rc = cs_unsupported;
    else {
        uint32_t size;
        int fd = open_code(code->values[0], &size);
        rc = fd < 0 ? fd : close_code(fd, check_validity(fd, size));
    }
    if (rc && errors) {
        const void *(*create)(const void *, const void *, long, const void *) = CF(CFErrorCreate);
        const void *const *domain = CF(kCFErrorDomainOSStatus);
        *errors = create && domain ? create(NULL, *domain, rc, NULL) : NULL;
        if (!*errors) return create && domain ? sec_allocate : cs_unsupported;
    }
    return rc;
}

int SecStaticCodeCreateWithPath(const void *url, uint32_t flags, const void **out)
{
    if (flags) return cs_invalid_flags;
    if (!url || !out) return cs_required;
    uint8_t identifier[1024];
    int rc = read_metadata(url, identifier, sizeof identifier, NULL, NULL);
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
    int rc = read_metadata(code->values[0], bytes, sizeof bytes, &length, NULL);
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

extern const void *const kSecCodeInfoIdentifier, *const kSecCodeInfoMainExecutable, *const kSecCodeInfoUnique;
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
    struct code_digest digest = {0};
    int rc = read_metadata(url, identifier, sizeof identifier, NULL, &digest);
    if (rc && rc != cs_unsigned) return rc;
    const void *keys[] = {kSecCodeInfoMainExecutable, kSecCodeInfoIdentifier, kSecCodeInfoUnique};
    const void *values[] = {url, NULL, NULL};
    if (!rc && !(values[1] = string(NULL, (const char *)identifier, 0x08000100))) return cs_unsupported;
    if (digest.length) {
        const void *(*data)(const void *, const uint8_t *, long) = CF(CFDataCreate);
        if (!data || !(values[2] = data(NULL, digest.bytes, digest.length))) {
            release(values[1]);
            return data ? sec_allocate : cs_unsupported;
        }
    }
    const void *(*send)(const void *, const char *, ...) = (void *)0x50003ff0;
    const void *dict = send(send(cls, alloc_sel), init_pairs_sel, values, keys, values[2] ? 3ul : values[1] ? 2ul : 1ul);
    if (values[2]) release(values[2]);
    if (values[1]) release(values[1]);
    if (!dict) return sec_allocate;
    *out = dict;
    return 0;
}
