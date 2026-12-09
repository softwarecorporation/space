/* AppKit status item configuration is process-local. Neither an output
 * description nor a client window loan authorizes placing desktop chrome. */
extern __attribute__((visibility("hidden"))) const char status_bar_class[], status_item_class[];
struct status_item {
    const void *isa, *bar;
    double length;
    const void *image, *tip;
    unsigned long flags;
    const void *menu;
    unsigned char reserved[32];
};
_Static_assert(sizeof(struct status_item)==88, "10.12 NSStatusItem prefix");

const void *status_system(void) {
    struct darwin_launch_slot *slot=main_slot(status_bar_class);
    if (!slot->value) slot->value=new_instance(status_bar_class);
    return slot->value;
}
void *status_new(const void *bar,const char *cmd,double length) {
    (void)cmd;
    if (bar!=status_system()) appkit_unsupported();
    struct status_item *item=new_instance(status_item_class);
    item->bar=bar; item->length=length;
    return appkit_borrow(item);
}
void status_remove(const void *bar,const char *cmd,struct status_item *item) {
    (void)cmd;
    if (item && item->bar==bar) item->bar=NULL;
}
const void *status_owner(const struct status_item *i) { return i->bar; }
double status_length(const struct status_item *i) { return i->length; }
void status_set_length(struct status_item *i,const char *cmd,double n) { (void)cmd; i->length=n; }
signed char status_highlight(const struct status_item *i) { return i->flags!=0; }
void status_set_highlight(struct status_item *i,const char *cmd,signed char h) { (void)cmd; i->flags=h!=0; }
void status_set_visible(const void *i,const char *cmd,signed char v) { (void)i; (void)cmd; if (v) appkit_unsupported(); }

static void status_replace(const void **slot,const void *v,const char *ownership) {
    const void *next=appkit_send(v,ownership);
    if (v && !next) appkit_unsupported();
    const void *old=*slot; *slot=next; appkit_send(old,"release");
}
#define STATUS_PROPERTY(field,ownership) \
const void *status_##field(const struct status_item *i) { return i->field; } \
void status_set_##field(struct status_item *i,const char *cmd,const void *v) \
{ (void)cmd; status_replace(&i->field,v,ownership); }
STATUS_PROPERTY(image,"retain")
STATUS_PROPERTY(menu,"retain")
STATUS_PROPERTY(tip,"copy")
#undef STATUS_PROPERTY
void status_dealloc(struct status_item *i) {
    appkit_send(i->image,"release"); appkit_send(i->menu,"release"); appkit_send(i->tip,"release");
    appkit_super_dealloc(i,status_item_class);
}

void *image_named(const void *cls,const char *cmd,const void *key) {
    (void)cmd;
#ifdef SPACE_APPKIT_CATALOG
    unsigned needed=(1u<<17)|(1u<<7)|1u;
    if (!key || (*(const uint32_t *)0x4ffffff8 & needed)!=needed || !catalog_codec()) return NULL;
    const void *(*create)(const void *,const uint8_t *,long)=CF(CFDataCreate);
    if (!create || !CF(CFRelease)) return NULL;
    size_t n=(size_t)appkit_send(key,"lengthOfBytesUsingEncoding:",4UL);
    const char *name=appkit_send(key,"UTF8String");
    if (!name || !n || n>=255) return NULL;
    for (size_t i=0;i<n;++i) if (!name[i]) return NULL;
    struct file f; SpaceCarFile catalog;
    if (!open_catalog(&f,&catalog)) return NULL;
    /* A complete representation must fit one guest heap allocation. */
    struct { struct tiff_header h; unsigned char rgba[3072]; } t;
    unsigned w,h;
    int ok=catalog_codec()->icon(&catalog,name,t.rgba,sizeof t.rgba,&w,&h);
    int (*close_file)(int)=LIBC(close);
    if (close_file(f.fd) || !ok) return NULL;
    for (size_t i=0;i<sizeof header;++i) ((uint8_t *)&t.h)[i]=((const uint8_t *)&header)[i];
    t.h.entry[0].value=w; t.h.entry[1].value=t.h.entry[7].value=h;
    t.h.entry[8].value=w*h*4; t.h.entry[13].value=1; /* associated alpha */
    for (unsigned i=0;i<w*h*4;i+=4) {
        unsigned char b=t.rgba[i]; t.rgba[i]=t.rgba[i+2]; t.rgba[i+2]=b;
    }
    const void *data=create(NULL,(const uint8_t *)&t,sizeof t.h+w*h*4);
    if (!data) return NULL;
    struct image *img=new_instance(cls); img->tiff=data; img->w=w; img->h=h;
    return appkit_borrow(img);
#else
    (void)cls; (void)key; return NULL;
#endif
}
