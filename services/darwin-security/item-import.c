#include "../darwin-cf-slot.h"
#include "../darwin-libsystem-lookup.h"
#include "data-input.h"
#include "public-key.h"

enum { openssl_format = 1, public_key_item = 2, sec_param = -50, sec_allocate = -108,
       sec_unimplemented = -4, sec_format = -25256, sec_decode = -26275 };

unsigned long SecKeyGetTypeID(void) { return key_tag; }

size_t SecKeyGetBlockSize(const struct slot *key)
{
    return live_slot(key, key_tag) ? (size_t)key->length : 0;
}

int SecItemImport(const void *data, const void *filename, uint32_t *format, uint32_t *item,
                  uint32_t flags, const void *params, const void *keychain, const void **out)
{
    if (!data) return sec_param;
    if (keychain || params || flags || filename) return sec_unimplemented;
    if ((format && *format && *format != openssl_format) ||
        (item && *item && *item != public_key_item)) return sec_format;
    unsigned long (*type)(const void *) = CF(CFGetTypeID);
    long (*size)(const void *) = CF(CFDataGetLength);
    const uint8_t *(*bytes)(const void *) = CF(CFDataGetBytePtr);
    const void *(*copy)(const void *, const uint8_t *, long) = CF(CFDataCreate);
    if (!type || !size || !bytes || !copy) return sec_unimplemented;
    if (type(data) != data_tag) return sec_param;
    uint8_t source[max_data_bytes], der[2048];
    size_t used, block_bytes;
    long n = copy_input_bytes(data, source, sizeof source);
    if (n <= 0 || !decode_dsa_public(source, (size_t)n, der, sizeof der, &used, &block_bytes))
        return sec_decode;

    if (out) {
        void (*release)(const void *) = CF(CFRelease);
        if (!release) return sec_unimplemented;
        struct slot *key = reserve_slot();
        if (!key) return sec_allocate;
        struct slot *array = reserve_slot();
        if (!array) { recycle_slot(key); return sec_allocate; }
        array->length = 1;
        key->values[0] = copy(NULL, der, (long)used);
        if (!key->values[0]) { recycle_slot(array); recycle_slot(key); return sec_allocate; }
        key->length = (int32_t)block_bytes;
        publish_slot(key, key_tag);
        array->values[0] = key; /* transfer the initial reference */
        publish_slot(array, owned_array_tag);
        /* Older CF images cannot release these containers. Unwind their
         * ownership here instead of handing an unsupported object to the caller. */
        if (type(key) != key_tag || type(array) != array_tag) {
            release(key->values[0]);
            recycle_slot(array); recycle_slot(key);
            return sec_unimplemented;
        }
        *out = array;
    }
    if (format) *format = openssl_format;
    if (item) *item = public_key_item;
    return 0;
}

int SecItemExport(const struct slot *key, uint32_t format, uint32_t flags, const void *params, const void **out)
{
    if (!out || !live_slot(key, key_tag)) return sec_param;
    if (format != openssl_format) return sec_format;
    if (flags || params) return sec_unimplemented;
    const void *(*retain)(const void *) = CF(CFRetain);
    if (!retain) return sec_unimplemented;
    const void *data = retain(key->values[0]);
    if (!data) return sec_allocate;
    *out = data;
    return 0;
}
