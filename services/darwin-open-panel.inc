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
_Static_assert(sizeof(struct save_panel)==104 && sizeof(struct open_panel)==120, "panel method layout");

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

const void *open_panel_urls(struct open_panel *p) { return p->urls; }
const void *open_panel_url(struct open_panel *p)
{
    return p->urls ? appkit_send(p->urls,"objectAtIndex:",0UL) : NULL;
}

static struct projected_control *panel_control(struct projected_content *view,const void *cls,
                                               struct view_rect frame,const void *value)
{
    struct projected_control *c=new_instance(cls);
    c->frame=frame;
    control_set_value(c,NULL,value);
    content_add(view,NULL,c);
    appkit_send(c,"release");
    return c;
}

long open_panel_run(struct open_panel *p)
{
    const void *string=foundation_export("_OBJC_CLASS_$_NSString",sizeof "_OBJC_CLASS_$_NSString");
    const void *types=p->save.types,*dir=p->save.directory;
    /* Multiple selection permits a singleton. The guest image exposes at
     * most one application, so both modes have the same possible results. */
    if (!p->files || p->directories ||
        !(signed char)(uintptr_t)appkit_send(dir,"isFileURL") ||
        !(signed char)(uintptr_t)appkit_send(appkit_send(dir,"path"),"isEqualToString:",
            projected_string(string,"/Applications"))) appkit_unsupported();

    int matches=!types;
    if (types) {
        const void *extension=projected_string(string,"app");
        const void *uti=projected_string(string,"com.apple.application-bundle");
        size_t count=(size_t)appkit_send(types,"count");
        for (size_t i=0;i<count && !matches;++i) {
            const void *type=appkit_send(types,"objectAtIndex:",i);
            matches=(signed char)(uintptr_t)appkit_send(type,"isEqualToString:",extension) ||
                (signed char)(uintptr_t)appkit_send(type,"isEqualToString:",uti);
        }
    }

    /* The image carries one main bundle. Require its selected filesystem rows,
     * not just an executable path record, before offering it as a choice. */
    char path[1024];
    unsigned end=main_bundle_length(path),start=sizeof "/Applications/"-1;
    if (end<=start+4 || !text_equal((struct text_span){(unsigned char *)path,start},"/Applications/") ||
        !text_equal((struct text_span){(unsigned char *)path+end-4,4},".app")) appkit_unsupported();
    int width=0;
    for (unsigned i=start;i<end;i++) {
        unsigned ch=(unsigned char)path[i];
        if (ch<32 || ch>126 || ch=='/') appkit_unsupported();
        width+=glyphs[ch-32].advance;
    }
    if (width>680) appkit_unsupported();
    path[end]=0;
    const void *bundle=projected_string(string,path);
    const void *manager=appkit_send(foundation_export("_OBJC_CLASS_$_NSFileManager",
        sizeof "_OBJC_CLASS_$_NSFileManager"),"defaultManager");
    if (!(signed char)(uintptr_t)appkit_send(manager,"fileExistsAtPath:",bundle)) appkit_unsupported();
    appkit_replace(&p->urls,NULL,"retain");
    struct projected_window *w=&p->save.window;
    window_content_init(w,(struct view_rect){0,0,mw,mh});
    panel_control(w->content,field_class,(struct view_rect){36,272,708,36},projected_string(string,"Choose an application"));
    panel_control(w->content,field_class,(struct view_rect){36,228,708,32},appkit_send(dir,"path"));
    /* Only buttons can activate. With no match, Tab goes directly to Cancel. */
    struct projected_control *choice=panel_control(w->content,matches ? button_class : field_class,
        (struct view_rect){36,164,708,48},projected_string(string,matches ? path+start : "No matching applications"));
    panel_control(w->content,button_class,(struct view_rect){612,36,132,40},projected_string(string,"Cancel"));
    long result=modal_loop((const void *)0x50005000,w,choice);
    appkit_send(w->content,"release"); w->content=NULL;
    appkit_send(w->title,"release"); w->title=NULL;
    if (result) {
        const void *url=appkit_send(dir,"class");
        url=appkit_send(url,"fileURLWithPath:isDirectory:",bundle,1);
        if (!url) appkit_unsupported();
        p->urls=appkit_send(foundation_export("_OBJC_CLASS_$_NSArray",sizeof "_OBJC_CLASS_$_NSArray"),
            "arrayWithObjects:count:",&url,1UL);
        if (!p->urls) appkit_unsupported();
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
