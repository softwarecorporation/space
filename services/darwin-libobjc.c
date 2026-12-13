/* Runtime metadata belongs to the guest. Adding it never installs an IMP. */
#include "darwin-libsystem-lookup.h"
#include "darwin-launch-slot.h"
#include "darwin-libobjc-observer.h"
#include <stdatomic.h>

typedef struct { const char *name, *attributes; } Property;
typedef struct { const char *name, *value; } Attribute;
typedef struct Record {
    struct Record *previous;
    void *owner;
    Property property;
    char strings[];
} Record;
typedef struct { uint32_t stride, count; Property rows[]; } List;

extern void unsupported(void) __attribute__((noreturn));
extern void require_registered(void *cls), require_editable(void *cls);
extern void *superclass(void *cls);
extern const List *property_base_list(void *cls), *property_category_list(void *cls);
extern size_t image_bytes(const void *ptr);

#define HEAD ((_Atomic(Record *) *)0x6000fd30UL)
#define ARENA 0x50005000UL

static void *arena_alloc(uintptr_t base, unsigned capacity, unsigned bytes) {
    unsigned char *lock = darwin_gcd2_acquire(DARWIN_ARENA_LOCK);
    uint32_t *cursor = (uint32_t *)(base + 16);
    unsigned used = *cursor, end = cursor[1];
    if (!used) used = 32;
    if (!end) end = capacity;
    if (used < 32 || used > end || end > capacity || ((used | end) & 15)) unsupported();
    void *result = NULL;
    if (bytes <= end - used) {
        __atomic_store_n(cursor, (used + bytes + 15) & ~15u, __ATOMIC_RELAXED);
        result = (void *)(base + used);
    }
    darwin_gcd2_release(lock);
    return result;
}

static void *objc_arena_alloc(unsigned bytes) { return arena_alloc(ARENA, 4096, bytes); }

static size_t readable(const void *ptr) {
    uintptr_t p = (uintptr_t)ptr;
    if (p >= ARENA + 32 && p < ARENA + 4096) return ARENA + 4096 - p;
    /* Caller-owned attributes can be in the launch stack or libSystem heap. */
    if (p >= 0x60000000 && p < 0x60011000) return 0x60011000 - p;
    size_t overflow = libsystem_overflow_span(ptr);
    if (overflow) return overflow;
    /* The optional worker stack exists when this call is executing on it.
     * Do not treat the adjacent queue page as caller-provided storage. */
    if (p >= 0x61000000 && p < 0x61010000 &&
        ((uintptr_t)__builtin_frame_address(0) >> 16) == 0x6100) return 0x61010000 - p;
    return image_bytes(ptr);
}

static size_t length(const char *s, size_t span) {
    for (size_t i = 0; i < span && i < 4096; ++i) if (!s[i]) return i;
    unsupported();
}

static int matches(const char *name, size_t span, const char *query, size_t len) {
    if (length(name, span) != len) return 0;
    for (size_t i = 0; i < len; ++i) if (name[i] != query[i]) return 0;
    return 1;
}

static const Property *in_list(const List *list, const char *query, size_t len) {
    if (!list) return NULL;
    size_t span = image_bytes(list);
    if ((uintptr_t)list % 8 || span < sizeof(*list) || list->stride != sizeof(Property) ||
        list->count > (span - sizeof(*list)) / sizeof(Property)) unsupported();
    for (unsigned i = 0; i < list->count; ++i) {
        const Property *p = &list->rows[i];
        if (matches(p->name, image_bytes(p->name), query, len)) return p;
    }
    return NULL;
}

const Property *guest_get_property(void *cls, const char *name) {
    if (!cls || !name) return NULL;
    size_t len = length(name, readable(name));
    require_editable(cls);
    Record *head = atomic_load_explicit(HEAD, memory_order_acquire);
    for (unsigned depth = 0; cls; cls = superclass(cls)) {
        if (++depth > 64) unsupported();
        uintptr_t ceiling = ARENA + 4096;
        for (Record *r = head; r; r = r->previous) {
            uintptr_t addr = (uintptr_t)r;
            if (addr < ARENA + 32 || addr % 16 || addr > ceiling - sizeof(*r)) unsupported();
            ceiling = addr;
            if (r->owner == cls && matches(r->property.name, readable(r->property.name), name, len))
                return &r->property;
        }
        const Property *p = in_list(property_category_list(cls), name, len);
        if (!p) p = in_list(property_base_list(cls), name, len);
        if (p) return p;
    }
    return NULL;
}

static char *copy(char *out, const char *s, size_t n) {
    while (n--) *out++ = *s++;
    return out;
}

static int add_property_locked(void *cls, const char *name, const Attribute *attrs, unsigned count) {
    if (!cls || !name || guest_get_property(cls, name)) return 0;
    size_t namesize = length(name, readable(name)) + 1;
    if (count > 256 || (count && (!attrs || (uintptr_t)attrs % 8 ||
                                  readable(attrs) / sizeof(*attrs) < count))) return 0;
    char encoded[4096];
    char *out = encoded;
    for (unsigned i = 0; i < count; ++i) {
        if (!attrs[i].value) continue;
        size_t n = length(attrs[i].name, readable(attrs[i].name));
        size_t v = length(attrs[i].value, readable(attrs[i].value));
        if (!n || n + v + 2 * (n > 1) + (out != encoded) >= sizeof(encoded) - (size_t)(out - encoded)) return 0;
        if (out != encoded) *out++ = ',';
        if (n > 1) *out++ = '"';
        out = copy(out, attrs[i].name, n);
        if (n > 1) *out++ = '"';
        out = copy(out, attrs[i].value, v);
    }
    *out = 0;
    size_t attrsize = (size_t)(out - encoded) + 1;
    Record *r = objc_arena_alloc((unsigned)(sizeof(*r) + namesize + attrsize));
    if (!r) return 0;
    r->owner = cls;
    r->property.name = r->strings;
    char *stored = copy(r->strings, name, namesize);
    r->property.attributes = stored;
    copy(stored, encoded, attrsize);
    r->previous = atomic_load_explicit(HEAD, memory_order_relaxed);
    atomic_store_explicit(HEAD, r, memory_order_release);
    return 1;
}

int guest_add_property(void *cls, const char *name, const Attribute *attrs, unsigned count) {
    unsigned char *lock = darwin_gcd2_acquire(DARWIN_METADATA_LOCK);
    int added = add_property_locked(cls, name, attrs, count);
    darwin_gcd2_release(lock);
    return added;
}

static const char *field(const Property *p, int attrs, size_t *size) {
    if (!p) return NULL;
    if ((uintptr_t)p % 8 || readable(p) < sizeof(*p)) unsupported();
    const char *s = attrs ? p->attributes : p->name;
    if (attrs && !s) return NULL;
    size_t n = length(s, readable(s));
    if (size) *size = n;
    return s;
}

const char *guest_property_name(const Property *p) { return field(p, 0, NULL); }
const char *guest_property_attrs(const Property *p) { return field(p, 1, NULL); }

Attribute *guest_copy_attribute_list(const Property *p, unsigned *count) {
    if (count) *count = 0;
    size_t bytes;
    const char *s = field(p, 1, &bytes);
    if (!s) return NULL;
    unsigned rows = 0;
    for (size_t i = 0; i < bytes; ++i)
        if (s[i] != ',' && (!i || s[i - 1] == ',')) ++rows;
    if (!rows) return NULL;

    /* As in objc4, a single free releases rows, terminator and strings.
     * At most `bytes` source characters and two NULs per row are copied. */
    if (!(*(const uint32_t *)0x4ffffff8 & 1)) unsupported();
    void *(*allocate)(size_t) = libsystem_lookup("_malloc", sizeof "_malloc");
    if (!allocate || !libsystem_lookup("_free", sizeof "_free")) unsupported();
    Attribute *result = allocate((rows + 1) * sizeof(Attribute) + bytes + 2 * rows);
    if (!result) return NULL;
    char *out = (char *)(result + rows + 1);
    const char *end = s + bytes;
    unsigned n = 0;
    while (s < end) {
        if (*s == ',') { ++s; continue; }
        if (n == rows) unsupported();
        const char *name = s++;
        int quoted = *name == '"';
        if (quoted) {
            name = s;
            while (s < end && *s != '"' && *s != ',') ++s;
        }
        result[n].name = out;
        out = copy(out, name, s - name);
        *out++ = 0;
        if (quoted && s < end && *s == '"') ++s;
        const char *value = s;
        while (s < end && *s != ',') ++s;
        result[n++].value = out;
        out = copy(out, value, s - value);
        *out++ = 0;
    }
    result[n] = (Attribute){0};
    if (count) *count = n;
    return result;
}

typedef struct Protocol Protocol;
typedef struct { uintptr_t count; Protocol *items[]; } ProtocolList;
struct Method { const char *selector, *types; void *original; };
typedef struct { uint32_t stride, count; struct Method rows[]; } ProtocolMethods;
struct Protocol {
    void *isa;
    const char *name;
    const ProtocolList *parents;
    const ProtocolMethods *methods[4]; /* required -/+, optional -/+ */
};
typedef struct Adoption {
    struct Adoption *previous;
    void *cls;
    Protocol *protocol;
} Adoption;
#define ADOPTIONS ((_Atomic(Adoption *) *)0x6000fd38UL)
extern const ProtocolList *protocol_base_list(void *cls);
extern Protocol *canonical_protocol(Protocol *p); /* checks identity in __objc_protolist */

static unsigned protocol_count(const ProtocolList *list) {
    if (!list) return 0;
    size_t bytes = image_bytes(list);
    if ((uintptr_t)list % 8 || bytes < sizeof(*list) || list->count > 256 ||
        list->count > (bytes - sizeof(*list)) / sizeof(Protocol *)) unsupported();
    return (unsigned)list->count;
}

typedef struct { const char *name, *types; } MethodDescription;
typedef struct {
    const char *selector;
    size_t length;
    unsigned slot, count;
    struct { Protocol *protocol; int complete; } visited[256];
} DescriptionSearch;

/* objc4 searches the requested list first, then completely searches each
 * adopted protocol in declaration order. An earlier parent's ancestor can
 * therefore win over a later parent's direct declaration. */
static const struct Method *protocol_method(Protocol *p, DescriptionSearch *s, unsigned depth) {
    if (!p || depth == 64) unsupported();
    p = canonical_protocol(p);
    unsigned i = 0;
    while (i < s->count && s->visited[i].protocol != p) ++i;
    if (i < s->count) {
        if (!s->visited[i].complete) unsupported(); /* adoption cycle */
        return NULL; /* already searched this branch of a diamond */
    }
    if (i == 256) unsupported();
    s->visited[i].protocol = p;
    s->visited[i].complete = 0;
    ++s->count;
    const ProtocolMethods *list = p->methods[s->slot];
    if (list) {
        size_t bytes = image_bytes(list);
        if ((uintptr_t)list % 8 || bytes < sizeof(*list) || list->stride != sizeof(struct Method) ||
            list->count > 256 || list->count > (bytes - sizeof(*list)) / sizeof(struct Method)) unsupported();
        for (unsigned j = 0; j < list->count; ++j) {
            const struct Method *m = &list->rows[j];
            if (m->original) unsupported(); /* declaration only, never an IMP */
            if (!matches(m->selector, image_bytes(m->selector), s->selector, s->length)) continue;
            if (!length(m->types, image_bytes(m->types))) unsupported();
            return m;
        }
    }
    unsigned parents = protocol_count(p->parents);
    for (unsigned j = 0; j < parents; ++j) {
        const struct Method *m = protocol_method(p->parents->items[j], s, depth + 1);
        if (m) return m;
    }
    s->visited[i].complete = 1;
    return NULL;
}

MethodDescription guest_protocol_method_description(Protocol *p, const char *sel, signed char required, signed char instance) {
    if (!p || !sel) return (MethodDescription){0};
    DescriptionSearch s;
    s.selector = sel;
    s.length = length(sel, image_bytes(sel));
    if (!s.length || s.length >= 256) unsupported();
    s.slot = (required ? 0 : 2) + !instance;
    s.count = 0;
    const struct Method *m = protocol_method(p, &s, 0);
    return m ? (MethodDescription){m->selector, m->types} : (MethodDescription){0};
}

/* Both C class APIs inspect only this class. A protocol's parents contribute
 * conformance, but neither they nor the superclass appear in the copied list. */
static unsigned direct_protocols(void *cls, Protocol **items) {
    require_editable(cls);
    unsigned n = 0;
    uintptr_t ceiling = ARENA + 4096;
    for (Adoption *a = atomic_load_explicit(ADOPTIONS, memory_order_acquire); a; a = a->previous) {
        uintptr_t addr = (uintptr_t)a;
        if (addr < ARENA + 32 || addr % 16 || addr > ceiling - sizeof(*a)) unsupported();
        ceiling = addr;
        if (a->cls == cls) items[n++] = a->protocol;
    }
    const ProtocolList *list = protocol_base_list(cls);
    unsigned count = protocol_count(list);
    if (count > 256 - n) unsupported();
    for (unsigned i = 0; i < count; ++i) items[n++] = list->items[i];
    for (unsigned i = 0; i < n; ++i) {
        if (!items[i]) unsupported();
        items[i] = canonical_protocol(items[i]);
    }
    return n;
}

static int conforms(Protocol **items, unsigned count, Protocol *target) {
    target = canonical_protocol(target);
    /* The same protocol may be reachable through more than one parent. */
    for (unsigned i = 0; i < count; ++i) {
        if (items[i] == target) return 1;
        const ProtocolList *list = items[i]->parents;
        unsigned parents = protocol_count(list);
        for (unsigned j = 0; j < parents; ++j) {
            Protocol *p = canonical_protocol(list->items[j]);
            unsigned k = 0;
            while (k < count && items[k] != p) ++k;
            if (k != count) continue;
            if (count == 256) unsupported();
            items[count++] = p;
        }
    }
    return 0;
}

int guest_conforms(void *cls, Protocol *p) {
    Protocol *items[256];
    return cls && p && conforms(items, direct_protocols(cls, items), p);
}

static int add_protocol_locked(void *cls, Protocol *p) {
    if (!cls || !p) return 0;
    Protocol *items[256];
    unsigned n = direct_protocols(cls, items);
    if (n == 256 || conforms(items, n, p)) return 0;
    Adoption *a = objc_arena_alloc(sizeof(*a));
    if (!a) return 0;
    *a = (Adoption){ atomic_load_explicit(ADOPTIONS, memory_order_relaxed), cls, p };
    atomic_store_explicit(ADOPTIONS, a, memory_order_release);
    return 1;
}

int guest_add_protocol(void *cls, Protocol *p) {
    unsigned char *lock = darwin_gcd2_acquire(DARWIN_METADATA_LOCK);
    int added = add_protocol_locked(cls, p);
    darwin_gcd2_release(lock);
    return added;
}

Protocol **guest_copy_protocols(void *cls, unsigned *count) {
    Protocol *items[256];
    unsigned n = cls ? direct_protocols(cls, items) : 0;
    if (count) *count = 0;
    if (!n) return NULL;
    if (!(*(const uint32_t *)0x4ffffff8 & 1)) unsupported();
    void *(*allocate)(size_t) = libsystem_lookup("_malloc", sizeof "_malloc");
    if (!allocate || !libsystem_lookup("_free", sizeof "_free")) unsupported();
    Protocol **result = allocate((n + 1) * sizeof(*result));
    if (!result) return NULL;
    for (unsigned i = 0; i < n; ++i) result[i] = items[i];
    result[n] = NULL;
    if (count) *count = n;
    return result;
}

typedef struct {
    int32_t *offset;
    const char *name, *type;
    uint32_t alignment, size;
} Ivar;
typedef struct { uint32_t stride, count; Ivar rows[]; } IvarList;
typedef struct {
    uint32_t flags, start, size, reserved;
    const char *layout, *name;
    const void *methods, *protocols;
    const IvarList *ivars;
    const char *weak_layout;
    const List *properties;
} ClassRO;
extern const ClassRO *class_metadata(void *cls);
enum { ro_arc = 1 << 7, ro_weak_without_arc = 1 << 9 };

/* Last 128 bytes of the cleared count page. A single release store publishes
 * both identities and their completed headers. Registering sets the low bit;
 * pending names are reserved but never returned from public name lookup. */
typedef struct Class {
    struct Class *isa, *parent;
    void *cache[2];
    const ClassRO *ro;
} Class;
#include "darwin-objc-image-classes.inc"

typedef struct {
    Class *meta, *parent, *meta_isa, *meta_parent;
    ClassRO ro[2];
} Pair;
typedef struct { _Atomic(uintptr_t) key; Pair *pair; } PairSlot;
#define PAIR_SLOTS ((PairSlot *)0x50172f80UL)
enum { pair_limit = 8, caller_class_size = 32 * sizeof(void *) }; /* objc-internal.h */
_Static_assert(sizeof(ClassRO) == 72 && sizeof(Class) == 40 && sizeof(PairSlot) == 16, "pair_info ABI");
_Static_assert(offsetof(Pair, ro) == 32 && sizeof(Pair) == 176, "pair_checked ABI");
extern Class *lookup_class(const char *name); /* inspected image and provider classes only */
extern __attribute__((visibility("hidden"))) char empty_cache[];

static int arena_address(const void *p) { return (uintptr_t)p - ARENA < 4096; }

/* pair_region calls this during dispatch, with the IMP's arguments still in
 * registers. The loader already checked command sizes, nonoverlapping section
 * extents, segment membership, and zerofill contents before guest entry. */
static inline __attribute__((always_inline)) size_t data_span(const void *address, const char *name, size_t len, unsigned flags) {
    const uintptr_t main = UINT64_C(0x100000000);
    if ((uintptr_t)address - main >= 0x2000000) return 0;
    const char *p = (const char *)(main + 32);
    for (unsigned i = 0; i < ((const uint32_t *)main)[4]; ++i) {
        const struct segment_command64 *seg = (const void *)p;
        p += seg->size;
        if (seg->cmd != 0x19 || seg->initprot != 3 || (seg->flags & 16) ||
            !remaining_in((struct objc_image_range){seg->va, seg->vm_size}, address) ||
            !image_prefix(seg->name, "__DATA", sizeof "__DATA")) continue;
        const struct section64 *s = (const void *)(seg + 1);
        for (unsigned j = 0; j < seg->sections; ++j, ++s) {
            size_t span = remaining_in((struct objc_image_range){s->va, s->size}, address);
            if (span && s->flags == flags && image_prefix(s->name, name, len)) return span;
        }
    }
    return 0;
}

__attribute__((preserve_all, force_align_arg_pointer)) size_t pair_bss_bytes(const void *address) {
    return data_span(address, "__bss", sizeof "__bss", 1);
}

static const char *pair_name(Class *cls) {
    const ClassRO *ro = class_metadata(cls); /* verifies the exact slot and RO address */
    if (!arena_address(ro->name)) unsupported();
    return ro->name;
}

const char *guest_pair_name(Class *cls) {
    const char *name = pair_name(cls);
    if (length(name, readable(name)) >= 256) unsupported();
    return name;
}

static Class *find_pair(const char *name, size_t len, int pending) {
    for (unsigned i = 0; i < pair_limit; ++i) {
        uintptr_t key = atomic_load_explicit(&PAIR_SLOTS[i].key, memory_order_acquire);
        if (!key) break;
        if (!(key & 1) && !pending) continue;
        Class *cls = (Class *)(key & ~(uintptr_t)1);
        if (!arena_address(cls) && pair_bss_bytes(cls) < caller_class_size) unsupported();
        const char *stored = pair_name(cls);
        if (matches(stored, readable(stored), name, len)) return cls;
    }
    return NULL;
}

Class *guest_lookup_class(const char *name) {
    if (!name) return NULL;
    /* The static lookup accepts image/stack queries, not names in the arena. */
    size_t len = length(name, readable(name));
    if (len >= 256) unsupported();
    char local[256];
    if (arena_address(name) || ((uintptr_t)name >= 0x60010000 && (uintptr_t)name < 0x60011000) || libsystem_overflow_span(name)) {
        copy(local, name, len + 1);
        name = local;
    }
    Class *cls = lookup_class(name);
    return cls ? cls : find_pair(name, len, 0);
}

static int buffers_overlap(const void *a, const void *b) {
    uintptr_t x = (uintptr_t)a, y = (uintptr_t)b;
    return (x > y ? x - y : y - x) < caller_class_size;
}

/* A pair outlives its caller's stack frame and malloc runs can be freed.
 * Accept only empty, permanent cells in the main image's writable __bss. */
static int caller_buffer(Class *cls) {
    if (!cls || (uintptr_t)cls % sizeof(void *) || pair_bss_bytes(cls) < caller_class_size) return 0;
    for (size_t i = 0; i < caller_class_size; ++i) if (((unsigned char *)cls)[i]) return 0;
    return 1;
}

static const ClassRO *realize_locked(Class *cls, unsigned depth);

static Class *make_pair_locked(Class *parent, const char *name, size_t extra, Class *cls, Class *meta) {
    if (!name || extra > 4096) return NULL;
    size_t len = length(name, readable(name));
    if (!len || len >= 256) return NULL;
    char local[256];
    copy(local, name, len + 1);
    if (lookup_class(local) || find_pair(local, len, 1)) return NULL;
    unsigned i = 0;
    for (; i < pair_limit; ++i) {
        uintptr_t key = atomic_load_explicit(&PAIR_SLOTS[i].key, memory_order_relaxed);
        if (!key) break;
        Class *other = (Class *)(key & ~(uintptr_t)1), *other_meta = PAIR_SLOTS[i].pair->meta;
        if (cls && (buffers_overlap(cls, other) || buffers_overlap(cls, other_meta) ||
                    buffers_overlap(meta, other) || buffers_overlap(meta, other_meta))) return NULL;
    }
    if (i == pair_limit) return NULL;
    uint32_t start = 0, size = sizeof(void *), meta_size = sizeof(Class);
    uint32_t header_bytes = sizeof(Class);
    if (parent) {
        const ClassRO *ro = realize_locked(parent, 0);
        if (ro->flags & 1) return NULL;
        if (arena_address(parent) || pair_bss_bytes(parent)) {
            unsigned n = 0;
            while (n < i && atomic_load_explicit(&PAIR_SLOTS[n].key, memory_order_relaxed) != ((uintptr_t)parent | 1)) ++n;
            if (n == i) return NULL;
        } else require_registered(parent);
        size = start = ro->size;
        const ClassRO *meta_ro = class_metadata(parent->isa);
        if (!(meta_ro->flags & 1) || meta_ro->size < sizeof(Class)) unsupported();
        meta_size = meta_ro->size;
        const ClassRO *root_meta_ro = class_metadata(parent->isa->isa);
        if (!(root_meta_ro->flags & 1) || root_meta_ro->size < sizeof(Class)) unsupported();
        header_bytes = meta_size > root_meta_ro->size ? meta_size : root_meta_ro->size;
    }
    if (header_bytes > 4096) return NULL;
    if (cls && header_bytes > caller_class_size) return NULL;
    size_t stride = cls ? 0 : (((header_bytes + 7) & ~7u) + extra + 15) & ~(size_t)15;
    unsigned bytes = (unsigned)(sizeof(Pair) + 2 * stride + len + 1);
    Pair *pair = objc_arena_alloc(bytes);
    if (!pair) return NULL;
    for (unsigned j = 0; j < bytes; ++j) ((char *)pair)[j] = 0;
    char *block = (char *)(pair + 1);
    char *stored = block + 2 * stride;
    copy(stored, local, len + 1);
    ClassRO *ro = &pair->ro[0], *mr = &pair->ro[1];
    if (!cls) { cls = (void *)block; meta = (void *)(block + stride); }
    ro->flags = parent ? 0 : 2; ro->start = start; ro->size = size; ro->name = stored;
    mr->flags = ro->flags | 1; mr->start = mr->size = meta_size; mr->name = stored;
    cls->isa = pair->meta = meta; cls->parent = pair->parent = parent; cls->ro = ro;
    meta->isa = pair->meta_isa = parent ? parent->isa->isa : meta;
    meta->parent = pair->meta_parent = parent ? parent->isa : cls; meta->ro = mr;
    cls->cache[0] = meta->cache[0] = empty_cache;
    PAIR_SLOTS[i].pair = pair;
    atomic_store_explicit(&PAIR_SLOTS[i].key, (uintptr_t)cls, memory_order_release);
    return cls;
}

Class *guest_allocate_pair(Class *parent, const char *name, size_t extra) {
    unsigned char *lock = darwin_gcd2_acquire(DARWIN_METADATA_LOCK);
    Class *cls = make_pair_locked(parent, name, extra, NULL, NULL);
    darwin_gcd2_release(lock);
    return cls;
}

Class *guest_initialize_pair(Class *parent, const char *name, Class *cls, Class *meta) {
    unsigned char *lock = darwin_gcd2_acquire(DARWIN_METADATA_LOCK);
    Class *result = NULL;
    if (caller_buffer(cls) && caller_buffer(meta) && !buffers_overlap(cls, meta))
        result = make_pair_locked(parent, name, 0, cls, meta);
    darwin_gcd2_release(lock);
    return result;
}

void guest_register_pair(Class *cls) {
    if (!cls || ((uintptr_t)cls & 7)) unsupported();
    unsigned char *lock = darwin_gcd2_acquire(DARWIN_METADATA_LOCK);
    for (unsigned i = 0; i < pair_limit; ++i) {
        if (atomic_load_explicit(&PAIR_SLOTS[i].key, memory_order_relaxed) != (uintptr_t)cls) continue;
        class_metadata(cls);
        class_metadata(PAIR_SLOTS[i].pair->meta);
        atomic_store_explicit(&PAIR_SLOTS[i].key, (uintptr_t)cls | 1, memory_order_release);
        darwin_gcd2_release(lock);
        return;
    }
    unsupported();
}

int is_meta(void *cls) { return cls && (class_metadata(cls)->flags & 1); }

const char *ivar_layout(void *cls) {
    if (!cls) return NULL;
    const ClassRO *ro = class_metadata(cls);
    if ((ro->flags & 1) || !ro->layout) return NULL;
    length(ro->layout, image_bytes(ro->layout));
    return ro->layout;
}

static const IvarList *checked_ivars(const ClassRO *ro) {
    const IvarList *list = ro->ivars;
    if (list) {
        size_t span = image_bytes(list);
        if ((uintptr_t)list % 8 || span < sizeof(*list) || list->stride != sizeof(Ivar) ||
            list->count > (span - sizeof(*list)) / sizeof(Ivar)) unsupported();
    }
    return list;
}

/* A framework superclass can grow after the client was compiled. Clang's
 * generated accessors load the offset cells directly, so changing just the
 * allocation size or the reflection API would still overwrite base state. */
static const ClassRO *realize_locked(Class *cls, unsigned depth) {
    if (depth >= 64) unsupported();
    const ClassRO *ro = class_metadata(cls);
    if ((uintptr_t)cls < UINT64_C(0x100000000) || (ro->flags & 1) || !cls->parent) return ro;
    uint32_t inherited = realize_locked(cls->parent, depth + 1)->size;
    if (inherited <= ro->start) return ro;
    if ((ro->flags & 64) || ro->start < 8 || ro->size < ro->start ||
        data_span(cls, "__objc_data", sizeof "__objc_data", 0) < sizeof *cls ||
        data_span(ro, "__objc_const", sizeof "__objc_const", 0) < sizeof *ro) unsupported();
    size_t slide = ((size_t)inherited - ro->start + 7) & ~(size_t)7;
    if (slide + ro->size > INT32_MAX) unsupported();
    const IvarList *list = checked_ivars(ro);
    uint32_t end = ro->start;
    if (list) for (unsigned i = 0; i < list->count; ++i) {
        const Ivar *v = &list->rows[i];
        if ((uintptr_t)v->offset % 4 || data_span(v->offset, "__objc_ivar", sizeof "__objc_ivar", 0) < 4 ||
            (v->alignment > 3 && v->alignment != UINT32_MAX) || !v->size) unsupported();
        uint32_t off = *v->offset;
        unsigned align = v->alignment == UINT32_MAX ? 8 : 1u << v->alignment;
        if (off < end || off % align || off > ro->size || v->size > ro->size - off) unsupported();
        end = off + v->size;
    }
    if (list) for (unsigned i = 0; i < list->count; ++i) *list->rows[i].offset += slide;
    ClassRO *layout = (ClassRO *)ro;
    layout->size += slide;
    layout->start += slide;
    return ro;
}

static const ClassRO *instance_layout(Class *cls) {
    if ((uintptr_t)cls < UINT64_C(0x100000000)) return class_metadata(cls);
    unsigned char *lock = darwin_gcd2_acquire(DARWIN_METADATA_LOCK);
    const ClassRO *ro = realize_locked(cls, 0);
    darwin_gcd2_release(lock);
    return ro;
}

size_t instance_size(void *cls) {
    return cls ? ((size_t)instance_layout(cls)->size + 7) & ~(size_t)7 : 0;
}

const Ivar *ivar_lookup(void *cls, const char *name) {
    if (!cls || !name) return NULL;
    size_t len = length(name, readable(name));
    for (unsigned depth = 0; cls; cls = superclass(cls)) {
        if (++depth > 64) unsupported();
        const IvarList *list = checked_ivars(instance_layout(cls));
        if (!list) continue;
        for (unsigned i = 0; i < list->count; ++i) {
            const Ivar *v = &list->rows[i];
            if (v->name && matches(v->name, image_bytes(v->name), name, len)) return v;
        }
    }
    return NULL;
}

static const char *ivar_field(const Ivar *v, int type) {
    if (!v) return NULL;
    if ((uintptr_t)v % 8 || image_bytes(v) < sizeof(*v)) unsupported();
    const char *s = type ? v->type : v->name;
    if (s) length(s, image_bytes(s));
    return s;
}

const char *ivar_name(const Ivar *v) { return ivar_field(v, 0); }
const char *ivar_type(const Ivar *v) { return ivar_field(v, 1); }

ptrdiff_t ivar_offset(const Ivar *v) {
    if (!v) return 0;
    if ((uintptr_t)v % 8 || image_bytes(v) < sizeof(*v) || (uintptr_t)v->offset % 4 ||
        image_bytes(v->offset) < sizeof(*v->offset)) unsupported();
    return *v->offset;
}

extern void *msg_send(void *receiver, const char *selector);
/* The flat provider has no GOT; these selector bytes have local binding. */
extern __attribute__((visibility("hidden"))) const char class_retain_sel[], class_release_sel[];
extern void *instance_method(void *cls, const char *selector);
const char dealloc_sel[] = "dealloc";

/* The loader clears this private RW/NX page between synchronous activations.
 * Only root_alloc gives an aligned arena address a count; arena metadata,
 * framework singletons and interior pointers are never owned instances. */
typedef _Atomic(uint32_t) RootCount;
_Static_assert(sizeof(RootCount) == 4, "one u32 per aligned arena address");
#define ROOT_COUNTS ((RootCount *)0x50172000UL)
#define DISPOSING (UINT32_MAX - 2)
#define DESTROYING (UINT32_MAX - 1)
#define DISPOSED UINT32_MAX

static size_t instance_span(const void *p) {
    uintptr_t base = objc_instance_base(), off = (uintptr_t)p - base;
    unsigned size = objc_instance_bytes(base);
    return off >= 32 && off < size ? size - off : 0;
}

static RootCount *instance_counts(uintptr_t base) {
    return base == ARENA ? ROOT_COUNTS : (RootCount *)objc_instance_end();
}

static RootCount *root_count(void *self) {
    uintptr_t base = objc_instance_base(), off = (uintptr_t)self - base;
    if (off < 32 || off >= objc_instance_bytes(base) || off % 16) unsupported();
    return instance_counts(base) + off / 16;
}

void *root_alloc(void *cls) {
    if (arena_address(cls) || pair_bss_bytes(cls)) require_registered(cls);
    const ClassRO *ro = instance_layout(cls);
    if ((ro->flags & 1) || ro->size < sizeof(void *) || ro->size < ro->start) unsupported();
    uintptr_t base = objc_instance_base();
    void **self = arena_alloc(base, objc_instance_bytes(base), ro->size);
    if (!self) return NULL;
    RootCount *count = root_count(self);
    if (atomic_load_explicit(count, memory_order_relaxed)) unsupported();
    for (unsigned i = sizeof(*self); i < ro->size; ++i) ((char *)self)[i] = 0;
    *self = cls;
    atomic_store_explicit(count, 1, memory_order_release);
    return self;
}

void *root_retain(void *self) {
    RootCount *count = root_count(self);
    uint32_t old = atomic_load_explicit(count, memory_order_relaxed);
    do {
        if (!old || old >= DISPOSING - 1) unsupported();
    } while (!atomic_compare_exchange_weak_explicit(count, &old, old + 1,
                 memory_order_relaxed, memory_order_relaxed));
    return self;
}

static void weak_clear(void *self);

void root_release(void *self) {
    RootCount *count = root_count(self);
    uint32_t old = atomic_load_explicit(count, memory_order_relaxed);
    /* Claim finalization in the decrement itself, before calling guest code.
     * Acquire prior owners' releases; never expose a transient zero count. */
    do {
        if (!old || old >= DISPOSING) unsupported();
    } while (!atomic_compare_exchange_weak_explicit(count, &old, old == 1 ? DISPOSING : old - 1,
                 memory_order_acq_rel, memory_order_relaxed));
    if (old != 1) return;
    weak_clear(self);
    msg_send(self, dealloc_sel);
    if (atomic_load_explicit(count, memory_order_acquire) != DISPOSED) unsupported();
}

enum { method_lock = 0x101 }; /* method_writer_enter in the dispatch provider */
struct Destructor {
    const struct Method *method;
    void (*invoke)(void *, const char *);
};
extern struct Destructor direct_destructor(void *cls);
struct Constructor {
    const struct Method *method;
    void *(*invoke)(void *, const char *);
};
extern struct Constructor direct_constructor(void *cls);
extern size_t construction_span(void *storage);

extern Class *object_class(void *self);
signed char guest_is_kind(void *self, const char *cmd, Class *target) {
    (void)cmd;
    unsigned depth = 0;
    for (Class *cls = object_class(self); cls; cls = superclass(cls)) {
        if (++depth > 64) unsupported();
        if (cls == target) return 1;
    }
    return 0;
}

void *guest_indexed_ivars(void *self) {
    /* LP64 Intel Darwin uses the low bit for tagged objects. Neither nil nor
     * tagged values carry trailing storage. No allocation happens here. */
    if (!self || ((uintptr_t)self & 1)) return NULL;
    Class *isa = object_class(self);
    const ClassRO *ro = class_metadata(isa);
    size_t bytes;
    if (ro->flags & 1) {
        require_editable(self); /* validate the class itself, including pending pairs */
        bytes = sizeof(Class); /* untagged, non-Swift class_t */
    } else {
        require_registered(isa);
        bytes = ((size_t)ro->size + 7) & ~(size_t)7;
        if (ro->size < sizeof(void *) || ro->start > ro->size) unsupported();
        if (instance_span(self) || arena_address(self)) {
            uint32_t count = atomic_load_explicit(root_count(self), memory_order_acquire);
            if (!count || count >= DISPOSING || bytes > instance_span(self)) unsupported();
        } else if (construction_span(self) < bytes) unsupported();
    }
    return (char *)self + bytes;
}

void *guest_construct_instance(Class *cls, Class **storage) {
    if (!cls || !storage) return NULL;
    require_registered(cls);
    const ClassRO *ro = instance_layout(cls);
    if ((ro->flags & 1) || ro->size < sizeof(*storage) || ro->start > ro->size ||
        (uintptr_t)storage % sizeof(*storage)) unsupported();
    if (instance_span(storage) || arena_address(storage)) {
        /* arclite can supply an already allocated instance. Do not construct
         * over metadata or a framework object sharing the same arena. */
        uint32_t count = atomic_load_explicit(root_count(storage), memory_order_acquire);
        if (!count || count >= DISPOSING || *storage != cls) unsupported();
    } else if (construction_span(storage) < instance_size(cls)) unsupported();

    Class *chain[64];
    unsigned n = 0;
    for (Class *p = cls; p; p = superclass(p)) {
        if (n == 64) unsupported();
        chain[n++] = p;
    }
    *storage = cls;
    for (unsigned i = n; i--;) {
        unsigned char *lock = darwin_gcd2_acquire(method_lock);
        struct Constructor c = direct_constructor(chain[i]);
        darwin_gcd2_release(lock);
        if (!c.method) continue;
        if (!matches(c.method->types, readable(c.method->types), "@16@0:8", 7)) unsupported();
        if (c.invoke(storage, c.method->selector)) continue;
        /* Only ancestors completed. Unwind their own ivars in reverse order
         * and leave the caller's allocation alone. */
        while (++i < n) {
            lock = darwin_gcd2_acquire(method_lock);
            struct Destructor d = direct_destructor(chain[i]);
            darwin_gcd2_release(lock);
            if (!d.method) continue;
            if (!matches(d.method->types, readable(d.method->types), "v16@0:8", 7)) unsupported();
            d.invoke(storage, d.method->selector);
        }
        return NULL;
    }
    return storage;
}

void root_dealloc(void **self) {
    RootCount *count = root_count(self);
    uint32_t expected = DISPOSING;
    if (!atomic_compare_exchange_strong(count, &expected, DESTROYING)) unsupported();
    /* Releasing an ivar may recursively destroy another object on the same
     * 64 KiB guest stack. Reserve one step per actual destructor. */
    struct Step { void (*invoke)(void *, const char *); const char *selector; struct Step *next; };
    struct Step *first = NULL, **tail = &first;
    unsigned depth = 0;
    unsigned char *lock = darwin_gcd2_acquire(method_lock);
    for (void *cls = *self; cls; cls = superclass(cls)) {
        if (++depth > 64) unsupported();
        const ClassRO *ro = class_metadata(cls);
        struct Destructor d = direct_destructor(cls);
        if (!d.method && !(ro->flags & (4 | 256)) && !ro->layout && !ro->weak_layout) continue;
        /* Only compiler dtor-only classes. ARC releases strong/weak ivars;
         * -fobjc-weak under MRC also emits .cxx_destruct for its weak cells. */
        if ((ro->flags & (4 | 256)) != (4 | 256) || !d.method ||
            (!(ro->flags & ro_arc) && !((ro->flags & ro_weak_without_arc) && ro->weak_layout)) ||
            !matches(d.method->types, readable(d.method->types), "v16@0:8", 7)) unsupported();
        struct Step *step = __builtin_alloca(sizeof *step);
        *step = (struct Step){d.invoke, d.method->selector, NULL};
        *tail = step;
        tail = &step->next;
    }
    darwin_gcd2_release(lock);
    for (struct Step *step = first; step; step = step->next) step->invoke(self, step->selector);
    *self = NULL; /* ordinary sends now refuse the isa; never recycle the address */
    atomic_store_explicit(count, DISPOSED, memory_order_release);
}

/* Only clang's ownership entry points bridge Blocks and system queues. No ObjC class layout,
 * method dispatch, or additional reference count is inferred for these isa's. */
static int system_queue(void *value) {
    if ((uintptr_t)value - 0x50000000UL >= 4096 && (uintptr_t)value - 0x50173000UL >= 14 * 4096) return 0;
    if (!(*(const uint32_t *)0x4ffffff8 & 1)) return 0;
    if (value == libsystem_lookup("__dispatch_main_q", sizeof "__dispatch_main_q")) return 1;
    const void *(*get)(long, unsigned long) = libsystem_lookup("_dispatch_get_global_queue", sizeof "_dispatch_get_global_queue");
    return get && (value == get(0, 0) || value == get(2, 0));
}

extern const void *ownership_isa(void *object);
enum BlockKind { ordinary, stack_block, global_block, heap_block };
#define BLOCK_EXPORT(symbol) libsystem_lookup(symbol, sizeof(symbol))
static enum BlockKind block_kind(void *value) {
    if (!value) return ordinary;
    const void *isa = ownership_isa(value);
    if ((uintptr_t)isa - 0x50000000UL >= 4096 || !(*(const uint32_t *)0x4ffffff8 & 1)) return ordinary;
    if (isa == BLOCK_EXPORT("__NSConcreteMallocBlock")) return heap_block;
    if (isa == BLOCK_EXPORT("__NSConcreteGlobalBlock")) return global_block;
    if (isa == BLOCK_EXPORT("__NSConcreteStackBlock")) return stack_block;
    return ordinary;
}

static void *copy_block(void *value) {
    void *(*fn)(void *) = BLOCK_EXPORT("__Block_copy");
    if (!fn) unsupported();
    return fn(value);
}

void *arc_retain_block(void *value) {
    if (!value) return NULL;
    if (block_kind(value) == ordinary) unsupported();
    return copy_block(value);
}

void *arc_retain(void *value) {
    if (system_queue(value)) return value;
    switch (block_kind(value)) {
    case ordinary: return msg_send(value, class_retain_sel);
    case heap_block: return copy_block(value);
    default: return value; /* objc_retain, unlike objc_retainBlock, never promotes */
    }
}

void arc_release(void *value) {
    if (system_queue(value)) return;
    if (block_kind(value) == ordinary) { msg_send(value, class_release_sel); return; }
    void (*fn)(void *) = BLOCK_EXPORT("__Block_release");
    if (!fn) unsupported();
    fn(value);
}

void store_strong(void **location, void *value) {
    void *old = *location;
    if (old == value) return;
    arc_retain(value);
    *location = value;
    arc_release(old);
}

/* The first 1 KiB of the count page holds the 256 arena counts. The rest
 * belongs to this activation too; main and the GCD2 worker never share a stack. */
enum { POOL_DEPTH = 16, POOL_OBJECTS = 128, CHUNK_OBJECTS = 32, GRAPHICAL_POOL_LIMIT = 1024 };
typedef struct PoolChunk { struct PoolChunk *previous; void *objects[CHUNK_OBJECTS]; } PoolChunk;
typedef struct {
    uint32_t generation;
    uint16_t depth, used;
    struct { uint32_t token, start; } frames[POOL_DEPTH];
    PoolChunk *spill;
    void *objects[POOL_OBJECTS];
    void *unpooled_return;
} Pools;
_Static_assert(1024 + 2 * sizeof(Pools) <= 4096, "pools fit in the count page");
#define POOLS ((Pools *)(ROOT_COUNTS + 256))

/* Private OWR1 subscriptions, not __weak storage in arbitrary guest memory.
 * The center owns a token until its last snapshot drops it. Disposing objects
 * clear the target before -dealloc, but cannot recycle an outstanding token. */
typedef struct { void *object, *cls; size_t subscriptions; } Weak;
enum { weak_limit = 24 };
#define WEAK ((Weak *)(POOLS + 2))
_Static_assert(1024 + 2*sizeof(Pools) + weak_limit*sizeof(Weak) <= 3968, "weak table precedes pair slots");
_Static_assert(3968 + pair_limit*sizeof(PairSlot) == 4096, "pair slots end at page boundary");
extern void *effective_imp(void *, const char *);
#include "darwin-objc-weak-storage.inc"

static void weak_clear(void *self) {
    unsigned char *lock = darwin_gcd2_acquire(method_lock);
    weak_storage_clear(self);
    for (unsigned i = 0; i < weak_limit; ++i) if (WEAK[i].object == self) {
        WEAK[i].object = NULL;
        WEAK[i].cls = NULL;
    }
    darwin_gcd2_release(lock);
}

/* Called under the method-writer lock before installing an override. A
 * subscribed root cannot switch ownership protocols under a retained load. */
__attribute__((force_align_arg_pointer)) void weak_check_edit(void *owner, void *method, const char *sel) {
    if (method) sel = *(const char **)method;
    weak_storage_check_edit(owner, method, sel);
    if (!matches(sel, readable(sel), "retain", 6) && !matches(sel, readable(sel), "release", 7)) return;
    for (unsigned i = 0; i < weak_limit; ++i) if (WEAK[i].cls) {
        weak_check_class_edit(WEAK[i].cls, owner, method, sel);
    }
}

observer_call root_observe;
void *root_observe(enum observer_op op, const void *input) {
    void *arg = (void *)input;
    unsigned char *lock = darwin_gcd2_acquire(method_lock);
    Weak *w = NULL;
    void *result = NULL;
    if (op == OBS_REGISTER) {
        /* Registration receives a live reference from its caller. Class
         * objects are immortal; other custom ownership protocols cannot be
         * upgraded via the root count and must not create a weak token. */
        void *cls = *(void **)arg;
        if (is_meta(cls)) {
            require_registered(arg);
        } else {
            weak_require_live_root(arg);
            for (unsigned i = 0; i < weak_limit; ++i) {
                if (WEAK[i].object == arg) { w = &WEAK[i]; break; }
                if (!w && !WEAK[i].subscriptions) w = &WEAK[i];
            }
            if (!w || w->subscriptions == SIZE_MAX) unsupported();
            w->object = arg; w->cls = cls; ++w->subscriptions;
            result = w;
        }
    } else {
        uintptr_t off = (uintptr_t)arg - (uintptr_t)WEAK;
        if (off >= weak_limit*sizeof(Weak) || off % sizeof(Weak)) unsupported();
        w = arg;
        if (!w->subscriptions) unsupported();
        if (op == OBS_LOAD_RETAINED && w->object) {
            result = weak_try_retain(w->object);
        } else if (op == OBS_FORGET) {
            if (!--w->subscriptions) *w = (Weak){0};
        } else if (op == OBS_LIVE) {
            result = w->object ? w : NULL; /* liveness hint; not an object borrow */
        } else if (op != OBS_LOAD_RETAINED) unsupported();
    }
    darwin_gcd2_release(lock);
    return result;
}

static Pools *context_pools(void) {
    int i = libsystem_context();
    if (i < 0 || i > 1) unsupported();
    return &POOLS[i];
}

static unsigned pool_limit(void) { return libsystem_has_ghp() ? GRAPHICAL_POOL_LIMIT : POOL_OBJECTS; }

void *pool_push(void) {
    Pools *p = context_pools();
    if (p->depth >= POOL_DEPTH || p->used > pool_limit() || p->generation >= UINT32_MAX / 2) unsupported();
    uint32_t token = (++p->generation << 1) | (p != POOLS);
    p->frames[p->depth].token = token;
    p->frames[p->depth++].start = p->used;
    return (void *)(uintptr_t)token;
}

static void pool_add(Pools *p, void *object) {
    if (!p->depth || p->depth > POOL_DEPTH) unsupported();
    unsigned i = p->used;
    if (i < POOL_OBJECTS) p->objects[i] = object;
    else {
        if (i >= pool_limit()) unsupported();
        unsigned slot = (i - POOL_OBJECTS) % CHUNK_OBJECTS;
        if (!slot) {
            void *(*allocate)(size_t) = libsystem_lookup("_malloc", sizeof "_malloc");
            if (!allocate || !libsystem_lookup("_free", sizeof "_free")) unsupported();
            PoolChunk *chunk = allocate(sizeof *chunk);
            if (!chunk) unsupported();
            chunk->previous = p->spill;
            p->spill = chunk;
        }
        p->spill->objects[slot] = object;
    }
    ++p->used;
}

void *root_autorelease(void **self) {
    if (!is_meta(*self)) pool_add(context_pools(), self);
    return self;
}

void *arc_autorelease(void *value) {
    if (system_queue(value)) return value;
    switch (block_kind(value)) {
    case ordinary: return msg_send(value, "autorelease");
    case heap_block: pool_add(context_pools(), value); break;
    default: break;
    }
    return value;
}

/* Take a provider's owned return. An explicit pool drains it normally;
 * without one the caller drops the previous borrow after replacement. */
void *pool_defer_owned(void *object) {
    Pools *p = context_pools();
    if (!p->depth) {
        void *previous = p->unpooled_return;
        p->unpooled_return = object;
        return previous;
    }
    if (object) pool_add(p, object);
    return NULL;
}

void pool_pop(void *token) {
    Pools *p = context_pools();
    unsigned depth = p->depth;
    if (!token || !depth || depth > POOL_DEPTH || p->frames[depth - 1].token != (uintptr_t)token) unsupported();
    unsigned start = p->frames[depth - 1].start;
    p->frames[depth - 1].token = 0; /* a release callback cannot recursively pop this frame */
    unsigned limit = pool_limit();
    for (unsigned drained = 0; ; ++drained) {
        if (p->depth != depth || p->used < start || p->used > limit) unsupported();
        if (p->used == start) break;
        if (drained >= limit) unsupported();
        unsigned i = --p->used;
        void *object;
        if (i < POOL_OBJECTS) object = p->objects[i];
        else {
            unsigned slot = (i - POOL_OBJECTS) % CHUNK_OBJECTS;
            PoolChunk *chunk = p->spill;
            object = chunk->objects[slot];
            if (!slot) {
                p->spill = chunk->previous; /* a release IMP may enqueue another object */
                ((void (*)(void *))libsystem_lookup("_free", sizeof "_free"))(chunk);
            }
        }
        arc_release(object);
    }
    --p->depth;
}

/* ObjC2 ownership maps encode runs of pointer words, starting at the
 * declaring class's aligned instanceStart, not the start of the receiver. */
static int layout_scans(const char *layout, size_t word, size_t words) {
    if (!layout) return 0;
    size_t n = length(layout, image_bytes(layout)), cursor = 0;
    int scanned = 0;
    for (size_t i = 0; i < n; ++i) {
        unsigned byte = (unsigned char)layout[i];
        cursor += byte >> 4;
        size_t end = cursor + (byte & 15);
        if (end > words) unsupported();
        if (cursor <= word && word < end) scanned = 1;
        cursor = end;
    }
    return scanned;
}

enum IvarOwnership { ivar_unretained, ivar_strong, ivar_weak };
typedef struct { void **cell; enum IvarOwnership ownership; } IvarAccess;

static IvarAccess object_ivar(void *self, const Ivar *v) {
    if (!self || !v || ((uintptr_t)self & 1)) return (IvarAccess){0};
    uint32_t count = atomic_load_explicit(root_count(self), memory_order_acquire);
    if (!count || count >= DISPOSING) unsupported();
    Class *cls = object_class(self);
    size_t limit = instance_span(self);
    for (unsigned depth = 0; cls; cls = superclass(cls)) {
        if (++depth > 64) unsupported();
        require_registered(cls);
        const ClassRO *ro = class_metadata(cls);
        if ((ro->flags & (1 | 64)) || ro->size > limit || ro->start > ro->size) unsupported();
        limit = ro->start;
        const IvarList *list = checked_ivars(ro);
        if (!list) continue;
        uintptr_t delta = (uintptr_t)v - (uintptr_t)list->rows;
        if (delta % sizeof(*v) || delta / sizeof(*v) >= list->count) continue;

        /* Only realized, non-overlapping object slots, never isa. */
        Class *parent = superclass(cls);
        if (parent && class_metadata(parent)->size > ro->start) unsupported();
        size_t start = ((size_t)ro->start + 7) & ~(size_t)7;
        size_t off = (size_t)ivar_offset(v);
        if (v->size != sizeof(void *) || (v->alignment != 3 && v->alignment != UINT32_MAX) ||
            off % 8 || off < 8 || off < start || off > ro->size || ro->size - off < 8) unsupported();
        size_t n = length(v->type, image_bytes(v->type));
        if (!(n == 1 && (*v->type == '@' || *v->type == '#')) &&
            !(n == 2 && *v->type == '@' && v->type[1] == '?') &&
            !(n > 3 && *v->type == '@' && v->type[1] == '"' && v->type[n-1] == '"')) unsupported();
        IvarAccess access = {(void **)((char *)self + off), ivar_unretained};
        if (ro->flags & (ro_arc | ro_weak_without_arc)) {
            size_t word = (off - start) / 8, words = (ro->size - start) / 8;
            int strong = layout_scans(ro->layout, word, words);
            int weak = layout_scans(ro->weak_layout, word, words);
            if (strong && weak) unsupported();
            access.ownership = strong ? ivar_strong : weak ? ivar_weak : ivar_unretained;
        }
        return access;
    }
    unsupported(); /* a descriptor from another class is not an offset */
}

void *guest_get_ivar(void *self, const Ivar *ivar) {
    IvarAccess a = object_ivar(self, ivar);
    if (!a.cell) return NULL;
    return a.ownership == ivar_weak ? arc_autorelease(guest_load_weak_retained(a.cell)) : *a.cell;
}

void guest_set_ivar(void *self, const Ivar *ivar, void *value) {
    IvarAccess a = object_ivar(self, ivar);
    if (!a.cell) return;
    switch (a.ownership) {
    case ivar_weak: guest_store_weak(a.cell, value); break;
    case ivar_strong: store_strong(a.cell, value); break;
    case ivar_unretained: *a.cell = value; break;
    }
}

#include "darwin-objc-accessors.inc"

#include "darwin-compiled-selector.h"

const char *guest_sel_get_uid(const char *name) {
    if (!name) return NULL;
    size_t span = readable(name);
    size_t n = length(name, span < 256 ? span : 256);
    if (!n) unsupported();
    const char *sel = compiled_selector(name, n);
    if (!sel) unsupported();
    return sel;
}
