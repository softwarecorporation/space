/* Runtime metadata belongs to the guest. Adding it never installs an IMP. */
#include "darwin-libsystem-lookup.h"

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
extern void require_registered(void *cls);
extern void *superclass(void *cls), *objc_arena_alloc(unsigned bytes);
extern const List *property_base_list(void *cls), *property_category_list(void *cls);
extern size_t image_bytes(const void *ptr);

#define HEAD (*(Record **)0x6000fd30UL)
#define ARENA 0x50005000UL

static size_t readable(const void *ptr) {
    uintptr_t p = (uintptr_t)ptr;
    if (p >= ARENA + 32 && p < ARENA + 4096) return ARENA + 4096 - p;
    /* Caller-owned attributes can be in the launch stack or libSystem heap. */
    if (p >= 0x60000000 && p < 0x60011000) return 0x60011000 - p;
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
    require_registered(cls);
    for (unsigned depth = 0; cls; cls = superclass(cls)) {
        if (++depth > 64) unsupported();
        uintptr_t ceiling = ARENA + 4096;
        for (Record *r = HEAD; r; r = r->previous) {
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

int guest_add_property(void *cls, const char *name, const Attribute *attrs, unsigned count) {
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
    r->previous = HEAD;
    HEAD = r;
    return 1;
}

static const char *field(const Property *p, int attrs) {
    if (!p) return NULL;
    if ((uintptr_t)p % 8 || readable(p) < sizeof(*p)) unsupported();
    const char *s = attrs ? p->attributes : p->name;
    length(s, readable(s));
    return s;
}

const char *guest_property_name(const Property *p) { return field(p, 0); }
const char *guest_property_attrs(const Property *p) { return field(p, 1); }

typedef struct Protocol Protocol;
typedef struct { uintptr_t count; Protocol *items[]; } ProtocolList;
struct Protocol { void *isa; const char *name; const ProtocolList *parents; };
typedef struct Adoption {
    struct Adoption *previous;
    void *cls;
    Protocol *protocol;
} Adoption;
#define ADOPTIONS (*(Adoption **)0x6000fd38UL)
extern const ProtocolList *protocol_base_list(void *cls);
extern const char *protocol_name(Protocol *p); /* checks identity in __objc_protolist */

static unsigned protocol_count(const ProtocolList *list) {
    if (!list) return 0;
    size_t bytes = image_bytes(list);
    if ((uintptr_t)list % 8 || bytes < sizeof(*list) || list->count > 256 ||
        list->count > (bytes - sizeof(*list)) / sizeof(Protocol *)) unsupported();
    return (unsigned)list->count;
}

/* Both C class APIs inspect only this class. A protocol's parents contribute
 * conformance, but neither they nor the superclass appear in the copied list. */
static unsigned direct_protocols(void *cls, Protocol **items) {
    require_registered(cls);
    unsigned n = 0;
    uintptr_t ceiling = ARENA + 4096;
    for (Adoption *a = ADOPTIONS; a; a = a->previous) {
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
        protocol_name(items[i]);
    }
    return n;
}

static int conforms(Protocol **items, unsigned count, Protocol *target) {
    protocol_name(target);
    /* The same protocol may be reachable through more than one parent. */
    for (unsigned i = 0; i < count; ++i) {
        if (items[i] == target) return 1;
        const ProtocolList *list = items[i]->parents;
        unsigned parents = protocol_count(list);
        for (unsigned j = 0; j < parents; ++j) {
            Protocol *p = list->items[j];
            unsigned k = 0;
            while (k < count && items[k] != p) ++k;
            if (k != count) continue;
            if (!p || count == 256) unsupported();
            protocol_name(p);
            items[count++] = p;
        }
    }
    return 0;
}

int guest_conforms(void *cls, Protocol *p) {
    Protocol *items[256];
    return cls && p && conforms(items, direct_protocols(cls, items), p);
}

int guest_add_protocol(void *cls, Protocol *p) {
    if (!cls || !p) return 0;
    Protocol *items[256];
    unsigned n = direct_protocols(cls, items);
    if (n == 256 || conforms(items, n, p)) return 0;
    Adoption *a = objc_arena_alloc(sizeof(*a));
    if (!a) return 0;
    *a = (Adoption){ ADOPTIONS, cls, p };
    ADOPTIONS = a;
    return 1;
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
