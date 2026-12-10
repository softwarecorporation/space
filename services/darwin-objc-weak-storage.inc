/* Included after OWR1's Weak table and effective_imp declaration. All access
 * to these referrers, including final clearing, holds the method-writer lock.
 * Unlike an observer token, each referrer names an actual guest pointer cell. */
#include "darwin-macho64.h"

typedef struct Referrer {
    struct Referrer *next;
    void **location;
    void *object;
} Referrer;
#define REFERRERS ((Referrer **)(WEAK + weak_limit))
_Static_assert(1024 + 2*sizeof(Pools) + weak_limit*sizeof(Weak) + sizeof(Referrer *) <= 3968,
               "weak storage head precedes the first class pair");

/* Fresh records are prepended; reusing a vacant one never changes the list.
 * Reject broken links rather than cycling under the method-writer lock. */
static Referrer *weak_record_after(Referrer *r) {
    Referrer *next = r ? r->next : *REFERRERS;
    uintptr_t end = r ? (uintptr_t)r : ARENA + 4096, addr = (uintptr_t)next;
    if (next && (addr < ARENA + 32 || addr % 16 || addr > end - sizeof *next)) unsupported();
    return next;
}

/* A zeroed global or ivar is a valid initial weak cell. Exclude loader and
 * runtime metadata even when it happens to live on a writable guest page. */
static int weak_name(const char field[16], const char *name) {
    for (unsigned i = 0; i < 16 && field[i] == name[i]; ++i) if (!name[i]) return 1;
    return 0;
}

static int weak_data_cell(uintptr_t loc, uintptr_t header, uintptr_t slide) {
    const char *p = (const char *)(header + 32);
    for (unsigned i = 0; i < ((const uint32_t *)header)[4]; ++i) {
        const struct segment_command64 *seg = (const void *)p;
        p += seg->size;
        if (seg->cmd != 0x19 || seg->initprot != 3 || (seg->flags & 16) || !weak_name(seg->name, "__DATA")) continue;
        const struct section64 *s = (const void *)(seg + 1);
        for (unsigned j = 0; j < seg->sections; ++j, ++s) {
            uintptr_t off = loc - (slide + s->va);
            if (off >= s->size || s->size - off < sizeof(void *)) continue;
            return weak_name(s->name, "__data") || weak_name(s->name, "__bss") || weak_name(s->name, "__common");
        }
    }
    return 0;
}

static void weak_require_cell(void **location) {
    uintptr_t p = (uintptr_t)location;
    if (p % sizeof(void *)) unsupported();
    if (p >= 0x60000000 && p < 0x6000fc00) return; /* below argc/argv and private main slots */
    if (p >= 0x61000000 && p < 0x61010000 && ((uintptr_t)__builtin_frame_address(0) >> 16) == 0x6100) return;
    if (instance_span(location)) {
        uintptr_t base = objc_instance_base();
        for (unsigned i = (p - base)/16; i >= 2; --i) {
            uintptr_t owner = base + 16*i, off = p - owner;
            uint32_t n = atomic_load_explicit(instance_counts(base) + i, memory_order_acquire);
            if (!n) continue;
            if (n != DISPOSED && off >= sizeof(void *) &&
                off + sizeof(void *) <= class_metadata(*(void **)owner)->size) return;
            break;
        }
    } else {
        uintptr_t framework = *(const uint32_t *)0x4fffffec;
        if (weak_data_cell(p, UINT64_C(0x100000000), 0) ||
            (framework && weak_data_cell(p, framework, framework))) return;
    }
    unsupported();
}

static int weak_hook_selector(const char *sel) {
    return matches(sel, readable(sel), "allowsWeakReference", 19) ||
           matches(sel, readable(sel), "retainWeakReference", 19);
}

static void weak_check_class_edit(void *cls, void *owner, void *method, const char *sel) {
    if (method) {
        if (instance_method(cls, sel) == method) unsupported();
    } else {
        unsigned depth = 0;
        for (; cls; cls = superclass(cls)) if (cls == owner || ++depth > 64) unsupported();
    }
}

static void weak_storage_check_edit(void *owner, void *method, const char *sel) {
    if (!weak_hook_selector(sel) && !matches(sel, readable(sel), "retain", 6) &&
        !matches(sel, readable(sel), "release", 7)) return;
    for (Referrer *r = weak_record_after(NULL); r; r = weak_record_after(r))
        if (r->object) weak_check_class_edit(*(void **)r->object, owner, method, sel);
}

static void weak_storage_clear(void *object) {
    for (Referrer *r = weak_record_after(NULL); r; r = weak_record_after(r)) if (r->object == object) {
        if (*r->location != object) unsupported();
        *r->location = NULL;
        r->location = NULL;
        r->object = NULL;
    }
}

static Referrer *weak_referrer(void **location, Referrer **vacant) {
    if (!location) unsupported();
    for (Referrer *r = weak_record_after(NULL); r; r = weak_record_after(r)) {
        if (r->location == location) return r;
        if (!r->location && vacant) *vacant = r;
    }
    weak_require_cell(location);
    return NULL;
}

static void weak_require_live_root(void *object) {
    uint32_t n = atomic_load_explicit(root_count(object), memory_order_acquire);
    if (!n || n >= DISPOSING || effective_imp(object, class_retain_sel) != root_retain ||
        effective_imp(object, class_release_sel) != root_release) unsupported();
}

static void *weak_assign(void **location, void *value, int initializing) {
    unsigned char *lock = darwin_gcd2_acquire(method_lock);
    Referrer *vacant = NULL, *r = weak_referrer(location, &vacant);
    /* init takes uninitialized memory: do not read it. A store/destroy may
     * start with zero, but never silently adopt an unregistered raw pointer. */
    if (initializing ? r != NULL : *location != (r ? r->object : NULL)) unsupported();
    if (value) {
        weak_require_live_root(value);
        if (instance_method(*(void **)value, "allowsWeakReference") ||
            instance_method(*(void **)value, "retainWeakReference")) unsupported();
        if (!r) r = vacant;
        if (!r) {
            r = objc_arena_alloc(sizeof *r);
            if (!r) unsupported();
            r->next = *REFERRERS;
            *REFERRERS = r;
        }
        r->location = location;
        r->object = value;
    } else if (r) {
        r->location = NULL;
        r->object = NULL;
    }
    *location = value;
    darwin_gcd2_release(lock);
    return value;
}

void *guest_init_weak(void **location, void *value) { return weak_assign(location, value, 1); }
void *guest_store_weak(void **location, void *value) { return weak_assign(location, value, 0); }
void guest_destroy_weak(void **location) { weak_assign(location, NULL, 0); }

/* Shared with OWR1 loads: either win a real +1 before the final release CAS,
 * or observe disposal and return nil. No messaging while holding the lock. */
static void *weak_try_retain(void *object) {
    RootCount *count = root_count(object);
    uint32_t old = atomic_load_explicit(count, memory_order_relaxed);
    while (old && old < DISPOSING) {
        if (old == DISPOSING - 1) unsupported();
        if (atomic_compare_exchange_weak_explicit(count, &old, old + 1,
                memory_order_acquire, memory_order_relaxed)) return object;
    }
    return NULL;
}

void *guest_load_weak_retained(void **location) {
    unsigned char *lock = darwin_gcd2_acquire(method_lock);
    Referrer *r = weak_referrer(location, NULL);
    if (*location != (r ? r->object : NULL)) unsupported();
    void *value = r ? weak_try_retain(r->object) : NULL;
    darwin_gcd2_release(lock);
    return value;
}
