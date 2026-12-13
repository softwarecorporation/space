/* The validated graph has one outline per tree. Expansion belongs to this
 * arrangement's nodes, never the guest dictionaries. A rebuild starts closed. */
struct outline_cursor {
    const void *item;
    long row, next, level;
};
static struct tree_node *outline_walk(struct tree_node *parent,struct outline_cursor *cursor,long level)
{
    size_t count=(size_t)appkit_send(parent->children,"count");
    for (size_t i=0;i<count;++i) {
        struct tree_node *child=appkit_send(parent->children,"objectAtIndex:",i);
        if (child==cursor->item || cursor->row==cursor->next) {
            cursor->level=level;
            return child;
        }
        ++cursor->next;
        if (child->flags) {
            struct tree_node *found=outline_walk(child,cursor,level+1);
            if (found) return found;
        }
    }
    return NULL;
}
static struct tree_node *outline_find(struct outline_view *v,struct outline_cursor *cursor)
{
    return v->tree ? outline_walk(tree_arranged(v->tree),cursor,0) : NULL;
}
long outline_rows(struct outline_view *v)
{
    struct outline_cursor c={.row=-1};
    outline_find(v,&c);
    return c.next;
}
struct tree_node *outline_item(struct outline_view *v,SEL cmd,long row)
{
    (void)cmd;
    return outline_find(v,&(struct outline_cursor){.row=row});
}
long outline_level(struct outline_view *v,SEL cmd,long row)
{
    (void)cmd;
    struct outline_cursor c={.row=row};
    return outline_find(v,&c) ? c.level : -1;
}
long outline_row(struct outline_view *v,SEL cmd,const void *item)
{
    (void)cmd;
    struct outline_cursor c={.row=-1,.item=item};
    return outline_find(v,&c) ? c.next : -1;
}
/* No row tracking session exists while validating an external menu. */
long outline_clicked_row(void) { return -1; }
long outline_selected_row(struct outline_view *v)
{
    struct tree_node *root=v->tree ? tree_arranged(v->tree) : NULL;
    if (!root || !root->selection) return -1;
    struct outline_cursor c={.row=-1,.item=root->selection};
    return outline_walk(root,&c,0) ? c.next : -1;
}
long outline_selected_count(struct outline_view *v) { return outline_selected_row(v)>=0; }
signed char outline_is_selected(struct outline_view *v,SEL cmd,long row)
{
    (void)cmd;
    return row>=0 && outline_selected_row(v)==row;
}
void outline_select(struct outline_view *v,SEL cmd,long row,signed char extend)
{
    struct tree_node *item=outline_item(v,cmd,row);
    if (!item || extend) appkit_unsupported();
    v->tree->root->selection=item;
}
void outline_deselect_all(struct outline_view *v)
{
    if (v->tree && v->tree->root) v->tree->root->selection=NULL;
}
void outline_deselect(struct outline_view *v,SEL cmd,long row)
{
    if (outline_is_selected(v,cmd,row)) outline_deselect_all(v);
}
static struct tree_node *outline_member(struct outline_view *v,const void *item)
{
    return outline_find(v,&(struct outline_cursor){.row=-1,.item=item});
}
signed char outline_expandable(struct outline_view *v,SEL cmd,const void *item)
{
    (void)cmd;
    struct tree_node *n=outline_member(v,item);
    return n && !node_leaf(n);
}
signed char outline_expanded(struct outline_view *v,SEL cmd,const void *item)
{
    (void)cmd;
    struct tree_node *n=outline_member(v,item);
    return n && n->flags;
}
void outline_expand(struct outline_view *v,SEL cmd,const void *item)
{
    (void)cmd;
    struct tree_node *n=outline_member(v,item);
    if (n && !node_leaf(n)) n->flags=1;
}
void outline_collapse(struct outline_view *v,SEL cmd,const void *item)
{
    (void)cmd;
    struct tree_node *n=outline_member(v,item);
    if (!n) return;
    n->flags=0;
    for (struct tree_node *p=v->tree->root->selection;p;p=p->parent)
        if (p->parent==n) { outline_deselect_all(v); break; }
}
const void *outline_columns(struct outline_view *v)
{
    if (!v->columns) v->columns=projected_array(NULL,0);
    return v->columns;
}
long outline_column_count(struct outline_view *v) { return (long)appkit_send(v->columns,"count"); }
static const void *paint_outline_frame(struct projected_control *c,struct area *r,int y0,int y1)
{
    struct scroll_container *scroll=(void *)c;
    struct outline_view *v=scroll_document(scroll);
    struct scroll_clip *header=scroll_child(scroll,1);
    int h=coord(header->bounds.h);
    if (outline_rows(v) || outline_column_count(v)!=1 || h<=0 || h>=r->h-2 || r->w<3) appkit_unsupported();
    struct table_column *column=appkit_send(v->columns,"objectAtIndex:",0UL);
    fill_box(*r,y0,y1,edge);
    fill_box((struct area){r->x+1,r->y+h+1,r->w-2,r->h-h-2},y0,y1,face);
    *r=(struct area){r->x+1,r->y+1,r->w-2,h-1};
    fill_box(*r,y0,y1,paper);
    return column->title;
}

struct table_column *outline_column(struct outline_view *v,SEL cmd,const void *identifier)
{
    (void)cmd;
    if (!outline_column_count(v)) return NULL;
    struct table_column *c=appkit_send(v->columns,"objectAtIndex:",0UL);
    return (signed char)(uintptr_t)appkit_send(c->identifier,"isEqualToString:",identifier) ? c : NULL;
}
long outline_column_index(struct outline_view *v,SEL cmd,const void *identifier)
{
    return outline_column(v,cmd,identifier) ? 0 : -1;
}
void *column_owner(struct table_column *c) { return c->owner; }
const void *column_identifier(struct table_column *c) { return c->identifier; }
const void *column_title(struct table_column *c) { return c->title; }
const void *column_sort(struct table_column *c) { return c->sort; }
double column_min(struct table_column *c) { return c->min; }
double column_width(struct table_column *c) { return c->width; }
double column_max(struct table_column *c) { return c->max; }
void column_dealloc(struct table_column *c)
{
    appkit_send(c->identifier,"release");
    appkit_send(c->title,"release");
    appkit_send(c->sort,"release");
    appkit_super_dealloc(c,table_column_class);
}
const void *outline_delegate(struct outline_view *v) { return get_delegate(&v->delegate); }
const void *outline_source(struct outline_view *v) { return get_delegate(&v->source); }
void outline_set_delegate(struct outline_view *v,SEL cmd,const void *value)
{
    (void)cmd;
    set_delegate(&v->delegate,value);
}
void outline_set_source(struct outline_view *v,SEL cmd,const void *value)
{
    (void)cmd;
    set_delegate(&v->source,value);
}
void *outline_menu(struct outline_view *v) { return v->menu; }
void outline_set_menu(struct outline_view *v,SEL cmd,void *menu)
{
    (void)cmd;
    OBJC_FN(objc_storeStrong,void,void **,void *)(&v->menu,menu);
}
void outline_dealloc(struct outline_view *v)
{
    set_delegate(&v->delegate,NULL);
    set_delegate(&v->source,NULL);
    if (outline_column_count(v)) {
        struct table_column *c=appkit_send(v->columns,"objectAtIndex:",0UL);
        c->owner=NULL;
    }
    appkit_send(v->columns,"release");
    appkit_send(v->tree,"release");
    appkit_send(v->menu,"release");
    appkit_super_dealloc(v,outline_class);
}
