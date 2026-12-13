#include "darwin-cf-slot.h"
#include "darwin-constant-data.h"
#include "darwin-fsref.h"
#include "darwin-libsystem-lookup.h"
#include "darwin-random.h"
#define SPACE_MANIFEST_UTF8
#include "darwin-bundle-manifest.h"
#include "darwin-fts.h"
#include "darwin-statfs.h"

static int identifier_field(void *ctx, struct text_span key, enum manifest_type type, struct text_span v)
{
    if (!text_equal(key, "CFBundleIdentifier")) return 1;
    struct text_span *id = ctx;
    if (id->p || type != manifest_string || !v.n || v.n > 255) return 0;
    for (unsigned i=0; i<v.n; ++i) {
        unsigned c=v.p[i];
        if (!((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='.' || c=='-')) return 0;
    }
    *id=v;
    return 1;
}

static uint8_t *data_alloc(size_t length);

enum { manifest_buffer_size = 4097 };
static unsigned read_plist(const char *path, unsigned char bytes[manifest_buffer_size]);

/* Return the Contents prefix of an app, or the selected framework version's directory. */
static unsigned bundle_directory_length(const char *exe, int main)
{
    if (!exe || *exe!='/') return 0;
    unsigned end=0, slash=0;
    while (end<1024 && exe[end]) { if (exe[end]=='/') slash=end; ++end; }
    if (end>=1024 || !slash || end==slash+1) return 0;
    if (main) {
        static const char dir[]="/Contents/MacOS";
        if (slash<sizeof dir-1 || !text_equal((struct text_span){(const unsigned char *)exe+slash-(sizeof dir-1),sizeof dir-1},dir)) return 0;
        slash-=6; /* remove /MacOS */
    }
    return slash;
}

/* Read only the exact VFS path for the selected image, never its host files. */
static unsigned read_manifest(const char *exe, int main, unsigned char bytes[manifest_buffer_size])
{
    if (!(*(const uint32_t *)0x4ffffff8 & 1)) return 0;
    unsigned slash=bundle_directory_length(exe,main);
    if (!slash) return 0;
    const char *suffix=main ? "/Info.plist" : "/Resources/Info.plist";
    char path[1024];
    for (unsigned i=0; i<slash; ++i) path[i]=exe[i];
    do { if (slash==sizeof path) return 0; path[slash++]=*suffix; } while (*suffix++);
    return read_plist(path,bytes);
}

static unsigned read_plist(const char *path, unsigned char bytes[manifest_buffer_size])
{
    int (*open_file)(const char *, int)=libsystem_lookup("_open",sizeof "_open");
    intptr_t (*read_file)(int,void *,size_t)=libsystem_lookup("_read",sizeof "_read");
    int (*close_file)(int)=libsystem_lookup("_close",sizeof "_close");
    if (!open_file || !read_file || !close_file) return 0;
    int fd=open_file(path,0);
    if (fd<0) return 0;
    unsigned n=0;
    while (n<manifest_buffer_size) {
        intptr_t got=read_file(fd,bytes+n,manifest_buffer_size-n);
        if (!got) break;
        if (got<0 || (size_t)got>manifest_buffer_size-n) { n=manifest_buffer_size; break; }
        n+=(unsigned)got;
    }
    return close_file(fd) || n==manifest_buffer_size ? 0 : n;
}

char *manifest_identifier(const char *exe, int main)
{
    unsigned char bytes[manifest_buffer_size];
    unsigned n=read_manifest(exe,main,bytes);
    struct text_span id={0};
    if (!manifest_fields((struct text_span){bytes,n},identifier_field,&id) || !id.n) return NULL;
    char *out=(char *)data_alloc(id.n+1);
    if (!out) return NULL;
    for (unsigned i=0; i<id.n; ++i) out[i]=(char)id.p[i];
    out[id.n]=0;
    return out;
}

struct slot *uuid_create(const void *allocator)
{
    unsigned long long words[2];
    if (allocator || !darwin_random_words(words, 2)) return NULL;
    struct slot *s = reserve_slot();
    if (s) {
        __builtin_memcpy(s->input, words, sizeof words);
        s->input[6] = (s->input[6] & 15) | 0x40;
        s->input[8] = (s->input[8] & 63) | 0x80;
        publish_slot(s, uuid_tag);
    }
    return s;
}

struct slot *url_from_ref(const void *allocator, const struct file_ref *ref)
{
    struct slot *s;
    if (allocator || !ref || ref->length > sizeof s->path || ref_kind(ref, NULL)) return NULL;
    s = reserve_slot();
    if (s) {
        s->length = ref->length;
        for (int i = 0; i < s->length; ++i) s->path[i] = ref->path[i];
        publish_slot(s, url_tag);
    }
    return s;
}

static uint8_t *data_alloc(size_t length)
{
    /* A CF-only activation need not have mapped libSystem. */
    if (!(*(const uint64_t *)0x4ffffff8 & 1)) return NULL;
    void *(*allocate)(size_t) = libsystem_lookup("_malloc", sizeof "_malloc");
    return allocate && libsystem_lookup("_free", sizeof "_free") ? allocate(length) : NULL;
}

extern const char data_class[] __attribute__((visibility("hidden")));
extern const char mutable_data_class[] __attribute__((visibility("hidden")));
extern void literal_unsupported(void) __attribute__((noreturn));

struct inline_data *new_data(const void *cls, const uint8_t *bytes, size_t length)
{
    if (cls != data_class && cls != mutable_data_class) literal_unsupported();
    if (length > max_slot_bytes || (length && !bytes)) return NULL;
    struct slot *s = reserve_slot();
    if (!s) return NULL;
    uint8_t *dest = s->data.bytes;
    if (length > sizeof s->data.bytes) {
        dest = data_alloc(length);
        if (!dest) {
            recycle_slot(s);
            return NULL;
        }
        s->data.heap = dest;
    }
    s->data.isa = cls;
    s->length = (int32_t)length;
    for (size_t i = 0; i < length; i++) dest[i] = bytes[i];
    publish_slot(s, data_tag);
    return &s->data;
}

struct inline_data *data_create(const void *allocator, const uint8_t *bytes, long length)
{
    return allocator ? NULL : new_data(data_class, bytes, (size_t)length);
}

/* Creation checked _free in the immutable provider before allocating. */
void data_free(void *bytes)
{
    void (*deallocate)(void *) = libsystem_lookup("_free", sizeof "_free");
    deallocate(bytes);
}

/* EVT5 has three immutable CF objects. Check the mapped provider and object
 * identity before treating anything as an image-backed constant. */
unsigned long tis_constant_type(const void *obj)
{
    uintptr_t offset = (uintptr_t)obj - 0x50009000;
    if (offset >= 4096 || !(*(const uint32_t *)0x4ffffff8 & (1u << 9)) ||
        *(const uint32_t *)0x500090c0 != 0x35545645) return 0;
    if (offset == 0xd0) return 0x54495331; /* opaque TISInputSource */
    if (offset == 0xd8) return string_tag;
    return obj == *(const void *const *)0x500090f8 ? data_tag : 0;
}

/* CF and Objective-C use these same getters. The returned pointer is borrowed:
 * only the choice of current storage is protected, not its use after return. */
uint8_t *get_data_bytes(const struct inline_data *data)
{
    if (tis_constant_type(data) == data_tag) return (uint8_t *)((const struct constant_data *)data)->bytes;
    lock_slots();
    struct slot *s = data_slot_locked(data);
    uint8_t *result = s ? data_storage(s) : NULL;
    unlock_slots();
    return result;
}

long get_data_length(const struct inline_data *data)
{
    if (tis_constant_type(data) == data_tag) return ((const struct constant_data *)data)->length;
    lock_slots();
    struct slot *s = data_slot_locked(data);
    long result = s ? s->length : 0;
    unlock_slots();
    return result;
}

static struct slot *lock_mutable(const struct inline_data *data)
{
    lock_slots();
    struct slot *s = data_slot_locked(data);
    if (s && data->isa == mutable_data_class) return s;
    unlock_slots();
    literal_unsupported();
}

uint8_t *mutable_bytes(const struct inline_data *data)
{
    uint8_t *result = data_storage(lock_mutable(data));
    unlock_slots();
    return result;
}

struct inline_data *mutable_copy(const struct inline_data *data)
{
    struct slot *s = lock_mutable(data);
    size_t n = s->length;
    uint8_t snapshot[n ? n : 1]; /* bounded by data_slot_locked; no allocator call under lock */
    const uint8_t *bytes = data_storage(s);
    for (size_t i = 0; i < n; ++i) snapshot[i] = bytes[i];
    unlock_slots();
    return new_data(data_class, snapshot, n);
}

void mutable_append(struct inline_data *data, const void *sel, const uint8_t *src, size_t n)
{
    (void)sel;
    struct slot *s = lock_mutable(data);
    size_t length = s->length;
    if (!n) { unlock_slots(); return; }
    uintptr_t start = (uintptr_t)src, end;
    if (!src || __builtin_add_overflow(start, n, &end)) goto invalid;
    uint8_t *old = data_storage(s);
    uintptr_t base = (uintptr_t)old, offset = start - base;
    int self = offset < length && n <= length - offset;
    if (!self && ((start < base + length && end > base) ||
                  (start < (uintptr_t)(s + 1) && end > (uintptr_t)s))) goto invalid;

    uint8_t *dest;
    for (;;) {
        if (n > max_slot_bytes - length) goto invalid;
        if (length + n <= sizeof data->bytes) { dest = old; break; }
        unlock_slots();
        dest = data_alloc(length + n);
        if (!dest) literal_unsupported(); /* a void method cannot return a partial append */
        lock_slots(); /* caller owns the receiver; another writer may have grown it */
        if ((size_t)s->length == length) break;
        unlock_slots();
        data_free(dest);
        lock_slots();
        length = s->length;
        old = data_storage(s);
    }
    if (self) src = old + offset;
    if (dest != old)
        for (size_t i = 0; i < length; ++i) dest[i] = old[i];
    for (size_t i = 0; i < n; ++i) dest[length + i] = src[i];
    if (dest != old) data->heap = dest;
    /* ref_tag reads this aligned word independently of the backing pointer. */
    __atomic_store_n(&s->length, (int32_t)(length + n), __ATOMIC_RELAXED);
    unlock_slots();
    if (length > sizeof data->bytes) data_free(old);
    return;
invalid:
    unlock_slots();
    literal_unsupported();
}

struct array_callbacks { long version; void (*retain)(void), (*release)(void), (*describe)(void), (*equal)(void); };

struct slot *array_create(const void *allocator, const void *const *values, long count,
                          const struct array_callbacks *callbacks)
{
    if (allocator || (unsigned long)count > max_values || (count && !values)) return NULL;
    if (callbacks && (callbacks->version || callbacks->retain || callbacks->release ||
                      callbacks->describe || callbacks->equal)) return NULL;
    struct slot *s = reserve_slot();
    if (s) {
        s->length = (int32_t)count;
        for (long i = 0; i < count; i++) s->values[i] = values[i];
        publish_slot(s, array_tag);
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

extern const char owned_class[] __attribute__((visibility("hidden")));

const struct inline_string *uuid_string(const void *allocator, const struct slot *uuid)
{
    if (allocator || !live_slot(uuid, uuid_tag)) return NULL;
    struct slot *s = reserve_slot();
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
    publish_slot(s, string_tag);
    return &s->string;
}

/* Read owned ASCII and compiler literals through the same conversion
 * code. Pointers returned to callers refer to object bytes, never this view. */
static const struct literal *string_view(const struct literal *s, struct literal *view)
{
    if (!s || s->isa != owned_class) return s;
    struct slot *owner = (void *)((uintptr_t)s - offsetof(struct slot, string));
    if (!live_slot(owner, string_tag) || (unsigned)owner->length > max_url_bytes)
        literal_unsupported();
    const char *bytes = (unsigned)owner->length < sizeof owner->string.bytes ? owner->string.bytes : owner->string.heap;
    *view = (struct literal){owned_class, 0x7c8, 0, bytes, (unsigned)owner->length};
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
                  empty_array[] __attribute__((visibility("hidden"))),
                  bool_true[] __attribute__((visibility("hidden"))),
                  bool_false[] __attribute__((visibility("hidden")));
extern const void *retain(const void *value);
extern unsigned long type_id(const void *value);
extern void release(const void *value);

const void *retain_cf_slot(const void *object, struct slot *s)
{
    return retain_slot(s) ? object : NULL;
}

void stream_destroy(struct file_stream *s);

void release_cf_slot(struct slot *s)
{
    uint32_t tag = retire_slot(s);
    if (!tag) return;
    int children = 0;
    switch (tag) {
    case owned_array_tag: children = s->length; break; /* validated by cf_slot_tag */
    case read_transform_tag: case static_code_tag: case requirement_tag: case key_tag:
        children = 1; break;
    case verify_tag: case transform_group_tag: children = 2; break;
    case verify_group_tag: children = 3; break;
    case stream_tag: stream_destroy(&s->stream); break;
    case objc_url_tag: release(s->url.absolute); release(s->url.file_path); break;
    case string_tag: if ((unsigned)s->length >= sizeof s->string.bytes) data_free(s->string.heap); break;
    case data_tag: if ((unsigned)s->length > sizeof s->data.bytes) data_free(s->data.heap); break;
    }
    for (int i = 0; i < children; ++i) release(s->values[i]);
    recycle_slot(s);
}

extern unsigned long immortal_type(const void *), dictionary_type(void), error_type(void);
extern const struct literal osstatus_string __attribute__((visibility("hidden")));
static const void *(*const objc_send)(const void *, const char *, ...) = (void *)0x50003ff0;
#define FOUNDATION(name) provider_lookup((const char *)0x50002000, name, sizeof(name))
enum { foundation_and_objc = (1u << 2) | (1u << 3) };

/* The supported Foundation classes all have at least 40-byte instances. Inspect the
 * isa only within libobjc's allocated arena, not through arbitrary CF refs. */
static unsigned long foundation_type(const void *obj)
{
    /* XML Foundation still constructs its owned array views in the shared
     * metadata page. Root allocations alone move to the new arena. */
    uintptr_t base = 0x50005000;
    if ((uintptr_t)obj - base >= 4096) base = objc_instance_base();
    uintptr_t off = (uintptr_t)obj - base;
    unsigned capacity = objc_instance_bytes(base);
    if (off < 32 || off > capacity - 40 || (off & 15) ||
        (*(const uint32_t *)0x4ffffff8 & foundation_and_objc) != foundation_and_objc) return 0;
    unsigned used = __atomic_load_n((uint32_t *)(base + 16), __ATOMIC_RELAXED);
    if (used > capacity || off + 40 > used) return 0;
    if (base == DARWIN_INSTANCE_BASE &&
        !__atomic_load_n((uint32_t *)(base + capacity) + off/16, __ATOMIC_ACQUIRE)) return 0;
    const void *isa = *(const void *const *)obj;
    if (!isa) return 0;
    if (isa == FOUNDATION("_OBJC_CLASS_$_NSError")) return error_type();
    if (isa == FOUNDATION("_OBJC_CLASS_$_NSDictionary") ||
        isa == FOUNDATION("_OBJC_CLASS_$_NSMutableDictionary")) return dictionary_type();
    /* The owned immutable NSArray subclass is private. Recognize its public
     * superclass only in the selected Foundation image's read-only class data. */
    uintptr_t off_cls = (uintptr_t)isa - 0x500e0000;
    unsigned size = *(const uint32_t *)0x50002ff8;
    if (size >= 4096 + 40 && size <= 4096 + 65536 && off_cls <= size - 4096 - 40 && !(off_cls & 7) &&
        ((const void *const *)isa)[1] && ((const void *const *)isa)[1] == FOUNDATION("_OBJC_CLASS_$_NSArray")) return array_tag;
    return 0;
}

long foundation_array_count(const void *obj)
{
    return foundation_type(obj) == array_tag ? (long)objc_send(obj, "count") : 0;
}

const void *foundation_array_at(const void *obj, unsigned long i)
{
    return i < (unsigned long)foundation_array_count(obj) ? objc_send(obj, "objectAtIndex:", i) : NULL;
}

/* Immutable provider objects, not entries in the process's writable CF pool.
 * Use the ordinary NSNumber layout so all scalar methods see the same value. */
extern const char number_class[] __attribute__((visibility("hidden")));
extern __attribute__((visibility("hidden"))) const char arena_number_class[], arena_number_super[];
_Static_assert(sizeof(struct boxed_number) == 24, "SpaceArenaNumber class layout");

static int arena_instance(const void *obj, size_t size, const void *cls)
{
    uintptr_t off = (uintptr_t)obj - DARWIN_INSTANCE_BASE;
    if (off < 32 || off > objc_instance_bytes(DARWIN_INSTANCE_BASE) - size || (off & 15) ||
        objc_instance_base() != DARWIN_INSTANCE_BASE) return 0;
    uint32_t count = __atomic_load_n((uint32_t *)objc_instance_end() + off/16,
                                     __ATOMIC_ACQUIRE);
    return count && count < UINT32_MAX - 2 && *(const void *const *)obj == cls;
}

static int arena_number(const struct boxed_number *n)
{
    return arena_instance(n, sizeof *n, arena_number_class);
}

enum { first_small_integer = -16 };
#define BOX(n) {number_class, {signed_int, .i=(n)}}
#define FOUR(n) BOX(n), BOX((n)+1), BOX((n)+2), BOX((n)+3)
#define SIXTEEN(n) FOUR(n), FOUR((n)+4), FOUR((n)+8), FOUR((n)+12)
static const struct boxed_number small_integers[] __attribute__((section(".rodata.numbers"))) = {
    SIXTEEN(first_small_integer), SIXTEEN(0), SIXTEEN(16), SIXTEEN(32), SIXTEEN(48),
    SIXTEEN(64), SIXTEEN(80), SIXTEEN(96), SIXTEEN(112)
};
#undef SIXTEEN
#undef FOUR
#undef BOX
enum { last_small_integer = first_small_integer + (int)(sizeof small_integers / sizeof *small_integers) - 1 };

static int is_small_integer(const void *obj)
{
    uintptr_t offset = (uintptr_t)obj - (uintptr_t)small_integers;
    return offset < sizeof small_integers && offset % sizeof *small_integers == 0;
}

unsigned long type_non_slot(const void *obj)
{
    if (is_small_integer(obj) || arena_number(obj)) return number_tag;
    unsigned long type = foundation_type(obj);
    return type ? type : immortal_type(obj);
}

const void *retain_non_slot(const void *obj)
{
    if (is_small_integer(obj)) return obj;
    return arena_number(obj) || foundation_type(obj) ? objc_send(obj, "retain") : immortal_type(obj) ? obj : NULL;
}

void release_non_slot(const void *obj)
{
    if (arena_number(obj) || foundation_type(obj)) objc_send(obj, "release");
}

extern long array_count(const void *array);
extern const struct literal *array_at(const void *array, long index);
static int same_string(const struct literal *a, const struct literal *b);

static int string_key(const struct literal *key)
{
    return key && (key->isa == literal_class || key->isa == owned_class);
}

/* MDI1: a projection of zero or one immortal string pair. Neither the
 * request array nor its strings need to outlive the call. */
struct slot *copy_requested_pair(const void *names, const struct literal *key, const void *value)
{
    if (type_id(names) != array_tag) return NULL;
    long count = array_count(names);
    if ((unsigned long)count > max_values) return NULL;
    int requested = 0;
    for (long i = 0; i < count; ++i) {
        const struct literal *name = array_at(names, i);
        if (!string_key(name)) return NULL;
        if (same_string(name, key)) requested = 1;
    }
    struct slot *s = reserve_slot();
    if (s) {
        s->length = requested && value;
        s->values[0] = key;
        s->values[1] = value;
        publish_slot(s, dictionary_tag);
    }
    return s;
}

const void *dictionary_get(const void *dict, const void *key)
{
    const struct slot *s = dict;
    if (live_slot(s, dictionary_tag))
        return s->length && string_key(key) && same_string(key, s->values[0]) ? s->values[1] : NULL;
    return key && foundation_type(dict) == dictionary_type() ? objc_send(dict, "objectForKey:", key) : NULL;
}

static const void *new_error(const void *domain, long code)
{
    unsigned providers = *(const uint32_t *)0x4ffffff8;
    if ((providers & foundation_and_objc) != foundation_and_objc) return NULL;
    if (!domain) {
        const void *const *cocoa = FOUNDATION("_NSCocoaErrorDomain");
        if (!cocoa) return NULL;
        domain = *cocoa;
    }
    const void *cls = FOUNDATION("_OBJC_CLASS_$_NSError");
    if (!cls) return NULL;
    const void *obj = objc_send(cls, "alloc");
    return objc_send(obj, "initWithDomain:code:userInfo:", domain, code, NULL);
}

const void *error_create(const void *allocator, const void *domain, long code, const void *info)
{
    if (allocator || info) return NULL;
    const struct slot *owner = (const void *)((uintptr_t)domain - offsetof(struct slot, string));
    if (domain != &osstatus_string && (!live_slot(owner, string_tag) || owner->string.isa != owned_class)) return NULL;
    return new_error(domain, code);
}

long error_code(const void *obj)
{
    if (foundation_type(obj) != error_type()) literal_unsupported();
    return (long)objc_send(obj, "code");
}

const void *error_domain(const void *obj)
{
    if (foundation_type(obj) != error_type()) literal_unsupported();
    return objc_send(obj, "domain");
}

extern __attribute__((visibility("hidden"))) const char value_class[], nonretained_class[];
extern __attribute__((visibility("hidden"))) const char arena_box_class[], arena_box_super[];
static int has_deferred_returns(void);
static void defer_objc_return(const void *owned);

static void *alloc_scalar(const void *super)
{
    void *(*alloc)(const void *, const char *) =
        provider_lookup((const char *)0x50003000, "_objc_msgSendSuper2", sizeof "_objc_msgSendSuper2");
    return alloc ? alloc(super, "alloc") : NULL;
}

struct nonretained_box *box_object(const void *cls, const void *cmd, const void *object)
{
    (void)cmd;
    if (cls != value_class) literal_unsupported();
    if (!(*(const uint32_t *)0x4ffffff8 & (1 << 3)) || !(*(const uint32_t *)0x50003ffc & 2048)) return NULL;
    struct slot *s = reserve_slot();
    if (!s) {
        if (objc_instance_base() != DARWIN_INSTANCE_BASE || !has_deferred_returns() ||
            *(const uint32_t *)0x50003e00 != UINT32_C(0x31435252)) return NULL;
        struct nonretained_box *box = alloc_scalar(arena_box_super);
        if (box) { box->object = object; defer_objc_return(box); }
        return box;
    }
    s->box = (struct nonretained_box){nonretained_class, object};
    publish_slot(s, nonretained_tag);
    return &s->box;
}

static struct slot *box_slot(const struct nonretained_box *box)
{
    struct slot *s = (void *)((uintptr_t)box - offsetof(struct slot, box));
    return live_slot(s, nonretained_tag) && box->isa == nonretained_class ? s : NULL;
}

const void *unbox_object(const struct nonretained_box *box)
{
    if (!box_slot(box) && !arena_instance(box, sizeof *box, arena_box_class)) literal_unsupported();
    return box->object; /* Return the address, never dereference or message it. */
}

signed char box_equal(const struct nonretained_box *box, const void *cmd, const struct nonretained_box *other)
{
    (void)cmd;
    const void *object = unbox_object(box);
    return (box_slot(other) || arena_instance(other, sizeof *other, arena_box_class)) && object == other->object;
}

const void *box_retain(const struct nonretained_box *box)
{
    struct slot *s = box_slot(box);
    if (!s || !retain_slot(s)) literal_unsupported();
    return box;
}

void box_release(const struct nonretained_box *box)
{
    struct slot *s = box_slot(box);
    if (!s) literal_unsupported();
    if (retire_slot(s)) recycle_slot(s);
}

const void *number_with_bool(const void *cls, const void *cmd, signed char b)
{
    (void)cmd;
    if (cls != number_class) literal_unsupported();
    return b ? bool_true : bool_false;
}

static int graphical_numbers(void)
{
    /* Pre-NBR1 Foundation explicitly releases the factories' initial +1 in JSON. */
    return objc_instance_base() == DARWIN_INSTANCE_BASE && has_deferred_returns() &&
        (*(const uint32_t *)0x4ffffff8 & (1u << 2)) && *(const uint32_t *)0x500024fc == UINT32_C(0x3152424e) &&
        *(const uint32_t *)0x50003e00 == UINT32_C(0x31435252); /* RRC1 */
}

const struct boxed_number *create_boxed_number(const void *cls, struct scalar value)
{
    if (cls != number_class) literal_unsupported();
    if (!(*(const uint32_t *)0x4ffffff8 & (1 << 3)) || !(*(const uint32_t *)0x50003ffc & 512)) return NULL;
    if (value.kind == signed_int && value.i >= first_small_integer && value.i <= last_small_integer)
        return &small_integers[value.i - first_small_integer];
    if (value.kind == unsigned_long && value.u <= last_small_integer)
        return &small_integers[(int)value.u - first_small_integer];
    /* The large ObjC profile has dedicated storage for boxes. Leave CF
     * slots available for preference bindings and objects with no other home. */
    int prefer_arena = objc_instance_end() > DARWIN_INSTANCE_BASE + 16384u && graphical_numbers();
    struct slot *s = prefer_arena ? NULL : reserve_slot();
    if (!s) {
        if (!graphical_numbers()) return NULL;
        /* NSValue and NSNumber refuse public +alloc. Invoke their root allocator
         * for our concrete, sized subclass only; its isa and count belong to libobjc. */
        struct boxed_number *n = alloc_scalar(arena_number_super);
        if (n) { n->value = value; return n; }
        if (!prefer_arena || !(s=reserve_slot())) return NULL;
    }
    s->number = (struct boxed_number){number_class, value};
    publish_slot(s, number_tag);
    return &s->number;
}

static const struct boxed_number *box_number(const void *cls, struct scalar value)
{
    const struct boxed_number *n = create_boxed_number(cls, value);
    if (n && !is_small_integer(n) && graphical_numbers()) defer_objc_return(n);
    return n;
}

const struct boxed_number *number_with_int(const void *cls, const void *cmd, int i)
{
    (void)cmd;
    return box_number(cls, (struct scalar){signed_int, .i=i});
}

const struct boxed_number *number_with_ulong(const void *cls, const void *cmd, unsigned long u)
{
    (void)cmd;
    return box_number(cls, (struct scalar){unsigned_long, .u=u});
}

const struct boxed_number *number_with_integer(const void *cls, const void *cmd, long i)
{
    if (i >= INT32_MIN && i <= INT32_MAX) return number_with_int(cls, cmd, (int)i);
    if (i > INT32_MAX) return number_with_ulong(cls, cmd, (unsigned long)i);
    return box_number(cls, (struct scalar){wide_negative, .l=i});
}

const struct boxed_number *number_with_double(const void *cls, const void *cmd, double d)
{
    (void)cmd;
    return box_number(cls, (struct scalar){binary64, .d=d});
}

static const struct scalar *boxed_scalar(const struct boxed_number *n)
{
    if (is_small_integer(n) || arena_number(n)) return &n->value;
    const struct slot *s = (const void *)((uintptr_t)n - offsetof(struct slot, number));
    return live_slot(s, number_tag) && n->isa == number_class ? &n->value : NULL;
}

static unsigned char scalar_long(const struct scalar *v, void *out)
{
    long value;
    int exact;
    switch (v->kind) {
    case signed_int: value = v->i; exact = 1; break;
    case wide_negative: value = v->l; exact = 1; break;
    case unsigned_long: value = (long)v->u; exact = v->u <= INT64_MAX; break;
    case binary64:
        if (v->d >= -0x1p63 && v->d < 0x1p63) {
            value = (long)v->d;
            exact = (double)value == v->d;
        } else {
            value = INT64_MIN; /* x86 integer-indefinite, without an invalid C cast */
            exact = 0;
        }
        break;
    default: return 0;
    }
    __builtin_memcpy(out, &value, sizeof value);
    return exact;
}

unsigned char cf_number_get_value(const struct boxed_number *n, long type, void *out)
{
    if (type != 10 || !out) return 0; /* kCFNumberLongType on Darwin LP64 */
    const struct scalar *v = boxed_scalar(n);
    return v && scalar_long(v, out); /* CFBoolean is an NSNumber receiver but not a CFNumber. */
}

static const struct scalar *number_scalar(const struct boxed_number *n)
{
    static const struct scalar zero = {signed_int, .i=0}, one = {signed_int, .i=1};
    if ((const void *)n == bool_true) return &one;
    if ((const void *)n == bool_false) return &zero;
    return boxed_scalar(n);
}

static const struct scalar *number_value(const struct boxed_number *n)
{
    const struct scalar *v = number_scalar(n);
    if (!v) literal_unsupported();
    return v;
}

static double scalar_double(const struct scalar *v)
{
    switch (v->kind) {
    case signed_int: return v->i;
    case wide_negative: return (double)v->l;
    case unsigned_long: return (double)v->u;
    case binary64: return v->d;
    }
    literal_unsupported();
}

double number_double(const struct boxed_number *n)
{
    return scalar_double(number_value(n));
}

signed char number_equal(const struct boxed_number *n, const void *cmd, const struct boxed_number *other)
{
    (void)cmd;
    const struct scalar *a = number_value(n), *b = number_scalar(other);
    if (!b) return 0;
    if (a->kind == binary64 || b->kind == binary64) {
        double x = scalar_double(a), y = scalar_double(b);
        return x == y || (x != x && y != y);
    }
    if (a->kind == wide_negative || b->kind == wide_negative)
        return a->kind == b->kind && a->l == b->l;
    if (a->kind == b->kind) return a->kind == signed_int ? a->i == b->i : a->u == b->u;
    if (a->kind == unsigned_long) { const struct scalar *tmp = a; a = b; b = tmp; }
    return a->i >= 0 && (unsigned long)a->i == b->u;
}

unsigned long number_hash(const struct boxed_number *n)
{
    /* Mixed equality rounds to binary64. Hash both kinds in that domain;
     * integer-only equality still distinguishes integers with colliding hashes. */
    double d = __builtin_fabs(number_double(n));
    unsigned long whole, fraction = 0;
    if (d < 0x1p52) {
        whole = (unsigned long)(d + 0.5);
        double delta = d - (double)whole;
        fraction = (unsigned long)(__builtin_fabs(delta) * 0x1p64);
        if (delta < 0) fraction = 0 - fraction;
    } else if (d < 0x1p64) whole = (unsigned long)d;
    else if (d < 0x1p116) {
        /* Low 64 integer bits, without an out-of-range FP-to-integer cast. */
        uint64_t bits;
        __builtin_memcpy(&bits, &d, sizeof bits);
        whole = ((bits & ((1ul << 52) - 1)) | (1ul << 52)) << ((bits >> 52) - 1023 - 52);
    } else return 0; /* All low bits zero, or non-finite. */
    return whole * 2654435761ul + fraction;
}

signed char number_bool(const struct boxed_number *n)
{
    return number_double(n) != 0.0; /* conversion cannot round a nonzero integer to zero */
}

int number_int(const struct boxed_number *n)
{
    const struct scalar *v = number_value(n);
    switch (v->kind) {
    case signed_int: return v->i;
    case wide_negative: break;
    case unsigned_long: if (v->u <= INT32_MAX) return (int)v->u; break;
    case binary64:
        if (v->d > (double)INT32_MIN - 1.0 && v->d < 0x1p31) return (int)v->d;
        break;
    }
    literal_unsupported(); /* no silent wrap, saturation, or out-of-range FP conversion */
}

unsigned long number_ulong(const struct boxed_number *n)
{
    const struct scalar *v = number_value(n);
    switch (v->kind) {
    case signed_int: if (v->i >= 0) return (unsigned long)v->i; break;
    case wide_negative: break;
    case unsigned_long: return v->u;
    case binary64: if (v->d >= 0.0 && v->d < 0x1p64) return (unsigned long)v->d; break;
    }
    literal_unsupported();
}

long number_integer(const struct boxed_number *n)
{
    long value = 0;
    scalar_long(number_value(n), &value);
    return value;
}

extern const char input_stream_class[] __attribute__((visibility("hidden")));
enum { not_open = 0, opened = 2, at_end = 5, closed = 6, stream_error = 7 };

#define SYSTEM(name) libsystem_lookup("_" #name, sizeof("_" #name))

static int alpha(unsigned c) { return (c | 32) >= 'a' && (c | 32) <= 'z'; }
static int digit(unsigned c) { return c >= '0' && c <= '9'; }
static int hex_digit(unsigned c) { return digit(c) || ((c | 32) >= 'a' && (c | 32) <= 'f'); }

/* Validate the representation, not reachability. No resolution, unescaping,
 * default port removal, path normalization or implicit escaping. */
static int simple_http_url(const uint8_t *p, size_t n)
{
    if (n < 8 || (p[0] | 32) != 'h' || (p[1] | 32) != 't' ||
        (p[2] | 32) != 't' || (p[3] | 32) != 'p') return 0;
    size_t i = (p[4] | 32) == 's' ? 5 : 4;
    if (p[i] != ':' || p[i+1] != '/' || p[i+2] != '/') return 0;
    i += 3;
    size_t host = i;
    for (;;) {
        size_t label = i;
        while (i < n && (alpha(p[i]) || digit(p[i]) || p[i] == '-')) ++i;
        if (i == label || i - label > 63 || p[label] == '-' || p[i-1] == '-') return 0;
        if (i == n || p[i] != '.') break;
        ++i;
    }
    if (i - host > 253) return 0;
    if (i < n && p[i] == ':') {
        if (++i == n || !digit(p[i])) return 0;
        unsigned port = 0;
        do {
            port = port * 10 + p[i++] - '0';
            if (port > 65535) return 0;
        } while (i < n && digit(p[i]));
    }
    if (i < n && p[i] != '/' && p[i] != '?' && p[i] != '#') return 0;
    int fragment = 0;
    for (; i < n; ++i) {
        unsigned c = p[i];
        if (alpha(c) || digit(c)) continue;
        switch (c) {
        case '%':
            if (n - i < 3 || !hex_digit(p[i+1]) || !hex_digit(p[i+2])) return 0;
            i += 2;
            break;
        case '#': if (fragment++) return 0; break;
        case '-': case '.': case '_': case '~': case '!': case '$': case '&':
        case '\'': case '(': case ')': case '*': case '+': case ',': case ';':
        case '=': case ':': case '@': case '/': case '?': break;
        default: return 0;
        }
    }
    return 1;
}

extern const char url_class[] __attribute__((visibility("hidden")));

static const uint8_t *string_bytes(const void *source, size_t *length)
{
    if (!source || !(*(const uint32_t *)0x4ffffff8 & (1 << 3)) ||
        !(*(const uint32_t *)0x50003ffc & 256)) return NULL;
    uintptr_t (*send)(const void *, const char *, ...) =
        provider_lookup((const char *)0x50003000, "_objc_msgSend", sizeof "_objc_msgSend");
    if (!send) return NULL;
    size_t n = send(source, "lengthOfBytesUsingEncoding:", 4UL);
    if (n > max_url_bytes) return NULL;
    const uint8_t *bytes = (const void *)send(source, "UTF8String");
    if (!bytes || bytes[n]) return NULL;
    *length = n;
    return bytes;
}

static const struct inline_string *ascii_text(const uint8_t *bytes, size_t n)
{
    struct slot *text = reserve_slot();
    if (!text) return NULL;
    char *dst = text->string.bytes;
    if (n >= sizeof text->string.bytes) {
        dst = (char *)data_alloc(n + 1);
        if (!dst) { recycle_slot(text); return NULL; }
        text->string.heap = dst;
    }
    for (size_t i = 0; i < n; ++i) dst[i] = bytes[i];
    dst[n] = 0;
    text->string.isa = owned_class;
    text->length = (int32_t)n;
    publish_slot(text, string_tag);
    return &text->string;
}

static struct objc_url *make_url(const uint8_t *absolute, size_t n, const uint8_t *path, size_t path_len)
{
    struct slot *url = reserve_slot();
    if (!url) return NULL;
    url->url = (struct objc_url){url_class, ascii_text(absolute, n), NULL};
    if (!url->url.absolute || (path && !(url->url.file_path = ascii_text(path, path_len)))) {
        release(url->url.absolute);
        recycle_slot(url);
        return NULL;
    }
    publish_slot(url, objc_url_tag);
    return &url->url;
}

struct objc_url *string_url_create(const void *cls, const void *cmd, const void *source)
{
    (void)cmd;
    size_t n;
    if (cls != url_class) literal_unsupported();
    const uint8_t *bytes = string_bytes(source, &n);
    return bytes && (!n || simple_http_url(bytes, n)) ? make_url(bytes, n, NULL, 0) : NULL;
}

/* For absolute POSIX paths the URL spelling escapes delimiters, while -path
 * and the filesystem representation keep the caller's literal bytes. */
static struct objc_url *file_url(const void *cls, const void *source, int directory)
{
    size_t n;
    if (cls != url_class) literal_unsupported();
    const uint8_t *path = string_bytes(source, &n);
    if (!path || path[0] != '/') literal_unsupported(); /* no working-directory URL */
    if (directory < 0) directory = path[n-1] == '/' || bundle_access(path, 1) == 0;
    if (!directory) while (n > 1 && path[n-1] == '/') --n;
    uint8_t encoded[max_url_bytes];
    __builtin_memcpy(encoded, "file://", 7);
    size_t j = 7;
    for (size_t i = 0; i < n; ++i) {
        unsigned c = path[i];
        if (!c || c > 127) literal_unsupported(); /* owned guest strings are ASCII */
        switch (c) {
        case '/': case '-': case '.': case '_': case '~': case '!': case '$': case '&':
        case '\'': case '(': case ')': case '*': case '+': case ',': case '=': case ':': case '@':
            break;
        default:
            if (!alpha(c) && !digit(c)) {
                static const char hex[] = "0123456789ABCDEF";
                if (j > max_url_bytes - 3) literal_unsupported();
                encoded[j++] = '%'; encoded[j++] = hex[c >> 4]; encoded[j++] = hex[c & 15];
                continue;
            }
        }
        if (j == max_url_bytes) literal_unsupported();
        encoded[j++] = c;
    }
    if (directory && path[n-1] != '/') {
        if (j == max_url_bytes) literal_unsupported();
        encoded[j++] = '/';
    }
    return make_url(encoded, j, path, n - (n > 1 && path[n-1] == '/'));
}

struct objc_url *file_url_create(const void *cls, const void *cmd, const void *path)
{
    (void)cmd;
    struct objc_url *url=file_url(cls,path,-1);
    if (url && has_deferred_returns()) defer_objc_return(url);
    return url;
}
struct objc_url *file_url_create_dir(const void *cls, const void *cmd, const void *path, signed char directory)
{ (void)cmd; return file_url(cls, path, directory != 0); }

static int live_url(const struct objc_url *url)
{
    const struct slot *s = (const void *)((uintptr_t)url - offsetof(struct slot, url));
    return live_slot(s, objc_url_tag) && url->isa == url_class;
}

const struct inline_string *url_absolute_string(const struct objc_url *url)
{
    if (!live_url(url)) literal_unsupported();
    return url->absolute;
}

signed char url_is_file(const struct objc_url *url)
{
    if (!live_url(url)) literal_unsupported();
    return url->file_path != NULL;
}

const struct inline_string *file_url_path(const struct objc_url *url)
{
    if (!url_is_file(url)) literal_unsupported(); /* HTTP path decomposition not implemented */
    return url->file_path;
}

uint8_t url_get_path(const void *ref, uint8_t resolve, uint8_t *buffer, long capacity)
{
    (void)resolve; /* Both representations already name absolute paths. */
    const struct slot *s = ref;
    const struct objc_url *url = ref;
    const uint8_t *bytes;
    unsigned n;
    if (live_slot(s, url_tag) && (unsigned)s->length <= sizeof s->path) {
        bytes = s->path; n = s->length;
    } else if (live_url(url) && url->file_path) {
        struct literal view;
        if (string_view((const struct literal *)url->file_path, &view) != &view) return 0;
        bytes = view.data; n = view.units;
    } else return 0;
    if (!buffer || capacity <= (long)n) return 0;
    for (unsigned i = 0; i < n; ++i) buffer[i] = bytes[i];
    buffer[n] = 0;
    return 1;
}

struct file_stream *stream_create(const void *cls, const void *cmd, const void *path)
{
    (void)cmd;
    if (cls != input_stream_class) literal_unsupported();
    const unsigned needed = (1 << 0) | (1 << 3) | (1 << 7); /* libSystem, libobjc, CF */
    if (!path || (*(const uint32_t *)0x4ffffff8 & needed) != needed) return NULL;
    uintptr_t (*send)(const void *, const char *, ...) =
        provider_lookup((const char *)0x50003000, "_objc_msgSend", sizeof "_objc_msgSend");
    if (!send || !SYSTEM(open) || !SYSTEM(read) || !SYSTEM(close) || !SYSTEM(__error)) return NULL;
    size_t n = send(path, "lengthOfBytesUsingEncoding:", 4UL); /* NSUTF8StringEncoding */
    if (!n || n >= 1024) return NULL;
    const char *bytes = (const char *)send(path, "UTF8String");
    if (!bytes) return NULL;
    for (size_t i = 0; i < n; ++i) if (!bytes[i]) return NULL;
    if (bytes[n]) return NULL;

    struct slot *s = reserve_slot();
    if (!s) return NULL;
    char *copy = (char *)data_alloc(n + 1);
    if (!copy) { recycle_slot(s); return NULL; }
    for (size_t i = 0; i <= n; ++i) copy[i] = bytes[i];
    s->stream = (struct file_stream){.isa = input_stream_class, .path = copy, .fd = -1, .state = not_open};
    publish_slot(s, stream_tag);
    return &s->stream;
}

static void check_stream(const struct file_stream *s)
{
    const struct slot *slot = (const void *)((uintptr_t)s - offsetof(struct slot, stream));
    if (!live_slot(slot, stream_tag) || s->isa != input_stream_class) literal_unsupported();
}

/* The caller owns a live reference. Serialize open/read/close on this one
 * stream through the syscall and errno capture, not just through fd lookup. */
static void stream_begin_io(struct file_stream *s)
{
    check_stream(s);
    while (__atomic_exchange_n(&s->io_lock, 1, __ATOMIC_ACQUIRE)) __builtin_ia32_pause();
}

static void stream_end_io(struct file_stream *s)
{
    __atomic_store_n(&s->io_lock, 0, __ATOMIC_RELEASE);
}

static int stream_failure(void)
{
    int *(*error_number)(void) = SYSTEM(__error);
    return -*error_number();
}

uint8_t stream_open(struct file_stream *s)
{
    stream_begin_io(s);
    uint8_t ok = 0;
    if (s->state == not_open) {
        int (*open_file)(const char *, int, ...) = SYSTEM(open);
        s->fd = open_file(s->path, 0); /* O_RDONLY, position owned by this descriptor */
        ok = s->fd >= 0;
        s->state = ok ? opened : stream_failure();
    }
    stream_end_io(s);
    return ok;
}

long stream_read(struct file_stream *s, uint8_t *buf, long length)
{
    stream_begin_io(s);
    int state = s->state;
    long got = state == at_end ? 0 : -1;
    if (state == opened) {
        long (*read_file)(int, void *, size_t) = SYSTEM(read);
        /* A short read is valid. Never exceed the guest syscall's 64 KiB limit. */
        got = read_file(s->fd, buf, length > 65536 ? 65536 : (size_t)length);
        if (got < 0) s->state = stream_failure();
        else if (!got) s->state = at_end;
    }
    stream_end_io(s);
    return got;
}

static void stream_close_fd(struct file_stream *s)
{
    if (s->fd < 0) return;
    int (*close_file)(int) = SYSTEM(close);
    int rc = close_file(s->fd);
    if (s->state >= 0) s->state = rc < 0 ? stream_failure() : closed;
    s->fd = -1;
}

void stream_close(struct file_stream *s)
{
    stream_begin_io(s);
    stream_close_fd(s);
    stream_end_io(s);
}

unsigned long stream_status(const struct file_stream *s)
{
    check_stream(s);
    int state = s->state;
    return state < 0 ? stream_error : state;
}

struct cf_stream_error { long domain; int32_t error; };
struct cf_stream_error stream_get_error(const struct file_stream *s)
{
    check_stream(s);
    int state = s->state;
    return state < 0 ? (struct cf_stream_error){1, -state} : (struct cf_stream_error){0, 0};
}

uint8_t stream_available(const struct file_stream *s)
{
    /* A synchronous regular file is read-ready (even at its final offset)
     * until read reports EOF. Do not seek, peek, or consume a byte here. */
    return stream_status(s) == opened;
}

/* Final release owns the retired slot exclusively; it has no live I/O caller. */
void stream_destroy(struct file_stream *s)
{
    stream_close_fd(s);
    data_free(s->path);
}

extern const char date_class[] __attribute__((visibility("hidden")));

struct inline_date *date_create(const void *allocator, double seconds)
{
    if (allocator) return NULL;
    struct slot *s = reserve_slot();
    if (!s) return NULL;
    s->date = (struct inline_date){date_class, seconds};
    publish_slot(s, date_tag);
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
    size_t n = literal_length(a, NULL);
    if (n != literal_length(b, NULL)) return 0;
    for (size_t i = 0; i < n; ++i)
        if (literal_unit(a, NULL, i) != literal_unit(b, NULL, i)) return 0;
    return 1;
}

extern const struct literal alias_string __attribute__((visibility("hidden"))),
                            volume_string __attribute__((visibility("hidden"))),
                            directory_string __attribute__((visibility("hidden")));

static const void *volume_name(const uint8_t *path, long *code)
{
    int (*stat_path)(const char *, struct guest_volume *) = SYSTEM(statfs$INODE64);
    int (*mounts)(struct guest_volume *, int, int) = SYSTEM(getfsstat$INODE64);
    struct guest_volume rows[guest_mount_count];
    if (!stat_path || !mounts) return NULL;
    /* Check the object itself before considering any mount prefix. */
    if (stat_path((const char *)path, rows)) {
        int *(*error_slot)(void) = SYSTEM(__error);
        if (error_slot && *error_slot() == 2) *code = 260; /* NSFileReadNoSuchFileError */
        return NULL;
    }
    if (mounts(rows, sizeof rows, 2) != guest_mount_count) return NULL;
    const char *best = NULL;
    size_t length = 0;
    for (int i = 0; i < guest_mount_count; ++i) {
        const char *root = rows[i].mount_point;
        size_t n = 0;
        while (root[n] && root[n] == path[n]) ++n;
        if (!root[n] && n > length && (n == 1 || !path[n] || path[n] == '/')) {
            best = root;
            length = n;
        }
    }
    if (!best) return NULL;
    size_t start = length;
    while (start && best[start - 1] != '/') --start;
    if (length == 1) start = 0;
    return ascii_text((const uint8_t *)best + start, length - start);
}

signed char url_resource_value(const struct objc_url *url, const char *cmd, const void **value,
                               const struct literal *key, const void **error)
{
    (void)cmd;
    if (!value || !has_deferred_returns()) return 0;
    *value = NULL;
    long code = 3328; /* NSFeatureUnsupportedError */
    uint8_t path[max_url_bytes + 1];
    if (string_key(key) && same_string(key, &volume_string) && url_get_path(url, 0, path, sizeof path)) {
        code = 256; /* NSFileReadUnknownError */
        *value = volume_name(path, &code);
        if (*value) { defer_objc_return(*value); return 1; }
    }
    if (error && (*error = new_error(NULL, code))) defer_objc_return(*error);
    return 0;
}

uint8_t url_copy_property(const struct slot *url, const struct literal *key,
                          const void **value, void **error)
{
    uint8_t path[max_url_bytes + 1], directory;
    if (!value || !url_get_path(url, 0, path, sizeof path) || bundle_kind(path, &directory)) {
        if (error) literal_unsupported(); /* No URL property error mapping. */
        return 0;
    }
    if (!key || key->isa != literal_class) literal_unsupported();
    if (same_string(key, &directory_string)) *value = directory ? bool_true : bool_false;
    else if (same_string(key, &alias_string)) *value = bool_false; /* SPBFILE1 has no alias or link nodes. */
    else literal_unsupported();
    return 1; /* Immortal CFBooleans already satisfy the Copy ownership rule. */
}

/* Both domains are activation-local. Explicit entries own their key, app and
 * value. Registration is a separate last-write-per-key fallback for current app. */
enum { pref_tag = 0x50524631 }; /* internal slot, not a CFTypeID */
enum { registration_tag = 0x52454731 };
enum { listener_tag = 0x50434831 };
extern const struct literal current_app_string __attribute__((visibility("hidden")));

static struct slot *listener_locked(void)
{
    for (unsigned i=0;i<64;++i) {
        struct slot *s=(struct slot *)(uintptr_t)slot_base+i;
        if (live_slot(s,listener_tag)) return s;
    }
    return NULL;
}

void prefs_listen(preference_changed *listener)
{
    if (libsystem_context()!=0) literal_unsupported();
    lock_slots();
    struct slot *s=listener_locked();
    if (!listener && s) recycle_slot(s);
    else if (listener && !s && (s=reserve_slot_locked())) {
        s->listener=listener; publish_slot(s,listener_tag);
    } else { unlock_slots(); literal_unsupported(); }
    unlock_slots();
}

static int preference_string(const struct literal *s)
{
    return s && (s->isa == literal_class || s->isa == owned_class);
}

static void validate_preference(const struct literal *key, const struct literal *app)
{
    if (!preference_string(key) || !preference_string(app)) literal_unsupported();
    literal_length(key, NULL);
    literal_length(app, NULL);
}

static void own_string(const struct literal *s)
{
    if (s->isa == owned_class && !retain_slot((void *)((uintptr_t)s - offsetof(struct slot, string)))) literal_unsupported();
}

static struct slot *preference_locked(const struct literal *key, const struct literal *app)
{
    for (unsigned i = 0; i < 64; ++i) {
        struct slot *s = (struct slot *)(uintptr_t)slot_base + i;
        if (live_slot(s, app ? pref_tag : registration_tag) && same_string(s->pref.key, key) &&
            (!app || same_string(s->pref.app, app)))
            return s;
    }
    return NULL;
}

/* Pin the binding, not an Objective-C object, under the CF pool lock. The
 * binding keeps the value alive while a reader runs its retain IMP unlocked. */
static void drop_registration(struct slot *s)
{
    if (retire_slot(s)) {
        release(s->pref.key);
        release(s->pref.value);
        recycle_slot(s);
    }
}

const void *prefs_copy(const struct literal *key, const struct literal *app)
{
    validate_preference(key, app);
    lock_slots();
    struct slot *s = preference_locked(key, app);
    if (!s && same_string(app, &current_app_string) && (s = preference_locked(key, NULL))) {
        if (!retain_slot(s)) { unlock_slots(); literal_unsupported(); }
        unlock_slots();
        const void *copy = retain(s->pref.value);
        drop_registration(s);
        if (!copy) literal_unsupported();
        return copy;
    }
    const void *copy = s ? s->pref.value : NULL;
    /* Owned strings and data share the bridged-object offset in a slot. */
    int ok = !copy || immortal_type(copy) ||
        retain_slot((struct slot *)((uintptr_t)copy - offsetof(struct slot, data)));
    unlock_slots();
    if (!ok) literal_unsupported();
    return copy;
}

static const void *preference_snapshot(const void *value)
{
    const struct literal *str=value;
    if (str->isa==literal_class) {
        /* A compiler literal has no CF retain count for Copy callers. */
        if (wide(str) || str->units>max_url_bytes) literal_unsupported();
        return ascii_text(str->data,str->units);
    }
    return retain(value);
}

void prefs_set(const struct literal *key, const void *value, const struct literal *app)
{
    validate_preference(key, app);
    if (value) {
        if (value==bool_true || value==bool_false || preference_string(value) || type_id(value)==data_tag) {
            value=preference_snapshot(value);
        } else if ((*(const uint32_t *)0x4ffffff8 & foundation_and_objc)==foundation_and_objc &&
                   *(const void *const *)value==FOUNDATION("_OBJC_CLASS_$_NSString")) {
            /* Foundation menu titles live in the application arena, not the CF pool. */
            size_t n=(size_t)objc_send(value,"lengthOfBytesUsingEncoding:",4UL);
            const uint8_t *bytes=objc_send(value,"UTF8String");
            if (!bytes || n>max_url_bytes) literal_unsupported();
            for (size_t i=0;i<n;++i) if (bytes[i]>127) literal_unsupported();
            value=ascii_text(bytes,n);
        } else literal_unsupported();
        if (!value) literal_unsupported();
    }
    int worker=(*(const uint32_t *)0x4ffffff8 & 1) && libsystem_context()!=0;
    lock_slots();
    struct slot *s = preference_locked(key, app);
    const void *old = NULL;
    struct preference removed = {0};
    struct slot *listener = same_string(app,&current_app_string) ? listener_locked() : NULL;
    preference_changed *changed = listener ? listener->listener : NULL;
    if (changed && worker) { unlock_slots(); literal_unsupported(); }
    if (s) {
        old = s->pref.value;
        s->pref.value = value;
        if (!value) { removed = s->pref; recycle_slot(s); }
    } else if (value && (s = reserve_slot_locked())) {
        own_string(key);
        own_string(app);
        s->pref = (struct preference){key, app, value};
        publish_slot(s, pref_tag);
    }
    unlock_slots();
    if (value && !s) { release(value); literal_unsupported(); }
    if (old) release(old);
    if (changed && old!=value) changed(key); /* The callback may read or mutate the store. */
    if (removed.key) { release(removed.key); release(removed.app); }
}

/* Both APIs address the same activation-local application domain. The store
 * owns its values; unlike CFPreferencesCopyAppValue, objectForKey: is +0. */
/* PRV1's unpooled slot is shared by all Objective-C providers. The
 * displaced object may be an ordinary guest object, not a CFTypeRef. */
static void defer_objc_return(const void *owned)
{
    const void *(*defer)(const void *) = (void *)0x50003fd9;
    objc_send(defer(owned), "release");
}

static int has_deferred_returns(void)
{
    return (*(const uint32_t *)0x4ffffff8 & (1u << 3)) &&
           (*(const uint32_t *)0x50003ffc & (1u << 14)) &&
           *(const uint32_t *)0x50003fc8 == UINT32_C(0x31565250); /* PRV1 */
}

struct selected_field {
    struct text_span key, value;
    enum manifest_type type;
    int found;
};

static int same_span(struct text_span a, struct text_span b)
{
    if (a.n != b.n) return 0;
    for (unsigned i=0; i<a.n; ++i) if (a.p[i]!=b.p[i]) return 0;
    return 1;
}

/* Append only a relative directory to the selected executable's Resources.
 * fts_open also requires a canonical root; do not normalize an escape. */
static int resource_directory(char path[1024], const char *exe, int main, const void *dir)
{
    unsigned slash=bundle_directory_length(exe,main);
    if (!slash) return 0;
    static const char resources[]="/Resources";
    size_t n=(size_t)objc_send(dir,"lengthOfBytesUsingEncoding:",4UL);
    if (slash+sizeof resources>1024 || (n && n>=1024-slash-sizeof resources)) return 0;
    for (unsigned i=0;i<slash;++i) path[i]=exe[i];
    for (unsigned i=0;i<sizeof resources-1;++i) path[slash++]=resources[i];
    if (n) {
        const char *s=objc_send(dir,"UTF8String");
        if (!s) return 0;
        path[slash++]='/';
        for (size_t i=0,start=0;i<=n;++i) {
            if (i==n || s[i]=='/') {
                size_t len=i-start;
                if (!len || (s[start]=='.' && (len==1 || (len==2 && s[start+1]=='.')))) return 0;
                start=i+1;
            }
            if (i<n) {
                if (!s[i] || s[i]=='\\') return 0;
                path[slash++]=s[i];
            }
        }
    }
    path[slash]=0;
    return 1;
}

/* BNDLRS01 returns a +1 immutable array (or an immortal empty one). The
 * Foundation string constructor consumes the heap bytes, including on failure. */
const void *bundle_paths_copy(const char *exe, int main, const void *ext, const void *dir,
                              const void *(*take_string)(char *,size_t,size_t))
{
    char root[1024];
    if (!resource_directory(root,exe,main,dir)) return empty_array;
    size_t n=(size_t)objc_send(ext,"lengthOfBytesUsingEncoding:",4UL);
    const unsigned char *suffix=objc_send(ext,"UTF8String");
    if (n>=sizeof root || (n && !suffix)) return empty_array;
    for (size_t i=0;i<n;++i) if (!suffix[i] || suffix[i]=='/' || suffix[i]=='\\') return empty_array;
    if (!(*(const uint32_t *)0x4ffffff8 & 1)) literal_unsupported();
    struct tree_walk *(*open_tree)(char *const *,int,tree_compare)=libsystem_lookup("_fts_open$INODE64",sizeof "_fts_open$INODE64");
    struct tree_entry *(*read_tree)(struct tree_walk *)=libsystem_lookup("_fts_read$INODE64",sizeof "_fts_read$INODE64");
    int (*close_tree)(struct tree_walk *)=libsystem_lookup("_fts_close$INODE64",sizeof "_fts_close$INODE64");
    int *(*error_slot)(void)=libsystem_lookup("___error",sizeof "___error");
    if (!open_tree || !read_tree || !close_tree || !error_slot) literal_unsupported();
    struct tree_walk *walk=open_tree((char *[]){root,NULL},0x14,NULL); /* PHYSICAL | NOCHDIR */
    if (!walk) return NULL;
    const void *items=NULL, *result=NULL;
    unsigned count=0;
    struct tree_entry *e;
    while ((e=read_tree(walk))) {
        if (e->err && !(e->level==0 && e->err==2)) break; /* ENOENT root is an empty result. */
        if (e->level!=1 || e->info!=tree_file) continue;
        const unsigned char *name=(const unsigned char *)e->path+e->pathlen-e->namelen;
        if (n && (e->namelen<=n+1 || name[e->namelen-n-1]!='.' ||
                  !same_span((struct text_span){name+e->namelen-n,n},(struct text_span){suffix,n}))) continue;
        if (count==32) break; /* Foundation's bounded array capacity. */
        if (!items) {
            const void *cls=FOUNDATION("_OBJC_CLASS_$_NSMutableArray");
            items=objc_send(objc_send(cls,"alloc"),"init");
            if (!items) break;
        }
        char *bytes=(char *)data_alloc(e->pathlen+1);
        if (!bytes) break;
        unsigned units=0;
        for (unsigned i=0;i<=e->pathlen;++i) {
            unsigned char c=bytes[i]=e->path[i];
            if (i<e->pathlen) units+=(c<128 || c>=192)+(c>=240);
        }
        const void *string=take_string(bytes,e->pathlen,units);
        if (!string) break;
        objc_send(items,"addObject:",string);
        objc_send(string,"release");
        ++count;
    }
    int complete=!e && !*error_slot();
    if (!close_tree(walk) && complete)
        result=items ? objc_send(items,"copyWithZone:",NULL) : empty_array;
    objc_send(items,"release");
    return result;
}

static int select_field(void *ctx, struct text_span key, enum manifest_type type, struct text_span v)
{
    struct selected_field *f = ctx;
    if (!same_span(key,f->key)) return 1;
    if (f->found) return 0;
    f->found=1; f->type=type; f->value=v;
    return 1;
}

typedef const void *(*take_manifest_string)(char *,size_t,size_t);
static const void *field_text(struct text_span text,take_manifest_string take)
{
    if (text.n>max_url_bytes) return NULL;
    /* The inline string representation has a single byte/unit count. */
    for (unsigned i=0;i<text.n;++i) if (text.p[i]>=128) return NULL;
    if (!take) return ascii_text(text.p,text.n);
    char *copy=(char *)data_alloc(text.n+1);
    if (!copy) return NULL;
    for (unsigned i=0;i<text.n;++i) copy[i]=text.p[i];
    copy[text.n]=0;
    return take(copy,text.n,text.n);
}

static const void *field_object(struct selected_field f,take_manifest_string take)
{
    if (f.type == manifest_true) return bool_true;
    if (f.type == manifest_false) return bool_false;
    if (f.type == manifest_string) return field_text(f.value,take);

    /* NSArray retains each string. Release our temporary owners even if a
     * later element exceeds the count, string or guest allocation bound. */
    const void *items[32], *array=NULL;
    unsigned count=0;
    struct text_span item;
    while (take_tag(&f.value,"<string>")) {
        if (count==32 || !xml_text(&f.value,"</string>",&item) || !(items[count]=field_text(item,take))) goto done;
        ++count;
    }
    /* A frozen empty NSArray needs no 32-element allocation in the arena. */
    if (!f.value.n) array=count ? objc_send(FOUNDATION("_OBJC_CLASS_$_NSArray"),"arrayWithObjects:count:",items,(size_t)count) : empty_array;
done:
    while (count) objc_send(items[--count],"release");
    return array;
}

/* Validate the complete document before allocating guest objects. The bound
 * also fits Foundation's mutable dictionary (which inherits this method). */
enum { plist_pairs = 32 };
struct plist_fields { unsigned n,limit; struct selected_field fields[plist_pairs]; };

static int collect_field(void *ctx, struct text_span key, enum manifest_type type, struct text_span value)
{
    struct plist_fields *p = ctx;
    if (p->n == p->limit || key.n > max_url_bytes) return 0;
    for (unsigned i=0; i<p->n; ++i) if (same_span(key,p->fields[i].key)) return 0;
    p->fields[p->n++] = (struct selected_field){.key=key, .type=type, .value=value};
    return 1;
}

static const void *decode_dictionary(const void *self,struct text_span bytes,unsigned limit,take_manifest_string take)
{
    struct plist_fields p;
    p.n=0; p.limit=limit;
    if (!self || !manifest_fields(bytes,collect_field,&p)) goto fail;

    const void *keys[plist_pairs], *values[plist_pairs], *result=NULL;
    unsigned count=0;
    for (; count<p.n; ++count) {
        struct selected_field *f=&p.fields[count];
        if (!(keys[count]=field_text(f->key,take))) break;
        if (!(values[count]=field_object(*f,take))) { objc_send(keys[count],"release"); break; }
    }
    if (count==p.n) result=objc_send(self,"initWithObjects:forKeys:count:",values,keys,(size_t)count);
    else objc_send(self,"release");
    while (count) {
        objc_send(values[--count],"release");
        objc_send(keys[count],"release");
    }
    return result;
fail:
    objc_send(self,"release");
    return NULL;
}

const void *plist_dictionary_init(const void *self,const void *cmd,const void *file)
{
    (void)cmd;
    size_t length;
    const uint8_t *path=string_bytes(file,&length);
    unsigned char bytes[manifest_buffer_size];
    unsigned n=0;
    if (path && length && (*(const uint32_t *)0x4ffffff8 & 1)) {
        size_t i=0; while (i<length && path[i]) ++i;
        if (i==length) n=read_plist((const char *)path,bytes);
    }
    return decode_dictionary(self,(struct text_span){bytes,n},16,NULL);
}

const void *bundle_dictionary_copy(const char *exe,int main,const void *ext,const void *dir,take_manifest_string take)
{
    (void)ext; (void)dir;
    unsigned char bytes[manifest_buffer_size];
    unsigned n=read_manifest(exe,main,bytes);
    if (!n) return NULL;
    const void *dict=objc_send(FOUNDATION("_OBJC_CLASS_$_NSDictionary"),"alloc");
    return decode_dictionary(dict,(struct text_span){bytes,n},plist_pairs,take);
}

const void *bundle_copy_info(const void *url)
{
    const unsigned required = foundation_and_objc | 1u;
    if ((*(const uint32_t *)0x4ffffff8 & required) != required || !has_deferred_returns()) return NULL;
    char path[1024];
    if (!url_get_path(url, 0, (uint8_t *)path, sizeof path) || path[0] != '/') return NULL;
    unsigned end = 1;
    while (path[end]) ++end;
    if (path[end-1] == '/') --end;

    /* Resolve only guest-visible app, versioned framework and flat layouts. */
    unsigned char bytes[manifest_buffer_size];
    const char *layouts[] = {"/Contents/Info.plist", "/Resources/Info.plist", "/Info.plist"};
    for (unsigned i=0; i<3; ++i) {
        unsigned at=end;
        const char *suffix=layouts[i];
        do { if (at == sizeof path) return NULL; path[at++]=*suffix; } while (*suffix++);
        unsigned n=read_plist(path,bytes);
        if (!n) continue;
        const void *dict=objc_send(FOUNDATION("_OBJC_CLASS_$_NSDictionary"),"alloc");
        return decode_dictionary(dict,(struct text_span){bytes,n},plist_pairs,NULL);
    }
    return NULL;
}

const void *manifest_lookup(const char *exe, int main, const void *key)
{
    if (!has_deferred_returns() || !(*(const uint32_t *)0x50003ffc & 256) ||
        !(*(const uint32_t *)0x4ffffff8 & (1u<<2))) literal_unsupported();
    const char *objc=(const char *)0x50003000;
    const void *(*isa)(const void *)=provider_lookup(objc,"_object_getClass",sizeof "_object_getClass");
    const void *(*parent)(const void *)=provider_lookup(objc,"_class_getSuperclass",sizeof "_class_getSuperclass");
    const void *string=FOUNDATION("_OBJC_CLASS_$_NSString");
    if (!isa || !parent || !string) literal_unsupported();
    const void *cls=isa(key);
    for (unsigned i=0; cls && cls!=string && i<64; ++i) cls=parent(cls);
    if (cls!=string) return NULL;
    size_t n=(size_t)objc_send(key,"lengthOfBytesUsingEncoding:",4UL);
    if (n>=manifest_buffer_size) return NULL;
    struct selected_field f={.key={objc_send(key,"UTF8String"),(unsigned)n}};
    if (!f.key.p) return NULL;
    unsigned char bytes[manifest_buffer_size];
    unsigned size=read_manifest(exe,main,bytes);
    const void *v=manifest_fields((struct text_span){bytes,size},select_field,&f) && f.found ? field_object(f,NULL) : NULL;
    defer_objc_return(v==bool_true || v==bool_false ? NULL : v);
    return v;
}

/* Boolean NSArgumentDomain overrides are local to this launch. Read the
 * guest's saved argv, never the shell alias or executable path as options. */
static const void *argument_boolean(const struct literal *key)
{
    if (!(*(const uint32_t *)0x4ffffff8 & 1)) return NULL;
    int (*pid)(void)=SYSTEM(getpid);
    int (*query)(int *,unsigned,void *,size_t *,void *,size_t)=SYSTEM(sysctl);
    if (!pid || !query) return NULL;
    int mib[]={1,49,pid()}; /* KERN_PROCARGS2 */
    struct { int argc; unsigned char bytes[1024+256]; } args;
    size_t size=sizeof args;
    if (query(mib,3,&args,&size,NULL,0) || size<sizeof(int) || size>sizeof args) return NULL;
    const unsigned char *p=args.bytes,*end=p+(size-sizeof(int));
    const void *result=NULL;
    int match=0;
    for (int i=-1;i<args.argc;++i) {
        const unsigned char *start=p;
        while (p<end && *p) ++p;
        if (p==end) return NULL;
        struct text_span arg={start,p-start};
        ++p;
        if (i<1) continue;
        if (text_equal(arg,"--")) break;
        if (arg.n && *start=='-') match=0;
        if (match) {
            result=text_equal(arg,"YES") ? bool_true : text_equal(arg,"NO") ? bool_false : NULL;
            match=0;
        } else if (arg.n>1 && *start=='-' && arg.n-1==literal_length(key,NULL)) {
            match=1;
            for (unsigned j=1;j<arg.n;++j)
                if (start[j]!=literal_unit(key,NULL,j-1)) { match=0; break; }
        }
    }
    return result;
}

const void *defaults_get(const void *self, const void *sel, const struct literal *key)
{
    (void)self; (void)sel;
    validate_preference(key,&current_app_string);
    const void *argument=argument_boolean(key);
    if (argument) return argument;
    const void *value = prefs_copy(key, &current_app_string);
    const void *owned = value == bool_true || value == bool_false ? NULL : value;
    if (has_deferred_returns()) {
        defer_objc_return(owned);
    } else if (owned) release(owned); /* Old single-context provider: return the store's borrow. */
    return value;
}

const void *defaults_data(const void *self, const void *sel, const struct literal *key)
{
    const void *value = defaults_get(self, sel, key);
    return value && type_id(value) == data_tag ? value : NULL;
}

const void *defaults_string(const void *self, const void *sel, const struct literal *key)
{
    const void *value=defaults_get(self,sel,key);
    return preference_string(value) ? value : NULL;
}

void defaults_set(const void *self, const void *sel, const void *value, const struct literal *key)
{
    (void)self; (void)sel;
    if (value && type_id(value) == data_tag && ((const struct inline_data *)value)->isa != data_class)
        literal_unsupported(); /* No immutable snapshot of mutable data yet. */
    prefs_set(key, value, &current_app_string);
}

void defaults_set_bool(const void *self, const void *sel, signed char enabled, const struct literal *key)
{
    (void)self; (void)sel;
    prefs_set(key, enabled ? bool_true : bool_false, &current_app_string);
}

void defaults_remove(const void *self, const void *sel, const struct literal *key)
{
    defaults_set(self, sel, NULL, key);
}

/* FND3's concrete immutable NSDictionary has this read-only prefix. Its
 * public subset lacks key enumeration. Never inspect mutable pair storage:
 * copyWithZone: snapshots that under Foundation's collection guard. */
struct registration_pair { const struct literal *key; const void *value; };
struct registration_dict { const void *isa; size_t count; const struct registration_pair *pairs; };
enum { registration_limit = 64 };

static int registration_dict_valid(const struct registration_dict *d)
{
    if (foundation_type(d) != dictionary_type() || d->isa != FOUNDATION("_OBJC_CLASS_$_NSDictionary") ||
        d->count > registration_limit || *(const uint32_t *)0x50002ffc != UINT32_C(0x33444e46)) return 0;
    if (!d->count) return 1;
    uintptr_t off = (uintptr_t)d->pairs - 0x60010100;
    size_t span = off < max_data_bytes ? max_data_bytes - off : libsystem_overflow_span(d->pairs);
    return !((uintptr_t)d->pairs & 15) && d->count <= span / sizeof *d->pairs;
}

/* Immutable collections already own their children. Only accept a bounded
 * tree of immutable plist objects: retaining an arbitrary NSObject or a
 * mutable child would not be a property-list snapshot. */
static int registration_plist(const void *v, unsigned depth, unsigned *budget)
{
    if (!v || !*budget || depth > 8) return 0;
    --*budget;
    if (preference_string(v) || v == bool_true || v == bool_false || v == empty_array) return 1;
    unsigned long t = type_id(v);
    if (t == number_tag || t == date_tag) return 1;
    if (t == data_tag) return ((const struct inline_data *)v)->isa == data_class;
    if (t == array_tag && foundation_type(v) == array_tag) {
        size_t n = (size_t)objc_send(v, "count");
        if (n > 32) return 0;
        for (size_t i = 0; i < n; ++i)
            if (!registration_plist(objc_send(v, "objectAtIndex:", i), depth + 1, budget)) return 0;
        return 1;
    }
    if (t == dictionary_type() && registration_dict_valid(v)) {
        const struct registration_dict *d = v;
        for (size_t i = 0; i < d->count; ++i)
            if (!preference_string(d->pairs[i].key) || !registration_plist(d->pairs[i].value, depth + 1, budget)) return 0;
        return 1;
    }
    return 0;
}

void defaults_register(const void *self, const void *sel, const void *dict)
{
    (void)self; (void)sel;
    if (foundation_type(dict) != dictionary_type()) literal_unsupported();
    const struct registration_dict *d = objc_send(dict, "copyWithZone:", NULL);
    if (!registration_dict_valid(d)) literal_unsupported();
    size_t n = d->count;
    unsigned budget = 256;
    struct change { struct registration_pair next, old; struct slot *target, *pinned; } changes[registration_limit];
    for (size_t i = 0; i < n; ++i) {
        struct registration_pair pair = d->pairs[i];
        validate_preference(pair.key, &current_app_string);
        for (size_t j = 0; j < i; ++j) if (same_string(pair.key, changes[j].next.key)) literal_unsupported();
        if (!registration_plist(pair.value, 0, &budget)) literal_unsupported();
        const void *value = preference_snapshot(pair.value);
        if (!value) literal_unsupported();
        own_string(pair.key);
        changes[i] = (struct change){.next = {pair.key, value}};
    }
    objc_send(d, "release");
    lock_slots();
    for (size_t i = 0; i < n; ++i) {
        struct change *c = &changes[i];
        struct slot *s = preference_locked(c->next.key, NULL);
        if (s && __atomic_load_n(&s->refs, __ATOMIC_ACQUIRE) == 1) {
            c->target = s;
            c->old = (struct registration_pair){s->pref.key, s->pref.value};
        } else {
            c->pinned = s;
            if (!(c->target = reserve_slot_locked())) {
                while (i) { struct change *saved = &changes[--i]; if (!saved->old.key) recycle_slot(saved->target); }
                unlock_slots(); literal_unsupported();
            }
        }
    }
    for (size_t i = 0; i < n; ++i) {
        struct change *c = &changes[i];
        if (c->pinned) c->pinned->tag = registration_tag + 1; /* invisible until the last reader drops it */
        c->target->pref = (struct preference){c->next.key, NULL, c->next.value};
        publish_slot(c->target, registration_tag);
    }
    unlock_slots();
    for (size_t i = 0; i < n; ++i) {
        if (changes[i].pinned) drop_registration(changes[i].pinned);
        if (changes[i].old.key) { release(changes[i].old.key); release(changes[i].old.value); }
    }
}

signed char defaults_bool(const void *self, const void *sel, const struct literal *key)
{
    (void)self; (void)sel;
    validate_preference(key, &current_app_string);
    const void *argument=argument_boolean(key);
    if (argument) return argument==bool_true;
    lock_slots();
    struct slot *s = preference_locked(key, &current_app_string);
    if (!s) s = preference_locked(key, NULL);
    signed char enabled = s && s->pref.value == bool_true;
    unlock_slots();
    return enabled;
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

const void *create_cstring(const void *allocator, const uint8_t *bytes, uint32_t encoding)
{
    if (allocator || !bytes || (encoding != cf_ascii && encoding != cf_utf8)) return NULL;
    size_t n = 0;
    while (n <= max_url_bytes && bytes[n]) {
        if (bytes[n++] > 127) return NULL; /* owned strings currently store ASCII */
    }
    return n <= max_url_bytes ? ascii_text(bytes, n) : NULL;
}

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
static const void *cache_wide_locked(const struct literal *s)
{
    struct entry { const struct literal *key; size_t span; uint8_t bytes[]; };
    /* The first double is the guest's writable CF framework version. */
    for (size_t pos = sizeof(double); 4096 - pos > sizeof(struct entry);) {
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

const void *literal_utf8(const struct literal *s, const void *sel)
{
    (void)sel;
    struct literal view;
    s = string_view(s, &view);
    if (!wide(s)) return s->data;
    lock_slots();
    const void *bytes = cache_wide_locked(s);
    unlock_slots();
    return bytes;
}

#include "darwin-cf-set.inc"
#include "darwin-cf-mutable-string.inc"
#include "darwin-image.h"
#define bundle_unsupported literal_unsupported
#include "darwin-bundle-path.h"
#include "darwin-asset-catalog.h"
#include "darwin-workspace-types.inc"
#include "darwin-icon.inc"
