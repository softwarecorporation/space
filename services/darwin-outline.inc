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
long outline_clicked_row(struct outline_view *v) { return v->table.clicked_row_plus_one-1; }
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
static void set_expansion(struct tree_node *n,int expanded,int recursive)
{
    size_t count=(size_t)appkit_send(n->children,"count");
    n->flags=expanded && count;
    if (recursive) for (size_t i=0;i<count;i++)
        set_expansion(appkit_send(n->children,"objectAtIndex:",i),expanded,1);
}
static void outline_expansion(struct outline_view *v,const void *item,int expanded,int recursive)
{
    if (!v->tree) return;
    struct tree_node *root=tree_arranged(v->tree);
    if (item) {
        struct tree_node *n=outline_member(v,item);
        if (n) set_expansion(n,expanded,recursive);
    } else {
        size_t count=(size_t)appkit_send(root->children,"count");
        for (size_t i=0;i<count;i++) set_expansion(appkit_send(root->children,"objectAtIndex:",i),expanded,recursive);
    }
    if (!expanded && root->selection && outline_selected_row(v)<0) root->selection=NULL;
}
void outline_expand_children(struct outline_view *v,SEL cmd,const void *item,signed char recursive)
{
    (void)cmd;
    outline_expansion(v,item,1,recursive);
}
void outline_collapse_children(struct outline_view *v,SEL cmd,const void *item,signed char recursive)
{
    (void)cmd;
    outline_expansion(v,item,0,recursive);
}
void outline_expand(struct outline_view *v,SEL cmd,const void *item) { outline_expand_children(v,cmd,item,0); }
void outline_collapse(struct outline_view *v,SEL cmd,const void *item) { outline_collapse_children(v,cmd,item,0); }
void outline_reload(struct outline_view *v)
{
    if (!v->tree) appkit_unsupported();
    tree_rearrange(v->tree);
}
const void *outline_columns(struct outline_view *v)
{
    if (!v->columns) v->columns=projected_array(NULL,0);
    return v->columns;
}
long outline_column_count(struct outline_view *v) { return (long)appkit_send(v->columns,"count"); }
enum { outline_line=22 };
extern __attribute__((visibility("hidden"))) const char outline_change_string[];
static struct area outline_body(struct scroll_container *scroll,struct area r)
{
    struct scroll_clip *header=scroll_child(scroll,1);
    int h=coord(header->bounds.h);
    if (h<=0 || h>=r.h-2 || r.w<3) appkit_unsupported();
    return (struct area){r.x+1,r.y+h+1,r.w-2,r.h-h-2};
}
static void outline_context(struct projected_control *c,int x,int y,const struct backing *b)
{
    struct outline_view *v=scroll_document((void *)c);
    struct area body=outline_body((void *)c,device_rect(c->frame));
    if (!v->menu || x<body.x || x>=body.x+body.w || y<body.y || y>=body.y+body.h) return;
    struct menu *menu=appkit_send(v->menu,"retain");
    long row=(y-body.y)/outline_line;
    if (row<body.h/outline_line && outline_item(v,NULL,row)) v->table.clicked_row_plus_one=row+1;
    menu_popup(menu,NULL,NULL,menu_point(b,x,y),NULL);
    v->table.clicked_row_plus_one=0;
    appkit_send(menu,"release");
}
static int outline_input(struct projected_control *c,int x,int y,unsigned key)
{
    struct outline_view *v=scroll_document((void *)c);
    if (!v->tree || !v->table.display_key) return 0;
    struct area body=outline_body((void *)c,device_rect(c->frame));
    if (!key && (x<body.x || x>=body.x+body.w || y<body.y || y>=body.y+body.h)) return 0;
    long row=(y-body.y)/outline_line;
    if (key) {
        long old=outline_selected_row(v);
        row=old<0 ? 0 : old+(key==128 ? -1 : 1);
    }
    struct tree_node *root=tree_arranged(v->tree);
    struct tree_node *item=row>=0 && row<body.h/outline_line ?
        outline_walk(root,&(struct outline_cursor){.row=row},0) : NULL;
    if ((key && !item) || item==root->selection) return 0;
    root->selection=item;
    appkit_send(default_center(),"postNotificationName:object:",outline_change_string,v);
    return 1;
}
static const void *paint_outline_frame(struct projected_control *c,struct area *r,int y0,int y1)
{
    struct scroll_container *scroll=(void *)c;
    struct outline_view *v=scroll_document(scroll);
    struct area body=outline_body(scroll,*r);
    if (outline_column_count(v)!=1) appkit_unsupported();
    struct table_column *column=appkit_send(v->columns,"objectAtIndex:",0UL);
    fill_box(*r,y0,y1,edge);
    fill_box(body,y0,y1,face);
    struct tree_node *root=v->tree ? tree_arranged(v->tree) : NULL;
    for (long row=0;root && (row+1)*outline_line<=body.h;row++) {
        struct outline_cursor cursor={.row=row};
        struct tree_node *node=outline_walk(root,&cursor,0);
        if (!node) break;
        if (!v->table.display_key) appkit_unsupported();
        const void *value=sort_value(node->model,v->table.display_key);
        const struct text_run *run=value && *(const void *const *)value==text_run_class ? value : NULL;
        size_t len;
        const char *text=foundation_ascii(run ? run->string : value,&len);
        if (!text || len>255) appkit_unsupported();
        for (size_t i=0;i<len;i++) if (text[i]<32 || text[i]>126) appkit_unsupported();
        struct area line={body.x,body.y+row*outline_line,body.w,outline_line};
        if (node==root->selection) fill_box(line,y0,y1,focused_edge);
        draw_text(text,line,line.x+6+16*cursor.level,y0,y1,node==root->selection ? face : run_ink(run));
    }
    *r=(struct area){body.x,r->y+1,body.w,body.y-r->y-2};
    fill_box(*r,y0,y1,paper);
    return column->header->title;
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
const void *column_header(struct table_column *c) { return c->header; }
const void *column_title(struct table_column *c) { return c->header->title; }
const void *header_value(struct column_header *h) { return h->title; }
void header_set_value(struct column_header *h,SEL cmd,const void *value)
{
    (void)cmd;
    if (libsystem_context() || !value) appkit_unsupported();
    appkit_replace(&h->title,value,"copy");
}
void header_cell_dealloc(struct column_header *h)
{
    appkit_send(h->title,"release");
    appkit_super_dealloc(h,column_header_class);
}
const void *column_sort(struct table_column *c) { return c->sort; }
double column_min(struct table_column *c) { return c->min; }
double column_width(struct table_column *c) { return c->width; }
double column_max(struct table_column *c) { return c->max; }
void column_dealloc(struct table_column *c)
{
    appkit_send(c->identifier,"release");
    appkit_send(c->header,"release");
    appkit_send(c->sort,"release");
    appkit_super_dealloc(c,table_column_class);
}
const void *outline_delegate(struct outline_view *v) { return get_delegate(&v->delegate); }
const void *outline_source(struct outline_view *v) { return get_delegate(&v->source); }
void outline_set_delegate(struct outline_view *v,SEL cmd,const void *value)
{
    (void)cmd;
    const void *old=outline_delegate(v);
    if (old && old==value) return;
    if (old) appkit_send(default_center(),"removeObserver:name:object:",old,outline_change_string,v);
    set_delegate(&v->delegate,value);
    observe_delegate(v,value,"outlineViewSelectionDidChange:",outline_change_string);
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
    outline_set_delegate(v,NULL,NULL);
    set_delegate(&v->source,NULL);
    if (outline_column_count(v)) {
        struct table_column *c=appkit_send(v->columns,"objectAtIndex:",0UL);
        c->owner=NULL;
    }
    appkit_send(v->columns,"release");
    appkit_send(v->table.display_key,"release");
    appkit_send(v->tree,"release");
    appkit_send(v->menu,"release");
    appkit_super_dealloc(v,outline_class);
}
