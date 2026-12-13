extern __attribute__((visibility("hidden"))) const char sort_class[];
struct comparator {
    const void *isa;
    unsigned flags, reserved;
    long (*invoke)(struct comparator *,const void *,const void *);
};
struct sort_descriptor {
    const void *isa;
    size_t ascending;
    const void *key;
    const char *selector;
    struct comparator *block;
};
_Static_assert(sizeof(struct sort_descriptor)==40,"10.12 NSSortDescriptor layout");

static struct sort_descriptor *sort_configure(struct sort_descriptor *d,const void *key,
                                              signed char ascending,const char *selector,struct comparator *block)
{
    if (!d || d->selector || d->block) appkit_unsupported();
    if (block) {
        struct comparator *(*copy)(struct comparator *)=LIBC(_Block_copy);
        if (!copy || !(d->block=copy(block))) appkit_unsupported();
    } else d->selector=selector ? selector : "compare:";
    d->ascending=!!ascending;
    appkit_replace(&d->key,key,"copy");
    return d;
}
void *sort_init_block(struct sort_descriptor *d,const char *cmd,const void *key,signed char ascending,struct comparator *block)
{
    (void)cmd;
    if (!block) appkit_unsupported();
    return sort_configure(d,key,ascending,NULL,block);
}
void *sort_init_selector(struct sort_descriptor *d,const char *cmd,const void *key,signed char ascending,const char *selector)
{
    (void)cmd;
    return sort_configure(d,key,ascending,selector,NULL);
}
void *sort_create(const void *cls,const char *cmd,const void *key,signed char ascending,struct comparator *block)
{
    return appkit_send(sort_init_block(appkit_send(cls,"alloc"),cmd,key,ascending,block),"autorelease");
}
void *sort_reverse(struct sort_descriptor *d)
{
    struct sort_descriptor *other=appkit_send(sort_class,"alloc");
    return appkit_send(sort_configure(other,d->key,!d->ascending,d->selector,d->block),"autorelease");
}
const void *sort_key(struct sort_descriptor *d) { return d->key; }
signed char sort_ascending(struct sort_descriptor *d) { return d->ascending; }
const char *sort_selector(struct sort_descriptor *d) { return d->selector; }
struct comparator *sort_comparator(struct sort_descriptor *d) { return d->block; }

static const void *sort_value(const void *object,const void *key)
{
    if (!key) return object;
    const char *name=appkit_send(key,"UTF8String");
    if (name && name[0]=='s' && name[1]=='e' && name[2]=='l' && name[3]=='f' && !name[4]) return object;
    const void *dict=foundation_export("_OBJC_CLASS_$_NSDictionary",sizeof "_OBJC_CLASS_$_NSDictionary");
    if (!(signed char)(uintptr_t)appkit_send(object,"isKindOfClass:",dict)) appkit_unsupported();
    return appkit_send(object,"objectForKey:",key);
}
long sort_compare(struct sort_descriptor *d,const char *cmd,const void *left,const void *right)
{
    (void)cmd;
    const void *a=sort_value(left,d->key), *b=sort_value(right,d->key);
    if (!d->ascending) { const void *tmp=a; a=b; b=tmp; }
    if (!a || !b) return !!a-!!b;
    if (d->block) return d->block->invoke(d->block,a,b);
    if (same_type(d->selector,"localizedCaseInsensitiveCompare:") && !action_types(a,d->selector)) {
        /* The guest locale is C. Only compare ASCII NSString values here. */
        size_t na,nb;
        const char *x=foundation_ascii(a,&na), *y=foundation_ascii(b,&nb);
        if (!x || !y) appkit_unsupported();
        for (size_t i=0;i<na && i<nb;i++) {
            int l=x[i],r=y[i];
            if (l>='A' && l<='Z') l+='a'-'A';
            if (r>='A' && r<='Z') r+='a'-'A';
            if (l!=r) return l<r ? -1 : 1;
        }
        return (na>nb)-(na<nb);
    }
    return (long)appkit_send(a,d->selector,b);
}
void sort_dealloc(struct sort_descriptor *d)
{
    if (d->block) {
        void (*release)(struct comparator *)=LIBC(_Block_release);
        if (!release) appkit_unsupported();
        release(d->block);
    }
    appkit_send(d->key,"release");
    appkit_super_dealloc(d,sort_class);
}
