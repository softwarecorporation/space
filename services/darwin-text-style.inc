/* The 10.12 LP64 paragraph flags occupy the word following the tab stops.
 * Reserve the entire SDK prefix so a client's subclass ivars stay untouched. */
struct paragraph_style {
    const void *isa;
    double spacing[7];
    const void *tabs;
    unsigned long alignment:4, wrapping:4, reserved:56;
    double interval;
    const void *extra;
};
struct text_shadow {
    const void *isa;
    unsigned long flags;
    struct image_size offset;
    double blur;
    const void *color;
    double reserved[3];
    const void *extra;
};
_Static_assert(sizeof(struct paragraph_style)==96 && sizeof(struct text_shadow)==80, "10.12 style prefixes");
extern __attribute__((visibility("hidden"))) const char paragraph_class[], mutable_paragraph_class[], shadow_class[];

const void *para_default(void) {
    struct darwin_launch_slot *slot=main_slot(paragraph_class);
    if (!slot->value) slot->value=appkit_send(paragraph_class,"new");
    return slot->value;
}
struct paragraph_style *para_init(struct paragraph_style *p) { p->alignment=4; return p; }
unsigned long para_align(const struct paragraph_style *p) { return p->alignment; }
unsigned long para_wrap(const struct paragraph_style *p) { return p->wrapping; }
void para_set_align(struct paragraph_style *p, const char *cmd, unsigned long v) {
    (void)cmd; if (v>4) appkit_unsupported(); p->alignment=v;
}
void para_set_wrap(struct paragraph_style *p, const char *cmd, unsigned long v) {
    (void)cmd; if (v>5) appkit_unsupported(); p->wrapping=v;
}
void *para_copy(const struct paragraph_style *p) { return appkit_send(p,"retain"); }
static struct paragraph_style *para_clone(const struct paragraph_style *p, const void *cls) {
    struct paragraph_style *copy=appkit_send(cls,"alloc");
    if (copy) { copy->alignment=p->alignment; copy->wrapping=p->wrapping; }
    return copy;
}
void *para_snapshot(const struct paragraph_style *p) { return para_clone(p,paragraph_class); }
void *para_mutable_zone(const struct paragraph_style *p) { return para_clone(p,mutable_paragraph_class); }
void *para_mutable_copy(const struct paragraph_style *p) { return appkit_send(p,"mutableCopyWithZone:",NULL); }

const void *shadow_color(const struct text_shadow *s) { return s->color; }
void shadow_set_color(struct text_shadow *s, const char *cmd, const void *value) {
    (void)cmd;
    const void *old=s->color;
    s->color=appkit_send(value,"copy");
    appkit_send(old,"release");
}
struct text_shadow *shadow_init(struct text_shadow *s) {
    const void *color=color_make(calibrated_white,0,0,0,1.0/3);
    if (!color) { appkit_send(s,"release"); return NULL; }
    shadow_set_color(s,NULL,color);
    return s;
}
struct image_size shadow_offset(const struct text_shadow *s) { return s->offset; }
void shadow_set_offset(struct text_shadow *s, const char *cmd, struct image_size size) { (void)cmd; s->offset=size; }
double shadow_blur(const struct text_shadow *s) { return s->blur; }
void shadow_set_blur(struct text_shadow *s, const char *cmd, double blur) { (void)cmd; s->blur=blur; }
void *shadow_copy(const struct text_shadow *s) {
    struct text_shadow *copy=appkit_send(shadow_class,"alloc");
    if (copy) {
        copy->offset=s->offset; copy->blur=s->blur;
        shadow_set_color(copy,NULL,s->color);
    }
    return copy;
}
void shadow_dealloc(struct text_shadow *s) {
    appkit_send(s->color,"release");
    appkit_super_dealloc(s,shadow_class);
}

/* NSAttributedString has no SDK ivars. Only the private concrete subclass
 * owns storage, and one immutable dictionary covers the whole UTF-16 range. */
struct text_run { const void *isa, *string, *attributes; };
_Static_assert(sizeof(struct text_run)==24, "SpaceTextRun metadata");
extern __attribute__((visibility("hidden"))) const char attributed_class[], text_run_class[];

struct text_run *attributed_init(const void *const *self, const char *cmd,
                                 const void *string, const void *attributes) {
    (void)cmd;
    if (*self!=attributed_class || !string) appkit_unsupported();
    struct text_run *run=appkit_send(text_run_class,"alloc");
    appkit_send(self,"release");
    if (!run) return NULL;
    run->string=appkit_send(string,"copy");
    if (attributes) run->attributes=appkit_send(attributes,"copy");
    else {
        const void *dict=foundation_export("_OBJC_CLASS_$_NSDictionary",sizeof "_OBJC_CLASS_$_NSDictionary");
        run->attributes=appkit_send(appkit_send(dict,"alloc"),"initWithObjects:forKeys:count:",NULL,NULL,0UL);
    }
    if (!run->string || !run->attributes) { appkit_send(run,"release"); return NULL; }
    return run;
}
const void *text_run_string(const struct text_run *run) { return run->string; }
size_t text_run_length(const struct text_run *run) { return (size_t)appkit_send(run->string,"length"); }
const void *text_run_attributes(const struct text_run *run, const char *cmd, size_t index, size_t *range) {
    (void)cmd;
    size_t length=text_run_length(run);
    if (index>=length) appkit_unsupported();
    if (range) { range[0]=0; range[1]=length; }
    return run->attributes;
}
void *text_run_copy(const struct text_run *run) { return appkit_send(run,"retain"); }
void text_run_dealloc(struct text_run *run) {
    appkit_send(run->string,"release");
    appkit_send(run->attributes,"release");
    appkit_super_dealloc(run,text_run_class);
}

void field_set_plain(struct projected_field *field,const char *cmd,const void *value) {
    control_set_value(&field->control,cmd,value);
    appkit_send(field->run,"release"); field->run=NULL;
}
void field_set_run(struct projected_field *field,const char *cmd,const void *value) {
    const struct text_run *copy=appkit_send(value,"copy");
    if (!copy || copy->isa!=text_run_class) appkit_unsupported();
    field_set_plain(field,cmd,copy->string);
    field->run=copy;
}
const struct text_run *field_run(struct projected_field *field) {
    if (!field->run && field->control.value)
        field->run=appkit_send(appkit_send(attributed_class,"alloc"),"initWithString:attributes:",field->control.value,NULL);
    return field->run;
}
void field_dealloc(struct projected_field *field) {
    appkit_send(field->run,"release");
    appkit_super_dealloc(field,field_class);
}
static uint32_t field_ink(const struct projected_field *field) {
    extern __attribute__((visibility("hidden"))) const void *const foreground_key;
    if (!field->run) return ink;
    const struct color_value *color=appkit_send(field->run->attributes,"objectForKey:",foreground_key);
    return color ? opaque_rgb(color) : ink;
}
