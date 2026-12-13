/* The visual arrays own their children. Resolve cross-links through the
 * parent chain so a retained document cannot outlive a borrowed sibling. */
extern __attribute__((visibility("hidden"))) const char scroll_class[],clip_class[],corner_class[],
    outline_class[],table_header_class[],scroller_class[];
struct scroll_part {
    Class isa;
    struct view_rect frame;
    struct scroll_part *parent;
};
struct scroll_container {
    struct projected_control view;
    unsigned char reserved[16];
    const void *children;
};
struct scroll_clip { struct scroll_container container; struct view_rect bounds; };
struct table_header_view { struct scroll_part view; void *menu; };
struct table_view {
    struct projected_control control;
    const void *display_key;
    long clicked_row_plus_one;
    SEL double_action;
    unsigned long drag_mask[2];
    double alpha;
};
struct outline_view {
    struct table_view table;
    struct tree_controller *tree;
    const void *columns;
    void *menu;
    struct delegate_slot delegate, source;
};
_Static_assert(sizeof(struct scroll_part)==48 && sizeof(struct scroll_container)==96 &&
    sizeof(struct scroll_clip)==128 && sizeof(struct table_view)==120 && sizeof(struct outline_view)==176 &&
    sizeof(struct table_header_view)==56,"scroll view layout");

double table_alpha(struct table_view *v) { return v->alpha; }
void table_set_alpha(struct table_view *v,SEL cmd,double alpha)
{
    (void)cmd;
    if (libsystem_context()!=0 || __builtin_isnan(alpha)) appkit_unsupported();
    v->alpha=alpha<0 ? 0 : alpha>1 ? 1 : alpha;
}

SEL table_double_action(struct table_view *v) { return v->double_action; }
void table_set_double_action(struct table_view *v,SEL cmd,SEL action)
{
    (void)cmd;
    v->double_action=action;
}
unsigned long table_drag_mask(struct table_view *v,SEL cmd,signed char local)
{
    (void)cmd;
    return v->drag_mask[local!=0];
}
void table_set_drag_mask(struct table_view *v,SEL cmd,unsigned long mask,signed char local)
{
    (void)cmd;
    v->drag_mask[local!=0]=mask;
}

extern __attribute__((visibility("hidden"))) const char table_column_class[],sort_class[];
extern __attribute__((visibility("hidden"))) const char column_header_class[];
struct column_header {
    struct button_cell cell;
    const void *title;
};
struct table_column {
    Class isa;
    struct outline_view *owner;
    const void *identifier;
    struct column_header *header;
    const void *sort;
    double min, width, max;
};
_Static_assert(sizeof(struct column_header)==72,"table header cell layout");
_Static_assert(sizeof(struct table_column)==64,"table column layout");

const void *scroll_children(struct scroll_container *v) { return v->children; }
struct view_rect clip_bounds(struct scroll_clip *v) { return v->bounds; }
static void *scroll_child(struct scroll_container *v,size_t index)
{
    return v ? appkit_send(v->children,"objectAtIndex:",index) : NULL;
}
void *scroll_content(struct scroll_container *v) { return scroll_child(v,0); }
void *scroll_horizontal(struct scroll_container *v) { return scroll_child(v,2); }
void *scroll_vertical(struct scroll_container *v) { return scroll_child(v,4); }
void *clip_document(struct scroll_container *v) { return scroll_child(v,0); }
void *scroll_document(struct scroll_container *v) { return clip_document(scroll_content(v)); }
void *enclosing_scroll(struct scroll_part *v) { return v->parent ? v->parent->parent : NULL; }
void *table_header(struct scroll_part *v) { return clip_document(scroll_child(enclosing_scroll(v),1)); }
void *header_table(struct scroll_part *v) { return scroll_document(enclosing_scroll(v)); }

void header_set_menu(struct table_header_view *v,SEL cmd,void *menu)
{
    (void)cmd;
    OBJC_FN(objc_storeStrong,void,void **,void *)(&v->menu,menu);
}
void header_dealloc(struct table_header_view *v)
{
    appkit_send(v->menu,"release");
    appkit_super_dealloc(v,table_header_class);
}

void scroll_dealloc(struct scroll_container *v)
{
    size_t count=(size_t)appkit_send(v->children,"count");
    for (size_t i=0;i<count;++i) {
        struct scroll_part *child=scroll_child(v,i);
        child->parent=NULL;
    }
    appkit_send(v->children,"release");
    appkit_super_dealloc(v,v->view.isa);
}

static void scroll_adopt(struct scroll_container *v,struct scroll_part **parts,unsigned count)
{
    v->children=projected_array(parts,count);
    for (unsigned i=0;i<count;++i) {
        parts[i]->parent=(void *)v;
        appkit_send(parts[i],"release");
    }
}

static void build_scroll(struct main_nib *g,unsigned slot)
{
    const struct darwin_nib_plan *p=&g->plan;
    const struct nib_plan_object *root=&p->objects[slot];
    struct scroll_container *scroll=g->objects[slot]=new_instance(scroll_class);
    scroll->view.frame=projected_rect(root->frame);
    scroll->view.uid=root->uid;
    struct scroll_part *parts[5]={0}, *documents[2]={0};
    struct scroll_clip *header=new_instance(clip_class);
    header->container.view.frame=projected_rect(root->header_clip);
    header->bounds=(struct view_rect){0,0,root->header_clip.w,root->header_clip.h};
    parts[1]=(void *)header;
    parts[3]=new_instance(corner_class);
    parts[3]->frame=(struct view_rect){0,0,root->corner_width,root->corner_height};
    for (unsigned i=0;i<p->object_count;++i) {
        const struct nib_plan_object *o=&p->objects[i];
        if (o->parent!=root->uid && !(o->kind==nib_outline && p->objects[nib_index(g,o->parent)].parent==root->uid)) continue;
        struct scroll_part *v=g->objects[i]=new_instance(g->classes[i]);
        v->frame=projected_rect(o->frame);
        if (o->kind==nib_outline) ((struct table_view *)v)->alpha=1;
        if (o->kind==nib_header || o->kind==nib_outline) documents[o->ordinal]=v;
        else parts[o->ordinal]=v;
        if (o->kind==nib_clip) ((struct scroll_clip *)v)->bounds=projected_rect(o->clip_bounds);
    }
    for (unsigned i=0;i<2;++i) scroll_adopt((void *)parts[i],&documents[i],1);
    scroll_adopt(scroll,parts,5);
}
