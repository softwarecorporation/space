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

signed char menu_popup(struct menu *menu,const char *cmd,const void *item,struct view_point at,const void *view)
{
    (void)cmd;
    if (item || view || menu->autoenables || menu->count>nib_window_children) appkit_unsupported();
    if (!menu->count) return 0;
    int height=0;
    for (unsigned i=0;i<menu->count;i++) height+=item_read(menu->items[i])->separator ? 10 : 36;
    struct projected_window *w=window_content_init(new_instance(win_class),(struct view_rect){at.x,at.y,240,height});
    for (unsigned i=0;i<menu->count;i++) {
        struct menu_item *entry=menu->items[i];
        const struct item_state *s=item_read(entry);
        if (s->submenu || (s->separator && s->image)) appkit_unsupported();
        if (s->separator) {
            height-=10;
            panel_control(w->content,box_class,(struct view_rect){8,height,224,10},NULL);
            continue;
        }
        if (s->enabled && !s->action) appkit_unsupported();
        height-=36;
        struct projected_control *row=panel_control(w->content,s->enabled ? button_class : field_class,
            (struct view_rect){8,height+2,224,32},NULL);
        appkit_replace(&row->value,entry,"retain");
        row->uid=i+1;
        if (!w->initial && s->enabled) w->initial=row;
    }
    long selected=window_loop((const void *)0x50005000,w,NULL,menu_tracking);
    appkit_send(w,"release");
    /* The action can open another modal. Release the popup seat first. */
    if (selected<=0) return 0;
    menu_perform(menu,NULL,selected-1);
    return 1;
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
        a->window=window_content_init(new_instance(win_class),(struct view_rect){0,0,520,208});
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

/* Both workspace queries and the picker require the executable's exact
 * application directory and a selected filesystem row for it. */
static const void *selected_application(char path[1024],unsigned end)
{
    if (end<=4 || !text_equal((struct text_span){(unsigned char *)path+end-4,4},".app")) return NULL;
    path[end]=0;
    const void *bundle=projected_string(path);
    const void *manager=appkit_send(foundation_export("_OBJC_CLASS_$_NSFileManager",
        sizeof "_OBJC_CLASS_$_NSFileManager"),"defaultManager");
    return (signed char)(uintptr_t)appkit_send(manager,"fileExistsAtPath:",bundle) ? bundle : NULL;
}

signed char workspace_package(struct darwin_launch_slot *workspace,const char *cmd,const void *name)
{
    (void)cmd;
    if (workspace!=workspace_shared(workspace_class)) appkit_unsupported();
    char path[1024];
    const void *bundle=selected_application(path,main_bundle_length(path));
    return bundle && (signed char)(uintptr_t)appkit_send(bundle,"isEqualToString:",name);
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

static int icon_leaf(struct text_span value)
{
    if (!value.p || !value.n || value.n>255 ||
        text_equal(value,".") || text_equal(value,"..")) return 0;
    for (unsigned i=0;i<value.n;++i)
        if (value.p[i]=='/' || value.p[i]=='\\' || value.p[i]<32) return 0;
    return 1;
}

static int icon_field(void *ctx,struct text_span key,enum manifest_type type,struct text_span value)
{
    if (!text_equal(key,"CFBundleIconFile")) return 1;
    struct text_span *icon=ctx;
    if (icon->p || type!=manifest_string || !icon_leaf(value)) return 0;
    *icon=value;
    return 1;
}

static void *bundle_icon(const void *key)
{
    extern __attribute__((visibility("hidden"))) const char image_class[];
    char path[1024];
    unsigned contents=main_bundle_length(path)+sizeof "/Contents/"-1;
    if (contents+sizeof "Resources/">sizeof path) return NULL;
    struct text_span manifest={0},icon={0};
    if (key) {
        size_t n=(size_t)appkit_send(key,"lengthOfBytesUsingEncoding:",4UL);
        if (n>255) return NULL;
        icon=(struct text_span){appkit_send(key,"UTF8String"),n};
        if (!icon_leaf(icon)) return NULL;
    } else {
        path_add(path,contents,"Info.plist");
        manifest=launch_map(path,24576);
        if (!manifest.p) return NULL;
        if (!manifest_fields(manifest,icon_field,&icon) || !icon.p) {
            launch_unmap(manifest);
            return NULL;
        }
    }
    unsigned pos=path_add(path,contents,"Resources/");
    int suffix=icon.n>=5 && text_equal((struct text_span){icon.p+icon.n-5,5},".icns");
    unsigned length=icon.n+(suffix ? 0 : 5);
    if (length>255 || pos+length>=sizeof path) {
        if (manifest.p) launch_unmap(manifest);
        return NULL;
    }
    for (unsigned i=0;i<icon.n;++i) path[pos++]=icon.p[i];
    if (manifest.p) launch_unmap(manifest);
    path_add(path,pos,suffix ? "" : ".icns");
    /* The manifest names a resource; only a selected file can be opened. */
    struct image *image=appkit_send(image_class,"alloc");
    if (image_init_file(image,NULL,projected_string(path))) return appkit_borrow(image);
    appkit_send(image,"release");
    return NULL;
}

void *application_icon(void) { return bundle_icon(NULL); }

void *image_from_resources(const void *cls,const char *cmd,const void *key)
{
    if (!key) return NULL;
    void *image=image_named(cls,cmd,key);
    return image ? image : bundle_icon(key);
}

void *workspace_icon(struct darwin_launch_slot *workspace,const char *cmd,const void *name)
{
    return workspace_package(workspace,cmd,name) ? application_icon() : NULL;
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
    if (!p->files || p->directories ||
        !(signed char)(uintptr_t)appkit_send(dir,"isFileURL") ||
        !(signed char)(uintptr_t)appkit_send(appkit_send(dir,"path"),"isEqualToString:",
            projected_string("/Applications"))) appkit_unsupported();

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
    window_content_init(w,(struct view_rect){0,0,mw,mh});
    panel_control(w->content,field_class,(struct view_rect){36,272,708,36},projected_string("Choose an application"));
    panel_control(w->content,field_class,(struct view_rect){36,228,708,32},appkit_send(dir,"path"));
    /* Only buttons can activate. With no match, Tab goes directly to Cancel. */
    struct projected_control *choice=panel_control(w->content,matches ? button_class : field_class,
        (struct view_rect){36,164,708,48},projected_string(matches ? path+start : "No matching applications"));
    panel_control(w->content,button_class,(struct view_rect){612,36,132,40},projected_string("Cancel"));
    long result=window_loop((const void *)0x50005000,w,choice,open_dialog);
    appkit_send(w->content,"release"); w->content=NULL;
    appkit_send(w->title,"release"); w->title=NULL;
    if (result==1) {
        const void *url=appkit_send(dir,"class");
        url=appkit_send(url,"fileURLWithPath:isDirectory:",bundle,1);
        if (!url) appkit_unsupported();
        p->urls=projected_array(&url,1);
    }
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
