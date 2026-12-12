/* The main context owns a private board. No host or cross-activation reads. */
extern __attribute__((visibility("hidden"))) const char pasteboard_class[];
enum { pasteboard_capacity = 32 }; /* Foundation's owned array bound */
struct pasteboard {
    const void *isa, *types;
    unsigned long changes;
    const void *values[pasteboard_capacity];
};
_Static_assert(sizeof(struct pasteboard)==280, "pasteboard method layout");

const void *pasteboard_general(void)
{
    struct darwin_launch_slot *slot=main_slot(pasteboard_class);
    if (!slot->value) slot->value=new_instance(pasteboard_class);
    return slot->value;
}

static int board_string(const void *value)
{
    return (signed char)(uintptr_t)appkit_send(value,"isKindOfClass:",
        foundation_export("_OBJC_CLASS_$_NSString",sizeof "_OBJC_CLASS_$_NSString"));
}

/* NSArray copy alone would still share mutable strings with the sender. */
static const void *board_strings(const void *source)
{
    const void *array=foundation_export("_OBJC_CLASS_$_NSArray",sizeof "_OBJC_CLASS_$_NSArray");
    if (!(signed char)(uintptr_t)appkit_send(source,"isKindOfClass:",array)) return NULL;
    size_t n=(size_t)appkit_send(source,"count");
    if (n>pasteboard_capacity) return NULL;
    const void *items[pasteboard_capacity], *result=NULL;
    size_t i=0;
    for (;i<n;i++) {
        const void *item=appkit_send(source,"objectAtIndex:",i);
        if (!board_string(item) || !(items[i]=appkit_send(item,"copy"))) break;
    }
    if (i==n) result=appkit_send(appkit_send(array,"arrayWithObjects:count:",items,n),"retain");
    while (i) appkit_send(items[--i],"release");
    return result;
}

static void board_reset(struct pasteboard *p)
{
    for (size_t i=0;i<pasteboard_capacity;i++) {
        appkit_send(p->values[i],"release");
        p->values[i]=NULL;
    }
    appkit_send(p->types,"release");
    p->types=NULL;
}
void board_dealloc(struct pasteboard *p)
{
    board_reset(p);
    appkit_super_dealloc(p,pasteboard_class);
}
unsigned long board_clear(struct pasteboard *p)
{
    board_reset(p);
    return ++p->changes;
}
unsigned long board_declare(struct pasteboard *p,const char *cmd,const void *types,const void *owner)
{
    (void)cmd;
    if (owner) appkit_unsupported();
    const void *snapshot=board_strings(types);
    if (!snapshot) appkit_unsupported();
    board_clear(p);
    p->types=snapshot;
    return p->changes;
}
unsigned long board_changes(struct pasteboard *p) { return p->changes; }
const void *board_types(struct pasteboard *p) { return p->types; }

static const void **board_slot(struct pasteboard *p,const void *type)
{
    size_t n=(size_t)appkit_send(p->types,"count");
    for (size_t i=0;i<n;i++) {
        const void *key=appkit_send(p->types,"objectAtIndex:",i);
        if ((signed char)(uintptr_t)appkit_send(key,"isEqualToString:",type)) return &p->values[i];
    }
    return NULL;
}
const void *board_read(struct pasteboard *p,const char *cmd,const void *type)
{
    (void)cmd;
    const void **slot=board_slot(p,type);
    return slot ? *slot : NULL;
}
const void *board_text(struct pasteboard *p,const char *cmd,const void *type)
{
    const void *value=board_read(p,cmd,type);
    return board_string(value) ? value : NULL;
}
signed char board_write(struct pasteboard *p,const char *cmd,const void *value,const void *type)
{
    (void)cmd;
    const void **slot=board_slot(p,type);
    if (!slot) return 0;
    const void *next=board_string(value) ? appkit_send(value,"copy") : board_strings(value);
    if (!next) return 0;
    const void *old=*slot;
    *slot=next;
    appkit_send(old,"release");
    return 1;
}
signed char board_set_text(struct pasteboard *p,const char *cmd,const void *value,const void *type)
{
    return board_string(value) && board_write(p,cmd,value,type);
}
