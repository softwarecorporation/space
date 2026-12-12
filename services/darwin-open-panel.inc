/* Configuration only. A directory URL conveys no filesystem authority. */
extern __attribute__((visibility("hidden"))) const char save_panel_class[];
struct save_panel {
    struct projected_window window;
    const void *types, *directory;
};
struct open_panel {
    struct save_panel save;
    signed char files, directories, multiple;
};
_Static_assert(sizeof(struct save_panel)==80 && sizeof(struct open_panel)==88, "panel method layout");

void *panel_create(const void *cls)
{
    return appkit_send(new_instance(cls),"autorelease");
}

struct open_panel *open_panel_init(struct open_panel *p)
{
    p->files=1;
    return p;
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
