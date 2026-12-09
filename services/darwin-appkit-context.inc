/* Selection is per activation's main context. No instance contains an address
 * or a grant. The modal owns its context and the kernel owns its generation. */
extern const char gc_class[] __attribute__((visibility("hidden")));

static struct selection *graphics_selection(int create) {
    struct darwin_launch_slot *slot=main_slot(gc_class);
    if (create && !slot->value) {
        void *(*allocate)(size_t,size_t)=LIBC(calloc);
        if (!allocate || !(slot->value=allocate(1,sizeof(struct selection)))) appkit_unsupported();
    }
    return (struct selection *)slot->value;
}

static struct modal *graphics_modal(void) {
    return (struct modal *)main_slot(win_class)->value;
}

static struct modal *graphics_live(const void *context) {
    struct modal *m=graphics_modal();
    if (!context || !m || m->context!=context || modal_call(SPACE_MODAL_QUERY,0)!=m->generation)
        appkit_unsupported();
    return m;
}

void *window_graphics(const void *w) {
    struct modal *m=graphics_modal();
    if (!m || m->w!=w || modal_call(SPACE_MODAL_QUERY,0)!=m->generation) return NULL;
    if (!m->context && !(m->context=appkit_send(gc_class,"alloc"))) appkit_unsupported();
    return m->context;
}

void *graphics_with_window(const void *cls,const char *cmd,const void *w) {
    (void)cls; (void)cmd;
    void *c=window_graphics(w);
    if (!c) appkit_unsupported();
    return appkit_borrow(appkit_send(c,"retain"));
}

void *graphics_current(void) {
    const struct selection *s=graphics_selection(0);
    return s ? s->current : NULL;
}

void graphics_select(const void *cls,const char *cmd,void *context) {
    (void)cls; (void)cmd;
    if (context) graphics_live(context);
    struct selection *s=graphics_selection(context!=NULL);
    if (s) s->current=context;
}

static void graphics_detach(struct modal *m) {
    /* The completed presentation established both objects. */
    struct selection *s=graphics_selection(0);
    s->current=NULL;
    for (unsigned i=0;i<s->depth;++i) s->saved[i]=NULL;
    appkit_send(m->context,"release");
}

signed char graphics_screen(const void *context) { graphics_live(context); return 1; }
signed char graphics_current_screen(void) {
    void *context=graphics_current();
    return context && graphics_screen(context);
}

void graphics_save(const void *context) {
    struct modal *m=graphics_live(context);
    if (m->depth>=graphics_levels) appkit_unsupported();
    m->saved_fill[m->depth++]=m->fill;
}
void graphics_restore(const void *context) {
    struct modal *m=graphics_live(context);
    if (!m->depth) appkit_unsupported();
    m->fill=m->saved_fill[--m->depth];
}

void graphics_push(void) {
    struct selection *s=graphics_selection(1);
    if (s->depth>=graphics_levels) appkit_unsupported();
    if (s->current) graphics_save(s->current);
    s->saved[s->depth++]=s->current;
}
void graphics_pop(void) {
    struct selection *s=graphics_selection(0);
    if (!s || !s->depth) appkit_unsupported();
    s->current=s->saved[--s->depth];
    if (s->current) graphics_restore(s->current);
}

void graphics_set_fill(const struct color_value *v) {
    struct modal *m=graphics_live(graphics_current());
    if (v->model!=device_rgb || v->a!=1) appkit_unsupported();
    m->fill=((uint32_t)(255*v->r+.5)<<16)|((uint32_t)(255*v->g+.5)<<8)|(uint32_t)(255*v->b+.5);
}
void graphics_fill_rect(const void *cls,const char *cmd,struct view_rect r) {
    (void)cls; (void)cmd;
    struct modal *m=graphics_live(graphics_current());
    fill_box(device_rect(r),0,mh,m->fill);
}
void graphics_flush(const void *context) {
    struct modal *m=graphics_live(context);
    if (m->painting) return;  /* present commits once all scanlines are complete */
    modal_commit(m->generation);
}
