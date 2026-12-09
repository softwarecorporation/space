/* NSMutableArray owns member references and the capacity check. Never expose
 * that array: allObjects takes an independently owned immutable snapshot. */
struct object_set { const void *isa, *members; size_t busy; };
_Static_assert(sizeof(struct object_set) == 24, "set instance metadata");
extern const char set_class[] __attribute__((visibility("hidden")));
#define SET_OBJC(sym) provider_lookup((const char *)0x50003000, sym, sizeof sym)

static const void *set_borrow(const void *owned)
{
    if (owned) defer_objc_return(owned);
    return owned;
}

static void set_enter(struct object_set *s, int write)
{
    size_t old = __atomic_load_n(&s->busy, __ATOMIC_RELAXED);
    do {
        if ((write && old) || old >= SIZE_MAX - 1) literal_unsupported();
    } while (!__atomic_compare_exchange_n(&s->busy, &old, write ? SIZE_MAX : old + 1, 1,
                                          __ATOMIC_ACQUIRE, __ATOMIC_RELAXED));
}

static void set_leave(struct object_set *s, int write)
{
    if (write) __atomic_store_n(&s->busy, 0, __ATOMIC_RELEASE);
    else __atomic_fetch_sub(&s->busy, 1, __ATOMIC_RELEASE);
}

struct object_set *set_init(struct object_set *s, const char *sel)
{
    (void)sel;
    if ((*(const uint32_t *)0x4ffffff8 & foundation_and_objc) != foundation_and_objc ||
        (*(const uint32_t *)0x50003ffc & 0x4080) != 0x4080 ||
        *(const uint32_t *)0x50003fc8 != UINT32_C(0x31565250)) literal_unsupported();
    const void *cls = FOUNDATION("_OBJC_CLASS_$_NSMutableArray");
    if (!cls || s->members) literal_unsupported();
    s->members = objc_send(cls, "new");
    if (!s->members) { objc_send(s, "release"); return NULL; }
    return s;
}

void set_dealloc(struct object_set *s, const char *sel)
{
    objc_send(s->members, "release");
    const void *super[] = {s, set_class};
    void (*send_super)(const void *, const char *) = SET_OBJC("_objc_msgSendSuper2");
    if (!send_super) literal_unsupported();
    send_super(super, sel);
}

static int set_type_matches(const char *a, const char *b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static int set_string_class(const void *cls)
{
    const void *string = FOUNDATION("_OBJC_CLASS_$_NSString");
    const void *(*parent)(const void *) = SET_OBJC("_class_getSuperclass");
    if (!parent || !string) literal_unsupported();
    for (unsigned depth=0; cls && depth<64; ++depth, cls=parent(cls)) if (cls == string) return 1;
    if (cls) literal_unsupported();
    return 0;
}

static int set_equal(const void *a, const void *b)
{
    if (a == b) return 1;
    const void *(*get_class)(const void *) = SET_OBJC("_object_getClass");
    const char *(*method_types)(const void *,const char *) = (void *)0x50003fe0;
    if (!get_class) literal_unsupported();
    const void *ac = get_class(a), *bc = get_class(b);
    const char *types = method_types(ac,"isEqual:");
    if (types) {
        if (!set_type_matches(types,"c24@0:8@16") && !set_type_matches(types,"c@:@")) literal_unsupported();
        return (signed char)(uintptr_t)objc_send(a,"isEqual:",b) != 0;
    }
    if (!set_string_class(ac) || !set_string_class(bc)) return 0; /* NSObject identity */
    size_t n = (size_t)objc_send(a,"length");
    if (n != (size_t)objc_send(b,"length")) return 0;
    for (size_t i=0; i<n; ++i)
        if ((uint16_t)(uintptr_t)objc_send(a,"characterAtIndex:",i) !=
            (uint16_t)(uintptr_t)objc_send(b,"characterAtIndex:",i)) return 0;
    return 1;
}

static size_t set_find(const struct object_set *s, const void *object)
{
    size_t count = (size_t)objc_send(s->members,"count");
    for (size_t i=0; object && i<count; ++i)
        if (set_equal(objc_send(s->members,"objectAtIndex:",i),object)) return i;
    return SIZE_MAX;
}

void set_add(struct object_set *s, const char *sel, const void *object)
{
    (void)sel;
    if (!object) literal_unsupported();
    set_enter(s,1);
    if (set_find(s,object) == SIZE_MAX) objc_send(s->members,"addObject:",object);
    set_leave(s,1);
}

void set_remove(struct object_set *s, const char *sel, const void *object)
{
    (void)sel;
    set_enter(s,1);
    size_t i = set_find(s,object);
    if (i != SIZE_MAX) objc_send(s->members,"removeObjectAtIndex:",i);
    set_leave(s,1);
}

const void *set_create(const void *cls, const char *sel, const void *array)
{
    struct object_set *s = (void *)objc_send(cls,"new");
    if (!s) return NULL;
    size_t n = (size_t)objc_send(array,"count");
    for (size_t i=0; i<n; ++i) set_add(s,sel,objc_send(array,"objectAtIndex:",i));
    return set_borrow(s);
}

signed char set_contains(struct object_set *s, const char *sel, const void *object)
{
    (void)sel;
    set_enter(s,0);
    int found = set_find(s,object) != SIZE_MAX;
    set_leave(s,0);
    return found;
}

size_t set_count(struct object_set *s, const char *sel)
{
    set_enter(s,0);
    size_t count = (size_t)objc_send(s->members,sel);
    set_leave(s,0);
    return count;
}

const void *set_all(struct object_set *s, const char *sel)
{
    (void)sel;
    set_enter(s,0);
    const void *copy = objc_send(s->members,"copyWithZone:",NULL);
    set_leave(s,0);
    return set_borrow(copy);
}

/* Called before entering the mutation guard. The IMP tail-jumps directly
 * to UNW2 with the application's return address, not a provider C frame. */
struct set_throw { const void *exception; void *entry; };
struct set_throw set_invalid_argument(void)
{
    const char *engine = (const char *)0x50123000;
    if (!(*(const uint32_t *)0x4ffffff8 & (1u << 23)) ||
        *(const uint32_t *)(engine + 4092) != UINT32_C(0x32574e55)) literal_unsupported();
    void *entry = provider_lookup(engine,"_objc_exception_throw",sizeof "_objc_exception_throw");
    const void *string = FOUNDATION("_OBJC_CLASS_$_NSString");
    const void *name = objc_send(string,"stringWithUTF8String:","NSInvalidArgumentException");
    const void *reason = objc_send(string,"stringWithUTF8String:","nil set member");
    const void *e = objc_send(FOUNDATION("_OBJC_CLASS_$_NSException"),"exceptionWithName:reason:userInfo:",name,reason,NULL);
    if (!e || !entry) literal_unsupported();
    return (struct set_throw){set_borrow(e),entry};
}
