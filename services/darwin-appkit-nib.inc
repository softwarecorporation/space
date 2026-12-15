/* Main-nib activation in this guest. The reader validates archive topology;
 * the binder validates receiver/value metadata. Neither runs guest code. */
typedef const void *Class, *Ivar, *objc_property_t, *Method;
typedef const void Protocol;
typedef const char *SEL;
#define Nil NULL
#define nil NULL
static void *nib_objc(const char *symbol,size_t n)
{
    void *entry=provider_lookup((const char *)0x50003000,symbol,n);
    if (!entry) appkit_unsupported();
    return entry;
}
#define OBJC_FN(name,ret,...) ((ret (*)(__VA_ARGS__))nib_objc("_" #name,sizeof "_" #name))
#define objc_lookUpClass(...) OBJC_FN(objc_lookUpClass,Class,const char *)(__VA_ARGS__)
#define objc_getProtocol(...) OBJC_FN(objc_getProtocol,Protocol *,const char *)(__VA_ARGS__)
#define class_getProperty(...) OBJC_FN(class_getProperty,objc_property_t,Class,const char *)(__VA_ARGS__)
#define class_getInstanceVariable(...) OBJC_FN(class_getInstanceVariable,Ivar,Class,const char *)(__VA_ARGS__)
#define property_getAttributes(...) OBJC_FN(property_getAttributes,const char *,objc_property_t)(__VA_ARGS__)
#define class_getSuperclass(...) OBJC_FN(class_getSuperclass,Class,Class)(__VA_ARGS__)
#define class_conformsToProtocol(...) OBJC_FN(class_conformsToProtocol,signed char,Class,Protocol *)(__VA_ARGS__)
static const char *class_types(Class cls, SEL sel);
extern __attribute__((visibility("hidden"))) const char tree_controller_class[];
static void tree_bind_model(void *controller,const void *model);

/* Standard menu commands can be archived without a selector in the Mach-O.
 * A stable name is not an implementation: sendAction: still needs a responder. */
static SEL responder_selector(const char *name)
{
    static const char *const commands[]={
        nib_terminate_sel,"arrangeInFront:","performMiniaturize:","performClose:","performZoom:",
        "runPageLayout:","print:","copy:","cut:","paste:","delete:","selectAll:","undo:","redo:"
    };
    unsigned n=0; while (name[n]) ++n;
    for (unsigned i=0;i<sizeof commands/sizeof *commands;++i)
        if (same_type(name,commands[i])) return compiled_selector_or(name,n,commands[i]);
    return compiled_selector(name,n);
}

static SEL launch_selector(const char *s,Class action_target)
{
    /* Provider methods have stable SEL spellings even in a client that does
     * not itself send them. Never use a temporary archive buffer as a SEL. */
    unsigned n=0; while (s[n]) ++n;
    const char *fallback=same_type(s,nib_delegate_sel) ? nib_delegate_sel : same_type(s,nib_terminate_sel) ? nib_terminate_sel : NULL;
    if (!action_target && same_type(s,"setMenu:")) fallback="setMenu:";
    extern const char set_initial_sel[], set_search_menu_sel[], outline_set_source_sel[];
    if (!action_target && same_type(s,outline_set_source_sel)) fallback=outline_set_source_sel;
    if (!action_target && same_type(s,set_initial_sel)) fallback=set_initial_sel;
    if (!action_target && same_type(s,set_search_menu_sel)) fallback=set_search_menu_sel;
    if (action_target==button_class && same_type(s,"performClick:")) fallback="performClick:";
    if (action_target==menu_class && same_type(s,submenu_action_sel)) fallback=submenu_action_sel;
    if (action_target==popup_cell_class && same_type(s,popup_action_sel)) return popup_action_sel;
    if (action_target==app_class && same_type(s,about_panel_sel)) fallback=about_panel_sel;
    extern const char app_hide_sel[],app_unhide_sel[];
    if (action_target==app_class && same_type(s,app_hide_sel)) fallback=app_hide_sel;
    if (action_target==app_class && same_type(s,app_unhide_sel)) fallback=app_unhide_sel;
    return compiled_selector_or(s,n,fallback);
}
static void nib_copy(void *dst,const void *src,size_t n)
{
    for (size_t i=0;i<n;++i) ((char *)dst)[i]=((const char *)src)[i];
}
#define SPACE_NIB_PROVIDER
#define strcmp(a,b) (!same_type(a,b))
#define strncmp(a,b,n) (!equal_bytes(a,b,n))
#define memcpy(d,s,n) nib_copy(d,s,n)
#include "darwin-nib-binding.m"
#undef memcpy
#undef strncmp
#undef strcmp

struct main_nib {
    struct darwin_nib_plan plan;
    Class classes[nib_plan_objects];
    void *objects[nib_plan_objects];
    SEL selectors[nib_plan_links];
    Ivar ivars[nib_plan_links];
    unsigned char awake[nib_plan_objects];
};
static unsigned nib_index(const struct main_nib *g,unsigned uid)
{
    unsigned i=object_slot(&g->plan,uid);
    if (i==nib_plan_objects) appkit_unsupported();
    return i;
}
static void *nib_instance(const struct main_nib *g,unsigned uid) { return g->objects[nib_index(g,uid)]; }
#include "darwin-scroll.inc"
static char *launch_text(const unsigned char *bytes,struct nib_plan_text t,char buf[256])
{
    if (t.len>=256) appkit_unsupported();
    nib_copy(buf,bytes+t.off,t.len); buf[t.len]=0; return buf;
}
static const char *class_types(Class cls, SEL sel)
{
    const char *(*get)(Class,SEL)=(void *)0x50003fe0;
    return get(cls,sel);
}
static int launch_method(Class cls,SEL sel,int arg)
{
    const char *abi=class_types(cls,sel);
    if (!abi) return 0;
    if (!same_type(abi,arg ? "v24@0:8@16" : "v16@0:8") && !same_type(abi,arg ? "v@:@" : "v@:")) appkit_unsupported();
    return 1;
}
static void preflight_main(const unsigned char *bytes,unsigned size,struct main_nib *g)
{
    const struct darwin_nib_plan *p=&g->plan;
    for (unsigned i=0;i<p->object_count;++i) {
        const struct nib_plan_object *o=&p->objects[i]; Class cls=NULL;
        switch (o->kind) {
        case nib_popup_subclass: case nib_custom: {
            char name[256];
            if (!archive_name(bytes,size,o->class_name,name,255)) appkit_unsupported();
            cls=objc_lookUpClass(name);
            uintptr_t addr=(uintptr_t)cls;
            /* Apart from AppKit's two shared objects, only classes in the
             * selected main executable or its inspected guest dylib. */
            uintptr_t dylib=*(const uint32_t *)0x4fffffec;
            if (!cls || (addr<UINT64_C(0x100000000) && (!dylib || addr-dylib>=524288) && cls!=app_class && cls!=fm_class)) appkit_unsupported();
            if (o->kind==nib_popup_subclass) {
                const char *abi=class_types(cls,"initWithCoder:");
                if (addr<UINT64_C(0x100000000) || !inherits(cls,popup_class,OBJC_FN(class_getSuperclass,Class,Class)) ||
                    !abi || !same_type(abi,"@24@0:8@16")) appkit_unsupported();
            }
            if ((o->uid==p->owner && cls!=app_class) || (o->uid==p->delegate && (cls==app_class || cls==fm_class))) appkit_unsupported();
            break;
        }
        case nib_item: cls=item_class; break;
        case nib_menu: cls=menu_class; break;
        case nib_window_template: cls=win_class; break;
        case nib_view: cls=content_class; break;
        case nib_button_view: cls=button_class; break;
        case nib_button_cell: cls=bcell_class; break;
        case nib_search: cls=search_class; break;
        case nib_search_cell: cls=search_cell_class; break;
        case nib_popup: cls=popup_class; break;
        case nib_popup_cell: cls=popup_cell_class; break;
        case nib_separator: cls=box_class; break;
        case nib_progress: cls=progress_class; break;
        case nib_scroll: cls=scroll_class; break;
        case nib_clip: cls=clip_class; break;
        case nib_scroller: cls=scroller_class; break;
        case nib_outline: cls=outline_class; break;
        case nib_header: cls=table_header_class; break;
        case nib_column: cls=table_column_class; break;
        case nib_tree:
            if (!o->tree.model) appkit_unsupported();
            cls=tree_controller_class;
            break;
        case nib_defaults: cls=defaults_class; break;
        case nib_text: cls=field_class; break;
        case nib_image: cls=image_view_class; break;
        case nib_image_cell: case nib_text_cell: break; /* projected values only; never bindable endpoints */
        default: appkit_unsupported();
        }
        g->classes[i]=cls;
        g->awake[i]=cls && launch_method(cls,"awakeFromNib",0);
    }
    Class delegate=g->classes[nib_index(g,p->delegate)];
    launch_method(delegate,"applicationWillFinishLaunching:",1);
    launch_method(delegate,"applicationDidFinishLaunching:",1);
    for (unsigned i=0;i<p->link_count;++i) {
        const struct nib_plan_link *l=&p->links[i]; char key[256];
        Class src=g->classes[nib_index(g,l->source)];
        Class dst=l->destination ? g->classes[nib_index(g,l->destination)] : NULL;
        if (!src || (l->destination && !dst)) appkit_unsupported();
        if (l->kind==nib_outlet) {
            /* The reader matched this reciprocal content outlet to both
             * bindings. The destination supplies the arrays, not the rows. */
            if (src==tree_controller_class) {
                const char *content=class_types(dst,"content"), *sort=class_types(dst,"sortDescriptors");
                if (!content || !sort || !same_type(content,"@16@0:8") || !same_type(sort,"@16@0:8")) appkit_unsupported();
                continue;
            }
            struct nib_setter w={0};
            if (!archive_name(bytes,size,l->label,key,max_key)) appkit_unsupported();
            struct nib_bind_result result=binding(l,src,dst,key,NULL,0,&w);
            if (result.status!=nib_bind_ok) appkit_unsupported();
            g->ivars[i]=result.candidate;
            g->selectors[i]=w.selector;
        } else {
            if (src!=item_class && l->destination!=p->owner && l->destination!=p->delegate) appkit_unsupported();
            const char *name=launch_text(bytes,l->label,key);
            /* A window loan covers this activation only. Keep the standard
             * workspace commands visible but disconnected, never retargeted. */
            if (l->kind==nib_action && src==item_class && dst==app_class && l->destination==p->owner &&
                (same_type(name,"hideOtherApplications:") || same_type(name,"unhideAllApplications:"))) {
                if (p->objects[nib_index(g,l->source)].menu_defaults_key.len) appkit_unsupported();
                g->selectors[i]=NULL;
                continue;
            }
            SEL sel=dst ? launch_selector(name,dst) : responder_selector(name);
            if (!sel || (dst && !launch_method(dst,sel,1))) appkit_unsupported();
            g->selectors[i]=sel;
        }
    }
}

static void check_direct_access(const struct main_nib *g)
{
    for (unsigned i=0;i<g->plan.link_count;++i) {
        const struct nib_plan_link *l=&g->plan.links[i];
        if (l->kind!=nib_outlet) continue;
        Class cls=g->classes[nib_index(g,l->source)];
        if (cls!=tree_controller_class && g->ivars[i] &&
            !(signed char)(uintptr_t)appkit_send(cls,"accessInstanceVariablesDirectly")) appkit_unsupported();
    }
}

static const void *owned_ascii_string(const char *text)
{
    if (!(*(const uint32_t *)0x4ffffff8 & (1u<<7))) appkit_unsupported();
    const void *(*create)(const void *,const char *,uint32_t)=CF(CFStringCreateWithCString);
    const void *s=create ? create(NULL,text,0x0600) : NULL;
    if (!s) appkit_unsupported();
    return s;
}

static const void *archive_cf_string(const unsigned char *bytes,struct nib_plan_text t)
{
    char buf[256];
    return owned_ascii_string(launch_text(bytes,t,buf));
}

static const void *menu_string(const char *text)
{
    return appkit_send(projected_string(text),"retain");
}

static const void *menu_text(const unsigned char *bytes,struct nib_plan_text t)
{
    extern __attribute__((visibility("hidden"))) const char empty_text[];
    if (!t.len) return empty_text;
    char buf[256];
    return owned_ascii(launch_text(bytes,t,buf));
}

extern __attribute__((visibility("hidden"))) const char popup_coder_class[];
struct popup_coder {
    Class isa;
    struct popup *receiver;
    struct button_cell *cell;
    struct menu *menu;
    struct menu_item *selection;
};
const void *popup_decode_key(struct popup_coder *coder,SEL cmd,const void *key)
{
    (void)cmd;
    const char *name=appkit_send(key,"UTF8String");
    if (!coder->cell || !name || !same_type(name,"NSCell")) appkit_unsupported();
    return coder->cell;
}
void *popup_decode(struct popup *popup,SEL cmd,struct popup_coder *coder)
{
    (void)cmd;
    require_instance_class(coder,popup_coder_class);
    if (coder->receiver!=popup || !coder->cell || !coder->menu) appkit_unsupported();
    coder->receiver=NULL;
    button_set_cell(&popup->button,NULL,coder->cell);
    popup_set_menu(popup,NULL,coder->menu);
    popup_select(popup,NULL,coder->selection);
    return popup;
}
static void decode_popup(struct main_nib *g,unsigned index,unsigned menu)
{
    const struct darwin_nib_plan *p=&g->plan;
    Class cls=g->classes[index];
    struct popup_coder *coder=new_instance(popup_coder_class);
    coder->cell=new_instance(popup_cell_class);
    coder->menu=g->objects[menu];
    for (unsigned j=0;j<p->object_count;++j) {
        const struct nib_plan_object *item=&p->objects[j];
        if (item->parent==p->objects[menu].uid && (item->flags&nib_plan_checked)) coder->selection=g->objects[j];
    }
    struct popup *popup=appkit_send(cls,"alloc");
    require_instance_class(popup,cls);
    popup->button.control.frame=projected_rect(p->objects[index].frame);
    coder->receiver=popup;
    if (appkit_send(popup,"initWithCoder:",coder)!=popup || coder->receiver || popup->button.cell!=coder->cell)
        appkit_unsupported();
    require_instance_class(popup,cls);
    g->objects[index]=popup;
    appkit_send(coder->cell,"release");
    coder->cell=NULL; coder->menu=NULL; coder->selection=NULL;
    appkit_send(coder,"release");
}

static __attribute__((noinline)) void build_window(const void *app,const unsigned char *bytes,
                                                    struct main_nib *g,unsigned i)
{
    const struct darwin_nib_plan *p=&g->plan;
    unsigned uid=p->objects[i].uid;
    for (unsigned j=0;j<p->link_count;++j) {
        const struct nib_plan_link *l=&p->links[j];
        if (l->kind!=nib_outlet || l->source!=p->delegate || l->destination!=uid) continue;
        struct nib_window model;
        if (!darwin_nib_project_window(bytes,p,uid,&model)) appkit_unsupported();
        struct projected_control *decoded[nib_window_children];
        for (unsigned k=0;k<model.count;++k) {
            unsigned slot=nib_index(g,model.controls[k].uid);
            if (p->objects[slot].kind==nib_scroll) build_scroll(g,slot);
            decoded[k]=g->objects[slot];
            if (p->objects[slot].kind==nib_popup_subclass && !decoded[k]) appkit_unsupported();
        }
        struct projected_window *w=materialize_window(app,&model,decoded);
        g->objects[i]=w; g->objects[nib_index(g,model.content)]=w->content;
        for (unsigned k=0;k<model.count;++k) {
            void *c=appkit_send(w->content->subviews,"objectAtIndex:",(size_t)k);
            unsigned view=nib_index(g,model.controls[k].uid);
            g->objects[view]=c;
            if (p->objects[view].kind==nib_scroll) continue;
            if (p->objects[view].control_tooltip.len)
                ((struct projected_control *)c)->tooltip=menu_text(bytes,p->objects[view].control_tooltip);
            if (p->objects[view].key.len)
                ((struct projected_button *)c)->defaults_key=archive_cf_string(bytes,p->objects[view].key);
            if (model.controls[k].kind==nib_search_field) {
                unsigned index=nib_index(g,model.controls[k].cell);
                g->objects[index]=search_cell(c);
                ((struct projected_search *)c)->placeholder=menu_text(bytes,p->objects[index].key);
            } else if (p->objects[view].kind==nib_button_view || model.controls[k].kind==nib_popup_button) {
                unsigned index=nib_index(g,model.controls[k].cell);
                struct button_cell *cell=button_cell(c);
                g->objects[index]=cell;
                cell->is_switch=!!(p->objects[index].flags&nib_plan_switch);
                cell->appearance=model.controls[k].kind;
                cell->checked=!!(p->objects[index].flags&nib_plan_checked);
                if (p->objects[index].key.len) cell->key=menu_text(bytes,p->objects[index].key);
            }
        }
        return;
    }
    appkit_unsupported(); /* No supported outlet selects this window. */
}

static __attribute__((noinline)) void stage_main(const void *app,struct main_nib *g)
{
    struct text_span archive=map_main_archive();
    const unsigned char *bytes=archive.p;
    unsigned size=archive.n;
    struct darwin_nib_plan *p=&g->plan;
    if (!darwin_nib_main_plan(bytes,size,p)) appkit_unsupported();
    preflight_main(bytes,size,g);
    launch_unmap(archive);
    /* One startup window can own the focused work loan. Refuse missing
     * authority before invoking any custom initializer. */
    unsigned visible=0;
    for (unsigned i=0;i<p->object_count;++i) {
        const struct nib_plan_object *o=&p->objects[i];
        if (o->kind==nib_window_template && (o->flags&nib_plan_visible)) {
            if (visible++) appkit_unsupported();
            show_work_window(o->frame.w,o->frame.h,NULL,NULL);
        }
    }
    check_direct_access(g);
    archive=map_main_archive();
    if (!archive.p || archive.n!=size) appkit_unsupported();
    bytes=archive.p;
    for (unsigned i=0;i<p->object_count;++i) {
        const struct nib_plan_object *o=&p->objects[i]; Class cls=g->classes[i];
        if (o->kind==nib_menu) {
            const void *title=menu_text(bytes,o->value);
            struct menu *menu=appkit_send(appkit_send(cls,"alloc"),init_title_sel,title);
            appkit_send(title,"release");
            if (!menu) appkit_unsupported();
            menu->autoenables=!(o->flags&nib_plan_manual_menu);
            g->objects[i]=menu;
        } else if (o->kind==nib_item) {
            const void *title, *key=menu_text(bytes,o->key);
            if (o->flags&nib_plan_wide_title) {
                char buf[256];
                if (!darwin_nib_title_utf8(bytes+o->value.off,o->value.len,buf)) appkit_unsupported();
                title=menu_string(buf);
            } else title=menu_text(bytes,o->value);
            struct menu_item *item=appkit_send(appkit_send(cls,"alloc"),init_item_sel,
                title,NULL,key);
            appkit_send(title,"release"); appkit_send(key,"release");
            if (!item) appkit_unsupported();
            item->state->tag=o->tag; item->state->separator=!!(o->flags&nib_plan_separator);
            item->state->key_mask=o->key_mask;
            item->state->check=!!(o->flags&nib_plan_checked);
            item->state->enabled=!(o->flags&nib_plan_disabled);
            if (o->tooltip.len) item->state->tooltip=menu_text(bytes,o->tooltip);
            if (o->menu_defaults_key.len) item->state->defaults_key=archive_cf_string(bytes,o->menu_defaults_key);
            g->objects[i]=item;
        } else if (o->kind==nib_tree) {
            g->objects[i]=new_instance(cls);
            appkit_send(g->objects[i],"setChildrenKeyPath:",projected_string(launch_text(bytes,o->key,(char[256]){0})));
        } else if (o->kind==nib_defaults) {
            extern __attribute__((visibility("hidden"))) void *shared_controller(void);
            g->objects[i]=shared_controller();
        }
    }
    /* Assemble menus before subclass initializers inspect or alter them. */
    for (unsigned n=0;n<p->object_count;++n) for (unsigned i=0;i<p->object_count;++i) {
        const struct nib_plan_object *o=&p->objects[i];
        if (o->kind==nib_item && o->ordinal==n) menu_add(nib_instance(g,o->parent),NULL,g->objects[i]);
    }
    for (unsigned i=0;i<p->object_count;++i) {
        const struct nib_plan_object *o=&p->objects[i];
        if (o->kind!=nib_menu) continue;
        const struct nib_plan_object *owner=&p->objects[nib_index(g,o->parent)];
        if (owner->kind!=nib_popup_cell) continue;
        unsigned view=nib_index(g,owner->parent);
        if (p->objects[view].kind!=nib_popup_subclass) continue;
        launch_unmap(archive);
        decode_popup(g,view,i);
        archive=map_main_archive();
        if (!archive.p || archive.n!=size) appkit_unsupported();
        preflight_main(archive.p,archive.n,g);
    }
    for (unsigned i=0;i<p->object_count;++i)
        if (p->objects[i].kind==nib_window_template) build_window(app,archive.p,g,i);
    for (unsigned i=0;i<p->object_count;++i) {
        const struct nib_plan_object *o=&p->objects[i];
        if (o->kind!=nib_column) continue;
        struct outline_view *view=nib_instance(g,o->parent);
        struct table_column *column=g->objects[i]=new_instance(table_column_class);
        column->owner=view;
        column->identifier=menu_text(archive.p,o->key);
        column->header=new_instance(column_header_class);
        column->header->title=menu_text(archive.p,o->value);
        if (o->flags&nib_plan_display_name) view->table.display_key=owned_ascii("displayname");
        column->min=o->min_width; column->width=o->width; column->max=o->max_width;
        const void *key=menu_text(archive.p,o->sort_key);
        column->sort=appkit_send(appkit_send(sort_class,"alloc"),"initWithKey:ascending:selector:",key,1,"compare:");
        appkit_send(key,"release");
        view->columns=projected_array(&column,1);
        appkit_send(column,"release");
    }
    launch_unmap(archive);
}

static __attribute__((noinline)) void recheck_main(struct main_nib *g)
{
    /* Bundle resources are immutable in this activation. Setters must use
     * current method/property metadata even if a custom initializer edited it. */
    struct text_span archive=map_main_archive();
    preflight_main(archive.p,archive.n,g);
    launch_unmap(archive);
}

static const void *connect_main_nib(const void *app,struct projected_window **startup)
{
    struct main_nib g;
    for (unsigned i=0;i<nib_plan_objects;++i) g.objects[i]=NULL;
    stage_main(app,&g);
    const struct darwin_nib_plan *p=&g.plan;
    /* No archive mapping survives into custom initializers or outlet setters. */
    for (unsigned i=0;i<p->object_count;++i) {
        if (p->objects[i].kind!=nib_custom) continue;
        Class cls=g.classes[i];
        if (cls==app_class) g.objects[i]=(void *)app;
        else if (cls==fm_class) g.objects[i]=(void *)fm_shared();
        else g.objects[i]=appkit_send(appkit_send(cls,"alloc"),"init");
    }
    recheck_main(&g);
    check_direct_access(&g);
    /* A custom initializer may substitute an instance. Nothing is connected
     * until all actual classes and identities agree with the preflight. */
    for (unsigned i=0;i<p->object_count;++i) if (g.classes[i]) {
        require_instance_class(g.objects[i],g.classes[i]);
        for (unsigned j=0;j<i;++j) if (g.objects[i]==g.objects[j] &&
            g.classes[i]!=app_class && g.classes[i]!=fm_class) appkit_unsupported();
        /* An outlet setter can replace a cell before awakeFromNib. */
        if (p->objects[i].kind==nib_button_cell || p->objects[i].kind==nib_popup_cell) appkit_send(g.objects[i],"retain");
    }
    for (unsigned i=0;i<p->object_count;++i) {
        const struct nib_plan_object *o=&p->objects[i];
        if (o->kind!=nib_menu) continue;
        const struct nib_plan_object *owner=&p->objects[nib_index(&g,o->parent)];
        if (owner->kind!=nib_popup_cell || p->objects[nib_index(&g,owner->parent)].kind==nib_popup_subclass) continue;
        struct popup *popup=nib_instance(&g,owner->parent);
        popup_set_menu(popup,NULL,g.objects[i]);
        for (unsigned j=0;j<p->object_count;++j) {
            const struct nib_plan_object *item=&p->objects[j];
            if (item->parent==o->uid && (item->flags&nib_plan_checked)) popup_select(popup,NULL,g.objects[j]);
        }
    }
    for (unsigned i=0;i<p->link_count;++i) {
        const struct nib_plan_link *l=&p->links[i];
        if (l->kind==nib_outlet) continue;
        void *src=nib_instance(&g,l->source), *dst=l->destination ? nib_instance(&g,l->destination) : NULL;
        if (!g.selectors[i]) {
            struct item_state *state=item_storage(src);
            state->enabled=0;
            state->target=NULL;
            state->action=NULL;
            continue;
        }
        if (l->kind==nib_inline_action && g.classes[nib_index(&g,l->destination)]==menu_class) item_set_submenu(src,NULL,dst);
        appkit_send(src,"setTarget:",dst);
        appkit_send(src,"setAction:",g.selectors[i]);
    }
    for (unsigned i=0;i<p->link_count;++i) {
        const struct nib_plan_link *l=&p->links[i];
        if (l->kind!=nib_outlet) continue;
        unsigned src=nib_index(&g,l->source);
        if (g.classes[src]==tree_controller_class) {
            tree_bind_model(g.objects[src],nib_instance(&g,l->destination));
            unsigned uid=p->objects[src].tree.outline;
            if (uid) {
                struct outline_view *view=nib_instance(&g,uid);
                view->tree=appkit_send(g.objects[src],"retain");
            }
        }
        else if (g.ivars[i]) OBJC_FN(object_setIvar,void,void *,Ivar,void *)(g.objects[src],g.ivars[i],nib_instance(&g,l->destination));
        else appkit_send(g.objects[src],g.selectors[i],nib_instance(&g,l->destination));
    }
    for (unsigned i=0;i<p->object_count;++i) if (g.awake[i]) {
        unsigned j=0; while (j<i && g.objects[j]!=g.objects[i]) ++j;
        if (j==i) appkit_send(g.objects[i],"awakeFromNib");
    }
    for (unsigned i=0;i<p->object_count;++i) {
        const struct nib_plan_object *o=&p->objects[i];
        /* The activation owns top-level objects. Menus own their items;
         * submenu items own their child menus. Projection owns its subtree. */
        if (o->kind==nib_window_template && (o->flags&nib_plan_visible)) *startup=g.objects[i];
        if (o->kind==nib_button_cell || o->kind==nib_popup_cell || o->kind==nib_item ||
            (o->kind==nib_menu && o->parent!=p->owner)) appkit_send(g.objects[i],"release");
    }
    return nib_instance(&g,p->delegate);
}
