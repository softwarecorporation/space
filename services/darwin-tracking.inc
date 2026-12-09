/* The two SDK-private words hold registration, not input state. Neither the
 * callback owner nor the installing view is retained by an area. */
struct tracking_area {
    const void *isa;
    struct view_rect rect;
    const void *owner, *info;
    unsigned long options;
    const void *view;
    struct tracking_area *next;
};
_Static_assert(sizeof(struct tracking_area)==80 && offsetof(struct tracking_area,rect)==8, "10.12 LP64 NSTrackingArea");
extern __attribute__((visibility("hidden"))) const char tracking_class[];

struct tracking_area *tracking_init(struct tracking_area *a,const char *cmd,struct view_rect rect,
                                    unsigned long options,const void *owner,const void *info) {
    (void)cmd;
    /* Enter/exit when first responder, optionally also during mouse drag. */
    if (a->options || (options & ~0x400UL)!=0x11) appkit_unsupported();
    a->rect=rect; a->options=options; a->owner=owner; a->info=appkit_send(info,"retain");
    return a;
}
unsigned long tracking_options(const struct tracking_area *a) { return a->options; }
const void *tracking_owner(const struct tracking_area *a) { return a->owner; }
const void *tracking_info(const struct tracking_area *a) { return a->info; }
void *tracking_copy(const struct tracking_area *a) {
    struct tracking_area *copy=appkit_send(tracking_class,"alloc");
    if (!copy) return NULL;
    const void *info=appkit_send(a->info,"copy");
    tracking_init(copy,NULL,a->rect,a->options,a->owner,info);
    appkit_send(info,"release");
    return copy;
}
void tracking_dealloc(struct tracking_area *a) {
    appkit_send(a->info,"release"); appkit_super_dealloc(a,tracking_class);
}

/* View subclasses start immediately after the existing 40-byte view prefix.
 * Keep registrations out of that memory. AppKit runs on main; a single list
 * in the activation's slot holds one retain on behalf of each installing view. */
static struct tracking_area **tracking_head(void) {
    struct __attribute__((may_alias)) anchor { const void *isa; struct tracking_area *head; };
    if (!(*(const uint32_t *)0x50003ffc & 2)) return NULL;
    struct anchor *slot=(void *)darwin_launch_slot(tracking_class,NULL);
    return slot ? &slot->head : NULL;
}
void tracking_add(const void *view,const char *cmd,struct tracking_area *a) {
    (void)cmd;
    struct tracking_area **head=tracking_head();
    if (!head || !a || a->isa!=tracking_class || !a->options || a->view) appkit_unsupported();
    unsigned count=0;
    for (struct tracking_area *p=*head; p; p=p->next) if (p->view==view && ++count>=32) appkit_unsupported();
    appkit_send(a,"retain"); a->view=view; a->next=*head; *head=a;
}
static void tracking_unlink(struct tracking_area **link) {
    struct tracking_area *a=*link; *link=a->next; a->view=NULL; a->next=NULL;
    appkit_send(a,"release");
}
void tracking_remove(const void *view,const char *cmd,const struct tracking_area *a) {
    (void)cmd;
    for (struct tracking_area **p=tracking_head(); p && *p; p=&(*p)->next) {
        if (*p==a && a->view==view) { tracking_unlink(p); return; }
    }
    appkit_unsupported(); /* removing from a different view cannot detach it */
}
void tracking_view_dealloc(const void *view) {
    struct tracking_area **head=tracking_head();
    for (struct tracking_area **p=head; p && *p; ) {
        if ((*p)->view==view) { tracking_unlink(p); p=head; }
        else p=&(*p)->next;
    }
    appkit_super_dealloc(view,view_class);
}
void *tracking_areas(const void *view) {
    const void *items[32]; size_t first=32;
    struct tracking_area **head=tracking_head();
    for (struct tracking_area *a=head ? *head : NULL; a; a=a->next) if (a->view==view) {
        if (!first) appkit_unsupported();
        items[--first]=a;
    }
    const void *array=foundation_export("_OBJC_CLASS_$_NSArray",sizeof "_OBJC_CLASS_$_NSArray");
    return appkit_borrow(appkit_send(array,"arrayWithObjects:count:",items+first,32-first));
}
