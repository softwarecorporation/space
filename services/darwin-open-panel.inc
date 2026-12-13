/* A directory URL conveys no filesystem authority. */
extern __attribute__((visibility("hidden"))) const char save_panel_class[],open_panel_class[];
struct save_panel {
    struct projected_window window;
    const void *types, *directory;
};
struct open_panel {
    struct save_panel save;
    signed char files, directories, multiple;
    const void *urls;
};
_Static_assert(sizeof(struct save_panel)==120 && sizeof(struct open_panel)==136, "panel method layout");

void *panel_create(const void *cls)
{
    return appkit_send(new_instance(cls),"autorelease");
}

struct open_panel *open_panel_init(struct open_panel *p)
{
    p->files=1;
    return p;
}

void open_panel_dealloc(struct open_panel *p)
{
    appkit_send(p->urls,"release");
    appkit_super_dealloc(p,open_panel_class);
}

const void *open_panel_urls(struct open_panel *p)
{
    if (!p->urls) p->urls=projected_array(NULL,0);
    return p->urls;
}
const void *open_panel_url(struct open_panel *p)
{
    return appkit_send(p->urls,"count") ? appkit_send(p->urls,"objectAtIndex:",0UL) : NULL;
}

static struct projected_control *panel_control(struct projected_content *view,const void *cls,
                                               struct view_rect frame,const void *value)
{
    struct projected_control *c=new_instance(cls);
    c->frame=frame;
    if (cls==box_class) c->box_type=2;
    else if (value) control_set_value(c,NULL,value);
    content_add(view,NULL,c);
    appkit_send(c,"release");
    return c;
}

static long track_menu_rows(struct menu *menu,struct view_point at,struct popup *popup,int allow_child)
{
    /* Drain delegate temporaries before the next level or action allocates. */
    struct appkit_pool pool __attribute__((cleanup(pop_pool)))=push_pool();
    if (!popup) {
        const void *delegate=menu_delegate(menu);
        const char *types=action_types(delegate,"menuWillOpen:");
        if (types) {
            if (!same_type(types,"v24@0:8@16")) appkit_unsupported();
            appkit_send(delegate,"menuWillOpen:",menu);
        }
    }
    if (menu->count>nib_window_children) appkit_unsupported();
    if (!menu->count) return 0;
    if (menu->autoenables) {
        unsigned long count=menu->count;
        for (unsigned i=0;i<count;i++) {
            struct menu_item *entry=menu->items[i];
            struct item_state *s=entry->state;
            if (s->separator || s->submenu) continue;
            const void *target=action_target((const void *)0x50005000,s->target,s->action);
            int enabled=action_types(target,s->action)!=NULL;
            const char *types=enabled ? action_types(target,"validateMenuItem:") : NULL;
            if (types) {
                if (!same_type(types,"c24@0:8@16") && !same_type(types,"B24@0:8@16")) appkit_unsupported();
                enabled=(signed char)(uintptr_t)appkit_send(target,"validateMenuItem:",entry);
                if ((popup && popup->menu!=menu) || menu->count!=count || menu->items[i]!=entry) appkit_unsupported();
            }
            s->enabled=!!enabled;
        }
    }
    struct menu_item *current=popup ? popup_selected(popup) : NULL;
    int height=0;
    for (unsigned i=0;i<menu->count;i++) height+=item_read(menu->items[i])->separator ? 10 : 36;
    const void *app=(const void *)0x50005000;
    struct modal *parent=(void *)modal_slot(app)->value;
    struct projected_window **cache=parent ? &parent->menu_windows[!allow_child] : NULL;
    struct projected_window *w=cache ? *cache : NULL;
    struct view_rect frame={at.x,at.y,240,height};
    struct projected_control *rows[nib_window_children];
    /* Only reuse private controls of the same shape. The delegate may have
     * replaced every item, changed separators or disabled an action. */
    if (w) {
        *cache=NULL;
        const void *children=w->content->subviews;
        int reuse=(size_t)appkit_send(children,"count")==menu->count;
        for (unsigned i=0;reuse && i<menu->count;i++) {
            rows[i]=appkit_send(children,"objectAtIndex:",i);
            const struct item_state *s=item_read(menu->items[i]);
            reuse=rows[i]->isa==(s->separator ? box_class : s->enabled ? button_class : field_class);
        }
        if (!reuse) { appkit_send(w,"release"); w=NULL; }
    }
    if (!w) w=new_instance(win_class);
    w->initial=NULL;
    for (unsigned i=0;i<menu->count;i++) {
        struct menu_item *entry=menu->items[i];
        const struct item_state *s=item_read(entry);
        if ((s->submenu && !allow_child) || (s->separator && s->image)) appkit_unsupported();
        if (s->separator) {
            height-=10;
            if (!w->content) rows[i]=new_instance(box_class);
            rows[i]->box_type=2;
            rows[i]->frame=(struct view_rect){8,height,224,10};
            continue;
        }
        if (s->enabled && !s->action && !s->submenu) appkit_unsupported();
        height-=36;
        if (!w->content) rows[i]=new_instance(s->enabled ? button_class : field_class);
        struct projected_control *row=rows[i];
        row->frame=(struct view_rect){8,height+2,224,32};
        appkit_replace(&row->value,entry,"retain");
        row->uid=i+1;
        if (s->enabled && (!w->initial || entry==current)) w->initial=row;
    }
    if (!w->content) window_content_init(w,frame,rows,menu->count);
    else w->frame=frame;
    long selected=window_loop(app,w,NULL,menu_tracking);
    if (cache) {
        for (unsigned i=0;i<menu->count;i++)
            if (rows[i]->isa!=box_class) appkit_replace(&rows[i]->value,NULL,"retain");
        *cache=w;
    } else appkit_send(w,"release");
    return selected;
}

signed char menu_popup(struct menu *menu,const char *cmd,const void *item,struct view_point at,const void *view)
{
    (void)cmd;
    if (item || view) appkit_unsupported();
    long selected=track_menu_rows(menu,at,NULL,1);
    if (selected<=0) return 0;
    /* Each level releases the focused seat before the next menu or panel.
     * A guest delegate can detach the child while rebuilding its rows. */
    struct menu *child=item_submenu(menu->items[selected-1]);
    if (child) {
        appkit_send(child,"retain");
        selected=track_menu_rows(child,at,NULL,0);
    }
    if (selected>0) menu_perform(child ? child : menu,NULL,selected-1);
    if (child) appkit_send(child,"release");
    return selected>0;
}

static struct view_point menu_point(const struct backing *b,int x,int y)
{
    int area[10];
    if (modal_call2(SPACE_OUTPUT_WORK_AREA,sizeof area,(long)area)) appkit_unsupported();
    return (struct view_point){b->x+x+area[0]-area[4],area[5]+area[7]-area[1]-b->y-y};
}

static void track_popup(struct popup *popup,const struct backing *b)
{
    struct menu *menu=popup->menu;
    if (!menu || !menu->count) return;
    struct area r=device_rect(popup->button.control.frame);
    struct view_point at=menu_point(b,r.x,r.y+r.h);
    long selected=track_menu_rows(menu,at,popup,0);
    if (selected<=0) return;
    struct menu_item *item=menu->items[selected-1];
    if (item->state->action!=popup_action_sel) popup_select(popup,NULL,item);
    menu_perform(menu,NULL,selected-1);
}

struct alert {
    const void *isa,*message,*info;
    struct projected_window *window;
    struct projected_control *button,*heading,*detail;
    unsigned long style;
};
_Static_assert(sizeof(struct alert)==64,"NSAlert layout");

unsigned long alert_style(struct alert *a) { return a->style; }
void alert_set_style(struct alert *a,const char *cmd,unsigned long style)
{
    (void)cmd;
    if (style>2) appkit_unsupported();
    a->style=style;
}

struct projected_window *alert_window(struct alert *a)
{
    if (!a->window) {
        a->window=window_content_init(new_instance(win_class),(struct view_rect){0,0,520,208},NULL,0);
        a->window->prevents_termination=1;
        a->heading=panel_control(a->window->content,field_class,(struct view_rect){28,138,464,32},a->message);
        a->detail=panel_control(a->window->content,field_class,(struct view_rect){28,100,464,32},a->info);
    }
    return a->window;
}

struct projected_control *alert_add_button(struct alert *a,const char *cmd,const void *title)
{
    (void)cmd;
    if (a->button) appkit_unsupported();
    struct projected_window *w=alert_window(a);
    a->button=panel_control(w->content,button_class,(struct view_rect){370,26,122,38},title);
    button_set_key((struct projected_button *)a->button,NULL,projected_string("\r"));
    w->initial=a->button;
    return a->button;
}

long alert_run(struct alert *a)
{
    if (!a->button) alert_add_button(a,NULL,projected_string("OK"));
    control_set_value(a->heading,NULL,a->message);
    control_set_value(a->detail,NULL,a->info);
    const char *title=a->style==2 ? "Critical" : a->style==1 ? "Information" : "Warning";
    appkit_replace(&a->window->title,projected_string(title),"copy");
    return window_loop((const void *)0x50005000,a->window,a->button,modal_alert);
}

void alert_dealloc(struct alert *a)
{
    extern __attribute__((visibility("hidden"))) const char alert_class[];
    appkit_send(a->window,"release");
    appkit_send(a->message,"release");
    appkit_send(a->info,"release");
    appkit_super_dealloc(a,alert_class);
}

signed char workspace_package(struct darwin_launch_slot *workspace,const char *cmd,const void *name)
{
    (void)cmd;
    if (workspace!=workspace_shared(workspace_class)) appkit_unsupported();
    char path[1024];
    const void *bundle=selected_application(path,main_bundle_length(path));
    signed char matches=(signed char)(uintptr_t)appkit_send(bundle,"isEqualToString:",name);
    appkit_send(bundle,"release");
    return matches;
}

#include "darwin-fsref.h"
/* The only reachable handler is the running application's own delegate.
 * Pass a name, never a file handle or a grant from the picker. */
signed char workspace_open(struct darwin_launch_slot *workspace,const char *cmd,
                           const void *document,const void *application)
{
    if (libsystem_context()!=0 || !application || !document ||
        !workspace_package(workspace,cmd,application)) return 0;
    const uint8_t *path=appkit_send(document,"UTF8String");
    uint8_t directory;
    if (!path || path[0]!='/' || bundle_kind(path,&directory) || directory) return 0;
    const void *app=appkit_send(app_class,"sharedApplication");
    const void *delegate=appkit_send(app,"delegate");
    const char *selector="application:openFile:";
    const char *types=action_types(delegate,selector);
    if (!types) return 0;
    if (!same_type(types,"c32@0:8@16@24") && !same_type(types,"c@:@@")) appkit_unsupported();
    return (signed char)(uintptr_t)appkit_send(delegate,selector,app,document);
}

void *application_icon(void) { return bundle_icon(NULL); }

void *image_from_resources(const void *cls,const char *cmd,const void *key)
{
    if (!key) return NULL;
    void *image=image_named(cls,cmd,key);
    return image ? image : bundle_icon(key);
}

/* One bit per pixel, top to bottom. Unknown types get a folded document. */
void *workspace_type_icon(struct darwin_launch_slot *workspace,const char *cmd,const void *type)
{
    (void)cmd;
    extern __attribute__((visibility("hidden"))) const char image_class[];
    static const uint16_t document[16]={0,0x1fc0,0x1040,0x1060,0x1050,0x1078,0x1008,0x1f88,
        0x1008,0x1f88,0x1008,0x1e08,0x1008,0x1008,0x1ff8,0};
    static const uint16_t home[16]={0,0x0180,0x03c0,0x0660,0x0c30,0x1818,0x300c,0x6006,
        0x1818,0x1818,0x1bd8,0x1a58,0x1a58,0x1a58,0x1e78,0};
    static const uint16_t lock[16]={0,0x03c0,0x0660,0x0c30,0x0c30,0x0c30,0x1ff8,0x3ffc,
        0x3ffc,0x3e7c,0x3e7c,0x3e7c,0x3ffc,0x3ffc,0x1ff8,0};
    if (workspace!=workspace_shared(workspace_class) || !type) appkit_unsupported();
    if (!(*(const uint32_t *)0x4ffffff8 & (1u<<7))) return NULL;
    const void *(*create)(const void *,const uint8_t *,long)=CF(CFDataCreate);
    if (!create || !CF(CFRelease)) return NULL;
    const uint16_t *rows=document;
    int open=0;
    if ((size_t)appkit_send(type,"lengthOfBytesUsingEncoding:",4UL)==6) {
        struct text_span code={appkit_send(type,"UTF8String"),6};
        if (!code.p) return NULL;
        open=text_equal(code,"'ulck'");
        if (open || text_equal(code,"'lock'")) rows=lock;
        if (text_equal(code,"'thom'")) rows=home;
    }
    struct tiff t;
    for (size_t i=0;i<sizeof header;++i) ((uint8_t *)&t.header)[i]=((const uint8_t *)&header)[i];
    for (unsigned y=0;y<side;++y) {
        unsigned bits=rows[y];
        if (open && (y==4 || y==5)) bits &= ~0x30u;
        for (unsigned x=0;x<side;++x) {
            uint8_t *p=t.rgba+4*(side*y+x);
            p[0]=36; p[1]=55; p[2]=76; p[3]=(bits & (0x8000u>>x)) ? 255 : 0;
        }
    }
    const void *data=create(NULL,(const uint8_t *)&t,sizeof t);
    if (!data) return NULL;
    struct image *image=new_instance(image_class);
    image->tiff=data; image->w=image->h=side;
    return appkit_borrow(image);
}

long open_panel_run(struct open_panel *p)
{
    const void *types=p->save.types,*dir=p->save.directory;
    /* Multiple selection permits a singleton. The guest image exposes at
     * most one application, so both modes have the same possible results. */
    const void *applications=projected_string("/Applications");
    if (!p->files || p->directories ||
        !(signed char)(uintptr_t)appkit_send(dir,"isFileURL") ||
        !(signed char)(uintptr_t)appkit_send(appkit_send(dir,"path"),"isEqualToString:",applications)) appkit_unsupported();
    appkit_send(applications,"release");

    int matches=!types;
    if (types) {
        const void *extension=projected_string("app");
        const void *uti=projected_string("com.apple.application-bundle");
        size_t count=(size_t)appkit_send(types,"count");
        for (size_t i=0;i<count && !matches;++i) {
            const void *type=appkit_send(types,"objectAtIndex:",i);
            matches=(signed char)(uintptr_t)appkit_send(type,"isEqualToString:",extension) ||
                (signed char)(uintptr_t)appkit_send(type,"isEqualToString:",uti);
        }
        appkit_send(extension,"release");
        appkit_send(uti,"release");
    }

    char path[1024];
    unsigned end=main_bundle_length(path),start=sizeof "/Applications/"-1;
    if (end<=start+4 ||
        !text_equal((struct text_span){(unsigned char *)path,start},"/Applications/")) appkit_unsupported();
    int width=0;
    for (unsigned i=start;i<end;i++) {
        unsigned ch=(unsigned char)path[i];
        if (ch<32 || ch>126 || ch=='/') appkit_unsupported();
        width+=glyphs[ch-32].advance;
    }
    if (width>680) appkit_unsupported();
    const void *bundle=selected_application(path,end);
    if (!bundle) appkit_unsupported();
    appkit_replace(&p->urls,NULL,"retain");
    struct projected_window *w=&p->save.window;
    const void *app=(const void *)0x50005000;
    struct modal *parent=(void *)modal_slot(app)->value;
    if (w->content) appkit_unsupported();
    struct projected_control *rows[4];
    const void *choice_class=matches ? button_class : field_class;
    if (parent && parent->picker_content) {
        struct projected_content *view=parent->picker_content;
        parent->picker_content=NULL;
        for (unsigned i=0;i<4;i++) rows[i]=appkit_send(view->subviews,"objectAtIndex:",i);
        if (rows[2]->isa==choice_class) {
            w->content=view;
            w->frame=(struct view_rect){0,0,mw,mh};
            w->title=projected_string("");
        } else appkit_send(view,"release");
    }
    if (!w->content) {
        rows[0]=new_instance(field_class);
        rows[0]->frame=(struct view_rect){36,272,708,36};
        rows[0]->value=projected_string("Choose an application");
        rows[1]=new_instance(field_class);
        rows[1]->frame=(struct view_rect){36,228,708,32};
        rows[2]=new_instance(choice_class);
        rows[2]->frame=(struct view_rect){36,164,708,48};
        rows[3]=new_instance(button_class);
        rows[3]->frame=(struct view_rect){612,36,132,40};
        rows[3]->value=projected_string("Cancel");
        window_content_init(w,(struct view_rect){0,0,mw,mh},rows,4);
    }
    control_set_value(rows[1],NULL,appkit_send(dir,"path"));
    rows[2]->value=projected_string(matches ? path+start : "No matching applications");
    long result=window_loop(app,w,rows[2],open_dialog);
    if (parent) {
        appkit_replace(&rows[1]->value,NULL,"retain");
        appkit_replace(&rows[2]->value,NULL,"retain");
        parent->picker_content=w->content;
    } else appkit_send(w->content,"release");
    w->content=NULL;
    appkit_send(w->title,"release"); w->title=NULL;
    if (result==1) {
        const void *url=appkit_send(dir,"class");
        url=appkit_send(url,"fileURLWithPath:isDirectory:",bundle,1);
        if (!url) appkit_unsupported();
        p->urls=projected_array(&url,1);
        appkit_send(url,"release");
    }
    appkit_send(bundle,"release");
    return result;
}

const void *panel_types(struct save_panel *p) { return p->types; }
const void *panel_directory(struct save_panel *p) { return p->directory; }
void panel_set_types(struct save_panel *p,const char *cmd,const void *v)
{
    (void)cmd;
    appkit_replace(&p->types,v,"copy");
}
void panel_set_directory(struct save_panel *p,const char *cmd,const void *v)
{
    (void)cmd;
    appkit_replace(&p->directory,v,"copy");
}
void save_panel_dealloc(struct save_panel *p)
{
    appkit_send(p->types,"release");
    appkit_send(p->directory,"release");
    appkit_super_dealloc(p,save_panel_class);
}

signed char panel_files(struct open_panel *p) { return p->files; }
signed char panel_directories(struct open_panel *p) { return p->directories; }
signed char panel_multiple(struct open_panel *p) { return p->multiple; }
void panel_set_files(struct open_panel *p,const char *cmd,signed char v) { (void)cmd; p->files=!!v; }
void panel_set_directories(struct open_panel *p,const char *cmd,signed char v) { (void)cmd; p->directories=!!v; }
void panel_set_multiple(struct open_panel *p,const char *cmd,signed char v) { (void)cmd; p->multiple=!!v; }
