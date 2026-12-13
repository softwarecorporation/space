/* 1A543a UIKit table objects. The fragile ABI includes the UITableCell prefix. */
struct table_column { const struct cls *isa; id identifier,title; float width; };
struct table_cell { struct view view; id transient; float right_margin; unsigned flags; id disclosure; };
struct simple_cell { struct table_cell cell; id font,icon; unsigned indent; id title; int color; };
_Static_assert(sizeof(struct table_column)==16 && __builtin_offsetof(struct table_column,width)==12,"UITableColumn");
_Static_assert(sizeof(struct table_cell)==44 && sizeof(struct simple_cell)==64 &&
               __builtin_offsetof(struct simple_cell,title)==56,"UISimpleTableCell");

static id column_init(struct table_column *c,const char *cmd,id title,id identifier,float width) {
    replace_string(&c->title,title,"");
    replace_string(&c->identifier,identifier,"");
    c->width=width;
    return (id)c;
}
static id column_title(struct table_column *c,const char *cmd) { return c->title; }
static id column_identifier(struct table_column *c,const char *cmd) { return c->identifier; }
static float column_width(struct table_column *c,const char *cmd) { return c->width; }
static id column_drop(struct table_column *c,const char *cmd) {
    objc_msgSend(c->identifier,"release");
    objc_msgSend(c->title,"release");
    return foundation_dealloc((id)c,cmd);
}
LIST(column_methods,5,{"initWithTitle:identifier:width:","@20@0:4@8@12f16",(imp)column_init},
     METHOD("title","@",column_title),METHOD("identifier","@",column_identifier),
     METHOD("width","f",column_width),METHOD("dealloc","v",column_drop));
static const struct cls column_meta={&foundation_meta,&foundation_meta,"UITableColumn",0,0x4002,48};
const struct cls uikit_column={&column_meta,&foundation_object,"UITableColumn",0,0x4001,sizeof(struct table_column),0,&column_methods};

static id cell_title(struct simple_cell *c,const char *cmd) { return c->title; }
static void cell_set_title(struct simple_cell *c,const char *cmd,id title) {
    replace_string(&c->title,title,"");
    repaint((id)c);
}
static id cell_drop(struct simple_cell *c,const char *cmd) {
    objc_msgSend(c->title,"release");
    return view_dealloc((id)c,cmd);
}
LIST(cell_methods,3,METHOD("title","@",cell_title),{"setTitle:","v12@0:4@8",(imp)cell_set_title},METHOD("dealloc","v",cell_drop));
static const struct cls cell_meta={&foundation_meta,&view_meta,"UITableCell",0,0x4002,48};
const struct cls uikit_cell={&cell_meta,&uikit_view,"UITableCell",0,0x4001,sizeof(struct table_cell)};
static const struct cls simple_cell_meta={&foundation_meta,&cell_meta,"UISimpleTableCell",0,0x4002,48};
const struct cls uikit_simple_cell={&simple_cell_meta,&uikit_cell,"UISimpleTableCell",0,0x4001,sizeof(struct simple_cell),0,&cell_methods};

struct table {
    struct scroller base;
    id source,columns,action,heights;
    unsigned first_row,visible_rows,first_column,visible_columns;
    id cells,animation;
    int selected,highlighted,rows;
    unsigned reserved[11];
};
_Static_assert(sizeof(struct table)==424 && __builtin_offsetof(struct table,source)==328 &&
               __builtin_offsetof(struct table,cells)==360 && __builtin_offsetof(struct table,selected)==368,"UITable");
static id table_init(struct table *t,const char *cmd,struct rect frame) {
    scroller_init(&t->base,cmd,frame);
    t->selected=-1;
    t->columns=objc_msgSend(objc_msgSend((id)&foundation_mutable_array,"alloc"),"init");
    t->cells=objc_msgSend(objc_msgSend((id)&foundation_mutable_array,"alloc"),"init");
    if (!t->columns || !t->cells) __builtin_trap();
    return (id)t;
}
static id table_empty(struct table *t,const char *cmd) { return table_init(t,cmd,(struct rect){0}); }
static void table_add(struct table *t,const char *cmd,id column) {
    if (!kind(column,&uikit_column) || objc_msgSend(t->columns,"count")) __builtin_trap();
    objc_msgSend(t->columns,"addObject:",column);
}
static void table_delegate(struct table *t,const char *cmd,id delegate) { t->base.delegate=delegate; }
static void table_source(struct table *t,const char *cmd,id source) { t->source=source; }
static id data_source(struct table *t,const char *cmd) { return t->source; }
static id table_columns(struct table *t,const char *cmd) { return t->columns; }
static int table_rows(struct table *t,const char *cmd) { return t->rows; }
static int selected_row(struct table *t,const char *cmd) { return t->selected; }
static void table_reload(struct table *t,const char *cmd) {
    if (t->rows<0) __builtin_trap();
    t->rows=-1; /* Reject recursive reloads during data-source calls. */
    t->selected=-1;
    for (unsigned i=0;i<t->visible_rows;i++) {
        id cell=objc_msgSend(t->cells,"objectAtIndex:",i);
        if (superview(cell,0)==(id)t) { in_window(cell,0); unlink_child((id)t,cell); }
    }
    objc_msgSend(t->cells,"removeAllObjects");
    t->visible_rows=0;
    id column=objc_msgSend(t->columns,"lastObject");
    t->visible_columns=column!=0;
    int rows=column ? (int)objc_msgSend(t->source,"numberOfRowsInTable:",t) : 0;
    if (rows<0) __builtin_trap();
    enum { height=36 };
    int limit=point(bounds((id)t,0).height);
    for (int i=0;i<rows && i*height<limit;i++) {
        id cell=objc_msgSend(t->source,"table:cellForRow:column:",t,i,0);
        if (!kind(cell,&uikit_simple_cell) || superview(cell,0)) __builtin_trap();
        init_frame(cell,0,(struct rect){0,i*height,((struct table_column *)column)->width,height});
        objc_msgSend(t->cells,"addObject:",cell);
        ++t->visible_rows;
        foundation_extra(cell)->row=i;
        attach((id)t,cell,0);
    }
    t->rows=rows;
    repaint((id)t);
}
static void visit_cell(id cell,struct box b,struct pick *p) {
    id parent=superview(cell,0);
    unsigned color=0x283744;
    if (kind(parent,&uikit_table)) {
        struct table *t=(struct table *)parent;
        unsigned i=foundation_extra(cell)->row;
        if (i<t->visible_rows && objc_msgSend(t->cells,"objectAtIndex:",i)==cell) {
            if (p) { p->bar=parent; p->button=i; }
            if (t->selected==(int)i) color=0x426981;
            if (ui_state.pressed==parent && ui_state.button==(int)i) color=0x236878;
        }
    }
    if (p) return;
    panel(b,color);
    id title=objc_msgSend(cell,"title");
    if (title && b.h>=18 && b.w>18) {
        struct box label={b.x+8,b.y+(b.h-18)/2,b.w-16,18};
        uikit_raster(ui_state.visible,&label,0xffffff,(unsigned)objc_msgSend(title,"UTF8String"));
    }
}
static void select_row(id table,int row) {
    ((struct table *)table)->selected=row;
    repaint(table);
}
static id table_drop(struct table *t,const char *cmd) {
    objc_msgSend(t->columns,"release");
    objc_msgSend(t->cells,"release");
    return view_dealloc((id)t,cmd);
}
LIST(table_methods,11,{"initWithFrame:","@24@0:4" RECT "8",(imp)table_init},
     {"addTableColumn:","v12@0:4@8",(imp)table_add},{"setDelegate:","v12@0:4@8",(imp)table_delegate},
     {"setDataSource:","v12@0:4@8",(imp)table_source},METHOD("dataSource","@",data_source),
     METHOD("tableColumns","@",table_columns),METHOD("numberOfRows","i",table_rows),
     METHOD("selectedRow","i",selected_row),METHOD("reloadData","v",table_reload),
     METHOD("dealloc","v",table_drop),METHOD("init","@",table_empty));
static const struct cls table_meta={&foundation_meta,&scroller_meta,"UITable",0,0x4002,48};
const struct cls uikit_table={&table_meta,&uikit_scroller,"UITable",0,0x4001,sizeof(struct table),0,&table_methods};
