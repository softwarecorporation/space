#include "../darwin-cf-slot.h"
#include "../darwin-libsystem-lookup.h"
#include "mbedtls/sha1.h"

extern const void *const kSecDigestSHA1, *const kSecTransformInputAttributeName, *const kSecTransformOutputAttributeName;

/* SecTransform.h error codes in com.apple.security.transforms.error. */
enum { invalid_operation = 2, init_failed = 3, invalid_input = 10, missing_parameter = 14, invalid_connection = 15 };

/* Only a reader -> digest edge is executable. The group owns both ends;
 * look up membership in the activation's bounded pool rather than storing
 * a non-owning pointer that could outlive a released group. */
static int grouped(const struct slot *node)
{
    for (unsigned i = 0; i < 64; ++i) {
        const struct slot *g = (const void *)(uintptr_t)(slot_base + i * sizeof *g);
        if (g->refs && g->tag == transform_group_tag && (g->values[0] == node || g->values[1] == node)) return 1;
    }
    return 0;
}

static struct slot *new_node(uint32_t tag)
{
    struct slot *node = take_slot(tag);
    if (!node) return NULL;
    node->length = 0;
    node->values[0] = node->values[1] = NULL;
    unsigned long (*type)(const void *) = CF(CFGetTypeID);
    if (type && type(node) == tag) return node;
    node->refs = 0; /* An older CF cannot release these children. */
    return NULL;
}

struct slot *SecTransformCreateGroupTransform(void)
{
    return new_node(transform_group_tag);
}

struct slot *SecTransformCreateReadTransformWithReadStream(const void *stream)
{
    unsigned long (*type)(const void *) = CF(CFGetTypeID);
    const void *(*retain)(const void *) = CF(CFRetain);
    if (!stream || !type || type(stream) != stream_tag || !retain) return NULL;
    struct slot *reader = new_node(read_transform_tag);
    if (reader && !(reader->values[0] = retain(stream))) { reader->refs = 0; return NULL; }
    return reader;
}

static void *failure(void **error, long code)
{
    if (error) {
        void *(*string)(const void *, const char *, uint32_t) = CF(CFStringCreateWithCString);
        void *(*create)(const void *, const void *, long, const void *) = CF(CFErrorCreate);
        void (*release)(const void *) = CF(CFRelease);
        void *domain = string && create && release ? string(NULL, "com.apple.security.transforms.error", 0x08000100) : NULL;
        *error = domain ? create(NULL, domain, code, NULL) : NULL;
        if (domain) release(domain);
    }
    return NULL;
}

struct slot *SecTransformConnectTransforms(struct slot *reader, const void *output, struct slot *digest,
                                          const void *input, struct slot *group, void **error)
{
    if (!live_slot(group, transform_group_tag)) return failure(error, missing_parameter);
    if (group->length || group->values[0] || !live_slot(reader, read_transform_tag) || reader->length ||
        !live_slot(digest, digest_tag) || digest->length != -1 || grouped(reader) || grouped(digest) ||
        (output && output != kSecTransformOutputAttributeName) || (input && input != kSecTransformInputAttributeName)) {
        group->length = -1; /* Never execute a partial chain after a refused edge. */
        return failure(error, invalid_connection);
    }
    const void *(*retain)(const void *) = CF(CFRetain);
    void (*release)(const void *) = CF(CFRelease);
    if (!retain || !release || !retain(reader)) return failure(error, init_failed);
    if (!retain(digest)) { release(reader); return failure(error, init_failed); }
    group->values[0] = reader;
    group->values[1] = digest;
    if (error) *error = NULL;
    return group;
}

unsigned long SecDigestTransformGetTypeID(void) { return digest_tag; }

struct slot *SecDigestTransformCreate(const void *algorithm, long length, void **error)
{
    if (error || algorithm != kSecDigestSHA1 || (length != 0 && length != 20)) return NULL;
    struct slot *t = take_slot(digest_tag);
    if (t) t->length = -1;
    return t;
}

uint8_t SecTransformSetAttribute(struct slot *t, const void *key, const void *value, void **error)
{
    if (error || key != kSecTransformInputAttributeName || !live_slot(t, digest_tag) || t->length < -1 || grouped(t))
        return 0;
    unsigned long (*data_type)(void) = CF(CFDataGetTypeID);
    unsigned long (*type)(const void *) = CF(CFGetTypeID);
    long (*length)(const void *) = CF(CFDataGetLength);
    const uint8_t *(*bytes)(const void *) = CF(CFDataGetBytePtr);
    if (!value || !data_type || !type || !length || !bytes) return 0;
    unsigned long expected = data_type();
    if (!expected || type(value) != expected) return 0;
    long n = length(value);
    if (n < 0 || n > max_input) return 0;
    const uint8_t *p = bytes(value);
    if (n && !p) return 0;
    for (long i = 0; i < n; i++) t->input[i] = p[i];
    t->length = (int32_t)n;
    return 1;
}

static void *execute_group(struct slot *group, void **error)
{
    if (group->length || !group->values[0]) return failure(error, invalid_operation);
    struct slot *reader = (void *)group->values[0], *digest = (void *)group->values[1];
    const void *stream = reader->values[0];
    group->length = reader->length = -1;
    digest->length = -2;
    unsigned long (*status)(const void *) = CF(CFReadStreamGetStatus);
    uint8_t (*open)(const void *) = CF(CFReadStreamOpen);
    long (*read)(const void *, uint8_t *, long) = CF(CFReadStreamRead);
    void *(*data)(const void *, const uint8_t *, long) = CF(CFDataCreate);
    if (!status || !open || !read || !data) return failure(error, init_failed);
    if (!status(stream) && !open(stream)) return failure(error, invalid_input);
    mbedtls_sha1_context ctx;
    uint8_t buf[512], hash[20];
    if (mbedtls_sha1_starts_ret(&ctx)) return failure(error, init_failed);
    for (;;) {
        long n = read(stream, buf, sizeof buf);
        if (!n) break;
        if (n < 0 || n > (long)sizeof buf || mbedtls_sha1_update_ret(&ctx, buf, (size_t)n)) return failure(error, invalid_input);
    }
    if (mbedtls_sha1_finish_ret(&ctx, hash)) return failure(error, init_failed);
    void *result = data(NULL, hash, sizeof hash);
    if (!result) return failure(error, init_failed);
    if (error) *error = NULL;
    return result;
}

void *SecTransformExecute(struct slot *t, void **error)
{
    if (live_slot(t, transform_group_tag)) return execute_group(t, error);
    if (error || !live_slot(t, digest_tag) || t->length < 0 || t->length > max_input || grouped(t)) return NULL;
    void *(*data_create)(const void *, const uint8_t *, long) = CF(CFDataCreate);
    if (!data_create) return NULL;
    uint8_t digest[20];
    size_t length = (size_t)t->length;
    t->length = -2;
    if (mbedtls_sha1_ret(t->input, length, digest)) return NULL;
    return data_create(NULL, digest, sizeof digest);
}
