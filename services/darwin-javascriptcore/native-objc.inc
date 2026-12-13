/* Only the guest's mapped, file-backed ObjC2 metadata describes an export.
 * The loader validated both Mach command tables before starting this image. */
static size_t image_extent(const void *ptr, unsigned prot) {
    uintptr_t headers[] = {0x100000000UL, *(const uint32_t *)0x4fffffec};
    for (unsigned i = 0; i < 2 && headers[i]; ++i) {
        uintptr_t h = headers[i];
        const char *cmd = (const char *)h + 32;
        for (unsigned j = *(const uint32_t *)(h + 16); j; --j) {
            const struct segment_command64 *seg = (const void *)cmd;
            cmd += seg->size;
            if (seg->cmd != 0x19 || (seg->initprot & prot) != prot) continue;
            uintptr_t off = (uintptr_t)ptr - seg->va - (i ? h : 0);
            if (off < seg->file_size) return seg->file_size - off;
        }
    }
    return 0;
}

static bool record(const void *p, size_t bytes) { return !((uintptr_t)p & 7) && image_extent(p, 1) >= bytes; }
static bool image_name(const char *s) {
    size_t span = image_extent(s, 1);
    for (unsigned i = 0; i < 256 && i < span; ++i) if (!s[i]) return i != 0;
    return false;
}
static bool equal(const char *s, const char *literal) {
    size_t n = strlen(literal);
    return strlen(s) == n && !memcmp(s, literal, n);
}

typedef struct { const char *sel, *types; void *imp; } Declaration;
typedef struct { uint32_t stride, count; Declaration rows[]; } Declarations;
typedef struct Protocol Protocol;
typedef struct { size_t count; Protocol *items[]; } ProtocolList;
struct Protocol {
    void *isa; const char *name; ProtocolList *parents; Declarations *methods[4];
    void *properties; uint32_t size, flags; const char **extended;
};

static bool list_ok(ProtocolList *l) {
    return record(l, 8) && l->count <= 64 && record(l, 8 + 8*l->count);
}

static bool directly_exports(Protocol *p) {
    if (!p->parents || !list_ok(p->parents)) return false;
    for (unsigned i = 0; i < p->parents->count; ++i) {
        Protocol *parent = p->parents->items[i];
        if (record(parent, 72) && image_name(parent->name) && equal(parent->name, "JSExport")) return true;
    }
    return false;
}

static bool take(const char **p, const char *token) {
    for (const char *s = token, *q = *p; *s; ++s, ++q) if (*s != *q) return false;
    *p += strlen(token);
    while (**p >= '0' && **p <= '9') ++*p;
    return true;
}

static bool method_shape(const char *ext, const char *impl, NativeMethod *m) {
    if (take(&ext, "v") && take(&impl, "v")) m->result = T_VOID;
    else if (take(&ext, "@\"JSValue\"") && take(&impl, "@")) m->result = T_VALUE;
    else return false;
    if (!take(&ext, "@") || !take(&ext, ":") || !take(&impl, "@") || !take(&impl, ":")) return false;
    while (*ext && m->argc < 2) {
        enum NativeType t;
        if (take(&ext, "@\"JSValue\"")) t = T_VALUE;
        else if (take(&ext, "@\"NSString\"")) t = T_STRING;
        else return false;
        /* A typedef'd NSString * can be encoded as a pointer to the opaque
         * NSString struct at the implementation, not in the protocol. */
        if (!take(&impl, "@") && !(t == T_STRING && take(&impl, "^{NSString=#}"))) return false;
        m->arg[m->argc++] = t;
    }
    return !*ext && !*impl;
}

static bool export_protocols(void *cls, NativeInput *in) {
    typedef struct { void *isa, *super, *cache[2]; uintptr_t data; } Class;
    const char *(*types)(void *, const char *) = (void *)0x50003fe0;
    if (!(*(const uint32_t *)0x50003ffc & 128)) return false;
    bool found = false;
    Class *c = cls;
    for (unsigned depth = 0; record(c, sizeof(*c)); c = c->super) {
        if (++depth > 32) return false;
        const char *ro = (const char *)(c->data & ~(uintptr_t)7);
        if (!record(ro, 72)) return false;
        ProtocolList *l = *(ProtocolList *const *)(ro + 40);
        if (!l) continue;
        if (!list_ok(l)) return false;
        for (unsigned i = 0; i < l->count; ++i) {
            Protocol *p = l->items[i];
            if (!record(p, 72)) return false;
            if (!directly_exports(p)) continue;
            found = true;
            Declarations *d = p->methods[0];
            if (!d) continue;
            if (p->size < sizeof(*p) || !record(p, sizeof(*p)) || !record(d, 8) ||
                d->stride != sizeof(Declaration) || d->count > HOST_METHODS-in->count ||
                !record(d, 8 + sizeof(Declaration)*d->count) || !record(p->extended, 8*d->count)) return false;
            for (unsigned j = 0; j < d->count; ++j) {
                const char *sel = d->rows[j].sel;
                if (d->rows[j].imp || !image_name(sel) || !image_name(p->extended[j])) return false;
                const char *impl = types(cls, sel);
                NativeMethod *m = &in->methods[in->count++];
                m->selector = sel;
                if (!impl || !method_shape(p->extended[j], impl, m)) return false;
            }
        }
    }
    return found;
}

static bool block_shape(Handler *b, NativeMethod *m) {
    if (!(b->flags & (1u << 30)) || !image_extent((void *)b->invoke, 5)) return false;
    unsigned idx = 2 + ((b->flags & (1u << 25)) ? 2 : 0);
    if (!record(b->descriptor, 8*(idx+1))) return false;
    const char *p = ((const char *const *)b->descriptor)[idx];
    if (!image_name(p)) return false;
    if (take(&p, "d")) m->result = T_DOUBLE;
    else if (take(&p, "c") || take(&p, "B")) m->result = T_BOOL;
    else return false;
    if (!take(&p, "@?")) return false;
    while (m->argc < 2 && take(&p, "{CGRect={CGPoint=dd}{CGSize=dd}}")) m->arg[m->argc++] = T_RECT;
    return !*p && m->argc == (m->result == T_DOUBLE ? 1 : 2);
}

static bool text_bytes(void *str, char *out, size_t size, size_t *len) {
    if (!str) return false;
    *len = SEND(size_t, unsigned long)(str, sel_length, 4);
    return *len < size && SEND(signed char, char *, size_t, unsigned long)(str, sel_copy, out, size, 4);
}
static const char *string_key(void *key, char buf[256]) {
    if (!key || !(*(const uint32_t *)0x50003ffc & 128)) return NULL;
    void *cls = *(void **)key;
    if (cls == SYSTEM("__NSConcreteStackBlock") || cls == SYSTEM("__NSConcreteGlobalBlock") ||
        cls == SYSTEM("__NSConcreteMallocBlock")) return NULL;
    const char *(*types)(void *, const char *) = (void *)0x50003fe0;
    if (!types(cls, sel_length) || !types(cls, sel_copy)) return NULL;
    size_t n;
    return text_bytes(key, buf, 256, &n) && strlen(buf) == n ? buf : NULL;
}

void *native_wrap(void *owner, void *handle) { return wrap(owner, handle); }
static NativeFrame *frames[2];
static NativeFrame **current_frame(void) {
    return &frames[darwin_worker_address((uintptr_t)__builtin_frame_address(0))];
}
void native_enter(NativeFrame *f) { NativeFrame **slot = current_frame(); f->outer = *slot; *slot = f; }
void *native_leave(NativeFrame *f) {
    *current_frame() = f->outer;
    return f->exception ? ((Value *)f->exception)->handle : NULL;
}
void *native_handle(void *owner, void *object) {
    Context *self = owner;
    for (Value *v = self->values; v; v = v->next) if (v == object) return v->handle;
    return NULL;
}
static bool has_cf(void) { return *(const uint32_t *)0x4ffffff8 & (1u << 7); }
static bool string_class(void *cls) {
    if (!has_cf()) return false;
    if (cls == CF(__CFConstantStringClassReference)) return true;
    if (!(*(const uint32_t *)0x4ffffff8 & (1u << 2))) return false;
    void *(*parent)(void *) = provider_lookup((const char *)0x50003000, "_class_getSuperclass", sizeof "_class_getSuperclass");
    void *string = provider_lookup((const char *)0x50002000, "_OBJC_CLASS_$_NSString", sizeof "_OBJC_CLASS_$_NSString");
    if (!string || !parent) return false;
    for (unsigned i = 0; cls && i < 64; ++i, cls = parent(cls)) if (cls == string) return true;
    return false;
}
void *native_string(const char *text) {
    if (!has_cf() || libsystem_context() != 0) return NULL;
    void *(*create)(void *, const char *, unsigned) = CF(CFStringCreateWithCString);
    return create ? create(NULL, text, 0x08000100) : NULL;
}
void native_drop_string(void *object) {
    void (*drop)(void *) = CF(CFRelease);
    if (!drop) __builtin_trap();
    drop(object);
}
void native_release(void *object, int block) {
    if (block) release_handler(object);
    else SEND(void)(object, sel_release);
}
void *native_send(const NativeMethod *m, void *receiver, void *a, void *b) {
    if (m->result == T_VOID) { SEND(void, void *, void *)(receiver, m->selector, a, b); return NULL; }
    return SEND(void *, void *, void *)(receiver, m->selector, a, b);
}

extern char sel_native_retain[];
void objc_set_global(Context *self, const char *cmd, void *object, void *key) {
    (void)cmd;
    char buf[256], text[8192];
    const char *name = string_key(key, buf);
    NativeInput in = {0};
    if (!object) in.kind = INPUT_UNDEFINED;
    else if ((in.object = native_handle(self, object))) in.kind = INPUT_VALUE;
    else {
        void *isa = *(void **)object;
        if (isa == SYSTEM("__NSConcreteStackBlock") || isa == SYSTEM("__NSConcreteGlobalBlock") ||
            isa == SYSTEM("__NSConcreteMallocBlock")) {
            if (block_shape(object, &in.methods[0])) {
                in.kind = INPUT_BLOCK; in.count = 1; in.object = copy_handler(object);
            }
        } else if (export_protocols(isa, &in)) {
            in.kind = INPUT_HOST; in.object = SEND(void *)(object, sel_native_retain);
        } else if (string_class(isa) &&
                   text_bytes(object, text, sizeof(text), &in.length)) {
            in.kind = INPUT_TEXT; in.bytes = text;
        }
    }
    void *e = NULL;
    native_global(self->engine, self, name, &in, &e);
    if (in.object && (in.kind == INPUT_BLOCK || in.kind == INPUT_HOST)) native_release(in.object, in.kind == INPUT_BLOCK);
    if (e) deliver(self, e);
}

Value *objc_get_global(Context *self, const char *cmd, void *key) {
    (void)cmd;
    char buf[256]; void *e = NULL;
    void *v = native_global(self->engine, self, string_key(key, buf), NULL, &e);
    if (e) { deliver(self, e); v = bridge_undefined(self->engine); }
    return wrap(self, v);
}
void *objc_to_object(Value *self) {
    void *e = NULL;
    void *object = native_original(self->owner->engine, self->handle, &e);
    if (e) deliver(self->owner, e);
    return object;
}
