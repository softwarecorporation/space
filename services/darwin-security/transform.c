#include "../darwin-cf-slot.h"
#include "../darwin-libsystem-lookup.h"
#include "public-key.h"
#include "mbedtls/sha1.h"

extern const void *const kSecDigestSHA1, *const kSecTransformInputAttributeName, *const kSecTransformOutputAttributeName;

/* SecTransform.h error codes in com.apple.security.transforms.error. */
enum { invalid_operation = 2, init_failed = 3, invalid_input = 10, missing_parameter = 14, invalid_connection = 15 };

/* Look up membership without keeping a pointer to a possibly released group. */
static int grouped(const struct slot *node)
{
    for (unsigned i = 0; i < 64; ++i) {
        const struct slot *g = (const void *)(uintptr_t)(slot_base + i * sizeof *g);
        if (!g->refs || (g->tag != transform_group_tag && g->tag != verify_group_tag)) continue;
        if (g->values[0] == node || g->values[1] == node || (g->tag == verify_group_tag && g->values[2] == node)) return 1;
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

struct slot *SecVerifyTransformCreate(struct slot *key, const void *signature, void **error)
{
    unsigned long (*type)(const void *) = CF(CFGetTypeID);
    const void *(*retain)(const void *) = CF(CFRetain);
    void (*release)(const void *) = CF(CFRelease);
    if (!type || !retain || !release) return failure(error, init_failed);
    if (!live_slot(key, key_tag) || !signature || type(signature) != data_tag) return failure(error, invalid_input);
    struct slot *v = new_node(verify_tag);
    if (!v) return failure(error, init_failed);
    if (!(v->verify.key = retain(key)) || !(v->verify.signature = retain(signature))) {
        release(v);
        return failure(error, init_failed);
    }
    v->length = -1;
    if (error) *error = NULL;
    return v;
}

struct slot *SecTransformConnectTransforms(struct slot *source, const void *output, struct slot *dest,
                                          const void *input, struct slot *group, void **error)
{
    if (!live_slot(group, transform_group_tag) && !live_slot(group, verify_group_tag)) return failure(error, missing_parameter);
    int open = group->length == 0;
    group->length = -1; /* A failed connection must not leave an executable partial chain. */
    if (!open || group->tag == verify_group_tag || (output && output != kSecTransformOutputAttributeName) ||
        (input && input != kSecTransformInputAttributeName) || grouped(dest))
        return failure(error, invalid_connection);
    const void *(*retain)(const void *) = CF(CFRetain);
    void (*release)(const void *) = CF(CFRelease);
    if (!retain || !release) return failure(error, init_failed);
    if (!group->values[0]) {
        if (!live_slot(source, read_transform_tag) || source->length || !live_slot(dest, digest_tag) ||
            dest->length != -1 || grouped(source)) return failure(error, invalid_connection);
        if (!retain(source)) return failure(error, init_failed);
        if (!retain(dest)) { release(source); return failure(error, init_failed); }
        group->values[0] = source;
        group->values[1] = dest;
    } else {
        if (source != group->values[1] || !live_slot(dest, verify_tag) || dest->length != -1)
            return failure(error, invalid_connection);
        if (!retain(dest)) return failure(error, init_failed);
        group->values[2] = dest;
        group->tag = verify_group_tag;
    }
    group->length = 0;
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
    int verifying = live_slot(t, verify_tag);
    if ((!verifying && (error || !live_slot(t, digest_tag))) || t->length < -1 || grouped(t))
        return 0;
    if (verifying) t->length = -1; /* Never verify stale input after a refused replacement. */
    if (key != kSecTransformInputAttributeName) return 0;
    unsigned long (*data_type)(void) = CF(CFDataGetTypeID);
    unsigned long (*type)(const void *) = CF(CFGetTypeID);
    long (*length)(const void *) = CF(CFDataGetLength);
    const uint8_t *(*bytes)(const void *) = CF(CFDataGetBytePtr);
    if (!value || !data_type || !type || !length || !bytes) return 0;
    unsigned long expected = data_type();
    if (!expected || type(value) != expected) return 0;
    long n = length(value);
    if (n < 0 || n > (verifying ? 3840 : max_input)) return 0;
    const uint8_t *p = bytes(value);
    if (n && !p) return 0;
    if (verifying) {
        /* Plaintext mode hashes the input even when it is itself a digest. */
        if (mbedtls_sha1_ret(p, (size_t)n, t->verify.hash)) return 0;
        t->length = 0;
    } else {
        for (long i = 0; i < n; i++) t->input[i] = p[i];
        t->length = (int32_t)n;
    }
    if (error) *error = NULL;
    return 1;
}

static void *verify_hash(struct slot *v, const uint8_t hash[20], void **error)
{
    long (*size)(const void *) = CF(CFDataGetLength);
    const uint8_t *(*bytes)(const void *) = CF(CFDataGetBytePtr);
    if (!size || !bytes) return failure(error, init_failed);
    const void *der = v->verify.key->values[0], *sig = v->verify.signature;
    int ok = verify_dsa_sha1(bytes(der), (size_t)size(der), bytes(sig), (size_t)size(sig), hash);
    if (ok < 0) return failure(error, invalid_input);
    void *const *result = ok ? CF(kCFBooleanTrue) : CF(kCFBooleanFalse);
    if (!result) return failure(error, init_failed);
    if (error) *error = NULL;
    return *result; /* Both CFBoolean objects are immortal. */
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
    if (group->tag == verify_group_tag) {
        struct slot *v = (void *)group->values[2];
        v->length = -2;
        uint8_t signed_hash[20];
        if (mbedtls_sha1_ret(hash, sizeof hash, signed_hash)) return failure(error, init_failed);
        return verify_hash(v, signed_hash, error);
    }
    void *result = data(NULL, hash, sizeof hash);
    if (!result) return failure(error, init_failed);
    if (error) *error = NULL;
    return result;
}

void *SecTransformExecute(struct slot *t, void **error)
{
    if (live_slot(t, transform_group_tag) || live_slot(t, verify_group_tag)) return execute_group(t, error);
    if (live_slot(t, verify_tag)) {
        if (t->length != 0 || grouped(t)) return failure(error, invalid_operation);
        t->length = -2;
        return verify_hash(t, t->verify.hash, error);
    }
    if (error || !live_slot(t, digest_tag) || t->length < 0 || t->length > max_input || grouped(t)) return NULL;
    void *(*data_create)(const void *, const uint8_t *, long) = CF(CFDataCreate);
    if (!data_create) return NULL;
    uint8_t digest[20];
    size_t length = (size_t)t->length;
    t->length = -2;
    if (mbedtls_sha1_ret(t->input, length, digest)) return NULL;
    return data_create(NULL, digest, sizeof digest);
}
