/* Compiler accessors, not class_getProperty reflection. The object allocator
 * owns the count and extent; the compiler owns the ivar and its destruction. */
static void **property_cell(void **self, ptrdiff_t offset) {
    uint32_t count = atomic_load_explicit(root_count(self), memory_order_acquire);
    if (!count || count == DISPOSED) unsupported();
    const ClassRO *ro = class_metadata(*self);
    if ((ro->flags & 1) || ro->size < sizeof(void *) || ro->size > instance_span(self)) unsupported();
    if (!offset) return self; /* objc4's object_getClass special case */
    if (offset < (ptrdiff_t)sizeof(void *) || offset % sizeof(void *) ||
        (size_t)offset > ro->size || ro->size - (size_t)offset < sizeof(void *)) unsupported();
    unsigned depth = 0;
    for (void *cls = *self; cls; cls = superclass(cls)) {
        if (++depth > 64) unsupported();
        const IvarList *list = checked_ivars(class_metadata(cls));
        if (!list) continue;
        for (unsigned i = 0; i < list->count; ++i) {
            const Ivar *v = &list->rows[i];
            if (ivar_offset(v) != offset) continue;
            if (v->size != sizeof(void *) || !image_bytes(v->type) || *v->type != '@') unsupported();
            return (void **)((char *)self + offset);
        }
    }
    unsupported();
}

void *guest_property_load(void **self, const char *cmd, ptrdiff_t offset, signed char atomic) {
    (void)cmd;
    if (!self && !offset) return NULL; /* object_getClass(nil) */
    void **cell = property_cell(self, offset);
    if (!offset || !atomic) return *cell;

    /* This lock is shared with atomic setters and ownership method writers.
     * Do not dispatch guest retain/dealloc/copy callbacks while holding it. */
    unsigned char *lock = darwin_gcd2_acquire(method_lock);
    void *value = *cell;
    if (value) {
        weak_require_live_root(value);
        if (effective_imp(value, "autorelease") != root_autorelease) unsupported();
        root_retain(value);
    }
    darwin_gcd2_release(lock);
    /* Same unoptimized +0 return as objc_autoreleaseReturnValue: a caller
     * may retain the result, independently of the producing context's pool. */
    return value ? root_autorelease(value) : NULL;
}

static void *property_copy(void *value, const char *selector) {
    unsigned char *lock = darwin_gcd2_acquire(method_lock);
    weak_require_live_root(value);
    const struct Method *m = instance_method(*(void **)value, selector);
    if (!m) unsupported();
    size_t span = readable(m->types);
    static const char zone[] = "@24@0:8^{_NSZone=}16", pointer[] = "@24@0:8^v16";
    if (!matches(m->types, span, zone, sizeof(zone) - 1) &&
        !matches(m->types, span, pointer, sizeof(pointer) - 1)) unsupported();
    void *(*invoke)(void *, const char *, void *) = effective_imp(value, selector);
    const char *cmd = m->selector;
    darwin_gcd2_release(lock);
    return invoke(value, cmd, NULL);
}

void guest_property_store(void **self, const char *cmd, ptrdiff_t offset, void *value,
                          signed char atomic, signed char copying) {
    (void)cmd;
    if (!offset) unsupported(); /* changing isa is not supported by this runtime */
    void **cell = property_cell(self, offset);
    if (copying && value) value = property_copy(value, copying == 2 ? "mutableCopyWithZone:" : "copyWithZone:");

    unsigned char *lock = atomic ? darwin_gcd2_acquire(method_lock) : NULL;
    void *old = *cell;
    if (value) weak_require_live_root(value);
    if (!copying && value == old) {
        darwin_gcd2_release(lock);
        return;
    }
    if (old) weak_require_live_root(old);
    if (!copying && value) root_retain(value);
    *cell = value; /* copy-family returns already own +1, even on an identity copy */
    darwin_gcd2_release(lock);
    if (old) root_release(old);
}

void guest_property_store_nonatomic_copy(void **self, const char *cmd, void *value, ptrdiff_t offset) {
    guest_property_store(self, cmd, offset, value, 0, 1);
}

void guest_property_store_atomic(void **self, const char *cmd, void *value, ptrdiff_t offset) {
    guest_property_store(self, cmd, offset, value, 1, 0);
}

void guest_property_store_atomic_copy(void **self, const char *cmd, void *value, ptrdiff_t offset) {
    guest_property_store(self, cmd, offset, value, 1, 1);
}
