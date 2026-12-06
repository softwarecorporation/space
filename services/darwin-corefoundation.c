#include "darwin-cf-slot.h"
#include "darwin-fsref.h"
#include "darwin-libsystem-lookup.h"
#include <cpuid.h>

/* Both CPUID and RDRAND execute at CPL3. Unavailable entropy is a creation
 * failure; do not use the stack guard, a clock, or an object address. */
__attribute__((target("rdrnd")))
struct slot *uuid_create(const void *allocator)
{
    unsigned a, b, c, d;
    __cpuid(1, a, b, c, d);
    if (allocator || !(c & bit_RDRND)) return NULL;
    unsigned long long words[2];
    for (unsigned i = 0; i < 2; ++i) {
        unsigned tries = 10;
        while (!__builtin_ia32_rdrand64_step(&words[i]))
            if (!--tries) return NULL;
    }
    struct slot *s = take_slot(uuid_tag);
    if (s) {
        __builtin_memcpy(s->input, words, sizeof words);
        s->input[6] = (s->input[6] & 15) | 0x40;
        s->input[8] = (s->input[8] & 63) | 0x80;
    }
    return s;
}

struct slot *url_from_ref(const void *allocator, const struct file_ref *ref)
{
    struct slot *s;
    if (allocator || !ref || ref->length > sizeof s->path || ref_kind(ref, NULL)) return NULL;
    s = take_slot(url_tag);
    if (s) {
        s->length = ref->length;
        for (int i = 0; i < s->length; ++i) s->path[i] = ref->path[i];
    }
    return s;
}

uint8_t url_get_path(const struct slot *s, uint8_t resolve, uint8_t *buffer, long capacity)
{
    (void)resolve; /* Every file URL in this subset is already absolute. */
    if (!live_slot(s, url_tag) || (unsigned)s->length > sizeof s->path ||
        !buffer || capacity <= s->length) return 0;
    for (int i = 0; i < s->length; ++i) buffer[i] = s->path[i];
    buffer[s->length] = 0;
    return 1;
}

static uint8_t *data_alloc(size_t length)
{
    /* A CF-only activation need not have mapped libSystem. */
    if (!(*(const uint64_t *)0x4ffffff8 & 1)) return NULL;
    void *(*allocate)(size_t) = libsystem_lookup("_malloc", sizeof "_malloc");
    return allocate && libsystem_lookup("_free", sizeof "_free") ? allocate(length) : NULL;
}

extern const char data_class[] __attribute__((visibility("hidden")));
struct inline_data *data_create(const void *allocator, const uint8_t *bytes, long length)
{
    if (allocator || (unsigned long)length > INT32_MAX || (length && !bytes)) return NULL;
    struct slot *s = take_slot(data_tag);
    if (!s) return NULL;
    uint8_t *dest = s->data.bytes;
    if ((size_t)length > sizeof s->data.bytes) {
        dest = data_alloc(length);
        if (!dest) {
            s->refs = 0;
            return NULL;
        }
        s->data.heap = dest;
    }
    s->data.isa = data_class;
    s->length = (int32_t)length;
    for (long i = 0; i < length; i++) dest[i] = bytes[i];
    return &s->data;
}

/* Creation checked _free in the immutable provider before allocating. */
void data_free(void *bytes)
{
    void (*deallocate)(void *) = libsystem_lookup("_free", sizeof "_free");
    deallocate(bytes);
}

struct array_callbacks { long version; void (*retain)(void), (*release)(void), (*describe)(void), (*equal)(void); };

struct slot *array_create(const void *allocator, const void *const *values, long count,
                          const struct array_callbacks *callbacks)
{
    if (allocator || (unsigned long)count > max_values || (count && !values)) return NULL;
    if (callbacks && (callbacks->version || callbacks->retain || callbacks->release ||
                      callbacks->describe || callbacks->equal)) return NULL;
    struct slot *s = take_slot(array_tag);
    if (s) {
        s->length = (int32_t)count;
        for (long i = 0; i < count; i++) s->values[i] = values[i];
    }
    return s;
}

/* x86_64 Clang __cfstring objects. All pointers and storage belong to the guest. */

struct literal {
    const void *isa;
    uint32_t flags, padding;
    const void *data;
    size_t units;
};

extern void literal_unsupported(void) __attribute__((noreturn));
extern const char owned_class[] __attribute__((visibility("hidden")));

const struct inline_string *uuid_string(const void *allocator, const struct slot *uuid)
{
    if (allocator || !live_slot(uuid, uuid_tag)) return NULL;
    struct slot *s = take_slot(string_tag);
    if (!s) return NULL;
    s->string.isa = owned_class;
    char *p = s->string.bytes;
    static const char hex[] = "0123456789ABCDEF";
    for (unsigned i = 0; i < 16; ++i) {
        if (i == 4 || i == 6 || i == 8 || i == 10) *p++ = '-';
        *p++ = hex[uuid->input[i] >> 4];
        *p++ = hex[uuid->input[i] & 15];
    }
    *p = 0;
    s->length = p - s->string.bytes;
    return &s->string;
}

/* Read owned inline ASCII and compiler literals through the same conversion
 * code. Pointers returned to callers refer to object bytes, never this view. */
static const struct literal *string_view(const struct literal *s, struct literal *view)
{
    if (!s || s->isa != owned_class) return s;
    struct slot *owner = (void *)((uintptr_t)s - offsetof(struct slot, string));
    if (!live_slot(owner, string_tag) || (unsigned)owner->length >= sizeof owner->string.bytes)
        literal_unsupported();
    *view = (struct literal){owned_class, 0x7c8, 0, owner->string.bytes, (unsigned)owner->length};
    return view;
}

static int wide(const struct literal *s)
{
    if (s->flags == 0x7c8) return 0; /* ASCII */
    if (s->flags == 0x7d0) return 1; /* UTF-16LE */
    literal_unsupported();
}

size_t literal_length(const struct literal *s, const void *sel)
{
    (void)sel;
    struct literal view;
    s = string_view(s, &view);
    wide(s);
    return s->units;
}

uint16_t literal_unit(const struct literal *s, const void *sel, size_t i)
{
    (void)sel;
    struct literal view;
    s = string_view(s, &view);
    if (i >= s->units) literal_unsupported();
    return wide(s) ? ((const uint16_t *)s->data)[i] : ((const uint8_t *)s->data)[i];
}

/* These are addresses in the same provider page, not imported GOT slots. */
extern const char literal_class[] __attribute__((visibility("hidden"))),
                  bool_true[] __attribute__((visibility("hidden"))),
                  bool_false[] __attribute__((visibility("hidden")));
extern const void *retain(const void *value);
extern unsigned long type_id(const void *value);
extern void release(const void *value);

extern const char date_class[] __attribute__((visibility("hidden")));

struct inline_date *date_create(const void *allocator, double seconds)
{
    if (allocator) return NULL;
    struct slot *s = take_slot(date_tag);
    if (!s) return NULL;
    s->date = (struct inline_date){date_class, seconds};
    return &s->date;
}

double date_seconds(const struct inline_date *date)
{
    if (type_id(date) != date_tag) literal_unsupported();
    return date->seconds;
}

double date_interval(const struct inline_date *self, const void *sel, const struct inline_date *other)
{
    (void)sel;
    return date_seconds(self) - date_seconds(other);
}

static int same_string(const struct literal *a, const struct literal *b)
{
    if (a == b) return 1;
    if (a->units != b->units) return 0;
    for (size_t i = 0; i < a->units; ++i)
        if (literal_unit(a, NULL, i) != literal_unit(b, NULL, i)) return 0;
    return 1;
}

extern const struct literal alias_string __attribute__((visibility("hidden"))),
                            directory_string __attribute__((visibility("hidden")));

uint8_t url_copy_property(const struct slot *url, const struct literal *key,
                          const void **value, void **error)
{
    uint8_t path[sizeof url->path + 1], directory;
    if (!value || !url_get_path(url, 0, path, sizeof path) || bundle_kind(path, &directory)) {
        if (error) literal_unsupported(); /* No CFError objects yet. */
        return 0;
    }
    if (!key || key->isa != literal_class) literal_unsupported();
    if (same_string(key, &directory_string)) *value = directory ? bool_true : bool_false;
    else if (same_string(key, &alias_string)) *value = bool_false; /* SPBFILE1 has no alias or link nodes. */
    else literal_unsupported();
    return 1; /* Immortal CFBooleans already satisfy the Copy ownership rule. */
}

/* A pending preference lives only in this activation. Its key and app are
 * compiler literals (image lifetime); its value has a separate owned retain. */
enum { pref_tag = 0x50524631 }; /* internal slot, not a CFTypeID */

static struct slot *preference(const struct literal *key, const struct literal *app)
{
    if (!key || key->isa != literal_class || !app || app->isa != literal_class) literal_unsupported();
    wide(key);
    wide(app);
    for (unsigned i = 0; i < 64; ++i) {
        struct slot *s = (struct slot *)(uintptr_t)slot_base + i;
        if (s->refs && s->tag == pref_tag && same_string(s->pref.key, key) && same_string(s->pref.app, app))
            return s;
    }
    return NULL;
}

const void *prefs_copy(const struct literal *key, const struct literal *app)
{
    struct slot *s = preference(key, app);
    if (!s) return NULL;
    const void *copy = retain(s->pref.value);
    if (!copy) literal_unsupported();
    return copy;
}

void prefs_set(const struct literal *key, const void *value, const struct literal *app)
{
    struct slot *s = preference(key, app);
    if (value) {
        if ((value != bool_true && value != bool_false && type_id(value) != data_tag) || !retain(value))
            literal_unsupported();
        if (!s) {
            s = take_slot(pref_tag);
            if (!s) literal_unsupported();
            s->pref = (struct preference){key, app, value};
            return;
        }
    }
    if (s) {
        release(s->pref.value);
        s->pref.value = value;
        if (!value) s->refs = 0;
    }
}

/* Return byte count including the terminator, or zero if unrepresentable.
 * Embedded NULs are units of the input, not terminators. */
static size_t encode(const struct literal *s, uint8_t *buf, size_t cap)
{
    if (!cap || s->units >= cap) return 0;
    size_t n = 0;
    if (wide(s)) {
        const uint16_t *u = s->data;
        for (size_t i = 0; i < s->units; i++) {
            unsigned c = u[i];
            if (c >= 0xd800 && c <= 0xdfff) {
                if (c > 0xdbff || ++i == s->units || u[i] < 0xdc00 || u[i] > 0xdfff) return 0;
                c = 0x10000 + ((c - 0xd800) << 10) + (u[i] - 0xdc00);
            }
            unsigned bytes = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
            if (bytes >= cap - n) return 0;
            if (buf && bytes == 1) buf[n] = c;
            else if (buf) {
                for (unsigned j = bytes - 1; j; j--) {
                    buf[n+j] = 0x80 | (c & 63);
                    c >>= 6;
                }
                buf[n] = (bytes == 2 ? 0xc0 : bytes == 3 ? 0xe0 : 0xf0) | c;
            }
            n += bytes;
        }
    } else {
        const uint8_t *ascii = s->data;
        if (buf) while (n < s->units) { buf[n] = ascii[n]; n++; }
        n = s->units;
    }
    if (buf) buf[n] = 0;
    return n + 1;
}

enum { cf_ascii = 0x0600, cf_utf8 = 0x08000100 };

const char *cf_cstring_ptr(const struct literal *s, uint32_t encoding)
{
    struct literal view;
    s = string_view(s, &view);
    if (!s || (s != &view && s->isa != literal_class) || s->flags != 0x7c8) return NULL;
    return encoding == cf_ascii || encoding == cf_utf8 ? s->data : NULL;
}

uint8_t cf_copy_cstring(const struct literal *s, uint8_t *buf, long cap, uint32_t encoding)
{
    struct literal view;
    s = string_view(s, &view);
    if (!s || (s != &view && s->isa != literal_class) || !buf || cap <= 0 || s->units >= (size_t)cap) return 0;
    if (encoding == cf_ascii && wide(s)) {
        const uint16_t *units = s->data;
        for (size_t i = 0; i < s->units; ++i) if (units[i] > 127) return 0;
    } else if (encoding != cf_ascii && encoding != cf_utf8) return 0;
    return encode(s, buf, (size_t)cap) != 0;
}

size_t literal_byte_length(const struct literal *s, const void *sel, unsigned long encoding)
{
    (void)sel;
    struct literal view;
    s = string_view(s, &view);
    size_t n = encoding == 4 ? encode(s, NULL, SIZE_MAX) : 0;
    return n ? n - 1 : 0;
}

int literal_get_cstring(const struct literal *s, const void *sel, uint8_t *buf,
                        size_t cap, unsigned long encoding)
{
    (void)sel;
    struct literal view;
    s = string_view(s, &view);
    return buf && encoding == 4 && encode(s, buf, cap) != 0; /* NSUTF8StringEncoding */
}

/* An immutable literal owns its UTF-8 representation for the activation.
 * Publish only complete entries; an oversized conversion consumes no space. */
const void *literal_utf8(const struct literal *s, const void *sel)
{
    (void)sel;
    struct literal view;
    s = string_view(s, &view);
    if (!wide(s)) return s->data;
    struct entry { const struct literal *key; size_t span; uint8_t bytes[]; };
    for (size_t pos = 0; 4096 - pos > sizeof(struct entry);) {
        struct entry *e = (struct entry *)(0x60011000ul + pos);
        if (!e->key) {
            size_t n = encode(s, e->bytes, 4096 - pos - sizeof(*e));
            if (!n) return NULL;
            e->span = (n + sizeof(*e) + 7) & ~(size_t)7;
            /* A preceding failed conversion may have written partial bytes. */
            if (4096 - pos - e->span > sizeof(*e))
                ((struct entry *)((uint8_t *)e + e->span))->key = NULL;
            e->key = s;
            return e->bytes;
        }
        if (e->span <= sizeof(*e) || e->span > 4096 - pos || (e->span & 7)) literal_unsupported();
        if (e->key == s) return e->bytes;
        pos += e->span;
    }
    return NULL;
}
