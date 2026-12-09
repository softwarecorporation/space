#include "../darwin-cf-slot.h"
#include "../darwin-libsystem-lookup.h"
#include "data-input.h"
#include "public-key.h"
#include "mbedtls/sha1.h"

extern const void *const kSecDigestSHA1, *const kSecTransformInputAttributeName, *const kSecTransformOutputAttributeName;

/* SecTransform.h error codes in com.apple.security.transforms.error. */
enum { invalid_operation = 2, init_failed = 3, invalid_input = 10, missing_parameter = 14, invalid_connection = 15 };

/* Call with the pool locked so membership and the following transition agree. */
static int grouped_locked(const struct slot *node)
{
    for (unsigned i = 0; i < 64; ++i) {
        const struct slot *g = (const void *)(uintptr_t)(slot_base + i * sizeof *g);
        if (!live_slot(g, transform_group_tag) && !live_slot(g, verify_group_tag)) continue;
        if (g->values[0] == node || g->values[1] == node || (g->tag == verify_group_tag && g->values[2] == node)) return 1;
    }
    return 0;
}

static int publish_node(struct slot *node, uint32_t tag)
{
    unsigned long (*type)(const void *) = CF(CFGetTypeID);
    publish_slot(node, tag);
    return type && type(node) == tag;
}

struct slot *SecTransformCreateGroupTransform(void)
{
    struct slot *g = reserve_slot();
    if (!g) return NULL;
    g->length = 0;
    g->values[0] = g->values[1] = NULL;
    if (publish_node(g, transform_group_tag)) return g;
    recycle_slot(g);
    return NULL;
}

struct slot *SecTransformCreateReadTransformWithReadStream(const void *stream)
{
    unsigned long (*type)(const void *) = CF(CFGetTypeID);
    const void *(*retain)(const void *) = CF(CFRetain);
    void (*release)(const void *) = CF(CFRelease);
    if (!stream || !type || type(stream) != stream_tag || !retain || !release) return NULL;
    struct slot *reader = reserve_slot();
    if (!reader) return NULL;
    reader->length = 0;
    if ((reader->values[0] = retain(stream))) {
        if (publish_node(reader, read_transform_tag)) return reader;
        release(stream);
    }
    recycle_slot(reader);
    return NULL;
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
    struct slot *v = reserve_slot();
    if (!v) return failure(error, init_failed);
    v->length = -1;
    if ((v->verify.key = retain(key))) {
        if ((v->verify.signature = retain(signature))) {
            if (publish_node(v, verify_tag)) {
                if (error) *error = NULL;
                return v;
            }
            release(signature);
        }
        release(key);
    }
    recycle_slot(v);
    return failure(error, init_failed);
}

static int connect_locked(struct slot *source, const void *output, struct slot *dest,
                          const void *input, struct slot *group)
{
    if (!live_slot(group, transform_group_tag) && !live_slot(group, verify_group_tag)) return missing_parameter;
    int open = group->length == 0;
    group->length = -1; /* A failed connection must not leave an executable partial chain. */
    if (!open || group->tag == verify_group_tag || (output && output != kSecTransformOutputAttributeName) ||
        (input && input != kSecTransformInputAttributeName) || grouped_locked(dest)) return invalid_connection;
    if (!CF(CFRetain) || !CF(CFRelease)) return init_failed;
    if (!group->values[0]) {
        if (!live_slot(source, read_transform_tag) || source->length || !live_slot(dest, digest_tag) ||
            dest->length != -1 || grouped_locked(source)) return invalid_connection;
        if (!retain_slot(source)) return init_failed;
        if (!retain_slot(dest)) { retire_slot(source); return init_failed; } /* caller still owns source */
        group->values[0] = source;
        group->values[1] = dest;
    } else {
        if (source != group->values[1] || !live_slot(dest, verify_tag) || dest->length != -1) return invalid_connection;
        if (!retain_slot(dest)) return init_failed;
        group->values[2] = dest;
        group->tag = verify_group_tag;
    }
    group->length = 0;
    return 0;
}

struct slot *SecTransformConnectTransforms(struct slot *source, const void *output, struct slot *dest,
                                          const void *input, struct slot *group, void **error)
{
    lock_slots();
    int code = connect_locked(source, output, dest, input, group);
    unlock_slots();
    if (code) return failure(error, code);
    if (error) *error = NULL;
    return group;
}

unsigned long SecDigestTransformGetTypeID(void) { return digest_tag; }

struct slot *SecDigestTransformCreate(const void *algorithm, long length, void **error)
{
    if (error || algorithm != kSecDigestSHA1 || (length != 0 && length != 20)) return NULL;
    struct slot *t = reserve_slot();
    if (t) {
        t->length = -1;
        publish_slot(t, digest_tag);
    }
    return t;
}

static long prepare_input(const void *value, int verifying, uint8_t input[max_input])
{
    unsigned long (*data_type)(void) = CF(CFDataGetTypeID);
    unsigned long (*type)(const void *) = CF(CFGetTypeID);
    if (!value || !data_type || !type) return -1;
    unsigned long expected = data_type();
    if (!expected || type(value) != expected) return -1;
    if (!verifying) return copy_input_bytes(value, input, max_input);
    uint8_t plaintext[max_data_bytes];
    long n = copy_input_bytes(value, plaintext, sizeof plaintext);
    return n < 0 || mbedtls_sha1_ret(plaintext, (size_t)n, input) ? -1 : 20;
}

uint8_t SecTransformSetAttribute(struct slot *t, const void *key, const void *value, void **error)
{
    int verifying = live_slot(t, verify_tag);
    if (!verifying && (error || !live_slot(t, digest_tag))) return 0;
    uint8_t input[max_input];
    long n = key == kSecTransformInputAttributeName ? prepare_input(value, verifying, input) : -1;
    lock_slots();
    if (t->length < -1 || grouped_locked(t)) n = -1;
    else if (n < 0) {
        if (verifying) t->length = -1; /* Never verify stale input after a refused replacement. */
    } else {
        uint8_t *dst = verifying ? t->verify.hash : t->input;
        for (long i = 0; i < n; ++i) dst[i] = input[i];
        t->length = verifying ? 0 : (int32_t)n;
    }
    unlock_slots();
    if (n < 0) return 0;
    if (error) *error = NULL;
    return 1;
}

static void *verify_hash(struct slot *v, const uint8_t hash[20], void **error)
{
    long (*size)(const void *) = CF(CFDataGetLength);
    const uint8_t *(*bytes)(const void *) = CF(CFDataGetBytePtr);
    if (!size || !bytes) return failure(error, init_failed);
    const void *der = v->verify.key->values[0], *sig = v->verify.signature;
    uint8_t signature[2048];
    long n = copy_input_bytes(sig, signature, sizeof signature);
    if (n < 0) return failure(error, invalid_input);
    int ok = verify_dsa_sha1(bytes(der), (size_t)size(der), signature, (size_t)n, hash);
    if (ok < 0) return failure(error, invalid_input);
    void *const *result = ok ? CF(kCFBooleanTrue) : CF(kCFBooleanFalse);
    if (!result) return failure(error, init_failed);
    if (error) *error = NULL;
    return *result; /* Both CFBoolean objects are immortal. */
}

static void *execute_group(struct slot *group, void **error)
{
    lock_slots();
    if (group->length || !group->values[0]) { unlock_slots(); return failure(error, invalid_operation); }
    struct slot *reader = (void *)group->values[0], *digest = (void *)group->values[1];
    struct slot *v = group->tag == verify_group_tag ? (void *)group->values[2] : NULL;
    const void *stream = reader->values[0];
    group->length = reader->length = -1;
    digest->length = -2;
    if (v) v->length = -2;
    unlock_slots();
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
    if (v) {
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
    int verifying = live_slot(t, verify_tag);
    if (!verifying && (error || !live_slot(t, digest_tag))) return NULL;
    lock_slots();
    int length = t->length;
    if (length < 0 || length > (verifying ? 0 : max_input) || grouped_locked(t)) {
        unlock_slots();
        return verifying ? failure(error, invalid_operation) : NULL;
    }
    t->length = -2; /* No setter or group can change this node after the claim. */
    unlock_slots();
    if (verifying) return verify_hash(t, t->verify.hash, error);
    void *(*data_create)(const void *, const uint8_t *, long) = CF(CFDataCreate);
    if (!data_create) return NULL;
    uint8_t digest[20];
    if (mbedtls_sha1_ret(t->input, (size_t)length, digest)) return NULL;
    return data_create(NULL, digest, sizeof digest);
}
